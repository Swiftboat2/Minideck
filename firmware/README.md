# Minideck — firmware

Firmware del macro pad Minideck para la **Waveshare ESP32-S3-LCD-1.47B**: 9 teclas en matriz 3×3, encoder EC11 y pantalla ST7789 en horizontal.
Por USB aparece como teclado, control multimedia, rueda de mouse, canal de configuración (HID vendor `0xFF00`) y puerto serie para métricas.

## Requisitos

- [PlatformIO Core](https://platformio.org/) (`python -m pip install -U platformio`).
- En Windows, compilá para el ESP32 desde **PowerShell o cmd**, no desde Git Bash: las herramientas de Espressif rechazan MSYS/MinGW.
- Para las pruebas en la PC (`native`) hace falta `g++` en el PATH (por ejemplo WinLibs: `winget install BrechtSanders.WinLibs.POSIX.UCRT`).
- `platformio.ini` guarda las herramientas en `D:/platformio-core` (`core_dir`). Si compilás en otra PC, cambiá o borrá esa línea.

## Comandos

```powershell
pio test -e native                 # pruebas de la lógica en la PC
pio run -e deck                    # compilar el firmware
pio run -e deck -t upload          # cargarlo en la placa por USB
pio run -e bringup -t upload       # firmware de prueba de hardware (ver abajo)
pio device monitor                 # monitor serie
python tools/make_manifest.py      # binarios + manifest.json para actualizar desde la web (en dist/)
```

## Pines

Todos en `src/pins.h`. Índice de tecla = fila × 3 + columna; la fila 0 es la de atrás (junto a la pantalla).

| Señal | GPIO |
|---|---|
| Filas 0 / 1 / 2 | 1 / 2 / 4 |
| Columnas 0 / 1 / 2 | 5 / 6 / 7 |
| Encoder A / B / pulsador | 8 / 9 / 10 |
| LCD MOSI / SCLK / CS / DC / RST / BL | 45 / 40 / 42 / 41 / 39 / 46 |

Matriz con diodos 1N4148 de columna a fila (la banda del diodo hacia la fila). El común del encoder y el pulsador van a GND.

## Primera prueba de hardware

1. `pio run -e bringup -t upload` y `pio device monitor`.
2. Cada tecla tiene que imprimir un solo `KEY n DOWN` y un solo `KEY n UP`.
3. Cada clic del encoder tiene que imprimir exactamente un `ENC +1` o `ENC -1`.
   - Si imprime 2 o ninguno por clic: cambiá `steps_per_detent` en la configuración (2 o 4).
   - Si gira al revés: intercambiá `ENC_A` y `ENC_B` en `src/pins.h`.
4. Si la pantalla se ve al revés: en `src/display.h` cambiá `kDisplayRotation` de 1 a 3.

## Recuperación

Si un firmware deja de aparecer por USB: con un clip, mantené apretado **BOOT** por el agujero de la pared trasera mientras enchufás el cable. El ESP32 entra en modo de carga y podés volver a flashear. La configuración y los iconos guardados no se borran.
