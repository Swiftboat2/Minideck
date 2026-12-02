using System.IO.Ports;
using System.Management;
using Minideck.Agent.Core;
using Handshake = Minideck.Agent.Core.Handshake;

namespace Minideck.Agent;

/// <summary>
/// Encuentra el puerto serie del Minideck (VID 303A + saludo), le manda una línea de métricas por segundo
/// y se reconecta solo si el deck se desenchufa.
/// </summary>
public sealed class DeckLink : IDisposable
{
    private SerialPort? _port;
    public string? PortName => _port?.PortName;
    public string? Firmware { get; private set; }
    public bool Connected => _port is { IsOpen: true };

    /// <summary>Puertos COM de Espressif según WMI (no abre nada).</summary>
    public static List<string> CandidatePorts()
    {
        var result = new List<string>();
        try
        {
            using var q = new ManagementObjectSearcher("SELECT Name, PNPDeviceID FROM Win32_PnPEntity WHERE Name LIKE '%(COM%'");
            foreach (ManagementObject o in q.Get())
            {
                var id = o["PNPDeviceID"] as string ?? "";
                var com = PortMatcher.ComFromName(o["Name"] as string ?? "");
                if (com != null && PortMatcher.IsCandidate(id)) result.Add(com);
            }
        }
        catch { }
        return result;
    }

    /// <summary>Prueba cada candidato con el saludo. Devuelve true si quedó conectado.</summary>
    public bool TryConnect()
    {
        if (Connected) return true;
        foreach (var name in CandidatePorts())
        {
            SerialPort? p = null;
            try
            {
                p = new SerialPort(name, 115200) { DtrEnable = true, RtsEnable = true, ReadTimeout = 300, WriteTimeout = 500, NewLine = "\n" };
                p.Open();
                p.DiscardInBuffer();
                p.Write(Handshake.Hello);
                var until = DateTime.UtcNow.AddMilliseconds(1500);
                while (DateTime.UtcNow < until)
                {
                    string line;
                    try { line = p.ReadLine(); } catch (TimeoutException) { continue; }
                    if (!Handshake.IsReply(line.Trim())) continue;  // puede llegar log del deck antes
                    Firmware = Handshake.FirmwareVersion(line.Trim());
                    _port = p;
                    return true;
                }
            }
            catch { }
            try { p?.Dispose(); } catch { }
        }
        return false;
    }

    public void Send(MetricsSnapshot s)
    {
        if (_port == null) return;
        try
        {
            _port.Write(MetricsLine.Format(s));
            if (_port.BytesToRead > 0) _port.DiscardInBuffer();  // el log del deck no se usa acá
        }
        catch { Drop(); }
    }

    public void Drop()
    {
        try { _port?.Dispose(); } catch { }
        _port = null;
        Firmware = null;
    }

    public void Dispose() => Drop();
}
