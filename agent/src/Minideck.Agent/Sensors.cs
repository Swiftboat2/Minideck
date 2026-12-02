using System.Diagnostics;
using System.Runtime.InteropServices;
using LibreHardwareMonitor.Hardware;
using Minideck.Agent.Core;
using NAudio.CoreAudioApi;

namespace Minideck.Agent;

/// <summary>
/// Lee CPU, RAM, GPU y volumen sin permisos de administrador.
/// CPU: contador de Windows (mismo valor que el Administrador de tareas). RAM: GlobalMemoryStatusEx.
/// GPU: LibreHardwareMonitor solo con GPU habilitada (usa APIs del fabricante, sin driver).
/// Volumen y mute: Core Audio del dispositivo de salida por defecto.
/// </summary>
public sealed class Sensors : IDisposable
{
    private readonly PerformanceCounter? _cpu;
    private readonly Computer? _computer;
    private readonly MMDeviceEnumerator? _audio;

    public Sensors()
    {
        try
        {
            _cpu = new PerformanceCounter("Processor Information", "% Processor Utility", "_Total");
            _cpu.NextValue();  // la primera lectura siempre es 0
        }
        catch { _cpu = null; }

        try
        {
            _computer = new Computer { IsGpuEnabled = true };
            _computer.Open();
        }
        catch { _computer = null; }

        try { _audio = new MMDeviceEnumerator(); }
        catch { _audio = null; }
    }

    public MetricsSnapshot Read()
    {
        float? cpu = null;
        try { if (_cpu != null) cpu = _cpu.NextValue(); } catch { }

        var (gpu, gpuTemp) = ReadGpu();
        var (vol, mute) = ReadAudio();
        return new MetricsSnapshot(cpu, gpu, gpuTemp, ReadRam(), vol, mute);
    }

    private (float?, float?) ReadGpu()
    {
        if (_computer == null) return (null, null);
        try
        {
            foreach (var hw in _computer.Hardware)
            {
                if (hw.HardwareType is not (HardwareType.GpuNvidia or HardwareType.GpuAmd or HardwareType.GpuIntel)) continue;
                hw.Update();
                float? load = hw.Sensors.FirstOrDefault(s => s.SensorType == SensorType.Load && s.Name == "GPU Core")?.Value;
                float? temp = hw.Sensors.FirstOrDefault(s => s.SensorType == SensorType.Temperature && s.Name.StartsWith("GPU Core"))?.Value;
                // la primera GPU dedicada con datos gana (en equipos con integrada + dedicada)
                if (load != null || temp != null) return (load, temp);
            }
        }
        catch { }
        return (null, null);
    }

    private (float?, bool?) ReadAudio()
    {
        if (_audio == null) return (null, null);
        try
        {
            using var dev = _audio.GetDefaultAudioEndpoint(DataFlow.Render, Role.Multimedia);
            var ep = dev.AudioEndpointVolume;
            return (ep.MasterVolumeLevelScalar * 100f, ep.Mute);
        }
        catch { return (null, null); }  // sin dispositivo de salida
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct MemoryStatusEx
    {
        public uint dwLength, dwMemoryLoad;
        public ulong ullTotalPhys, ullAvailPhys, ullTotalPageFile, ullAvailPageFile, ullTotalVirtual, ullAvailVirtual, ullAvailExtendedVirtual;
    }

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern bool GlobalMemoryStatusEx(ref MemoryStatusEx buffer);

    private static float? ReadRam()
    {
        var m = new MemoryStatusEx { dwLength = (uint)Marshal.SizeOf<MemoryStatusEx>() };
        return GlobalMemoryStatusEx(ref m) ? m.dwMemoryLoad : null;
    }

    public void Dispose()
    {
        _cpu?.Dispose();
        try { _computer?.Close(); } catch { }
        _audio?.Dispose();
    }
}
