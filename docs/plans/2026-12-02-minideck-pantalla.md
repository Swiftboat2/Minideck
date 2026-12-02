# Pantalla personalizable — Plan de implementación

> **Cambio (2026-12-02, pedido del usuario):** se cancelan la hora y la fecha. No hay widgets `clock`, `date` ni `clockdate`, ni comando `SET_TIME`, ni campo `t` en el agente. Los huecos admiten `image`, `gif`, `metrics` y `keys`. Donde este documento diga lo contrario, manda esta nota.

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** que la pantalla muestre lo que el usuario arme en la web (plantilla + contenido por hueco), con hora, fecha, imagen, GIF, métricas o teclas.

**Architecture:** la config gana un bloque `screen`; el firmware (núcleo testeable en `lib/core`) parsea plantillas y lleva la hora; la UI dibuja cada hueco con su widget y los avisos encima. La web convierte imágenes/GIF al tamaño del hueco y los sube por un destino nuevo del protocolo. El agente agrega la hora a su línea.

**Tech Stack:** PlatformIO + Arduino-ESP32 4.0, ArduinoJson 7, LovyanGFX, AnimatedGIF (bitbank2), Unity; Vite + TS + Vitest, `gifenc`, ImageDecoder; .NET 8 + xUnit.

**Spec:** `docs/specs/2026-12-02-minideck-pantalla-design.md` (y `docs/specs/2026-12-01-minideck-design.md`).

## Global Constraints

- Pantalla 320×172 en horizontal. Plantillas y huecos exactamente como la tabla del spec.
- `screen` es opcional; sin él, `mitades` = teclas + métricas `["cpu","gpu","ram"]`, `bg` `#000000`, `fg` `#ffffff`.
- Nombres de medios: `^[a-z0-9_-]{1,32}\.(img|gif)$`; tope 1 048 576 bytes por archivo.
- Comandos nuevos: `SET_TIME` 0x0D (u32 LE epoch local), `LIST_MEDIA` 0x0E, `DELETE_MEDIA` 0x0F; destino `TARGET_MEDIA` = 2.
- Formato `.img`: `[w u16 LE][h u16 LE]` + `w*h*2` bytes RGB565 big-endian.
- Línea del agente: campo opcional `"t"` (entero, epoch local en segundos).
- Textos de la UI en castellano rioplatense; días `dom lun mar mié jue vie sáb`, meses `ene feb mar abr may jun jul ago sep oct nov dic`.
- Builds del ESP32 desde PowerShell; npm con `--cache D:/npm-cache`; NuGet en `D:\nuget-packages`.

## Review Focus

1. Config vieja sin `screen` (la que ya está en la placa): debe cargar y verse igual que hoy.
2. `screen` con tipo no permitido en un hueco (`keys` en la franja de 44 px) o `items` vacío: rechazo claro en web y firmware, nunca un render roto.
3. Medio referenciado que no existe en la placa o con tamaño distinto al hueco: placeholder, no crash.
4. Hora nunca recibida, o recibida y luego `millis()` da la vuelta: `--:--` / hora correcta.
5. GIF que no entra en PSRAM o corrupto: se muestra un placeholder y el resto de la pantalla sigue andando.

---

### Task 1: Reloj (núcleo)

**Files:** Create `firmware/lib/core/src/clock.h`, `clock.cpp`; Test `firmware/test/test_clock/test_main.cpp`

**Interfaces — Produces:**
- `struct CivilTime { int year, month, day, weekday, hour, minute, second; };` (`month` 1–12, `weekday` 0 = domingo)
- `CivilTime civilFromEpoch(uint32_t epoch);`
- `class WallClock { void set(uint32_t epoch, uint32_t nowMs); bool valid() const; uint32_t epochAt(uint32_t nowMs) const; };`
- `std::string formatTime(const CivilTime&, bool h12, bool seconds);` → `"09:05"`, `"09:05:07"`, `"9:05 pm"` (h12: sin cero a la izquierda, `am`/`pm`, 0 h → 12)
- `std::string formatDate(const CivilTime&);` → `"mar 2 dic"`

- [ ] Tests: `civilFromEpoch(1764677107)` = 2025-12-02 12:05:07, weekday 2; `civilFromEpoch(951782400)` = 2000-02-29; `WallClock` inválido hasta `set`; `epochAt` suma `(nowMs - setMs)/1000` también cuando `nowMs` dio la vuelta (`set(1000, 0xFFFFF000)`, `epochAt(0x00000FA0)` = 1008); los formatos de arriba; `formatTime` 0:30 h12 → `"12:30 am"`.
- [ ] Ver fallar, implementar (días civiles de Howard Hinnant), ver pasar. Commit.

### Task 2: Config de pantalla (núcleo)

**Files:** Modify `firmware/lib/core/src/config.h`, `config.cpp`, `defaults.cpp`; Test `firmware/test/test_config/test_main.cpp`

**Interfaces — Produces:**
- `enum class ScreenTemplate { Una, Mitades, Franja };`
- `enum class WidgetType { Clock, Date, ClockDate, Image, Gif, Metrics, Keys };`
- `struct Widget { WidgetType type; bool h12=false, seconds=false; uint8_t size=2; std::string name; uint8_t items=0; };` (`items` bits: 1 cpu, 2 gpu, 4 ram, 8 vol)
- `struct Rect { int16_t x, y, w, h; };`  `struct ScreenConfig { ScreenTemplate tmpl; uint32_t bg, fg; std::vector<Widget> slots; };` (`bg`/`fg` 0xRRGGBB)
- `DeckConfig::screen` con el valor por defecto del spec.
- `std::vector<Rect> templateSlots(ScreenTemplate);`
- `bool validMediaName(const std::string&);`

- [ ] Tests: config sin `screen` → defecto; round-trip de las tres plantillas con cada tipo; rechazos: plantilla desconocida, cantidad de huecos distinta a la plantilla, `keys` en un hueco de alto < 150, `metrics` con `items` vacío o desconocido, `image`/`gif` sin nombre válido, color que no es `#rrggbb`, `size` fuera de 1–3.
- [ ] Ver fallar, implementar, ver pasar (toda la suite nativa). Commit.

### Task 3: Protocolo, métricas y almacenamiento de medios

**Files:** Modify `firmware/lib/core/src/protocol.h/.cpp`, `metrics.h/.cpp`; `firmware/src/device_backend.h/.cpp`, `storage.h/.cpp`, `main.cpp`; Tests `test_protocol`, `test_metrics`

**Interfaces — Produces:**
- `ProtocolBackend`: `Status setTime(uint32_t epoch)`, `Status writeMedia(const std::string& name, const std::vector<uint8_t>&)`, `std::vector<std::string> listMedia()`, `Status deleteMedia(const std::string&)`.
- `constexpr size_t kMaxMediaBytes = 1048576;`
- `Metrics::epoch` (`uint32_t`, 0 = no vino).
- Storage: `writeMediaFile`, `listMediaFiles`, `deleteMediaFile`, `readMediaFile(name, std::vector<uint8_t>&)` en `/media`; `wipeUserData` también borra `/media`.

- [ ] Tests: `SET_TIME` con 4 bytes llama al backend, con menos → `ERR_INVALID`; subida `TARGET_MEDIA` válida llega a `writeMedia`; nombre inválido o > 1 MB → `ERR_INVALID`/`ERR_TOO_LARGE`; `LIST_MEDIA` lista separada por `\n`; `DELETE_MEDIA` con nombre inválido → `ERR_INVALID`; `parseMetricsLine` con `"t":1764677107` llena `epoch`, sin `t` deja 0.
- [ ] Ver fallar, implementar; en el dispositivo `setTime` y el `t` del agente llaman a `WallClock::set`. Ver pasar. Commit.

### Task 4: UI con plantillas, widgets, GIF y avisos

**Files:** Modify `firmware/src/ui.h`, `ui.cpp`, `main.cpp`, `platformio.ini` (lib `bitbank2/AnimatedGIF`)

**Interfaces — Consumes:** Tasks 1–3. **Produces:** `void uiSetClock(const WallClock*)`; `uiSetConfig` recarga medios.

- [ ] Cada hueco se dibuja recortado a su `Rect` (clip del sprite) con su widget; `keys` usa celda `min(w,h)/3`; `metrics` en una línea si `h < 80`; `image` centrada/recortada; `gif` cargado en PSRAM y avanzado según su retardo (AnimatedGIF con buffer de cuadro RGB565); medio faltante → rectángulo con el nombre.
- [ ] Avisos encima de todo: volumen (1,5 s), nombre de perfil al cambiar (1,5 s), menú de perfiles mientras esté abierto.
- [ ] Redibujo: cada segundo si hay reloj; al ritmo del GIF si hay GIF; si no, solo ante cambios.
- [ ] Verificación: `pio run -e deck` compila; en la placa, la config de fábrica se ve como antes y una config con `una` + `clock` muestra la hora tras `SET_TIME`. Commit.

### Task 5: Web — config, protocolo y medios

**Files:** Modify `web/src/lib/config.ts`, `protocol.ts`; Create `web/src/lib/media.ts`; Tests `config.test.ts`, `protocol.test.ts`, `media.test.ts`; `package.json` (+`gifenc`)

**Interfaces — Produces:**
- Tipos `ScreenConfig`, `Widget`, `TEMPLATES` (rects del spec), `defaultScreen()`; `validateConfig` valida `screen` con las mismas reglas que el firmware.
- `Client.setTime(epoch)`, `putMedia(name, bytes, onProgress)`, `listMedia()`, `deleteMedia(name)`.
- `media.ts`: `encodeImg(rgba, w, h, bg): Uint8Array` (cabecera + RGB565 BE), `coverRect(srcW, srcH, dstW, dstH)`, `planGifFit(frames: {delay}[], bytesPerFrame, max)` → qué cuadros quedan y si hubo recorte; `localEpoch(date)`.
- [ ] Tests de lo de arriba (valores exactos de la cabecera, recorte "cubrir", plan que baja fps antes de recortar el final, `localEpoch` con zona −3). Ver fallar, implementar, ver pasar. Commit.

### Task 6: Web — sección Pantalla

**Files:** Create `web/src/ui/screen-editor.ts`; Modify `web/src/ui/app.ts`, `style.css`

- [ ] Selector de plantilla; por hueco: tipo (solo los permitidos para su tamaño) y opciones; colores; subir imagen/GIF con progreso y aviso de recorte; vista previa 320×172 en canvas.
- [ ] Al conectar: `setTime(localEpoch(new Date()))` y `listMedia()`.
- [ ] `npm test` y `npm run build` verdes; probar en el navegador contra la placa. Commit.

### Task 7: Agente — hora

**Files:** Modify `agent/src/Minideck.Agent.Core/Core.cs`, `agent/src/Minideck.Agent/Sensors.cs`; Test `CoreTests.cs`

- [ ] `MetricsSnapshot` gana `long? Time`; `MetricsLine.Format` agrega `"t":<n>` al final si hay valor. Test con valor exacto. Ver fallar, implementar, ver pasar; `Sensors.Read` pone la hora local. Commit.

### Task 8: Cierre

- [ ] Revisión final de la rama; correcciones con TDD.
- [ ] Flashear `deck`, regenerar `web/public/firmware`, actualizar README del firmware y de la web. Commit.
