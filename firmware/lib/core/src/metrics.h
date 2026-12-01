#pragma once
#include <stddef.h>
#include <stdint.h>

// Métricas que manda el agente de Windows por CDC, una línea JSON por segundo:
// {"cpu":23,"gpu":10,"gpu_t":48,"ram":61,"vol":40,"mute":false}   (cpu_t opcional, reservado)
struct Metrics {
  int8_t cpu = -1, cpuT = -1, gpu = -1, gpuT = -1, ram = -1, vol = -1, mute = -1;
  uint32_t receivedMs = 0;
};

constexpr uint32_t kMetricsStaleMs = 3000;

bool parseMetricsLine(const char* line, size_t len, Metrics& out, uint32_t nowMs);
bool metricsFresh(const Metrics& m, uint32_t nowMs);

// Saludo del agente: {"hello":"minideck-agent"}. El firmware responde kAgentHelloReply para que el
// agente distinga el puerto del Minideck de otros con el mismo VID/PID (p. ej. el bootloader).
bool isAgentHello(const char* line, size_t len);
constexpr const char* kAgentHelloReply = "{\"minideck\":\"0.1.0\"}";
