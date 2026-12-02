using Minideck.Agent.Core;
using Xunit;

public class MetricsLineTests
{
    [Fact]
    public void FormatsAllFieldsAsOneJsonLine()
    {
        var s = new MetricsSnapshot(Cpu: 23.4f, Gpu: 10f, GpuTemp: 48.6f, Ram: 61f, Volume: 40f, Muted: false);
        Assert.Equal("{\"cpu\":23,\"gpu\":10,\"gpu_t\":49,\"ram\":61,\"vol\":40,\"mute\":false}\n", MetricsLine.Format(s));
    }

    [Fact]
    public void OmitsUnknownValues()
    {
        var s = new MetricsSnapshot(Cpu: 5f, Gpu: null, GpuTemp: null, Ram: 50f, Volume: null, Muted: null);
        Assert.Equal("{\"cpu\":5,\"ram\":50}\n", MetricsLine.Format(s));
    }

    [Fact]
    public void ClampsPercentagesAndDropsNaN()
    {
        var s = new MetricsSnapshot(Cpu: 130f, Gpu: float.NaN, GpuTemp: -3f, Ram: 100.4f, Volume: 0f, Muted: true);
        Assert.Equal("{\"cpu\":100,\"ram\":100,\"vol\":0,\"mute\":true}\n", MetricsLine.Format(s));
    }
}

public class PortMatcherTests
{
    [Theory]
    [InlineData(@"USB\VID_303A&PID_1001&MI_00\7&1A2B3C&0&0000", true)]
    [InlineData(@"USB\VID_303a&PID_4002&MI_02\8&ABC&0&0002", true)]
    [InlineData(@"USB\VID_1A86&PID_7523\5&123&0&2", false)]
    [InlineData(@"FTDIBUS\VID_0403+PID_6001+A50285BIA\0000", false)]
    [InlineData("", false)]
    public void RecognizesEspressifPorts(string pnpId, bool expected)
    {
        Assert.Equal(expected, PortMatcher.IsCandidate(pnpId));
    }

    [Fact]
    public void ExtractsComPortFromFriendlyName()
    {
        Assert.Equal("COM7", PortMatcher.ComFromName("Dispositivo serie USB (COM7)"));
        Assert.Null(PortMatcher.ComFromName("Sin puerto"));
    }
}

public class HandshakeTests
{
    [Fact]
    public void HelloIsTheLineTheFirmwareExpects()
    {
        Assert.Equal("{\"hello\":\"minideck-agent\"}\n", Handshake.Hello);
    }

    [Theory]
    [InlineData("{\"minideck\":\"0.1.0\"}", true)]
    [InlineData("Minideck 0.1.0 listo: 3 perfiles", false)]
    [InlineData("{\"cpu\":3}", false)]
    [InlineData("garbage{", false)]
    public void RecognizesReply(string line, bool expected)
    {
        Assert.Equal(expected, Handshake.IsReply(line));
    }

    [Fact]
    public void ExtractsFirmwareVersion()
    {
        Assert.Equal("0.1.0", Handshake.FirmwareVersion("{\"minideck\":\"0.1.0\"}"));
    }
}
