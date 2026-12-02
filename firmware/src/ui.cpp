#include "ui.h"

#include <AnimatedGIF.h>
#include <Arduino.h>
#include <esp_heap_caps.h>
#include <string.h>

#include "display.h"
#include "protocol.h"  // kIconBytes
#include "storage.h"

namespace {

constexpr int W = 320, H = 172;
constexpr int ICON = 48;

constexpr uint16_t CELL_BG = 0x18E3;  // gris oscuro
constexpr uint16_t CELL_HI = 0x041F;  // azul
constexpr uint16_t MUTED = 0x8410;    // gris
constexpr uint16_t OK_GREEN = 0x07E0;
constexpr uint16_t WARN = 0xFD20;     // naranja
constexpr uint16_t BOX_BG = 0x2104;   // fondo de los avisos

bool canvasInternal = false;  // lienzo en RAM interna → se puede mandar por DMA
LGFX lcd;
LGFX_Sprite canvas(&lcd);

const ActionEngine* engine = nullptr;
const Metrics* metrics = nullptr;
const DeckConfig* cfg = nullptr;

uint8_t* iconBuf = nullptr;  // 9 iconos en PSRAM
bool iconOk[9] = {};
int loadedProfile = -1;

bool dirty = true;
uint32_t lastFrame = 0;
int highlightKey = -1;
uint32_t highlightUntil = 0;
int overlayDir = 0;
uint32_t overlayUntil = 0;
int toastProfile = -1;
uint32_t toastUntil = 0;
uint32_t lastInput = 0;
bool asleep = false;
bool lastFresh = false;

uint16_t fgColor = 0xFFFF, bgColor = 0x0000;

// ---- Medios por hueco ----
struct SlotMedia {
  uint8_t* file = nullptr;     // archivo completo en PSRAM (imagen o GIF)
  size_t fileLen = 0;
  uint16_t* pixels = nullptr;  // RGB565 big-endian listo para pushImage
  bool ownPixels = false;      // GIF: buffer propio; imagen: apunta dentro de `file`
  int w = 0, h = 0;
  bool isGif = false, ok = false;
  AnimatedGIF* gif = nullptr;
  bool animated = false;        // GIF de un solo cuadro: se dibuja una vez y no se re-decodifica
  uint32_t nextFrameMs = 0;
};
SlotMedia media[2];
std::string loadedKey[2];  // "tipo:nombre" cargado en cada hueco, para no releer lo que no cambió

uint16_t rgb565(uint32_t rgb) {
  return uint16_t(((rgb >> 8) & 0xF800) | ((rgb >> 5) & 0x07E0) | ((rgb >> 3) & 0x001F));
}

void freeMedia(SlotMedia& m) {
  if (m.gif) {
    m.gif->close();
    delete m.gif;
  }
  if (m.ownPixels && m.pixels) heap_caps_free(m.pixels);
  if (m.file) heap_caps_free(m.file);
  m = SlotMedia{};
}

// Los GIF los re-codifica la web: cuadros completos y opacos, así que alcanza con copiar cada línea.
void gifDraw(GIFDRAW* d) {
  SlotMedia* m = static_cast<SlotMedia*>(d->pUser);
  const int y = d->iY + d->y;
  if (!m || !m->pixels || y < 0 || y >= m->h) return;
  const uint16_t* pal = reinterpret_cast<const uint16_t*>(d->pPalette);
  uint16_t* row = m->pixels + y * m->w;
  for (int i = 0; i < d->iWidth; ++i) {
    const int x = d->iX + i;
    if (x < 0 || x >= m->w) continue;
    const uint8_t idx = d->pPixels[i];
    if (d->ucHasTransparency && idx == d->ucTransparent) continue;
    row[x] = pal[idx];
  }
}

void loadMedia(int slot, const Widget& wd, uint32_t now) {
  SlotMedia& m = media[slot];
  freeMedia(m);
  if (wd.type != WidgetType::Image && wd.type != WidgetType::Gif) return;
  if (!readMediaFile(wd.name, m.file, m.fileLen)) return;
  if (wd.type == WidgetType::Image) {
    if (m.fileLen < 4) return;
    m.w = m.file[0] | m.file[1] << 8;
    m.h = m.file[2] | m.file[3] << 8;
    // tope al tamaño de la pantalla: además evita que w*h*2 desborde con una cabecera inventada
    if (m.w <= 0 || m.h <= 0 || m.w > W || m.h > H || m.fileLen != 4 + size_t(m.w) * m.h * 2) { freeMedia(m); return; }
    m.pixels = reinterpret_cast<uint16_t*>(m.file + 4);  // ya está en el formato de la pantalla
    m.ok = true;
    return;
  }
  m.isGif = true;
  m.gif = new AnimatedGIF();
  m.gif->begin(GIF_PALETTE_RGB565_BE);
  if (!m.gif->open(m.file, int(m.fileLen), gifDraw)) { freeMedia(m); return; }
  m.w = m.gif->getCanvasWidth();
  m.h = m.gif->getCanvasHeight();
  if (m.w <= 0 || m.h <= 0 || m.w > W || m.h > H) { freeMedia(m); return; }
  m.pixels = static_cast<uint16_t*>(heap_caps_calloc(size_t(m.w) * m.h, 2, MALLOC_CAP_SPIRAM));
  if (!m.pixels) { freeMedia(m); return; }
  m.ownPixels = true;
  int delayMs = 0;
  const int rc = m.gif->playFrame(false, &delayMs, &m);
  if (rc < 0) { freeMedia(m); return; }  // dañado: se muestra el aviso en vez de un cuadro negro
  m.animated = rc > 0;                   // 0 = ese era el último (y único) cuadro
  if (!m.animated) m.gif->reset();
  m.nextFrameMs = now + uint32_t(delayMs > 20 ? delayMs : 20);
  m.ok = true;
}

void loadIcons(int profile) {
  loadedProfile = profile;
  for (int k = 0; k < 9; ++k) {
    iconOk[k] = false;
    if (!cfg || !iconBuf || profile >= int(cfg->profiles.size())) continue;
    const std::string& name = cfg->profiles[profile].keys[k].icon;
    if (!name.empty()) iconOk[k] = readIconFile(name, iconBuf + k * kIconBytes, kIconBytes);
  }
}

// ---- Widgets (cada uno dibuja dentro de su rectángulo; el clip recorta lo que sobre) ----

void drawKeys(const Rect& r, const Profile& p, uint32_t now) {
  const int cell = (r.w < r.h ? r.w : r.h) / 3;
  const int ox = r.x + (r.w - 3 * cell) / 2, oy = r.y + (r.h - 3 * cell) / 2;
  for (int k = 0; k < 9; ++k) {
    const int x = ox + (k % 3) * cell, y = oy + (k / 3) * cell;
    const bool hi = k == highlightKey && int32_t(highlightUntil - now) > 0;
    canvas.fillRoundRect(x + 1, y + 1, cell - 2, cell - 2, 6, hi ? CELL_HI : CELL_BG);
    if (iconOk[k] && cell >= ICON + 2) {
      canvas.pushImage(x + (cell - ICON) / 2, y + (cell - ICON) / 2, ICON, ICON,
                       reinterpret_cast<const lgfx::swap565_t*>(iconBuf + k * kIconBytes));
    } else if (!p.keys[k].label.empty()) {
      canvas.setTextColor(fgColor);
      canvas.setTextDatum(textdatum_t::middle_center);
      canvas.setFont(&fonts::Font0);
      canvas.drawString(p.keys[k].label.substr(0, 9).c_str(), x + cell / 2, y + cell / 2);
    }
  }
}

void metricText(char* buf, size_t n, int8_t pct, int8_t temp) {
  if (pct >= 0 && temp >= 0) snprintf(buf, n, "%d%% %dC", pct, temp);
  else if (pct >= 0) snprintf(buf, n, "%d%%", pct);
  else if (temp >= 0) snprintf(buf, n, "%dC", temp);
  else snprintf(buf, n, "--");
}

void drawMetrics(const Rect& r, const Widget& wd, const Profile& p, uint32_t now) {
  const bool fresh = metrics && metricsFresh(*metrics, now);
  struct Item { uint8_t bit; const char* name; int8_t pct, temp; };
  Item items[4] = {{METRIC_CPU, "CPU", -1, -1}, {METRIC_GPU, "GPU", -1, -1}, {METRIC_RAM, "RAM", -1, -1}, {METRIC_VOL, "VOL", -1, -1}};
  if (fresh) {
    items[0].pct = metrics->cpu; items[0].temp = metrics->cpuT;
    items[1].pct = metrics->gpu; items[1].temp = metrics->gpuT;
    items[2].pct = metrics->ram;
    items[3].pct = metrics->vol;
  }
  char buf[24];
  canvas.setFont(&fonts::Font2);

  if (r.h < 80) {  // franja: todo en una línea
    std::string line;
    for (const auto& it : items) {
      if (!(wd.items & it.bit)) continue;
      metricText(buf, sizeof(buf), it.pct, it.temp);
      line += std::string(line.empty() ? "" : "   ") + it.name + " " + buf;
    }
    if (fresh && metrics->mute == 1) line += "   MUTE";
    canvas.setTextDatum(textdatum_t::middle_center);
    canvas.setTextColor(fresh ? fgColor : MUTED);
    canvas.drawString(line.c_str(), r.x + r.w / 2, r.y + r.h / 2);
    return;
  }

  const int x = r.x + 8, w = r.w - 16;
  canvas.setTextDatum(textdatum_t::top_left);
  canvas.setTextColor(fgColor);
  canvas.drawString(p.name.c_str(), x, r.y + 4);
  if (fresh) canvas.fillCircle(r.x + r.w - 10, r.y + 12, 4, OK_GREEN);
  if (fresh && metrics->mute == 1) {
    canvas.setTextColor(WARN);
    canvas.drawString("MUTE", x, r.y + 22);
  }
  int y = r.y + 42;
  for (const auto& it : items) {
    if (!(wd.items & it.bit) || y + 24 > r.y + r.h) continue;
    canvas.setTextColor(MUTED);
    canvas.drawString(it.name, x, y);
    metricText(buf, sizeof(buf), it.pct, it.temp);
    canvas.setTextColor(fgColor);
    canvas.drawString(buf, x + 40, y);
    if (it.pct >= 0) {
      canvas.drawRect(x, y + 17, w, 5, MUTED);
      canvas.fillRect(x + 1, y + 18, (w - 2) * it.pct / 100, 3, it.pct > 85 ? WARN : CELL_HI);
    }
    y += 30;
  }
}

void drawMedia(const Rect& r, const Widget& wd, const SlotMedia& m) {
  if (!m.ok) {  // falta el archivo o está dañado: se avisa sin romper el resto
    canvas.drawRect(r.x + 4, r.y + 4, r.w - 8, r.h - 8, MUTED);
    canvas.setFont(&fonts::Font2);
    canvas.setTextDatum(textdatum_t::middle_center);
    canvas.setTextColor(MUTED);
    canvas.drawString(wd.name.c_str(), r.x + r.w / 2, r.y + r.h / 2);
    return;
  }
  canvas.pushImage(r.x + (r.w - m.w) / 2, r.y + (r.h - m.h) / 2, m.w, m.h,
                   reinterpret_cast<const lgfx::swap565_t*>(m.pixels));
}

// ---- Avisos (encima de todo) ----

void box(int w, int h, int& x, int& y) {
  x = (W - w) / 2;
  y = (H - h) / 2;
  canvas.fillRoundRect(x, y, w, h, 8, BOX_BG);
  canvas.drawRoundRect(x, y, w, h, 8, MUTED);
}

void drawMenu() {
  const int n = int(cfg->profiles.size());
  int x, y;
  box(200, 28 + n * 18, x, y);
  canvas.setFont(&fonts::Font2);
  canvas.setTextDatum(textdatum_t::top_left);
  canvas.setTextColor(MUTED);
  canvas.drawString("Perfil", x + 10, y + 6);
  for (int i = 0; i < n; ++i) {
    const int ry = y + 24 + i * 18;
    if (i == engine->menuSelection()) canvas.fillRoundRect(x + 6, ry - 1, 188, 18, 4, CELL_HI);
    canvas.setTextColor(0xFFFF);
    canvas.drawString(cfg->profiles[i].name.c_str(), x + 12, ry);
  }
}

void drawVolume(uint32_t now) {
  const bool fresh = metrics && metricsFresh(*metrics, now);
  int x, y;
  box(220, 34, x, y);
  canvas.setFont(&fonts::Font2);
  canvas.setTextColor(0xFFFF);
  if (fresh && metrics->vol >= 0) {
    canvas.setTextDatum(textdatum_t::middle_left);
    canvas.drawString(metrics->mute == 1 ? "Mute" : "Vol", x + 10, y + 17);
    canvas.drawRect(x + 50, y + 11, 160, 12, 0xFFFF);
    canvas.fillRect(x + 52, y + 13, 156 * metrics->vol / 100, 8, CELL_HI);
  } else {
    canvas.setTextDatum(textdatum_t::middle_center);
    canvas.drawString(overlayDir > 0 ? "Volumen +" : "Volumen -", W / 2, y + 17);
  }
}

void drawToast(const char* text) {
  int x, y;
  box(220, 34, x, y);
  canvas.setFont(&fonts::Font2);
  canvas.setTextDatum(textdatum_t::middle_center);
  canvas.setTextColor(0xFFFF);
  canvas.drawString(text, W / 2, y + 17);
}

void render(uint32_t now) {
  lcd.waitDMA();
  canvas.fillScreen(bgColor);
  if (cfg && engine && !cfg->profiles.empty()) {
    const int active = engine->activeProfile() < cfg->profiles.size() ? engine->activeProfile() : 0;
    if (active != loadedProfile) loadIcons(active);
    const Profile& p = cfg->profiles[active];
    const std::vector<Rect> rects = templateSlots(cfg->screen.tmpl);
    for (size_t i = 0; i < rects.size() && i < cfg->screen.slots.size() && i < 2; ++i) {
      const Rect& r = rects[i];
      const Widget& wd = cfg->screen.slots[i];
      canvas.setClipRect(r.x, r.y, r.w, r.h);
      switch (wd.type) {
        case WidgetType::Keys: drawKeys(r, p, now); break;
        case WidgetType::Metrics: drawMetrics(r, wd, p, now); break;
        case WidgetType::Image:
        case WidgetType::Gif: drawMedia(r, wd, media[i]); break;
      }
      canvas.clearClipRect();
    }
    if (engine->menuOpen()) drawMenu();
    else if (int32_t(overlayUntil - now) > 0) drawVolume(now);
    else if (int32_t(toastUntil - now) > 0 && toastProfile >= 0 && toastProfile < int(cfg->profiles.size()))
      drawToast(cfg->profiles[toastProfile].name.c_str());
  }
  const auto* px = static_cast<const lgfx::swap565_t*>(canvas.getBuffer());
  if (canvasInternal) lcd.pushImageDMA(0, 0, W, H, px);
  else lcd.pushImage(0, 0, W, H, px);  // el DMA desde PSRAM no es confiable en el S3
}

// Solo relee los huecos cuyo archivo cambió: subir un icono o un medio nuevo no debe releer (ni reiniciar)
// los GIF que ya se están mostrando.
void reloadScreen(uint32_t now) {
  if (cfg) {
    fgColor = rgb565(cfg->screen.fg);
    bgColor = rgb565(cfg->screen.bg);
  }
  for (int i = 0; i < 2; ++i) {
    const Widget* wd = cfg && size_t(i) < cfg->screen.slots.size() ? &cfg->screen.slots[i] : nullptr;
    const bool isMedia = wd && (wd->type == WidgetType::Image || wd->type == WidgetType::Gif);
    const std::string key = isMedia ? std::string(wd->type == WidgetType::Gif ? "gif:" : "img:") + wd->name : "";
    if (key == loadedKey[i] && (key.empty() || media[i].ok)) continue;
    freeMedia(media[i]);
    loadedKey[i] = key;
    if (isMedia) loadMedia(i, *wd, now);
  }
}

}  // namespace

void uiBegin(const ActionEngine* e, const Metrics* m) {
  engine = e;
  metrics = m;
  lcd.init();
  lcd.setRotation(kDisplayRotation);
  lcd.setBrightness(200);
  lcd.initDMA();
  canvas.setColorDepth(16);
  // Lienzo en RAM interna: el DMA del SPI no lee bien desde PSRAM.
  canvas.setPsram(false);
  canvasInternal = canvas.createSprite(W, H) != nullptr;
  if (!canvasInternal) {
    canvas.setPsram(true);
    canvas.createSprite(W, H);
  }
  iconBuf = static_cast<uint8_t*>(heap_caps_malloc(9 * kIconBytes, MALLOC_CAP_SPIRAM));
  lastInput = millis();
}

void uiSetConfig(const DeckConfig* c) {
  cfg = c;
  loadedProfile = -1;  // fuerza recarga de iconos
  if (cfg) lcd.setBrightness(uint8_t(uint16_t(cfg->brightness) * 255 / 100));
  lcd.waitDMA();
  reloadScreen(millis());
  dirty = true;
}

void uiOnEvent(const UiEvent& e, uint32_t now) {
  switch (e.kind) {
    case UiEvent::KeyPressed:
      highlightKey = e.value;
      highlightUntil = now + kHighlightMs;
      break;
    case UiEvent::EncoderTurned:
      overlayDir = e.value ? 1 : -1;
      overlayUntil = now + kOverlayMs;
      toastUntil = 0;
      break;
    case UiEvent::ProfileChanged:
      toastProfile = e.value;
      toastUntil = now + kOverlayMs;
      overlayUntil = 0;
      break;
    default:
      break;
  }
  dirty = true;
}

void uiWake(uint32_t now) {
  lastInput = now;
  if (asleep) {
    asleep = false;
    if (cfg) lcd.setBrightness(uint8_t(uint16_t(cfg->brightness) * 255 / 100));
    dirty = true;
  }
}

bool uiAsleep() { return asleep; }

void uiTick(uint32_t now) {
  if (!asleep && cfg && cfg->sleepMin > 0 && now - lastInput >= uint32_t(cfg->sleepMin) * 60000u) {
    asleep = true;
    lcd.setBrightness(0);
  }
  if (asleep) return;

  const bool fresh = metrics && metricsFresh(*metrics, now);
  if (fresh != lastFresh) { lastFresh = fresh; dirty = true; }
  // las animaciones temporales necesitan un cuadro más al vencer
  if (highlightKey >= 0 && int32_t(highlightUntil - now) <= 0) { highlightKey = -1; dirty = true; }
  if (overlayDir && int32_t(overlayUntil - now) <= 0) { overlayDir = 0; dirty = true; }
  if (toastProfile >= 0 && int32_t(toastUntil - now) <= 0) { toastProfile = -1; dirty = true; }
  static uint32_t lastMetricsMs = 0;
  if (metrics && metrics->receivedMs != lastMetricsMs) { lastMetricsMs = metrics->receivedMs; dirty = true; }

  for (auto& m : media) {
    if (!m.ok || !m.animated || int32_t(m.nextFrameMs - now) > 0) continue;
    int delayMs = 0;
    const int rc = m.gif->playFrame(false, &delayMs, &m);
    if (rc < 0) { m.ok = false; dirty = true; continue; }  // se dañó a mitad: aviso, sin reintentar
    if (rc == 0) m.gif->reset();  // terminó: vuelve a empezar
    m.nextFrameMs = now + uint32_t(delayMs > 20 ? delayMs : 20);
    dirty = true;
  }

  if (!dirty || now - lastFrame < kFrameMinMs) return;
  dirty = false;
  lastFrame = now;
  render(now);
}
