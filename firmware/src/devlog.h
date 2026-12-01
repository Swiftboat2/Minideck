#pragma once
#include <string>

// Log de depuración: va por Serial (CDC) y a un buffer circular de 2 KB legible con GET_LOG.
void logf(const char* fmt, ...) __attribute__((format(printf, 1, 2)));
std::string logDump();  // motivo del último reinicio + contenido del buffer
