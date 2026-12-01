#include "metrics.h"

#include <ArduinoJson.h>
#include <string.h>

// Campo ausente o negativo -> -1 (desconocido); se recorta a [0, maxVal].
static int8_t field(JsonVariantConst v, int maxVal) {
  if (!v.is<int>() && !v.is<float>()) return -1;
  const int x = int(v.as<float>() + 0.5f);
  if (x < 0) return -1;
  return int8_t(x > maxVal ? maxVal : x);
}

bool parseMetricsLine(const char* line, size_t len, Metrics& out, uint32_t nowMs) {
  JsonDocument doc;
  if (deserializeJson(doc, line, len) || !doc.is<JsonObject>()) return false;
  Metrics m;
  m.cpu = field(doc["cpu"], 100);
  m.cpuT = field(doc["cpu_t"], 127);
  m.gpu = field(doc["gpu"], 100);
  m.gpuT = field(doc["gpu_t"], 127);
  m.ram = field(doc["ram"], 100);
  m.vol = field(doc["vol"], 100);
  m.mute = doc["mute"].is<bool>() ? int8_t(doc["mute"].as<bool>() ? 1 : 0) : int8_t(-1);
  m.receivedMs = nowMs ? nowMs : 1;  // 0 significa "nunca recibido"
  out = m;
  return true;
}

bool metricsFresh(const Metrics& m, uint32_t nowMs) {
  return m.receivedMs != 0 && nowMs - m.receivedMs < kMetricsStaleMs;
}

bool isAgentHello(const char* line, size_t len) {
  JsonDocument doc;
  if (deserializeJson(doc, line, len) || !doc.is<JsonObject>()) return false;
  const char* h = doc["hello"] | (const char*)nullptr;
  return h && strcmp(h, "minideck-agent") == 0;
}
