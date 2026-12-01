#include "engine.h"

#include "layout.h"
#include "utf8.h"

ActionEngine::ActionEngine(HidSink& sink, std::function<void(const UiEvent&)> onUi) : sink_(sink), onUi_(onUi) {}

const Profile* ActionEngine::profile() const {
  if (!cfg_ || cfg_->profiles.empty()) return nullptr;
  return &cfg_->profiles[active_ < cfg_->profiles.size() ? active_ : 0];
}

void ActionEngine::emit(UiEvent::Kind k, uint8_t v) {
  if (onUi_) onUi_(UiEvent{k, v});
}

void ActionEngine::setConfig(const DeckConfig* cfg) {
  cfg_ = cfg;
  if (!cfg_ || active_ >= cfg_->profiles.size()) active_ = 0;
  if (menuOpen_ && cfg_ && menuSel_ >= cfg_->profiles.size()) menuSel_ = 0;
}

void ActionEngine::setActiveProfile(uint8_t idx) {
  if (!cfg_ || idx >= cfg_->profiles.size() || idx == active_) return;
  active_ = idx;
  emit(UiEvent::ProfileChanged, active_);
}

void ActionEngine::sendReport() {
  uint8_t mods = 0;
  uint8_t codes[6] = {};
  int n = 0;
  auto add = [&](uint8_t m, const uint8_t* cs, uint8_t cn) {
    mods |= m;
    for (uint8_t i = 0; i < cn; ++i) {
      bool dup = false;
      for (int j = 0; j < n; ++j) dup |= codes[j] == cs[i];
      if (!dup && n < 6 && cs[i]) codes[n++] = cs[i];
    }
  };
  for (int k = 0; k < 9; ++k)
    if (held_[k]) add(heldAction_[k].mods, heldAction_[k].codes, heldAction_[k].ncodes);
  if (strokeActive_) add(strokeMods_, strokeCodes_, strokeN_);
  sink_.keyboard(mods, codes);
}

void ActionEngine::enqueueCombo(uint8_t mods, const uint8_t* codes, uint8_t n) {
  if (queue_.size() + 2 > kMaxQueuedItems) return;  // se descarta: nunca un press sin su release
  QItem p{QItem::Press, mods, {}, n, 0};
  for (uint8_t i = 0; i < n && i < 6; ++i) p.codes[i] = codes[i];
  queue_.push_back(p);
  queue_.push_back(QItem{QItem::Release, 0, {}, 0, 0});
}

void ActionEngine::enqueueText(const std::string& text) {
  const Layout layout = cfg_ ? cfg_->layout : Layout::EsLa;
  const char* p = text.data();
  const char* end = p + text.size();
  char32_t c;
  while (utf8Next(p, end, c)) {
    Stroke s[2];
    const size_t n = strokesFor(c, layout, s);
    for (size_t i = 0; i < n; ++i) enqueueCombo(s[i].mods, &s[i].code, 1);
  }
}

void ActionEngine::enqueueWait(uint32_t ms) {
  if (queue_.size() < kMaxQueuedItems) queue_.push_back(QItem{QItem::Wait, 0, {}, 0, ms});
}

void ActionEngine::run(const Action& a, uint32_t nowMs) {
  if (queue_.empty()) nextAt_ = nowMs;  // cola ociosa: arranca ya (evita problemas de desborde de millis)
  switch (a.type) {
    case ActionType::None:
    case ActionType::Keys:  // las teclas sostenidas se manejan en keyDown/keyUp
    case ActionType::ProfileMenu:
      break;
    case ActionType::Media:
      sink_.consumerTap(a.usage);
      break;
    case ActionType::Scroll:
      sink_.scroll(a.v, a.h);
      break;
    case ActionType::Text:
      enqueueText(a.text);
      break;
    case ActionType::Launch: {
      const uint8_t r = 0x15;
      enqueueCombo(MOD_LGUI, &r, 1);
      enqueueWait(kLaunchWaitMs);
      enqueueText(a.text);
      const uint8_t enter = 0x28;
      enqueueCombo(0, &enter, 1);
      break;
    }
    case ActionType::Sequence:
      for (const auto& s : a.steps) {
        if (s.kind == SeqStep::Keys) enqueueCombo(s.mods, s.codes, s.ncodes);
        else if (s.kind == SeqStep::Text) enqueueText(s.text);
        else enqueueWait(s.delayMs);
      }
      break;
    case ActionType::Profile: {
      if (!cfg_ || cfg_->profiles.empty()) break;
      const uint8_t n = uint8_t(cfg_->profiles.size());
      uint8_t next = active_;
      if (a.op == ProfileOp::Next) next = uint8_t((active_ + 1) % n);
      else if (a.op == ProfileOp::Prev) next = uint8_t((active_ + n - 1) % n);
      else if (a.index < n) next = a.index;
      setActiveProfile(next);
      break;
    }
  }
  tick(nowMs);
}

void ActionEngine::keyDown(uint8_t key, uint32_t nowMs) {
  const Profile* p = profile();
  if (!p || key >= 9) return;
  emit(UiEvent::KeyPressed, key);
  const Action& a = p->keys[key].action;
  if (a.type == ActionType::Keys) {
    held_[key] = true;
    heldAction_[key] = a;  // se guarda lo que se presionó, no se relee al soltar
    sendReport();
  } else {
    run(a, nowMs);
  }
}

void ActionEngine::keyUp(uint8_t key, uint32_t) {
  if (key >= 9 || !held_[key]) return;
  held_[key] = false;
  sendReport();
}

void ActionEngine::encoderTurn(int8_t detents, uint32_t nowMs) {
  const Profile* p = profile();
  if (!p || detents == 0) return;
  const int steps = detents > 0 ? detents : -detents;
  for (int i = 0; i < steps; ++i) {
    if (menuOpen_) {
      const uint8_t n = uint8_t(cfg_->profiles.size());
      menuSel_ = uint8_t(detents > 0 ? (menuSel_ + 1) % n : (menuSel_ + n - 1) % n);
      emit(UiEvent::MenuMoved, menuSel_);
    } else {
      if (encDown_) turnedWhileDown_ = true;
      emit(UiEvent::EncoderTurned, detents > 0 ? 1 : 0);
      run(detents > 0 ? p->cw : p->ccw, nowMs);
    }
  }
}

void ActionEngine::encoderButton(bool down, uint32_t nowMs) {
  const Profile* p = profile();
  if (!p) return;
  if (down) {
    encDown_ = true;
    longFired_ = false;
    turnedWhileDown_ = false;
    encDownAt_ = nowMs;
    return;
  }
  if (!encDown_) return;
  encDown_ = false;
  if (menuOpen_) {
    menuOpen_ = false;
    emit(UiEvent::MenuClosed, menuSel_);
    setActiveProfile(menuSel_);
  } else if (!longFired_ && !turnedWhileDown_) {
    run(p->press, nowMs);
  }
}

void ActionEngine::tick(uint32_t nowMs) {
  if (encDown_ && !longFired_ && nowMs - encDownAt_ >= kLongPressMs) {
    longFired_ = true;
    const Profile* p = profile();
    if (p && p->longPress.type == ActionType::ProfileMenu) {
      menuOpen_ = true;
      menuSel_ = active_;
      emit(UiEvent::MenuOpened, menuSel_);
    } else if (p) {
      run(p->longPress, nowMs);
    }
  }

  while (!queue_.empty() && int32_t(nowMs - nextAt_) >= 0) {
    const QItem it = queue_.front();
    queue_.pop_front();
    if (it.kind == QItem::Press) {
      strokeActive_ = true;
      strokeMods_ = it.mods;
      strokeN_ = it.n;
      for (int i = 0; i < 6; ++i) strokeCodes_[i] = it.codes[i];
      sendReport();
      nextAt_ = nowMs + kStrokeGapMs;
    } else if (it.kind == QItem::Release) {
      strokeActive_ = false;
      sendReport();
      nextAt_ = nowMs + kStrokeGapMs;
    } else {
      nextAt_ = nowMs + it.ms;
    }
  }
}
