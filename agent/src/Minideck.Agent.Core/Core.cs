using System.Globalization;
using System.Text;
using System.Text.Json;
using System.Text.RegularExpressions;

namespace Minideck.Agent.Core;

/// <summary>Una lectura de sensores. null = no disponible en este equipo (se omite de la línea).</summary>
public sealed record MetricsSnapshot(float? Cpu, float? Gpu, float? GpuTemp, float? Ram, float? Volume, bool? Muted);

/// <summary>Arma la línea JSON que entiende el firmware (una por segundo, terminada en \n).</summary>
public static class MetricsLine
{
    public static string Format(MetricsSnapshot s)
    {
        var sb = new StringBuilder("{");
        Add(sb, "cpu", Percent(s.Cpu));
        Add(sb, "gpu", Percent(s.Gpu));
        Add(sb, "gpu_t", Temperature(s.GpuTemp));
        Add(sb, "ram", Percent(s.Ram));
        Add(sb, "vol", Percent(s.Volume));
        if (s.Muted is bool m) Append(sb, "mute", m ? "true" : "false");
        return sb.Append("}\n").ToString();
    }

    private static int? Percent(float? v) =>
        v is float f && float.IsFinite(f) ? (int)Math.Clamp(MathF.Round(f), 0, 100) : null;

    // Temperatura en °C: negativa o absurda = sensor roto, se omite.
    private static int? Temperature(float? v) =>
        v is float f && float.IsFinite(f) && f >= 0 && f < 200 ? (int)MathF.Round(f) : null;

    private static void Add(StringBuilder sb, string key, int? value)
    {
        if (value is int i) Append(sb, key, i.ToString(CultureInfo.InvariantCulture));
    }

    private static void Append(StringBuilder sb, string key, string raw)
    {
        if (sb.Length > 1) sb.Append(',');
        sb.Append('"').Append(key).Append("\":").Append(raw);
    }
}

/// <summary>Reconoce puertos COM de Espressif (VID 303A) a partir de los datos de WMI.</summary>
public static class PortMatcher
{
    private static readonly Regex Com = new(@"\((COM\d+)\)", RegexOptions.CultureInvariant);

    public static bool IsCandidate(string pnpDeviceId) =>
        pnpDeviceId.Contains("VID_303A", StringComparison.OrdinalIgnoreCase);

    public static string? ComFromName(string name)
    {
        var m = Com.Match(name);
        return m.Success ? m.Groups[1].Value : null;
    }
}

/// <summary>Saludo con el firmware: distingue el Minideck del bootloader ROM (mismo VID/PID).</summary>
public static class Handshake
{
    public const string Hello = "{\"hello\":\"minideck-agent\"}\n";

    public static bool IsReply(string line) => FirmwareVersion(line) != null;

    public static string? FirmwareVersion(string line)
    {
        try
        {
            using var doc = JsonDocument.Parse(line);
            return doc.RootElement.ValueKind == JsonValueKind.Object
                && doc.RootElement.TryGetProperty("minideck", out var v)
                && v.ValueKind == JsonValueKind.String
                ? v.GetString()
                : null;
        }
        catch (JsonException) { return null; }
    }
}
