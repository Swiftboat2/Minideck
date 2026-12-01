#include "config.h"

#include <ArduinoJson.h>

namespace {

const char* layoutName(Layout l) {
  switch (l) {
    case Layout::Us: return "us";
    case Layout::UsIntl: return "us-intl";
    default: return "es-la";
  }
}

bool layoutFrom(const char* s, Layout& out) {
  if (!s) return false;
  std::string v(s);
  if (v == "es-la") out = Layout::EsLa;
  else if (v == "us") out = Layout::Us;
  else if (v == "us-intl") out = Layout::UsIntl;
  else return false;
  return true;
}

bool readCodes(JsonVariantConst obj, uint8_t& mods, uint8_t codes[6], uint8_t& n, std::string& err) {
  JsonVariantConst m = obj["mods"];
  if (!m.isNull() && !(m.is<int>() && m.as<int>() >= 0 && m.as<int>() <= 255)) { err = "mods inválido"; return false; }
  mods = m.isNull() ? 0 : uint8_t(m.as<int>());
  JsonArrayConst arr = obj["codes"].as<JsonArrayConst>();
  if (arr.isNull()) { err = "faltan codes"; return false; }
  if (arr.size() > 6) { err = "más de 6 codes"; return false; }
  n = 0;
  for (JsonVariantConst c : arr) {
    if (!c.is<int>() || c.as<int>() < 0 || c.as<int>() > 255) { err = "code inválido"; return false; }
    codes[n++] = uint8_t(c.as<int>());
  }
  return true;
}

bool readString(JsonVariantConst v, std::string& out, size_t maxLen, const char* what, std::string& err) {
  if (!v.is<const char*>()) { err = std::string("falta ") + what; return false; }
  out = v.as<const char*>();
  if (out.size() > maxLen) { err = std::string(what) + " demasiado largo"; return false; }
  return true;
}

bool readAction(JsonVariantConst a, Action& out, std::string& err) {
  out = Action{};
  const char* t = a["type"] | (const char*)nullptr;
  if (!t) { err = "acción sin type"; return false; }
  std::string type(t);
  if (type == "none") { out.type = ActionType::None; return true; }
  if (type == "profile_menu") { out.type = ActionType::ProfileMenu; return true; }
  if (type == "keys") { out.type = ActionType::Keys; return readCodes(a, out.mods, out.codes, out.ncodes, err); }
  if (type == "text") { out.type = ActionType::Text; return readString(a["text"], out.text, 256, "text", err); }
  if (type == "launch") { out.type = ActionType::Launch; return readString(a["path"], out.text, 200, "path", err); }
  if (type == "media") {
    out.type = ActionType::Media;
    JsonVariantConst u = a["usage"];
    if (!u.is<int>() || u.as<int>() <= 0 || u.as<int>() > 0xFFFF) { err = "usage inválido"; return false; }
    out.usage = uint16_t(u.as<int>());
    return true;
  }
  if (type == "scroll") {
    out.type = ActionType::Scroll;
    int v = a["v"] | 0, h = a["h"] | 0;
    if (v < -127 || v > 127 || h < -127 || h > 127) { err = "scroll fuera de rango"; return false; }
    out.v = int8_t(v);
    out.h = int8_t(h);
    return true;
  }
  if (type == "profile") {
    out.type = ActionType::Profile;
    std::string op = a["op"] | "";
    if (op == "next") out.op = ProfileOp::Next;
    else if (op == "prev") out.op = ProfileOp::Prev;
    else if (op == "goto") out.op = ProfileOp::Goto;
    else { err = "op de perfil inválida"; return false; }
    int idx = a["index"] | 0;
    if (idx < 0 || idx >= int(kMaxProfiles)) { err = "index fuera de rango"; return false; }
    out.index = uint8_t(idx);
    return true;
  }
  if (type == "sequence") {
    out.type = ActionType::Sequence;
    JsonArrayConst steps = a["steps"].as<JsonArrayConst>();
    if (steps.isNull() || steps.size() == 0 || steps.size() > 32) { err = "steps inválidos"; return false; }
    for (JsonVariantConst s : steps) {
      SeqStep st;
      if (!s["keys"].isNull()) {
        st.kind = SeqStep::Keys;
        if (!readCodes(s["keys"], st.mods, st.codes, st.ncodes, err)) return false;
      } else if (!s["text"].isNull()) {
        st.kind = SeqStep::Text;
        if (!readString(s["text"], st.text, 256, "text", err)) return false;
      } else if (s["delay"].is<int>()) {
        int d = s["delay"].as<int>();
        if (d < 0 || d > 10000) { err = "delay fuera de rango"; return false; }
        st.kind = SeqStep::Delay;
        st.delayMs = uint16_t(d);
      } else {
        err = "paso de secuencia inválido";
        return false;
      }
      out.steps.push_back(st);
    }
    return true;
  }
  err = "tipo de acción desconocido: " + type;
  return false;
}

void writeCodes(JsonObject o, uint8_t mods, const uint8_t codes[6], uint8_t n) {
  o["mods"] = mods;
  JsonArray arr = o["codes"].to<JsonArray>();
  for (uint8_t i = 0; i < n; ++i) arr.add(codes[i]);
}

void writeAction(JsonObject o, const Action& a) {
  switch (a.type) {
    case ActionType::None: o["type"] = "none"; break;
    case ActionType::ProfileMenu: o["type"] = "profile_menu"; break;
    case ActionType::Keys: o["type"] = "keys"; writeCodes(o, a.mods, a.codes, a.ncodes); break;
    case ActionType::Text: o["type"] = "text"; o["text"] = a.text; break;
    case ActionType::Launch: o["type"] = "launch"; o["path"] = a.text; break;
    case ActionType::Media: o["type"] = "media"; o["usage"] = a.usage; break;
    case ActionType::Scroll: o["type"] = "scroll"; o["v"] = a.v; o["h"] = a.h; break;
    case ActionType::Profile:
      o["type"] = "profile";
      o["op"] = a.op == ProfileOp::Next ? "next" : a.op == ProfileOp::Prev ? "prev" : "goto";
      o["index"] = a.index;
      break;
    case ActionType::Sequence: {
      o["type"] = "sequence";
      JsonArray steps = o["steps"].to<JsonArray>();
      for (const auto& s : a.steps) {
        JsonObject so = steps.add<JsonObject>();
        if (s.kind == SeqStep::Keys) writeCodes(so["keys"].to<JsonObject>(), s.mods, s.codes, s.ncodes);
        else if (s.kind == SeqStep::Text) so["text"] = s.text;
        else so["delay"] = s.delayMs;
      }
      break;
    }
  }
}

bool readRange(JsonVariantConst v, int lo, int hi, int& out, const char* what, std::string& err) {
  if (!v.is<int>() || v.as<int>() < lo || v.as<int>() > hi) { err = std::string(what) + " fuera de rango"; return false; }
  out = v.as<int>();
  return true;
}

bool badGoto(const Action& a, size_t nProfiles) {
  return a.type == ActionType::Profile && a.op == ProfileOp::Goto && a.index >= nProfiles;
}

}  // namespace

bool parseConfig(const char* json, size_t len, DeckConfig& out, std::string& err) {
  JsonDocument doc;
  DeserializationError de = deserializeJson(doc, json, len);
  if (de) { err = std::string("JSON inválido: ") + de.c_str(); return false; }
  JsonVariantConst root = doc.as<JsonVariantConst>();

  DeckConfig c;
  int v;
  if (!readRange(root["version"], 1, 1, v, "version", err)) return false;
  c.version = uint8_t(v);
  if (!layoutFrom(root["layout"] | (const char*)nullptr, c.layout)) { err = "layout inválido"; return false; }
  if (!readRange(root["brightness"], 0, 100, v, "brightness", err)) return false;
  c.brightness = uint8_t(v);
  if (!readRange(root["sleep_min"], 0, 240, v, "sleep_min", err)) return false;
  c.sleepMin = uint16_t(v);
  if (!readRange(root["steps_per_detent"], 1, 8, v, "steps_per_detent", err)) return false;
  c.stepsPerDetent = uint8_t(v);

  JsonArrayConst profiles = root["profiles"].as<JsonArrayConst>();
  if (profiles.isNull() || profiles.size() == 0 || profiles.size() > kMaxProfiles) {
    err = "se esperan 1 a 8 perfiles";
    return false;
  }
  for (JsonVariantConst p : profiles) {
    Profile pr;
    if (!readString(p["name"], pr.name, 24, "name", err)) return false;
    JsonArrayConst ks = p["keys"].as<JsonArrayConst>();
    if (ks.isNull() || ks.size() != 9) { err = "cada perfil necesita 9 teclas"; return false; }
    size_t i = 0;
    for (JsonVariantConst k : ks) {
      KeySlot& slot = pr.keys[i++];
      slot.label = k["label"] | "";
      slot.icon = k["icon"] | "";
      if (slot.label.size() > 16 || slot.icon.size() > 32) { err = "label/icon demasiado largo"; return false; }
      if (!readAction(k["action"], slot.action, err)) return false;
    }
    JsonVariantConst enc = p["encoder"];
    if (!readAction(enc["cw"], pr.cw, err) || !readAction(enc["ccw"], pr.ccw, err) ||
        !readAction(enc["press"], pr.press, err) || !readAction(enc["long_press"], pr.longPress, err))
      return false;
    c.profiles.push_back(std::move(pr));
  }
  const size_t n = c.profiles.size();
  for (const auto& p : c.profiles) {
    for (const auto& k : p.keys)
      if (badGoto(k.action, n)) { err = "goto a un perfil inexistente"; return false; }
    if (badGoto(p.cw, n) || badGoto(p.ccw, n) || badGoto(p.press, n) || badGoto(p.longPress, n)) {
      err = "goto a un perfil inexistente";
      return false;
    }
  }
  out = std::move(c);
  return true;
}

std::string serializeConfig(const DeckConfig& cfg) {
  JsonDocument doc;
  doc["version"] = cfg.version;
  doc["layout"] = layoutName(cfg.layout);
  doc["brightness"] = cfg.brightness;
  doc["sleep_min"] = cfg.sleepMin;
  doc["steps_per_detent"] = cfg.stepsPerDetent;
  JsonArray profiles = doc["profiles"].to<JsonArray>();
  for (const auto& p : cfg.profiles) {
    JsonObject po = profiles.add<JsonObject>();
    po["name"] = p.name;
    JsonArray ks = po["keys"].to<JsonArray>();
    for (const auto& k : p.keys) {
      JsonObject ko = ks.add<JsonObject>();
      ko["label"] = k.label;
      ko["icon"] = k.icon;
      writeAction(ko["action"].to<JsonObject>(), k.action);
    }
    JsonObject enc = po["encoder"].to<JsonObject>();
    writeAction(enc["cw"].to<JsonObject>(), p.cw);
    writeAction(enc["ccw"].to<JsonObject>(), p.ccw);
    writeAction(enc["press"].to<JsonObject>(), p.press);
    writeAction(enc["long_press"].to<JsonObject>(), p.longPress);
  }
  std::string out;
  serializeJson(doc, out);
  return out;
}
