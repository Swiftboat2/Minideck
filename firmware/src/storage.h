#pragma once
#include <stddef.h>
#include <stdint.h>

#include <string>
#include <vector>

#include "config.h"

bool storageBegin();  // monta LittleFS (formatea si falla) y borra .tmp huérfanos
bool atomicWrite(const char* path, const uint8_t* data, size_t len);  // path.tmp + rename
bool readFile(const char* path, std::string& out);
DeckConfig loadConfigOrDefault();
bool saveConfigJson(const std::string& json);
uint8_t loadActiveProfile();
bool saveActiveProfile(uint8_t idx);

std::vector<std::string> listIconFiles();
bool writeIconFile(const std::string& name, const std::vector<uint8_t>& rgb565);
bool readIconFile(const std::string& name, uint8_t* out, size_t len);
bool deleteIconFile(const std::string& name);
// Medios de la pantalla (/media). readMediaFile reserva en PSRAM; liberar con heap_caps_free.
std::vector<std::string> listMediaFiles();
bool writeMediaFile(const std::string& name, const std::vector<uint8_t>& data);
bool readMediaFile(const std::string& name, uint8_t*& out, size_t& len);
bool deleteMediaFile(const std::string& name);
bool wipeUserData();
