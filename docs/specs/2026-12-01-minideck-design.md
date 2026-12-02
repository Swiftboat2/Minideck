# Minideck — Diseño

Fecha: 2026-12-01 · Estado: borrador para revisión

## 1. Intención

Construir un macro pad compacto estilo Stream Deck: 9 teclas mecánicas (3×3), un encoder rotativo con pulsador y una pantalla de 1,47", sobre un ESP32-S3 Waveshare, con carcasa y keycaps impresas en 3D. Electrónica artesanal en placa perforada, firmware propio y configuración desde el navegador. Es un prototipo funcional que más adelante debería poder pasar a una PCB propia y a un producto más terminado, así que las decisiones de firmware y protocolo tienen que sobrevivir a ese cambio.

## 2. Objetivos, no-objetivos y anti-objetivos

**Objetivos**
- 9 teclas totalmente configurables: atajos, combinaciones, texto/macro, multimedia, abrir programas, cambio de perfil.
- Encoder: volumen por defecto, pulsación = mute; configurable por perfil.
- Varios perfiles (mínimo 3 por defecto: General, Multimedia, Libre; hasta 8).
- Pantalla con el mapa del perfil activo (iconos 3×3), nombre de perfil, estados y, si el agente corre, métricas de la PC (CPU, GPU, RAM, temperaturas).
- Configuración desde una página web (Chrome/Edge) por USB, sin instalar nada. Desde la misma web se actualiza el firmware.
- Todo lo básico (teclas, encoder, perfiles, iconos) funciona sin ninguna app abierta: la configuración vive en el ESP32.

**No-objetivos (por ahora)**
- Pantalla por tecla (la LCD es una sola tira de 172×320).
- Inalámbrico (WiFi/Bluetooth) para uso normal.
- Agente de métricas para macOS/Linux.
- Iluminación RGB por tecla.

**Anti-objetivos (fracaso aunque “funcione”)**
- Que una tecla falle, rebote o produzca pulsaciones fantasma.
- Que el deck dependa de una app abierta para las funciones básicas o pierda la configuración.
- Que la configuración requiera instalar toolchains o drivers.

## 3. Restricciones

### 3.1 Hardware disponible
- Waveshare **ESP32-S3-LCD-1.47B** (con cargador de batería e IMU QMI8658); PCB 36,37 × 20,32 mm, 4 agujeros M2, header con GPIO 1–11, 3V3, G, VBUS, BAT, RXD, TXD; botones BOOT/RST laterales cerca del USB-C. ESP32-S3R8, 16 MB flash, 8 MB PSRAM (octal), LCD ST7789 172×320, slot microSD, LED RGB, USB-C nativo.
- 9 switches Blue de un teclado Redragon (tipo Outemu, compatibles MX, 2 patas metálicas). Clicky.
- 9 diodos 1N4148, encoder EC11 (20 pulsos, con pulsador), placa perforada 10×10 cm, cable 28 AWG.

### 3.2 Pines ocupados de la placa (según wiki de Waveshare)
| Uso | GPIO |
|---|---|
| LCD MOSI / SCLK / CS / DC / RST / BL | 45 / 40 / 42 / 41 / 39 / **46** (variante 1.47B) |
| IMU QMI8658 (I2C) | pines no documentados en la wiki; no están en el header 1–11 |
| microSD (SDMMC 4 bits) CMD/SCK/D0/D1/D2/D3 | 15 / 14 / 16 / 18 / 17 / 21 |
| LED RGB | 38 |
| USB D− / D+ | 19 / 20 |
| PSRAM octal (inferido por ESP32-S3R8) | 33–37 |
| Strapping (evitar) | 0, 3, 45, 46 |

### 3.3 Asignación propuesta (PROVISIONAL)
Candidatos libres: GPIO 1–13 y 47. **Verificar contra la serigrafía/esquemático qué pines salen realmente al header antes de soldar** (el esquemático no pudo leerse automáticamente).

| Señal | GPIO |
|---|---|
| ROW0 / ROW1 / ROW2 | 11 / 2 / 4 (ROW0 movida de 1 a 11 al soldar el prototipo) |
| COL0 / COL1 / COL2 | 5 / 6 / 7 |
| ENC_A / ENC_B / ENC_SW | 8 / 9 / 10 |
| Libres en el header | 1, 3 (de arranque: no usar) |

Si alguno no está expuesto, se reemplaza por otro de la reserva; el firmware define los pines en un único archivo de configuración.

## 4. Enfoques considerados

| Enfoque | Qué ofrece | Contra | Decisión |
|---|---|---|---|
| **A. Firmware Arduino/PlatformIO + configurador web por USB (WebHID) + agente mínimo C# para métricas** | Sin instalar nada para configurar; actualización de firmware desde la web; ecosistema enorme; migra tal cual a PCB | Navegador Chromium obligatorio; métricas requieren un programa local | **Elegido** |
| B. ESP32 sirve su propia web por WiFi | Configurable desde cualquier dispositivo, incluso celular | Configurar WiFi, más consumo/calor, la web y los iconos compiten por la flash | Descartado |
| C. App de escritorio completa (C#/Python/Electron) | Todo en un programa | Instalación obligatoria; más código de UI; Python difícil de empaquetar y de leer sensores | Descartado |

Ninguna web puede leer sensores de la PC, por eso el agente de métricas existe sí o sí, pero es mínimo y opcional.

## 5. Diseño

### 5.1 Electrónica

**Matriz 3×3 (COL2ROW):** cada switch va de su columna a su fila a través de un 1N4148, cátodo (banda) hacia la fila. El firmware pone una fila en LOW por vez y lee las columnas con pull-up interno; las filas no activas quedan en alta impedancia (INPUT). Escaneo cada 1 ms, antirrebote de 5 ms por tecla.

```
COL0 ──┬────────┬────────┐   (igual COL1, COL2)
      SW00     SW10     SW20
       │        │        │
      ▼|D      ▼|D      ▼|D     (banda del diodo hacia la fila)
       │        │        │
ROW0 ──┘  ROW1 ─┘  ROW2 ─┘
```

**Encoder EC11:** pin común (C) a GND, A y B a GPIO con pull-up interno; pulsador entre ENC_SW y GND. Recomendado: capacitor de 10 nF de A y B a GND si aparecen saltos (opcional, no está en el inventario). Decodificación por tabla de estados en cuadratura (robusta a rebote). Los EC11 varían entre ciclo completo o medio ciclo por detent: se mide en el bring-up y queda como parámetro (`steps_per_detent`) para que 1 evento = 1 detent.

**Montaje:** switches y encoder fijados a la placa superior impresa; el cableado va con 28 AWG a la placa perforada, recortada al tamaño necesario, que lleva los diodos y un header/conector hacia el ESP32. El ESP32 va enchufado a la perforada con tiras de pines hembra (removible) si la geometría lo permite; si no, cableado directo. Termocontraíble en toda unión al aire.

### 5.2 Firmware (ESP32-S3)

- **Toolchain:** PlatformIO con framework Arduino-ESP32 (core 3.x), USB en modo **USB-OTG (TinyUSB)**.
- **Dispositivo USB compuesto**, un solo cable:
  - HID teclado (NKRO no necesario; 6KRO alcanza con 9 teclas).
  - HID consumer control (multimedia, volumen, mute).
  - HID mouse (solo para rueda/scroll como acción de encoder).
  - HID vendor (usage page propia en el rango 0xFF00–0xFFFF, **distinta de 0xFF60** que usa QMK/VIA, reportes de 64 bytes) → **canal de configuración** para la web vía WebHID.
  - CDC serie → **canal de métricas** para el agente. El log de depuración también sale por aquí, así que no se lee mientras el agente tiene el puerto abierto; además el canal de configuración tiene un comando `get_log` que devuelve un buffer circular de los últimos mensajes y el motivo del último reinicio (para diagnosticar cuelgues).
  Separar configuración (HID) y métricas (CDC) evita que la web y el agente peleen por el mismo puerto COM, que en Windows es exclusivo.
- **Tabla de particiones fija desde el primer build** (app OTA no necesaria; app ~3 MB + LittleFS ~8 MB). Las actualizaciones de firmware escriben solo bootloader/particiones/app y **nunca la partición LittleFS**, para no borrar la configuración.
- **Almacenamiento:** LittleFS en la flash interna. `/config.json` (perfiles y acciones) + `/icons/<id>.bin` (RGB565 crudo, 48×48). Escritura atómica: se escribe `config.tmp` y se renombra. Si el JSON está corrupto o falta, se carga una configuración por defecto compilada. La microSD no se usa.
- **Pantalla:** LovyanGFX (driver ST7789, SPI en los pines de la tabla), con buffer en PSRAM. Sin LVGL en esta fase.
- **Tareas:** escaneo de matriz/encoder en una tarea de alta prioridad; render de pantalla y protocolo en otra. Las pulsaciones nunca esperan al render.

**Modelo de acciones** (lo que puede hacer una tecla o un evento del encoder):

| Tipo | Parámetros | Ejemplo |
|---|---|---|
| `keys` | combinación de modificadores + hasta 6 teclas. **Refleja la tecla física**: se presiona al bajar el switch y se suelta al soltarlo (mantener = autorepetición de Windows, modificadores sostenibles) | Ctrl+Shift+Esc |
| `sequence` | lista de pasos (combinación / texto / pausa ms) | macro de varios pasos |
| `text` | cadena (layout del host configurable, ver abajo) | firma de mail |
| `media` | código consumer | play/pause, next, vol+, mute |
| `launch` | ruta o comando | Win+R → ruta → Enter (funciona sin agente) |
| `profile` | `next` / `prev` / `goto:<n>` | cambiar perfil |
| `scroll` | delta vertical/horizontal | para el encoder |
| `none` | — | — |

**Encoder por perfil:** acciones para `cw`, `ccw`, `press`, `long_press`. Por defecto: vol+ / vol− / mute / menú de perfiles.

**Cambio de perfil (mi propuesta):** mantener presionado el encoder (>600 ms) abre la lista de perfiles en pantalla; girar elige; soltar confirma. Además cualquier tecla puede tener acción `profile`. El perfil activo se recuerda tras reiniciar.

**Acciones de un solo disparo:** `sequence`, `text`, `launch`, `profile` y `media` se ejecutan una vez al bajar la tecla (presionar y soltar) e ignoran el tiempo que se mantenga. Mientras corre una `sequence`, las demás teclas se encolan.

**Layout de texto:** `text` y `launch` traducen caracteres a scancodes según el layout del host elegido en la configuración: **Español Latinoamérica (por defecto)**, US y US-Internacional (con teclas muertas: para escribir `'` `"` `` ` `` `~` `^` se envía el carácter + espacio).

### 5.3 Pantalla (320×172, **horizontal** desde la elección de la opción 4; el boceto vertical de abajo se reorganiza: grilla 3×3 a la izquierda, perfil/métricas a la derecha)

```
┌──────────────┐
│ GENERAL   ●  │  nombre de perfil + indicador de agente conectado
├──────────────┤
│ [ic][ic][ic] │
│ [ic][ic][ic] │  mapa 3×3 de iconos 48×48 con etiqueta corta
│ [ic][ic][ic] │
├──────────────┤
│ CPU 23%      │  métricas (solo si hay agente; sin temp. de CPU por ahora)
│ GPU 10% 48°C │
│ RAM 61%      │
└──────────────┘
```

- Al presionar una tecla, su celda se resalta ~150 ms.
- Al girar el encoder, aparece un overlay temporal (1,5 s) con la acción; si el agente informa el volumen real, se muestra la barra de nivel, si no, solo el icono.
- Mute activo → indicador fijo (cuando el agente informa el estado; sin agente el firmware no puede conocer el estado real del mute de Windows).
- Brillo de backlight configurable; apagado tras N minutos sin uso (configurable), se despierta con cualquier tecla/encoder (esa pulsación sí se envía).

### 5.4 Configurador web

- Aplicación estática (HTML/JS/TS, sin backend), alojable en GitHub Pages o abrible localmente con un servidor local mínimo (WebHID exige contexto seguro: https o localhost).
- Conecta por **WebHID** filtrando por la interfaz vendor (usage page 0xFF60).
- Funciones: editar perfiles (crear, renombrar, ordenar, borrar), asignar acción a cada tecla y al encoder, cargar iconos (la web escala y convierte a RGB565 48×48) o elegir de un set incluido, etiquetas, brillo y timeout de pantalla, layout de teclado, exportar/importar la configuración como archivo JSON (respaldo).
- Vista previa del deck que imita la pantalla.
- **Actualización de firmware** con ESP Web Tools (Web Serial), en dos pasos guiados por la UI: (1) la web manda "reiniciar en modo descarga" por WebHID; (2) el deck reaparece como otro puerto (bootloader ROM del ESP32-S3, USB-Serial/JTAG, PID 0x1001) y el usuario lo elige en el diálogo del navegador. El manifiesto de ESP Web Tools no incluye la partición LittleFS. Recuperación si el firmware no arranca: mantener BOOT (agujero en la pared trasera, con un clip) al enchufar.

**Protocolo de configuración (HID vendor, 64 bytes):** mensajes con encabezado `[cmd, seq, len]` y payload; transferencias largas (config JSON, iconos) en bloques con CRC32 al final. Comandos mínimos: `hello/version`, `get_config`, `put_config`, `put_icon`, `delete_icon`, `list_icons`, `set_active_profile`, `reboot`, `enter_bootloader`, `factory_reset`. El firmware valida el JSON completo antes de reemplazar el archivo.

### 5.5 Agente de métricas (Windows, opcional)

- C# .NET 8, app de bandeja del sistema, sin ventana de configuración (solo menú: iniciar con Windows, salir).
- Lee CPU %, GPU %, RAM % y temperatura de GPU con **LibreHardwareMonitorLib** (o APIs de Windows equivalentes). **Corre sin permisos de administrador y sin drivers adicionales** (decisión del usuario): no hay temperatura de CPU en esta versión. Un `.exe` normal, inicio con Windows por la clave Run del usuario. El protocolo ya reserva el campo `cpu_t` para sumarlo más adelante sin tocar el firmware.
- Lee volumen y mute de Windows (Core Audio) y los envía para mostrarlos en pantalla.
- Busca el deck por VID/PID y abre el puerto CDC; envía una línea JSON por segundo: `{"cpu":23,"cpu_t":54,"gpu":10,"gpu_t":48,"ram":61,"vol":40,"mute":false}`. Reintenta solo si el deck se desconecta.
- Si el agente no corre, el firmware oculta el bloque de métricas tras 3 s sin datos.

### 5.6 Carcasa (impresa en 3D)

- **Disposición (vista superior), opción 4 invertida, elegida por el usuario:** pantalla **horizontal** arriba a la izquierda; perilla arriba a la derecha; grilla 3×3 a 19,05 mm debajo; USB-C por la pared izquierda. Huella 70 × 90 mm. Modelo paramétrico en `cad/minideck.scad` + `cad/params.scad`.
- **Fijación de la placa:** la cara del LCD apoya contra la tapa superior; un clamp impreso se atornilla a los dos separadores M2 del lado opuesto al USB (tornillos M2) y a un boss M3 de la carcasa; el USB-C encastrado en la pared fija el otro extremo.
- **Botones de la placa:** con la placa en esta orientación, BOOT mira a la pared trasera → agujero de 1,6 mm para apretarlo con un clip con la carcasa cerrada. RST queda hacia adentro (desenchufar el cable equivale a un reset).
- **Inclinación:** ~8° (frente más bajo), integrada en la carcasa.
- **Placa superior:** 1,5 mm de espesor en la zona de switches, calados de **14,1 × 14,1 mm** (medido con la pieza de prueba en la impresora del usuario). Agujero de **7,3 mm** para el roscado M7 del EC11 más una ranura para su pestaña antigiro; se ajusta con la tuerca del encoder.
- **Pantalla:** ventana a la medida del área activa del LCD; el ESP32 se apoya en un soporte con topes para que la pantalla quede al ras del bisel. USB-C del ESP32 accesible por la parte trasera con un recorte con chaflán.
- **Interior:** placa perforada abajo, fijada con postes; altura libre suficiente para switches (~11 mm bajo la placa) + cableado + perforada.
- **Tapa inferior desmontable:** 4 tornillos M3 a insertos térmicos (o M2.5 autorroscantes si no hay insertos); patas de goma.
- **Keycaps:** perfil plano/DSA impreso, encastre MX en cruz; iconos en relieve o bajo relieve **correspondientes al perfil General**; en otros perfiles manda la pantalla. Son baratas de reimprimir si cambia el uso. Perilla del encoder para eje EC11 de 6 mm moleteado (D).
- Software CAD: a elección del constructor (recomendado un modelo paramétrico, p. ej. Fusion 360 u OpenSCAD, para ajustar tolerancias).

### 5.7 Configuración por defecto

| Perfil | Teclas (fila por fila) | Encoder |
|---|---|---|
| General | Copiar, Pegar, Deshacer / Captura (Win+Shift+S), Escritorio (Win+D), Explorador (Win+E) / Administrador de tareas, Bloquear (Win+L), Perfil siguiente | vol± / mute |
| Multimedia | Anterior, Play/Pausa, Siguiente / Stop, Mute, Vol+ / Navegador, — , Perfil siguiente | vol± / mute |
| Libre | vacías salvo Perfil siguiente en la última | vol± / mute |

## 6. Orden de construcción sugerido

1. Bring-up: verificar pines expuestos; prueba de matriz y encoder imprimiendo por serie (en protoboard o con 2–3 switches).
2. Firmware HID con configuración fija (teclas + encoder + multimedia).
3. Pantalla con mapa de perfil.
4. LittleFS + protocolo de configuración + configurador web.
5. ESP Web Tools para actualizar firmware desde la web.
6. Agente de métricas.
7. Carcasa: primero una pieza de prueba de calados (switch, encoder, ventana LCD), después la carcasa completa.
8. Soldado final en perforada y montaje.

## 7. Decisiones del constructor

- VID/PID para el prototipo (usar el de Espressif de pruebas o uno de desarrollo; un producto real requerirá uno propio).
- Framework JS del configurador (vanilla/TypeScript con Vite recomendado).
- Estructura interna de archivos del firmware y del agente.
- Set de iconos incluido (licencia libre, p. ej. Lucide/Tabler rasterizados a 48×48).
- Estilo visual exacto de la UI en pantalla y de la web.
- Dimensiones finales de la carcasa a partir de medidas reales de la placa y componentes.
