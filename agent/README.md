# Minideck Agent

App de bandeja de Windows (opcional) que manda métricas de la PC al Minideck por USB, una vez por segundo:
CPU, GPU (carga y temperatura), RAM, volumen y mute. Corre **sin permisos de administrador** (por eso no hay
temperatura de CPU).

## Uso

1. Instalá el [.NET 8 Desktop Runtime](https://dotnet.microsoft.com/download/dotnet/8.0) (si ya tenés el SDK, no hace falta).
2. Ejecutá `MinideckAgent.exe`. Aparece un ícono en la bandeja; clic derecho muestra el estado,
   "Iniciar con Windows" y "Salir".
3. Enchufá el Minideck: el agente lo encuentra solo (VID 303A + saludo) y se reconecta si lo desenchufás.

Diagnóstico sin deck: `MinideckAgent.exe --probar` muestra una lectura de sensores.

## Compilar

```powershell
dotnet test tests\Minideck.Agent.Tests
dotnet publish src\Minideck.Agent -c Release -r win-x64 -o dist
```

## Protocolo

- Agente → deck: `{"hello":"minideck-agent"}\n`; el firmware responde `{"minideck":"<versión>"}\n`.
  Así se distingue del bootloader ROM, que usa el mismo VID/PID.
- Después, una línea por segundo: `{"cpu":23,"gpu":10,"gpu_t":49,"ram":61,"vol":40,"mute":false}\n`.
  Los valores que no se pueden leer se omiten.
