#pragma once
#include <stdint.h>
#include <array>
#include <string>
#include <vector>

enum class ActionType { None, Keys, Sequence, Text, Media, Launch, Profile, Scroll, ProfileMenu };
enum class ProfileOp { Next, Prev, Goto };
enum class Layout { EsLa, Us, UsIntl };

struct SeqStep {
  enum Kind { Keys, Text, Delay } kind = Keys;
  uint8_t mods = 0;
  uint8_t codes[6] = {};
  uint8_t ncodes = 0;
  std::string text;
  uint16_t delayMs = 0;
};

struct Action {
  ActionType type = ActionType::None;
  uint8_t mods = 0;
  uint8_t codes[6] = {};
  uint8_t ncodes = 0;
  uint16_t usage = 0;
  std::string text;  // text / launch path
  ProfileOp op = ProfileOp::Next;
  uint8_t index = 0;
  int8_t v = 0, h = 0;
  std::vector<SeqStep> steps;
};

struct KeySlot {
  std::string label, icon;
  Action action;
};

struct Profile {
  std::string name;
  std::array<KeySlot, 9> keys;
  Action cw, ccw, press, longPress;
};

// Pantalla: una plantilla fija con 1 o 2 huecos, cada uno con un widget (ver spec de la pantalla).
enum class ScreenTemplate { Una, Mitades, Franja };
enum class WidgetType { Image, Gif, Metrics, Keys };
constexpr uint8_t METRIC_CPU = 1, METRIC_GPU = 2, METRIC_RAM = 4, METRIC_VOL = 8;

struct Widget {
  WidgetType type = WidgetType::Image;
  std::string name;      // image/gif: archivo en /media
  uint8_t items = 0;     // metrics: bits METRIC_*
};

struct Rect { int16_t x, y, w, h; };

struct ScreenConfig {
  ScreenTemplate tmpl = ScreenTemplate::Mitades;
  uint32_t bg = 0x000000, fg = 0xFFFFFF;  // 0xRRGGBB
  std::vector<Widget> slots;
};

ScreenConfig defaultScreen();  // mitades: teclas + métricas (lo que se veía antes)
std::vector<Rect> templateSlots(ScreenTemplate t);
bool validMediaName(const std::string& n);  // [a-z0-9_-]{1,32}.(img|gif)

struct DeckConfig {
  uint8_t version = 1;
  Layout layout = Layout::EsLa;
  uint8_t brightness = 80;
  uint16_t sleepMin = 10;
  uint8_t stepsPerDetent = 4;
  std::vector<Profile> profiles;
  ScreenConfig screen = defaultScreen();
};

constexpr size_t kMaxProfiles = 8;

// Modificadores HID
constexpr uint8_t MOD_LCTRL = 0x01, MOD_LSHIFT = 0x02, MOD_LALT = 0x04, MOD_LGUI = 0x08, MOD_RALT = 0x40;
// Usos consumer
constexpr uint16_t CC_PLAY_PAUSE = 0xCD, CC_NEXT = 0xB5, CC_PREV = 0xB6, CC_STOP = 0xB7,
                   CC_MUTE = 0xE2, CC_VOL_UP = 0xE9, CC_VOL_DOWN = 0xEA;

bool parseConfig(const char* json, size_t len, DeckConfig& out, std::string& err);
std::string serializeConfig(const DeckConfig& cfg);
DeckConfig defaultConfig();
