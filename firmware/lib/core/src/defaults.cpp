#include "config.h"

namespace {

Action keys(uint8_t mods, uint8_t code) {
  Action a;
  a.type = ActionType::Keys;
  a.mods = mods;
  a.codes[0] = code;
  a.ncodes = 1;
  return a;
}
Action media(uint16_t usage) { Action a; a.type = ActionType::Media; a.usage = usage; return a; }
Action launch(const char* path) { Action a; a.type = ActionType::Launch; a.text = path; return a; }
Action nextProfile() { Action a; a.type = ActionType::Profile; a.op = ProfileOp::Next; return a; }
Action menu() { Action a; a.type = ActionType::ProfileMenu; return a; }

KeySlot slot(const char* label, const char* icon, Action a) {
  KeySlot k;
  k.label = label;
  k.icon = icon;
  k.action = a;
  return k;
}

Profile base(const char* name) {
  Profile p;
  p.name = name;
  p.cw = media(CC_VOL_UP);
  p.ccw = media(CC_VOL_DOWN);
  p.press = media(CC_MUTE);
  p.longPress = menu();
  p.keys[8] = slot("Perfil", "next-profile", nextProfile());
  return p;
}

}  // namespace

// Índice de tecla = fila * 3 + columna; fila 0 = la de atrás (junto a la pantalla).
DeckConfig defaultConfig() {
  // Los perfiles se arman directo en el vector: cada Profile ocupa ~1,7 KB y copiarlos
  // (p. ej. c.profiles = {g, m, l}) desbordaba la pila de 8 KB de loopTask en el ESP32.
  DeckConfig c;
  c.profiles.reserve(3);

  c.profiles.push_back(base("General"));
  {
    Profile& g = c.profiles.back();
    g.keys[0] = slot("Copiar", "copy", keys(MOD_LCTRL, 0x06));
    g.keys[1] = slot("Pegar", "paste", keys(MOD_LCTRL, 0x19));
    g.keys[2] = slot("Deshacer", "undo", keys(MOD_LCTRL, 0x1D));
    g.keys[3] = slot("Captura", "screenshot", keys(MOD_LGUI | MOD_LSHIFT, 0x16));
    g.keys[4] = slot("Escritorio", "desktop", keys(MOD_LGUI, 0x07));
    g.keys[5] = slot("Explorador", "folder", keys(MOD_LGUI, 0x08));
    g.keys[6] = slot("Tareas", "taskmgr", keys(MOD_LCTRL | MOD_LSHIFT, 0x29));
    g.keys[7] = slot("Bloquear", "lock", keys(MOD_LGUI, 0x0F));
  }

  c.profiles.push_back(base("Multimedia"));
  {
    Profile& m = c.profiles.back();
    m.keys[0] = slot("Anterior", "prev", media(CC_PREV));
    m.keys[1] = slot("Play", "play", media(CC_PLAY_PAUSE));
    m.keys[2] = slot("Siguiente", "next", media(CC_NEXT));
    m.keys[3] = slot("Stop", "stop", media(CC_STOP));
    m.keys[4] = slot("Mute", "mute", media(CC_MUTE));
    m.keys[5] = slot("Vol+", "vol-up", media(CC_VOL_UP));
    m.keys[6] = slot("Navegador", "browser", launch("msedge"));
  }

  c.profiles.push_back(base("Libre"));
  return c;
}
