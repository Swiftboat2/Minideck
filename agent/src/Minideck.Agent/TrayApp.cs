using Microsoft.Win32;

namespace Minideck.Agent;

/// <summary>Icono en la bandeja del sistema. Sin ventanas: estado, iniciar con Windows y salir.</summary>
public sealed class TrayApp : ApplicationContext
{
    private const string RunKey = @"Software\Microsoft\Windows\CurrentVersion\Run";
    private const string RunName = "MinideckAgent";

    private readonly NotifyIcon _icon;
    private readonly ToolStripMenuItem _status = new("Buscando el Minideck…") { Enabled = false };
    private readonly ToolStripMenuItem _autostart = new("Iniciar con Windows") { CheckOnClick = true };
    private readonly Sensors _sensors = new();
    private readonly DeckLink _link = new();
    private readonly System.Windows.Forms.Timer _timer = new() { Interval = 1000 };
    private DateTime _nextSearch = DateTime.MinValue;
    private bool _working;

    public TrayApp()
    {
        _autostart.Checked = IsAutostart();
        _autostart.CheckedChanged += (_, _) => SetAutostart(_autostart.Checked);

        var menu = new ContextMenuStrip();
        menu.Items.Add(_status);
        menu.Items.Add(new ToolStripSeparator());
        menu.Items.Add(_autostart);
        menu.Items.Add("Salir", null, (_, _) => ExitThread());

        _icon = new NotifyIcon { Icon = SystemIcons.Application, Text = "Minideck Agent", ContextMenuStrip = menu, Visible = true };
        _timer.Tick += async (_, _) => await TickAsync();
        _timer.Start();
    }

    private async Task TickAsync()
    {
        if (_working) return;
        _working = true;
        try
        {
            if (!_link.Connected)
            {
                if (DateTime.UtcNow < _nextSearch) return;
                var ok = await Task.Run(_link.TryConnect);
                _nextSearch = DateTime.UtcNow.AddSeconds(3);
                SetStatus(ok ? $"Conectado a {_link.PortName} · firmware {_link.Firmware}" : "Buscando el Minideck…");
                if (!ok) return;
            }
            var snapshot = await Task.Run(_sensors.Read);
            await Task.Run(() => _link.Send(snapshot));
            if (!_link.Connected) SetStatus("Se desconectó el Minideck. Buscando…");
        }
        finally { _working = false; }
    }

    private void SetStatus(string text)
    {
        _status.Text = text;
        _icon.Text = text.Length > 63 ? text[..63] : text;  // límite de Windows para el tooltip
    }

    private static bool IsAutostart()
    {
        using var k = Registry.CurrentUser.OpenSubKey(RunKey);
        return k?.GetValue(RunName) is string;
    }

    private static void SetAutostart(bool on)
    {
        using var k = Registry.CurrentUser.CreateSubKey(RunKey);
        if (on) k.SetValue(RunName, $"\"{Environment.ProcessPath}\"");
        else k.DeleteValue(RunName, throwOnMissingValue: false);
    }

    protected override void Dispose(bool disposing)
    {
        if (disposing)
        {
            _timer.Dispose();
            _icon.Visible = false;
            _icon.Dispose();
            _link.Dispose();
            _sensors.Dispose();
        }
        base.Dispose(disposing);
    }
}
