#include "config.h"

#include <ArduinoJson.h>
#include <stdio.h>
#include <string.h>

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

const char* const kTemplateNames[] = {"una", "mitades", "franja"};
const char* const kWidgetNames[] = {"image", "gif", "metrics", "keys"};
const char* const kMetricNames[] = {"cpu", "gpu", "ram", "vol"};
constexpr int kKeysMinHeight = 150;  // la grilla 3x3 necesita celdas de ~50 px

bool readColor(JsonVariantConst v, uint32_t def, uint32_t& out, std::string& err) {
  if (v.isNull()) { out = def; return true; }
  const char* s = v | (const char*)nullptr;
  if (!s || strlen(s) != 7 || s[0] != '#') { err = "color inválido (se espera #rrggbb)"; return false; }
  uint32_t c = 0;
  for (int i = 1; i < 7; ++i) {
    const char ch = s[i];
    int d = ch >= '0' && ch <= '9' ? ch - '0' : ch >= 'a' && ch <= 'f' ? ch - 'a' + 10 : ch >= 'A' && ch <= 'F' ? ch - 'A' + 10 : -1;
    if (d < 0) { err = "color inválido (se espera #rrggbb)"; return false; }
    c = c << 4 | uint32_t(d);
  }
  out = c;
  return true;
}

std::string colorString(uint32_t c) {
  char buf[8];
  snprintf(buf, sizeof(buf), "#%06x", unsigned(c & 0xFFFFFF));
  return buf;
}

bool hasExt(const std::string& n, const char* ext) {
  const size_t e = strlen(ext);
  return n.size() > e && n.compare(n.size() - e, e, ext) == 0;
}

bool readWidget(JsonVariantConst w, const Rect& r, Widget& out, std::string& err) {
  out = Widget{};
  const char* t = w["type"] | (const char*)nullptr;
  int type = -1;
  for (int i = 0; t && i < 4; ++i)
    if (strcmp(t, kWidgetNames[i]) == 0) type = i;
  if (type < 0) { err = std::string("widget desconocido: ") + (t ? t : "(sin type)"); return false; }
  out.type = WidgetType(type);
  switch (out.type) {
    case WidgetType::Image:
    case WidgetType::Gif: {
      out.name = w["name"] | "";
      const char* ext = out.type == WidgetType::Gif ? ".gif" : ".img";
      if (!validMediaName(out.name) || !hasExt(out.name, ext)) { err = "nombre de archivo inválido en la pantalla"; return false; }
      break;
    }
    case WidgetType::Metrics: {
      JsonArrayConst items = w["items"].as<JsonArrayConst>();
      for (JsonVariantConst it : items) {
        const char* n = it | (const char*)nullptr;
        int bit = -1;
        for (int i = 0; n && i < 4; ++i)
          if (strcmp(n, kMetricNames[i]) == 0) bit = i;
        if (bit < 0) { err = "métrica desconocida"; return false; }
        out.items |= uint8_t(1u << bit);
      }
      if (!out.items) { err = "el widget de métricas necesita al menos una"; return false; }
      break;
    }
    case WidgetType::Keys:
      if (r.h < kKeysMinHeight) { err = "las teclas no entran en ese hueco"; return false; }
      break;
    default:
      break;
  }
  return true;
}

bool readScreen(JsonVariantConst v, ScreenConfig& out, std::string& err) {
  ScreenConfig s;
  const char* t = v["template"] | (const char*)nullptr;
  int tmpl = -1;
  for (int i = 0; t && i < 3; ++i)
    if (strcmp(t, kTemplateNames[i]) == 0) tmpl = i;
  if (tmpl < 0) { err = "plantilla de pantalla desconocida"; return false; }
  s.tmpl = ScreenTemplate(tmpl);
  if (!readColor(v["bg"], 0x000000, s.bg, err) || !readColor(v["fg"], 0xFFFFFF, s.fg, err)) return false;
  const std::vector<Rect> rects = templateSlots(s.tmpl);
  JsonArrayConst slots = v["slots"].as<JsonArrayConst>();
  if (slots.isNull() || slots.size() != rects.size()) { err = "la cantidad de huecos no coincide con la plantilla"; return false; }
  size_t i = 0;
  for (JsonVariantConst w : slots) {
    Widget wd;
    if (!readWidget(w, rects[i++], wd, err)) return false;
    s.slots.push_back(std::move(wd));
  }
  out = std::move(s);
  return true;
}

void writeScreen(JsonObject o, const ScreenConfig& s) {
  o["template"] = kTemplateNames[int(s.tmpl)];
  o["bg"] = colorString(s.bg);
  o["fg"] = colorString(s.fg);
  JsonArray slots = o["slots"].to<JsonArray>();
  for (const auto& w : s.slots) {
    JsonObject wo = slots.add<JsonObject>();
    wo["type"] = kWidgetNames[int(w.type)];
    switch (w.type) {
      case WidgetType::Image:
      case WidgetType::Gif: wo["name"] = w.name; break;
      case WidgetType::Metrics: {
        JsonArray items = wo["items"].to<JsonArray>();
        for (int i = 0; i < 4; ++i)
          if (w.items & (1u << i)) items.add(kMetricNames[i]);
        break;
      }
      case WidgetType::Keys: break;
    }
  }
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
  if (!root["screen"].isNull() && !readScreen(root["screen"], c.screen, err)) return false;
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
  writeScreen(doc["screen"].to<JsonObject>(), cfg.screen);
  std::string out;
  serializeJson(doc, out);
  return out;
}

ScreenConfig defaultScreen() {
  ScreenConfig s;
  s.tmpl = ScreenTemplate::Mitades;
  Widget keys;
  keys.type = WidgetType::Keys;
  Widget metrics;
  metrics.type = WidgetType::Metrics;
  metrics.items = METRIC_CPU | METRIC_GPU | METRIC_RAM;
  s.slots = {keys, metrics};
  return s;
}

std::vector<Rect> templateSlots(ScreenTemplate t) {
  switch (t) {
    case ScreenTemplate::Una: return {{0, 0, 320, 172}};
    case ScreenTemplate::Mitades: return {{0, 0, 160, 172}, {160, 0, 160, 172}};
    case ScreenTemplate::Franja: return {{0, 0, 320, 128}, {0, 128, 320, 44}};
  }
  return {};
}

bool validMediaName(const std::string& n) {
  const size_t dot = n.size() >= 5 ? n.size() - 4 : 0;
  if (dot == 0 || dot > 32) return false;
  const std::string ext = n.substr(dot);
  if (ext != ".img" && ext != ".gif") return false;
  for (size_t i = 0; i < dot; ++i) {
    const char ch = n[i];
    if (!((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '_' || ch == '-')) return false;
  }
  return true;
}
