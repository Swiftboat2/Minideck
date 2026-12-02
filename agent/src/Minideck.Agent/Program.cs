namespace Minideck.Agent;

internal static class Program
{
    [STAThread]
    private static void Main(string[] args)
    {
        // Diagnóstico sin deck: una lectura de sensores en pantalla (o en un archivo si se pasa ruta).
        if (args.Length > 0 && args[0] == "--probar")
        {
            using var sensors = new Sensors();
            Thread.Sleep(1000);  // el contador de CPU necesita un intervalo
            var line = Minideck.Agent.Core.MetricsLine.Format(sensors.Read());
            if (args.Length > 1) File.WriteAllText(args[1], line);
            else MessageBox.Show(line, "Minideck Agent: lectura de sensores");
            return;
        }

        // Una sola instancia: si ya corre, no abre otra (las dos pelearían por el puerto COM).
        using var mutex = new Mutex(initiallyOwned: true, @"Local\MinideckAgent", out var first);
        if (!first) return;

        ApplicationConfiguration.Initialize();
        Application.Run(new TrayApp());
    }
}
