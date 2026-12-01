#include "storage.h"

#include <ArduinoJson.h>
#include <LittleFS.h>

#include "devlog.h"

static const char* kConfigPath = "/config.json";
static const char* kStatePath = "/state.json";
static const char* kIconDir = "/icons";

static void removeOrphanTmp(const char* dir) {
  File d = LittleFS.open(dir);
  if (!d || !d.isDirectory()) return;
  std::vector<std::string> victims;
  for (File f = d.openNextFile(); f; f = d.openNextFile()) {
    std::string n = f.path();
    if (n.size() > 4 && n.compare(n.size() - 4, 4, ".tmp") == 0) victims.push_back(n);
  }
  for (const auto& v : victims) {
    LittleFS.remove(v.c_str());
    logf("storage: borrado temporal huérfano %s", v.c_str());
  }
}

bool storageBegin() {
  if (!LittleFS.begin(true)) {
    logf("storage: no se pudo montar LittleFS");
    return false;
  }
  if (!LittleFS.exists(kIconDir)) LittleFS.mkdir(kIconDir);
  removeOrphanTmp("/");
  removeOrphanTmp(kIconDir);
  return true;
}

bool atomicWrite(const char* path, const uint8_t* data, size_t len) {
  std::string tmp = std::string(path) + ".tmp";
  File f = LittleFS.open(tmp.c_str(), "w");
  if (!f) return false;
  const size_t written = f.write(data, len);
  f.close();
  if (written != len) {
    LittleFS.remove(tmp.c_str());
    return false;
  }
  LittleFS.remove(path);
  return LittleFS.rename(tmp.c_str(), path);
}

bool readFile(const char* path, std::string& out) {
  File f = LittleFS.open(path, "r");
  if (!f) return false;
  out.resize(f.size());
  const size_t n = f.read(reinterpret_cast<uint8_t*>(&out[0]), out.size());
  f.close();
  return n == out.size();
}

DeckConfig loadConfigOrDefault() {
  std::string json, err;
  DeckConfig c;
  if (readFile(kConfigPath, json) && parseConfig(json.data(), json.size(), c, err)) return c;
  if (!json.empty()) logf("storage: config inválida (%s), uso la de fábrica", err.c_str());
  return defaultConfig();
}

bool saveConfigJson(const std::string& json) {
  return atomicWrite(kConfigPath, reinterpret_cast<const uint8_t*>(json.data()), json.size());
}

uint8_t loadActiveProfile() {
  std::string s;
  if (!readFile(kStatePath, s)) return 0;
  JsonDocument doc;
  if (deserializeJson(doc, s)) return 0;
  return doc["active"] | 0;
}

bool saveActiveProfile(uint8_t idx) {
  char buf[24];
  const int n = snprintf(buf, sizeof(buf), "{\"active\":%u}", unsigned(idx));
  return atomicWrite(kStatePath, reinterpret_cast<const uint8_t*>(buf), size_t(n));
}

static std::string iconPath(const std::string& name) { return std::string(kIconDir) + "/" + name + ".bin"; }

std::vector<std::string> listIconFiles() {
  std::vector<std::string> out;
  File d = LittleFS.open(kIconDir);
  if (!d || !d.isDirectory()) return out;
  for (File f = d.openNextFile(); f; f = d.openNextFile()) {
    std::string n = f.name();
    if (n.size() > 4 && n.compare(n.size() - 4, 4, ".bin") == 0) out.push_back(n.substr(0, n.size() - 4));
  }
  return out;
}

bool writeIconFile(const std::string& name, const std::vector<uint8_t>& rgb565) {
  return atomicWrite(iconPath(name).c_str(), rgb565.data(), rgb565.size());
}

bool readIconFile(const std::string& name, uint8_t* out, size_t len) {
  File f = LittleFS.open(iconPath(name).c_str(), "r");
  if (!f || f.size() != len) return false;
  const size_t n = f.read(out, len);
  f.close();
  return n == len;
}

bool deleteIconFile(const std::string& name) { return LittleFS.remove(iconPath(name).c_str()); }

bool wipeUserData() {
  for (const auto& n : listIconFiles()) deleteIconFile(n);
  LittleFS.remove(kConfigPath);
  LittleFS.remove(kStatePath);
  return true;
}
