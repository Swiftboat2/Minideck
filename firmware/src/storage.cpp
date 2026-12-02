#include "storage.h"

#include <ArduinoJson.h>
#include <LittleFS.h>
#include <esp_heap_caps.h>
#include <esp_task_wdt.h>

#include "devlog.h"

static const char* kConfigPath = "/config.json";
static const char* kStatePath = "/state.json";
static const char* kIconDir = "/icons";
static const char* kMediaDir = "/media";

// Un .tmp huérfano quedó de un corte de energía. Si el archivo final no existe, el .tmp es la última
// versión completa (el rename no llegó a correr): se promueve. Si existe, el .tmp se descarta.
static void recoverTmp(const char* dir) {
  File d = LittleFS.open(dir);
  if (!d || !d.isDirectory()) return;
  std::vector<std::string> tmps;
  for (File f = d.openNextFile(); f; f = d.openNextFile()) {
    std::string n = f.path();
    if (n.size() > 4 && n.compare(n.size() - 4, 4, ".tmp") == 0) tmps.push_back(n);
  }
  for (const auto& t : tmps) {
    const std::string final = t.substr(0, t.size() - 4);
    if (LittleFS.exists(final.c_str())) {
      LittleFS.remove(t.c_str());
    } else {
      LittleFS.rename(t.c_str(), final.c_str());
      logf("storage: recuperado %s", final.c_str());
    }
  }
}

bool storageBegin() {
  if (!LittleFS.begin(true)) {
    logf("storage: no se pudo montar LittleFS");
    return false;
  }
  if (!LittleFS.exists(kIconDir)) LittleFS.mkdir(kIconDir);
  if (!LittleFS.exists(kMediaDir)) LittleFS.mkdir(kMediaDir);
  recoverTmp("/");
  recoverTmp(kIconDir);
  recoverTmp(kMediaDir);
  return true;
}

bool atomicWrite(const char* path, const uint8_t* data, size_t len) {
  std::string tmp = std::string(path) + ".tmp";
  File f = LittleFS.open(tmp.c_str(), "w");
  if (!f) return false;
  // En tramos de 32 KB alimentando el watchdog: un GIF de 1 MB tarda varios segundos en grabarse.
  size_t written = 0;
  while (written < len) {
    const size_t chunk = len - written < 32768 ? len - written : 32768;
    const size_t n = f.write(data + written, chunk);
    written += n;
    esp_task_wdt_reset();
    if (n != chunk) break;
  }
  f.close();
  if (written != len) {
    LittleFS.remove(tmp.c_str());
    return false;
  }
  // LittleFS reemplaza el destino de forma atómica: nunca hay un instante sin archivo válido.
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

static std::string mediaPath(const std::string& name) { return std::string(kMediaDir) + "/" + name; }

std::vector<std::string> listMediaFiles() {
  std::vector<std::string> out;
  File d = LittleFS.open(kMediaDir);
  if (!d || !d.isDirectory()) return out;
  for (File f = d.openNextFile(); f; f = d.openNextFile()) {
    std::string n = f.name();
    if (validMediaName(n)) out.push_back(n);  // descarta .tmp
  }
  return out;
}

bool writeMediaFile(const std::string& name, const std::vector<uint8_t>& data) {
  return atomicWrite(mediaPath(name).c_str(), data.data(), data.size());
}

bool readMediaFile(const std::string& name, uint8_t*& out, size_t& len) {
  out = nullptr;
  len = 0;
  File f = LittleFS.open(mediaPath(name).c_str(), "r");
  if (!f) return false;
  len = f.size();
  out = static_cast<uint8_t*>(heap_caps_malloc(len ? len : 1, MALLOC_CAP_SPIRAM));
  if (!out) { f.close(); return false; }
  const size_t n = f.read(out, len);
  f.close();
  if (n != len) { heap_caps_free(out); out = nullptr; return false; }
  return true;
}

bool deleteMediaFile(const std::string& name) { return LittleFS.remove(mediaPath(name).c_str()); }

bool wipeUserData() {
  for (const auto& n : listIconFiles()) deleteIconFile(n);
  for (const auto& n : listMediaFiles()) deleteMediaFile(n);
  LittleFS.remove(kConfigPath);
  LittleFS.remove(kStatePath);
  return true;
}
