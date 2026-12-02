#include "ui.h"

#include <Arduino.h>
#include <esp_heap_caps.h>

#include "display.h"
#include "protocol.h"  // kIconBytes
#include "storage.h"

namespace {
bool canvasInternal = false;  // lienzo en RAM interna → se puede mandar por DMA

constexpr int W = 320, H = 172;
constexpr int CELL = 56, ICON = 48, GRID_X = 2, GRID_Y = 2;
constexpr int PANEL_X = 3 * CELL + 8;  // 176
constexpr int PANEL_W = W - PANEL_X - 4;

constexpr uint16_t BG = 0x0000;
constexpr uint16_t CELL_BG = 0x18E3;     // gris oscuro
constexpr uint16_t CELL_HI = 0x041F;     // azul
constexpr uint16_t FG = 0xFFFF;
constexpr uint16_t MUTED = 0x8410;       // gris
constexpr uint16_t OK_GREEN = 0x07E0;
constexpr uint16_t WARN = 0xFD20;        // naranja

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
uint32_t lastInput = 0;
bool asleep = false;
bool lastFresh = false;

void loadIcons(int profile) {
  loadedProfile = profile;
  for (int k = 0; k < 9; ++k) {
    iconOk[k] = false;
    if (!cfg || !iconBuf || profile >= int(cfg->profiles.size())) continue;
    const std::string& name = cfg->profiles[profile].keys[k].icon;
    if (!name.empty()) iconOk[k] = readIconFile(name, iconBuf + k * kIconBytes, kIconBytes);
  }
}

void drawGrid(const Profile& p, uint32_t now) {
  for (int k = 0; k < 9; ++k) {
    const int x = GRID_X + (k % 3) * CELL, y = GRID_Y + (k / 3) * CELL;
    const bool hi = k == highlightKey && int32_t(highlightUntil - now) > 0;
    canvas.fillRoundRect(x + 1, y + 1, CELL - 2, CELL - 2, 6, hi ? CELL_HI : CELL_BG);
    if (iconOk[k]) {
      canvas.pushImage(x + (CELL - ICON) / 2, y + (CELL - ICON) / 2, ICON, ICON,
                       reinterpret_cast<const lgfx::swap565_t*>(iconBuf + k * kIconBytes));
    } else if (!p.keys[k].label.empty()) {
      canvas.setTextColor(FG);
      canvas.setTextDatum(textdatum_t::middle_center);
      canvas.setFont(&fonts::Font0);
      canvas.drawString(p.keys[k].label.substr(0, 9).c_str(), x + CELL / 2, y + CELL / 2);
    }
  }
}

void drawMenu() {
  canvas.setFont(&fonts::Font2);
  canvas.setTextDatum(textdatum_t::top_left);
  canvas.setTextColor(MUTED);
  canvas.drawString("Perfil", PANEL_X, 4);
  const int n = int(cfg->profiles.size());
  for (int i = 0; i < n; ++i) {
    const int y = 24 + i * 18;
    const bool sel = i == engine->menuSelection();
    if (sel) canvas.fillRoundRect(PANEL_X - 2, y - 2, PANEL_W, 18, 4, CELL_HI);
    canvas.setTextColor(FG);
    canvas.drawString(cfg->profiles[i].name.c_str(), PANEL_X + 2, y);
  }
}

void drawMetric(int y, const char* name, int8_t pct, int8_t temp) {
  if (pct < 0 && temp < 0) return;
  char buf[24];
  canvas.setTextColor(MUTED);
  canvas.drawString(name, PANEL_X, y);
  canvas.setTextColor(FG);
  if (pct >= 0 && temp >= 0) snprintf(buf, sizeof(buf), "%d%%  %dC", pct, temp);
  else if (pct >= 0) snprintf(buf, sizeof(buf), "%d%%", pct);
  else snprintf(buf, sizeof(buf), "%dC", temp);
  canvas.drawString(buf, PANEL_X + 40, y);
  if (pct >= 0) {
    canvas.drawRect(PANEL_X, y + 17, PANEL_W, 5, MUTED);
    canvas.fillRect(PANEL_X + 1, y + 18, (PANEL_W - 2) * pct / 100, 3, pct > 85 ? WARN : CELL_HI);
  }
}

void drawPanel(const Profile& p, uint32_t now) {
  const bool fresh = metrics && metricsFresh(*metrics, now);
  canvas.setFont(&fonts::Font2);
  canvas.setTextDatum(textdatum_t::top_left);
  canvas.setTextColor(FG);
  canvas.drawString(p.name.c_str(), PANEL_X, 4);
  if (fresh) canvas.fillCircle(W - 10, 12, 4, OK_GREEN);
  if (fresh && metrics->mute == 1) {
    canvas.setTextColor(WARN);
    canvas.drawString("MUTE", PANEL_X, 24);
  }
  if (fresh) {
    drawMetric(46, "CPU", metrics->cpu, metrics->cpuT);
    drawMetric(78, "GPU", metrics->gpu, metrics->gpuT);
    drawMetric(110, "RAM", metrics->ram, -1);
  }
  if (int32_t(overlayUntil - now) > 0) {
    const int y = H - 26;
    canvas.fillRoundRect(PANEL_X - 2, y - 4, PANEL_W + 2, 26, 4, CELL_BG);
    canvas.setTextColor(FG);
    if (fresh && metrics->vol >= 0) {
      canvas.drawString("Vol", PANEL_X + 2, y);
      canvas.drawRect(PANEL_X + 30, y + 3, PANEL_W - 36, 10, FG);
      canvas.fillRect(PANEL_X + 31, y + 4, (PANEL_W - 38) * metrics->vol / 100, 8, CELL_HI);
    } else {
      canvas.drawString(overlayDir > 0 ? "Vol +" : "Vol -", PANEL_X + 2, y);
    }
  }
}

void render(uint32_t now) {
  lcd.waitDMA();
  canvas.fillScreen(BG);
  if (cfg && engine && !cfg->profiles.empty()) {
    const int active = engine->activeProfile() < cfg->profiles.size() ? engine->activeProfile() : 0;
    if (active != loadedProfile) loadIcons(active);
    const Profile& p = cfg->profiles[active];
    drawGrid(p, now);
    if (engine->menuOpen()) drawMenu();
    else drawPanel(p, now);
  }
  const auto* px = static_cast<const lgfx::swap565_t*>(canvas.getBuffer());
  if (canvasInternal) lcd.pushImageDMA(0, 0, W, H, px);
  else lcd.pushImage(0, 0, W, H, px);  // el DMA desde PSRAM sale corrupto en el S3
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
  // Lienzo en RAM interna: el DMA del SPI no lee bien desde PSRAM (la imagen salía rota).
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
  static uint32_t lastMetricsMs = 0;
  if (metrics && metrics->receivedMs != lastMetricsMs) { lastMetricsMs = metrics->receivedMs; dirty = true; }

  if (!dirty || now - lastFrame < kFrameMinMs) return;
  dirty = false;
  lastFrame = now;
  render(now);
}
