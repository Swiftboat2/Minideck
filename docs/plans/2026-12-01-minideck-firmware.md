# Minideck Firmware — Plan de implementación

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Firmware del ESP32-S3 que convierte la matriz 3×3 + encoder en un dispositivo USB compuesto (teclado, multimedia, scroll, canal de configuración HID vendor, CDC de métricas), con perfiles persistentes en LittleFS y UI en la LCD.

**Architecture:** Toda la lógica sin hardware (antirrebote, cuadratura, modelo de configuración, layouts de teclado, motor de acciones, protocolo, métricas) vive en `firmware/lib/core` como C++17 puro y se prueba en PC con el entorno `native` de PlatformIO + Unity. `firmware/src` contiene solo los adaptadores de hardware (escaneo GPIO, USB, LittleFS, LovyanGFX) y el `main`. El hardware se verifica manualmente en cada tarea que lo toca.

**Tech Stack:** PlatformIO, Arduino-ESP32 core 3.x (USB-OTG/TinyUSB), ArduinoJson 7, LovyanGFX 1.x, Unity (tests nativos).

**Spec:** `docs/specs/2026-12-01-minideck-design.md`

Fuera de este plan (planes separados después): configurador web, agente de métricas, carcasa.

## Global Constraints

- Placa: Waveshare ESP32-S3-LCD-1.47, ESP32-S3R8, 16 MB flash, 8 MB PSRAM octal. GPIO 33–37 prohibidos (PSRAM); 0, 3, 45, 46 son strapping; 19/20 USB.
- Placa variante **1.47B**. LCD ST7789 172×320: MOSI 45, SCLK 40, CS 42, DC 41, RST 39, BL **46**.
- Pines del deck (provisionales, todos definidos solo en `src/pins.h`): ROW 1/2/4, COL 5/6/7, ENC_A 8, ENC_B 9, ENC_SW 10.
- Matriz COL2ROW: filas se activan en LOW una por vez; columnas `INPUT_PULLUP`; filas inactivas en `INPUT`. Escaneo cada 1 ms, antirrebote 5 ms.
- USB modo TinyUSB (`ARDUINO_USB_MODE=0`), un único cable: HID teclado + consumer + mouse + vendor (usage page **0xFF00**, nunca 0xFF60) + CDC.
- Máximo 8 perfiles, exactamente 9 teclas por perfil.
- Iconos: 48×48 RGB565, 4608 bytes, big-endian (orden que espera el ST7789), en `/icons/<nombre>.bin`.
- Configuración en `/config.json`; perfil activo en `/state.json`. Escritura siempre atómica (`.tmp` + rename). JSON inválido o ausente ⇒ configuración por defecto compilada.
- La partición LittleFS nunca se escribe al actualizar firmware.
- Pulsación larga del encoder: **600 ms**. Métricas obsoletas tras **3000 ms** sin datos. Highlight de tecla 150 ms. Overlay del encoder 1,5 s.
- Layout por defecto: `es-la`. Soportados: `es-la`, `us`, `us-intl`.
- Códigos consumer: play/pause 0xCD, next 0xB5, prev 0xB6, stop 0xB7, mute 0xE2, vol+ 0xE9, vol− 0xEA.

## Review Focus

1. **Configuración subida inválida o enorme** (JSON roto, 9 perfiles, 8 teclas) → se rechaza con error y la config anterior sigue funcionando. Test en Task 4 y Task 8.
2. **Tecla mantenida mientras cambia el perfil** → al soltarla se libera exactamente lo que se presionó (sin teclas trabadas). Test en Task 6.
3. **Varias teclas sostenidas con modificadores compartidos** → soltar una no suelta el modificador que sigue sostenido por otra. Test en Task 6.
4. **Texto con caracteres que el layout no puede escribir** (emoji, CJK) → se omiten sin enviar basura. Test en Task 5 y Task 6.
5. **Subida interrumpida o fuera de orden** (DATA sin BEGIN, BEGIN nuevo a mitad, datos de más) → error de estado, nada escrito, el siguiente BEGIN funciona. Test en Task 8.

---

### Task 1: Proyecto PlatformIO, particiones y antirrebote

**Files:**
- Create: `firmware/platformio.ini`, `firmware/partitions.csv`, `firmware/lib/core/src/debounce.h`, `firmware/lib/core/src/debounce.cpp`, `firmware/src/main.cpp` (stub), `.gitignore`
- Test: `firmware/test/test_debounce/test_main.cpp`

**Interfaces:**
- Produces: `class Debouncer { explicit Debouncer(uint32_t ms = 5); uint16_t update(uint16_t raw, uint32_t nowMs); /* devuelve bits que cambiaron de estado estable */ uint16_t state() const; }` (bit i = tecla i, 1 = presionada).

- [ ] **Step 1: Prerrequisitos.** Instalar VS Code + extensión PlatformIO. Para tests nativos en Windows hace falta `gcc`/`g++` en el PATH (MSYS2 `mingw-w64-ucrt-x86_64-gcc`). Verificar: `g++ --version`.
- [ ] **Step 2: `git init` en `D:\Minideck`**, `.gitignore` con `.pio/`, `node_modules/`, `bin/`, `obj/`.
- [ ] **Step 3: `platformio.ini`** con dos entornos:
  - `[env:deck]`: `platform = espressif32` (versión con core Arduino 3.x, p. ej. pioarduino `platform = https://github.com/pioarduino/platform-espressif32/releases/download/stable/platform-espressif32.zip`), `board = esp32-s3-devkitc-1`, `framework = arduino`, `board_build.arduino.memory_type = qio_opi`, `board_upload.flash_size = 16MB`, `board_build.partitions = partitions.csv`, `board_build.filesystem = littlefs`, `build_flags = -DARDUINO_USB_MODE=0 -DARDUINO_USB_CDC_ON_BOOT=1 -DBOARD_HAS_PSRAM -std=gnu++17`, `lib_deps = bblanchon/ArduinoJson@^7, lovyan03/LovyanGFX@^1`.
  - `[env:native]`: `platform = native`, `test_framework = unity`, `build_flags = -std=gnu++17`, `lib_deps = bblanchon/ArduinoJson@^7`, `build_src_filter = -<*>` (no compila `src/`).
- [ ] **Step 4: `partitions.csv`:**
  ```
  # Name,   Type, SubType, Offset,   Size
  nvs,      data, nvs,     0x9000,   0x5000
  factory,  app,  factory, 0x10000,  0x300000
  spiffs,   data, spiffs,  0x310000, 0x800000
  coredump, data, coredump,0xB10000, 0x10000
  ```
  (La etiqueta `spiffs` es la que monta `LittleFS.begin()` por defecto.)
- [ ] **Step 5: Test que falla** (`test_debounce`):
  ```cpp
  void test_press_needs_5ms_stable() {
    Debouncer d(5);
    TEST_ASSERT_EQUAL_HEX16(0, d.update(0x0001, 0));
    TEST_ASSERT_EQUAL_HEX16(0, d.update(0x0001, 4));
    TEST_ASSERT_EQUAL_HEX16(0x0001, d.update(0x0001, 5));
    TEST_ASSERT_EQUAL_HEX16(0x0001, d.state());
  }
  void test_bounce_restarts_timer() {
    Debouncer d(5);
    d.update(1, 0); d.update(0, 2); d.update(1, 3);
    TEST_ASSERT_EQUAL_HEX16(0, d.update(1, 7));
    TEST_ASSERT_EQUAL_HEX16(1, d.update(1, 8));
  }
  void test_keys_independent() {
    Debouncer d(5);
    d.update(0x0001, 0); d.update(0x0101, 3);
    TEST_ASSERT_EQUAL_HEX16(0x0001, d.update(0x0101, 5));
    TEST_ASSERT_EQUAL_HEX16(0x0100, d.update(0x0101, 8));
  }
  void test_release_debounced() {
    Debouncer d(5);
    d.update(1, 0); d.update(1, 5);
    d.update(0, 10);
    TEST_ASSERT_EQUAL_HEX16(0, d.update(0, 14));
    TEST_ASSERT_EQUAL_HEX16(1, d.update(0, 15));
    TEST_ASSERT_EQUAL_HEX16(0, d.state());
  }
  ```
- [ ] **Step 6:** `pio test -e native -f test_debounce` → FAIL (no compila).
- [ ] **Step 7: Implementar `Debouncer`**: por tecla guarda el último valor crudo y el instante en que cambió; si el crudo difiere del estable y lleva ≥ `ms` sin cambiar, invierte el estable.
- [ ] **Step 8:** `pio test -e native -f test_debounce` → PASS. `pio run -e deck` → compila.
- [ ] **Step 9: Commit** `feat(fw): scaffold PlatformIO, particiones y antirrebote`.

### Task 2: Decodificador de cuadratura

**Files:**
- Create: `firmware/lib/core/src/quadrature.h`, `.cpp`
- Test: `firmware/test/test_quadrature/test_main.cpp`

**Interfaces:**
- Produces: `class QuadratureDecoder { explicit QuadratureDecoder(uint8_t stepsPerDetent = 4); int8_t update(uint8_t ab); /* ab = (A<<1)|B; devuelve +1, -1 o 0 detents */ void setStepsPerDetent(uint8_t); }`

- [ ] **Step 1: Test que falla:**
  ```cpp
  static int feed(QuadratureDecoder& q, std::initializer_list<uint8_t> s){int t=0; for(auto v:s) t+=q.update(v); return t;}
  void test_cw_full_cycle()   { QuadratureDecoder q(4); q.update(3); TEST_ASSERT_EQUAL(1,  feed(q,{2,0,1,3})); }
  void test_ccw_full_cycle()  { QuadratureDecoder q(4); q.update(3); TEST_ASSERT_EQUAL(-1, feed(q,{1,0,2,3})); }
  void test_bounce_no_extra() { QuadratureDecoder q(4); q.update(3); TEST_ASSERT_EQUAL(1,  feed(q,{2,3,2,0,2,0,1,3})); }
  void test_invalid_jump_ignored() { QuadratureDecoder q(4); q.update(3); TEST_ASSERT_EQUAL(0, feed(q,{0,3})); }
  void test_half_cycle_detent() { QuadratureDecoder q(2); q.update(3); TEST_ASSERT_EQUAL(1, feed(q,{2,0})); TEST_ASSERT_EQUAL(1, feed(q,{1,3})); }
  ```
- [ ] **Step 2:** `pio test -e native -f test_quadrature` → FAIL.
- [ ] **Step 3: Implementar** con tabla de transición de 16 entradas (`prev<<2|cur` → −1/0/+1, transiciones inválidas = 0), acumulador; al llegar a ±`stepsPerDetent` emite ±1 y resta.
- [ ] **Step 4:** test → PASS.
- [ ] **Step 5: Commit** `feat(fw): decodificador de cuadratura`.

### Task 3: Bring-up de hardware (matriz + encoder)

**Files:**
- Create: `firmware/src/pins.h`, `firmware/src/input_hw.h`, `firmware/src/input_hw.cpp`
- Modify: `firmware/src/main.cpp`

**Interfaces:**
- Consumes: `Debouncer`, `QuadratureDecoder`.
- Produces: `namespace pins { constexpr uint8_t ROWS[3], COLS[3], ENC_A, ENC_B, ENC_SW; }`; `void inputBegin(); struct InputEvents { uint16_t changed; uint16_t state; int8_t detents; bool encSwChanged; bool encSwDown; }; InputEvents inputPoll(uint32_t nowMs);` Índice de tecla = `row*3 + col`.

- [ ] **Step 1: Verificar pines físicos.** Con la placa en mano, confirmar por serigrafía que GPIO 1, 2, 4, 5, 6, 7, 8, 9, 10 están expuestos; si alguno no, reemplazar por 11, 12, 13 o 47 en `pins.h` y anotar el cambio en el spec (3.3).
- [ ] **Step 2: Implementar `input_hw`**: escaneo de la matriz según Global Constraints (esperar ~5 µs tras activar fila antes de leer), botón del encoder por el mismo `Debouncer` usando el bit 9, lectura A/B con `INPUT_PULLUP`.
- [ ] **Step 3: `main.cpp` de prueba:** cada 1 ms `inputPoll`; imprime por `Serial` `KEY n DOWN/UP`, `ENC +1/-1`, `ENC_SW DOWN/UP`.
- [ ] **Step 4: Verificación manual** (protoboard o 2–3 switches con diodo): `pio run -e deck -t upload` y `pio device monitor`. Esperado: cada tecla imprime un solo DOWN y un solo UP por pulsación, sin rebotes; con 2 teclas en la misma fila y 1 en otra columna no aparecen teclas fantasma; un clic del encoder = exactamente 1 `ENC ±1`. Si da 2 o 0 por clic, fijar `stepsPerDetent` (2 o 4) y anotarlo; si el sentido está invertido, intercambiar ENC_A/ENC_B en `pins.h`.
- [ ] **Step 5: Commit** `feat(fw): bring-up de matriz y encoder`.

### Task 4: Modelo de configuración (JSON ↔ structs) y defaults

**Files:**
- Create: `firmware/lib/core/src/config.h`, `config.cpp`, `defaults.cpp`
- Test: `firmware/test/test_config/test_main.cpp`

**Interfaces:**
- Produces:
  ```cpp
  enum class ActionType { None, Keys, Sequence, Text, Media, Launch, Profile, Scroll, ProfileMenu };
  enum class ProfileOp { Next, Prev, Goto };
  enum class Layout { EsLa, Us, UsIntl };
  struct SeqStep { enum Kind { Keys, Text, Delay } kind; uint8_t mods; uint8_t codes[6]; uint8_t ncodes; std::string text; uint16_t delayMs; };
  struct Action { ActionType type = ActionType::None; uint8_t mods = 0; uint8_t codes[6] = {}; uint8_t ncodes = 0;
                  uint16_t usage = 0; std::string text; ProfileOp op = ProfileOp::Next; uint8_t index = 0;
                  int8_t v = 0, h = 0; std::vector<SeqStep> steps; };
  struct KeySlot { std::string label, icon; Action action; };
  struct Profile { std::string name; std::array<KeySlot, 9> keys; Action cw, ccw, press, longPress; };
  struct DeckConfig { uint8_t version = 1; Layout layout = Layout::EsLa; uint8_t brightness = 80;
                      uint16_t sleepMin = 10; uint8_t stepsPerDetent = 4; std::vector<Profile> profiles; };
  bool parseConfig(const char* json, size_t len, DeckConfig& out, std::string& err);
  std::string serializeConfig(const DeckConfig& cfg);
  DeckConfig defaultConfig();
  ```
- Formato JSON (el configurador web lo usará igual): raíz `{"version":1,"layout":"es-la"|"us"|"us-intl","brightness":0-100,"sleep_min":0-240,"steps_per_detent":1-8,"profiles":[...]}`; perfil `{"name","keys":[9×{"label","icon","action"}],"encoder":{"cw","ccw","press","long_press"}}`; acciones: `{"type":"none"}`, `{"type":"keys","mods":<bitmask HID>,"codes":[≤6 códigos HID]}`, `{"type":"sequence","steps":[{"keys":{mods,codes}}|{"text":"..."}|{"delay":ms}]}`, `{"type":"text","text"}`, `{"type":"media","usage"}`, `{"type":"launch","path"}`, `{"type":"profile","op":"next"|"prev"|"goto","index"}`, `{"type":"scroll","v","h"}`, `{"type":"profile_menu"}`.

- [ ] **Step 1: Tests que fallan:**
  ```cpp
  void test_defaults() {
    auto c = defaultConfig();
    TEST_ASSERT_EQUAL(3, c.profiles.size());
    TEST_ASSERT_EQUAL_STRING("General", c.profiles[0].name.c_str());
    TEST_ASSERT_EQUAL_STRING("Multimedia", c.profiles[1].name.c_str());
    TEST_ASSERT_EQUAL_STRING("Libre", c.profiles[2].name.c_str());
    for (auto& p : c.profiles) {
      TEST_ASSERT(p.keys[8].action.type == ActionType::Profile && p.keys[8].action.op == ProfileOp::Next);
      TEST_ASSERT_EQUAL_HEX16(0xE9, p.cw.usage); TEST_ASSERT_EQUAL_HEX16(0xEA, p.ccw.usage);
      TEST_ASSERT_EQUAL_HEX16(0xE2, p.press.usage); TEST_ASSERT(p.longPress.type == ActionType::ProfileMenu);
    }
    TEST_ASSERT(c.layout == Layout::EsLa);
  }
  void test_roundtrip() { auto c = defaultConfig(); auto s = serializeConfig(c);
    DeckConfig d; std::string e; TEST_ASSERT_TRUE(parseConfig(s.c_str(), s.size(), d, e));
    TEST_ASSERT_EQUAL_STRING(s.c_str(), serializeConfig(d).c_str()); }
  void test_rejects_9_profiles();      // 9 perfiles → false, err no vacío
  void test_rejects_8_keys();          // "keys" con 8 elementos → false
  void test_rejects_unknown_type();    // {"type":"foo"} → false
  void test_rejects_7_codes();         // "codes" con 7 elementos → false
  void test_rejects_broken_json();     // "{\"version\":" → false
  void test_rejects_brightness_101();  // → false
  ```
- [ ] **Step 2:** `pio test -e native -f test_config` → FAIL.
- [ ] **Step 3: Implementar** con ArduinoJson 7. `defaultConfig()` según spec 5.7 (General: Ctrl+C, Ctrl+V, Ctrl+Z / Win+Shift+S, Win+D, Win+E / Ctrl+Shift+Esc, Win+L, perfil siguiente. Multimedia: prev, play/pause, next / stop, mute, vol+ / `launch` con path `"msedge"` (navegador), none, perfil siguiente. Libre: none×8 + perfil siguiente). Iconos por nombre (`copy`, `paste`, `undo`, `screenshot`, `desktop`, `folder`, `taskmgr`, `lock`, `next-profile`, `prev`, `play`, `next`, `stop`, `mute`, `vol-up`, `browser`).
- [ ] **Step 4:** test → PASS.
- [ ] **Step 5: Commit** `feat(fw): modelo de configuración y defaults`.

### Task 5: Layouts de teclado (texto → scancodes)

**Files:**
- Create: `firmware/lib/core/src/layout.h`, `layout.cpp`, `utf8.h`
- Test: `firmware/test/test_layout/test_main.cpp`

**Interfaces:**
- Produces: `struct Stroke { uint8_t mods; uint8_t code; }; size_t strokesFor(char32_t c, Layout l, Stroke out[2]); /* 0 = no soportado */` y `bool utf8Next(const char*& p, const char* end, char32_t& out);`. Bits de mods: LCTRL 0x01, LSHIFT 0x02, LALT 0x04, LGUI 0x08, RALT 0x40.

- [ ] **Step 1: Tests que fallan:**
  ```cpp
  Stroke s[2];
  // es-la
  TEST_ASSERT_EQUAL(1, strokesFor(U'@', Layout::EsLa, s)); TEST_ASSERT_EQUAL_HEX8(0x40, s[0].mods); TEST_ASSERT_EQUAL_HEX8(0x14, s[0].code);
  TEST_ASSERT_EQUAL(1, strokesFor(U'/', Layout::EsLa, s)); TEST_ASSERT_EQUAL_HEX8(0x02, s[0].mods); TEST_ASSERT_EQUAL_HEX8(0x24, s[0].code);
  TEST_ASSERT_EQUAL(1, strokesFor(U':', Layout::EsLa, s)); TEST_ASSERT_EQUAL_HEX8(0x02, s[0].mods); TEST_ASSERT_EQUAL_HEX8(0x37, s[0].code);
  TEST_ASSERT_EQUAL(1, strokesFor(U'ñ', Layout::EsLa, s)); TEST_ASSERT_EQUAL_HEX8(0x00, s[0].mods); TEST_ASSERT_EQUAL_HEX8(0x33, s[0].code);
  TEST_ASSERT_EQUAL(1, strokesFor(U'A', Layout::EsLa, s)); TEST_ASSERT_EQUAL_HEX8(0x02, s[0].mods); TEST_ASSERT_EQUAL_HEX8(0x04, s[0].code);
  // us
  TEST_ASSERT_EQUAL(1, strokesFor(U'@', Layout::Us, s)); TEST_ASSERT_EQUAL_HEX8(0x02, s[0].mods); TEST_ASSERT_EQUAL_HEX8(0x1F, s[0].code);
  // us-intl: tecla muerta + espacio
  TEST_ASSERT_EQUAL(2, strokesFor(U'\'', Layout::UsIntl, s)); TEST_ASSERT_EQUAL_HEX8(0x34, s[0].code); TEST_ASSERT_EQUAL_HEX8(0x2C, s[1].code);
  // no soportados
  TEST_ASSERT_EQUAL(0, strokesFor(U'😀', Layout::EsLa, s));
  TEST_ASSERT_EQUAL(0, strokesFor(U'ñ', Layout::Us, s));
  ```
  Más un test de `utf8Next` sobre `"añ😀"` que devuelve `'a'`, `0xF1`, `0x1F600` y luego false.
- [ ] **Step 2:** test → FAIL.
- [ ] **Step 3: Implementar** tablas para ASCII imprimible + `\n` (Enter 0x28) + `\t` (0x2B) en los tres layouts, y `ñ Ñ á é í ó ú ¿ ¡` en es-la (vocales acentuadas = tecla muerta `´` 0x2F + vocal). En us-intl, `' " ` ~ ^` = tecla muerta + espacio.
- [ ] **Step 4:** test → PASS.
- [ ] **Step 5: Commit** `feat(fw): layouts es-la, us, us-intl`.

### Task 6: Motor de acciones

**Files:**
- Create: `firmware/lib/core/src/engine.h`, `engine.cpp`
- Test: `firmware/test/test_engine/test_main.cpp` (con `FakeSink` que registra cada llamada)

**Interfaces:**
- Consumes: `DeckConfig`, `Action`, `strokesFor`, `utf8Next`.
- Produces:
  ```cpp
  struct HidSink { virtual ~HidSink() = default;
    virtual void keyboard(uint8_t mods, const uint8_t codes[6]) = 0;  // reporte completo
    virtual void consumerTap(uint16_t usage) = 0;
    virtual void scroll(int8_t v, int8_t h) = 0; };
  struct UiEvent { enum Kind { KeyPressed, ProfileChanged, EncoderTurned, MenuOpened, MenuMoved, MenuClosed } kind; uint8_t value; };
  class ActionEngine {
   public:
    ActionEngine(HidSink& sink, std::function<void(const UiEvent&)> onUi);
    void setConfig(const DeckConfig* cfg);         // conserva el perfil activo si sigue existiendo, si no 0
    void keyDown(uint8_t key, uint32_t nowMs); void keyUp(uint8_t key, uint32_t nowMs);
    void encoderTurn(int8_t detents, uint32_t nowMs);
    void encoderButton(bool down, uint32_t nowMs);
    void tick(uint32_t nowMs);                      // procesa cola de texto/secuencias y la pulsación larga
    uint8_t activeProfile() const; void setActiveProfile(uint8_t idx);
    bool menuOpen() const; uint8_t menuSelection() const;
  };
  ```
- Reglas: `keys` refleja la tecla física; cada tecla presionada guarda **la acción que disparó** (no se relee del perfil al soltar). El reporte de teclado se arma con la unión de todas las teclas `keys` sostenidas más el paso actual de la cola (máx. 6 códigos; si se excede se descartan los últimos). `sequence`, `text`, `launch`, `media`, `profile`, `scroll` son de un disparo al bajar. Cola: cada stroke = reporte con la tecla, 8 ms, reporte vacío, 8 ms. `launch` = Win+R (mods 0x08, code 0x15), espera 300 ms, texto de `path`, Enter. Encoder: `press` se dispara al soltar si duró < 600 ms; al llegar a 600 ms sostenido se abre el menú (si `longPress` es `ProfileMenu`), girar mueve la selección (circular), soltar confirma.

- [ ] **Step 1: Tests que fallan** (config de prueba armada en el test):
  - `test_keys_mirror`: tecla 0 = Ctrl+C. `keyDown(0)` → último reporte `mods=0x01, codes[0]=0x06`; `keyUp(0)` → `mods=0, codes` todos 0.
  - `test_shared_modifier`: tecla 0 = Ctrl+C, tecla 1 = Ctrl+V. bajar 0, bajar 1 → `mods=0x01`, códigos {0x06,0x19}; soltar 0 → `mods=0x01`, códigos {0x19}.
  - `test_release_after_profile_change`: tecla 0 = Ctrl+C en perfil 0, `none` en perfil 1. bajar 0, `setActiveProfile(1)`, soltar 0 → último reporte vacío.
  - `test_media_one_shot`: tecla = media 0xCD → exactamente un `consumerTap(0xCD)` en down y ninguno en up.
  - `test_text_queue`: layout `us`, texto `"ab"`, ticks cada 8 ms hasta vaciar → reportes `[0,0x04] [0,0] [0,0x05] [0,0]`.
  - `test_text_skips_unsupported`: texto `"a😀b"` → mismos reportes que `"ab"`.
  - `test_encoder_volume`: `encoderTurn(+1)` → `consumerTap(0xE9)`; `encoderTurn(-2)` → dos `consumerTap(0xEA)`.
  - `test_encoder_short_press_mute`: down t=0, up t=300 → un `consumerTap(0xE2)` al soltar.
  - `test_encoder_long_press_menu`: down t=0, `tick(600)` → `menuOpen()`; `encoderTurn(+1)` → `menuSelection()==1`, sin consumerTap; up → `activeProfile()==1`, `!menuOpen()`, sin `0xE2`.
  - `test_profile_next_wraps`: 3 perfiles, `profile next` desde el 2 → 0; emite `UiEvent::ProfileChanged`.
  - `test_launch`: path `"calc"`, layout us → primer reporte `mods=0x08, code=0x15`; ningún otro reporte antes de 300 ms; luego `c a l c` y Enter (0x28).
- [ ] **Step 2:** `pio test -e native -f test_engine` → FAIL.
- [ ] **Step 3: Implementar `ActionEngine`.**
- [ ] **Step 4:** test → PASS.
- [ ] **Step 5: Commit** `feat(fw): motor de acciones`.

### Task 7: USB compuesto y deck funcionando con config por defecto

**Files:**
- Create: `firmware/src/usb_hid.h`, `usb_hid.cpp`
- Modify: `firmware/src/main.cpp`

**Interfaces:**
- Consumes: `HidSink`, `ActionEngine`, `inputPoll`, `defaultConfig`.
- Produces: `class UsbHid : public HidSink { void begin(); /* + overrides */ bool vendorRead(uint8_t out[63]); void vendorWrite(const uint8_t in[63]); }`; `USBCDC`/`Serial` disponible para métricas (Task 9).

- [ ] **Step 1: Implementar `UsbHid`** con `USBHIDKeyboard` (reporte crudo vía `sendReport`), `USBHIDConsumerControl`, `USBHIDMouse`, `USBHIDVendor` (63 bytes de reporte; verificar que su usage page sea 0xFF00 en el core instalado, si no, definir el descriptor propio). Nombre de producto `"Minideck"`, fabricante `"DIY"`, VID/PID: usar los de prueba de Espressif por defecto del core.
- [ ] **Step 2: `main.cpp`**: tarea de entrada (prioridad alta, cada 1 ms) → `ActionEngine`; `engine.tick` en el mismo lazo.
- [ ] **Step 3: Verificación manual en Windows:** el dispositivo aparece como teclado + control multimedia sin drivers; en el Bloc de notas, perfil General: tecla 0 copia, tecla 1 pega; mantener una tecla `keys` autorepite; encoder sube/baja volumen y clic hace mute; mantener el encoder 600 ms y girar no cambia el volumen; Win+L bloquea. `Serial` sigue apareciendo como COM.
- [ ] **Step 4: Commit** `feat(fw): dispositivo USB compuesto con config por defecto`.

### Task 8: Almacenamiento y protocolo de configuración

**Files:**
- Create: `firmware/lib/core/src/crc32.h`, `crc32.cpp`, `protocol.h`, `protocol.cpp`; `firmware/src/storage.h`, `storage.cpp`, `device_backend.cpp`
- Test: `firmware/test/test_protocol/test_main.cpp` (con `FakeBackend`)

**Interfaces:**
- Produces:
  ```cpp
  uint32_t crc32(const uint8_t* d, size_t n, uint32_t seed = 0);
  enum Cmd : uint8_t { HELLO=0x01, GET_CONFIG=0x02, BEGIN_UPLOAD=0x03, DATA=0x04, COMMIT=0x05, LIST_ICONS=0x06,
    DELETE_ICON=0x07, SET_PROFILE=0x08, GET_LOG=0x09, REBOOT=0x0A, ENTER_BOOTLOADER=0x0B, FACTORY_RESET=0x0C };
  enum Status : uint8_t { OK=0, ERR_CRC=1, ERR_INVALID=2, ERR_NOSPACE=3, ERR_STATE=4, ERR_UNKNOWN_CMD=5, ERR_TOO_LARGE=6 };
  struct ProtocolBackend { virtual ~ProtocolBackend() = default;
    virtual void send(const uint8_t frame[63]) = 0;
    virtual std::string firmwareVersion() = 0;
    virtual std::string readConfigJson() = 0;
    virtual Status writeConfigJson(const std::string& json) = 0;   // valida con parseConfig; inválido → ERR_INVALID sin tocar nada
    virtual Status writeIcon(const std::string& name, const std::vector<uint8_t>& rgb565) = 0;
    virtual std::vector<std::string> listIcons() = 0;
    virtual Status deleteIcon(const std::string& name) = 0;
    virtual Status setProfile(uint8_t idx) = 0;
    virtual std::string log() = 0;
    virtual void reboot() = 0; virtual void enterBootloader() = 0; virtual Status factoryReset() = 0; };
  class ProtocolHandler { public: explicit ProtocolHandler(ProtocolBackend& b); void onFrame(const uint8_t frame[63]); };
  ```
- Trama (63 bytes): `[0]=cmd [1]=seq [2]=len (≤60) [3..62]=payload`. Respuesta: `cmd|0x80`, mismo `seq`, `len`, payload `[0]=status [1]=more (1 si siguen más tramas) [2..]=datos`. `HELLO` → datos = `[protoVersion=1]` + versión de firmware ASCII. `BEGIN_UPLOAD` payload = `[target: 0 config, 1 icono][total u32 LE][nombre ASCII ≤32]`; límites: config ≤ 32768 bytes, icono exactamente 4608. `DATA` = bytes crudos, responde OK por trama. `COMMIT` payload = `crc32 u32 LE` del total. Las respuestas largas (`GET_CONFIG`, `LIST_ICONS` separados por `\n`, `GET_LOG`) van en varias tramas con `more`.

- [ ] **Step 1: Tests que fallan:**
  - `test_crc_check_value`: `crc32("123456789",9) == 0xCBF43926`.
  - `test_hello`: respuesta `cmd 0x81`, status OK, `data[0]==1`, versión `"0.1.0"` del fake.
  - `test_upload_config_ok`: BEGIN(0, n) + DATA×k + COMMIT(crc correcto) → `writeConfigJson` recibe exactamente el texto; status OK.
  - `test_upload_bad_crc`: COMMIT con crc distinto → `ERR_CRC`, `writeConfigJson` no llamado.
  - `test_data_without_begin`: DATA → `ERR_STATE`.
  - `test_overflow`: BEGIN(total=10) + DATA de 20 bytes → `ERR_TOO_LARGE`; luego COMMIT → `ERR_STATE`.
  - `test_new_begin_resets`: BEGIN, DATA parcial, BEGIN nuevo, upload completo → OK con solo los datos nuevos.
  - `test_icon_wrong_size`: BEGIN(1, 4000, "x") → `ERR_INVALID`.
  - `test_config_too_large`: BEGIN(0, 40000) → `ERR_TOO_LARGE`.
  - `test_invalid_json_propagates`: backend devuelve `ERR_INVALID` → respuesta `ERR_INVALID`.
  - `test_get_config_multiframe`: config de 150 bytes → 3 tramas, `more` = 1,1,0, concatenadas = config.
  - `test_unknown_cmd`: cmd 0x7F → `ERR_UNKNOWN_CMD`.
- [ ] **Step 2:** `pio test -e native -f test_protocol` → FAIL.
- [ ] **Step 3: Implementar** `crc32` (polinomio reflejado 0xEDB88320) y `ProtocolHandler`.
- [ ] **Step 4:** test → PASS.
- [ ] **Step 5: Implementar `storage`** (dispositivo): `bool storageBegin()` (monta LittleFS, formatea si falla); `bool atomicWrite(const char* path, const uint8_t*, size_t)` (escribe `path.tmp`, `remove(path)`, `rename`); `DeckConfig loadConfigOrDefault()`; `uint8_t loadActiveProfile()` / `void saveActiveProfile(uint8_t)` (`/state.json`, guardado diferido 2 s tras el último cambio). Al arrancar, si existe `path.tmp` huérfano se borra.
- [ ] **Step 6: Implementar `device_backend.cpp`**: `ProtocolBackend` real sobre `storage` + `UsbHid::vendorWrite`; tras `writeConfigJson` OK, recarga `ActionEngine::setConfig`. `log()` = buffer circular de 2 KB (todo lo que se imprime por `Serial` pasa también por ahí) + `esp_reset_reason()`. `enterBootloader()` = `REG_WRITE(RTC_CNTL_OPTION1_REG, RTC_CNTL_FORCE_DOWNLOAD_BOOT); esp_restart();`. `factoryReset()` borra `/config.json`, `/state.json`, `/icons/*` y reinicia.
- [ ] **Step 7: Verificación manual** con un script de prueba en Chrome (consola de DevTools, `navigator.hid.requestDevice({filters:[{usagePage:0xFF00}]})`): HELLO responde; subir un JSON válido cambia una tecla; subir uno roto devuelve ERR_INVALID y el deck sigue igual; desenchufar a mitad de una subida y reconectar → config anterior intacta; reiniciar conserva config y perfil activo.
- [ ] **Step 8: Commit** `feat(fw): almacenamiento y protocolo de configuración`.

### Task 9: Métricas por CDC

**Files:**
- Create: `firmware/lib/core/src/metrics.h`, `metrics.cpp`
- Modify: `firmware/src/main.cpp`
- Test: `firmware/test/test_metrics/test_main.cpp`

**Interfaces:**
- Produces: `struct Metrics { int8_t cpu=-1, cpuT=-1, gpu=-1, gpuT=-1, ram=-1, vol=-1, mute=-1; uint32_t receivedMs=0; }; bool parseMetricsLine(const char* line, size_t len, Metrics& out, uint32_t nowMs); bool metricsFresh(const Metrics& m, uint32_t nowMs);`
- Línea del agente: `{"cpu":23,"gpu":10,"gpu_t":48,"ram":61,"vol":40,"mute":false}` (`cpu_t` opcional, reservado). Campos ausentes = −1; `mute` true=1/false=0.

- [ ] **Step 1: Tests que fallan:** línea completa → valores exactos y `receivedMs==now`; línea sin `gpu_t` → `gpuT==-1`; JSON roto → false y `out` sin cambios; `metricsFresh` true a +2999 ms, false a +3000 ms; con `receivedMs==0` siempre false.
- [ ] **Step 2:** test → FAIL. **Step 3:** implementar. **Step 4:** test → PASS.
- [ ] **Step 5: `main.cpp`**: leer `Serial` por líneas (buffer 256 bytes, descarta líneas más largas) → `parseMetricsLine`.
- [ ] **Step 6: Verificación manual:** enviar la línea de ejemplo desde un monitor serie y comprobar (por log) que se parsea.
- [ ] **Step 7: Commit** `feat(fw): recepción de métricas por CDC`.

### Task 10: Pantalla y UI

**Files:**
- Create: `firmware/src/display.h`, `display.cpp` (config LovyanGFX), `ui.h`, `ui.cpp`
- Modify: `firmware/src/main.cpp`

**Interfaces:**
- Consumes: `UiEvent`, `DeckConfig`, `Metrics`, `metricsFresh`, `ActionEngine::menuOpen/menuSelection/activeProfile`.
- Produces: `void uiBegin(); void uiSetConfig(const DeckConfig*); void uiOnEvent(const UiEvent&); void uiSetMetrics(const Metrics&); void uiTick(uint32_t nowMs); /* render a ≤30 fps solo si algo cambió */ void uiWake(uint32_t nowMs); bool uiAsleep() const;`

- [ ] **Step 1: `display.cpp`**: `lgfx::Panel_ST7789`, `SPI2_HOST`, 40 MHz, pines de Global Constraints, `panel_width=172`, `panel_height=320`, `offset_x=34`, `invert=true`, backlight PWM en GPIO 46. **Uso horizontal 320×172** (`setRotation` según cómo quedó montada la placa: USB-C a la izquierda). Sprite de pantalla completa en PSRAM.
- [ ] **Step 2: `ui.cpp`** según spec 5.3, en horizontal: grilla 3×3 de celdas 56×56 a la izquierda (168×168), panel derecho de 152 px con nombre de perfil + punto verde si `metricsFresh` arriba y métricas debajo. Celdas con icono 48×48 cargado de `/icons/<icon>.bin` (cache en PSRAM; si falta, la etiqueta en texto), pie con CPU %, GPU % + °C, RAM %, oculto si no hay métricas frescas. Highlight 150 ms en `KeyPressed`; overlay 1,5 s en `EncoderTurned` (barra de volumen si `vol>=0`, si no icono); lista de perfiles mientras `menuOpen`; indicador de mute si `mute==1`. Brillo = `brightness`; apaga backlight tras `sleepMin` minutos sin entrada (0 = nunca); cualquier entrada lo despierta.
- [ ] **Step 3: Verificación manual:** imagen correctamente orientada y sin franjas (si hay desplazamiento, ajustar `offset_x/offset_y`); cambiar de perfil actualiza la grilla; al presionar se resalta la celda correcta; con métricas por serie aparece el pie y desaparece a los 3 s sin datos; el render no introduce demoras perceptibles en las teclas (mantener una tecla y girar el encoder mientras se redibuja).
- [ ] **Step 4: Commit** `feat(fw): pantalla y UI`.

### Task 11: Robustez final y empaquetado para la web

**Files:**
- Modify: `firmware/src/main.cpp`, `firmware/platformio.ini`
- Create: `firmware/tools/make_manifest.py`, `firmware/README.md`

- [ ] **Step 1: Watchdog** de tarea en la tarea de entrada y la de UI; al arrancar se registra `esp_reset_reason()` en el log.
- [ ] **Step 2: `make_manifest.py`**: tras `pio run -e deck`, copia `bootloader.bin` (0x0), `partitions.bin` (0x8000), `boot_app0.bin` si existe (0xE000) y `firmware.bin` (0x10000) a `firmware/dist/` y genera `manifest.json` de ESP Web Tools con `chipFamily: "ESP32-S3"` y **sin** entrada para 0x310000 (LittleFS). Test: el script falla si algún offset ≥ 0x310000.
- [ ] **Step 3: Verificación manual de recuperación:** comando `ENTER_BOOTLOADER` → el deck reaparece como `303a:1001`; flashear `dist/` con `esptool.py --chip esp32s3 write_flash` usando los offsets del manifiesto → la config y los iconos siguen ahí. Mantener BOOT al enchufar también entra en modo descarga.
- [ ] **Step 4: `README.md`**: cómo compilar, testear (`pio test -e native`), flashear, pinout y cómo cambiar pines.
- [ ] **Step 5: Commit** `feat(fw): watchdog, manifiesto ESP Web Tools y README`.
