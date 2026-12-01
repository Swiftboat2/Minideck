#pragma once
#include <stdint.h>

#include <deque>
#include <functional>

#include "config.h"

struct HidSink {
  virtual ~HidSink() = default;
  virtual void keyboard(uint8_t mods, const uint8_t codes[6]) = 0;  // reporte completo
  virtual void consumerTap(uint16_t usage) = 0;
  virtual void scroll(int8_t v, int8_t h) = 0;
};

struct UiEvent {
  enum Kind { KeyPressed, ProfileChanged, EncoderTurned, MenuOpened, MenuMoved, MenuClosed } kind;
  uint8_t value;  // tecla, perfil, 1 = horario / 0 = antihorario, selección del menú
};

constexpr uint32_t kLongPressMs = 600;
constexpr uint32_t kStrokeGapMs = 8;
constexpr uint32_t kLaunchWaitMs = 300;
constexpr size_t kMaxQueuedItems = 1024;  // tope de la cola de macros (~16 KB)

class ActionEngine {
 public:
  ActionEngine(HidSink& sink, std::function<void(const UiEvent&)> onUi);
  void setConfig(const DeckConfig* cfg);
  void keyDown(uint8_t key, uint32_t nowMs);
  void keyUp(uint8_t key, uint32_t nowMs);
  void encoderTurn(int8_t detents, uint32_t nowMs);
  void encoderButton(bool down, uint32_t nowMs);
  void tick(uint32_t nowMs);
  uint8_t activeProfile() const { return active_; }
  void setActiveProfile(uint8_t idx);
  bool menuOpen() const { return menuOpen_; }
  uint8_t menuSelection() const { return menuSel_; }

 private:
  struct QItem {
    enum Kind { Press, Release, Wait } kind;
    uint8_t mods;
    uint8_t codes[6];
    uint8_t n;
    uint32_t ms;
  };

  void run(const Action& a, uint32_t nowMs);
  void enqueueText(const std::string& text);
  void enqueueCombo(uint8_t mods, const uint8_t* codes, uint8_t n);
  void enqueueWait(uint32_t ms);
  void sendReport();
  void emit(UiEvent::Kind k, uint8_t v);
  const Profile* profile() const;

  HidSink& sink_;
  std::function<void(const UiEvent&)> onUi_;
  const DeckConfig* cfg_ = nullptr;
  uint8_t active_ = 0;

  bool held_[9] = {};
  Action heldAction_[9];

  std::deque<QItem> queue_;
  uint32_t nextAt_ = 0;
  bool strokeActive_ = false;
  uint8_t strokeMods_ = 0;
  uint8_t strokeCodes_[6] = {};
  uint8_t strokeN_ = 0;

  bool encDown_ = false;
  bool longFired_ = false;
  bool turnedWhileDown_ = false;
  uint32_t encDownAt_ = 0;
  bool menuOpen_ = false;
  uint8_t menuSel_ = 0;
};
