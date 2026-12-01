#pragma once
#include <stdint.h>

#include "config.h"
#include "engine.h"
#include "metrics.h"

constexpr uint32_t kHighlightMs = 150;
constexpr uint32_t kOverlayMs = 1500;
constexpr uint32_t kFrameMinMs = 33;  // ~30 fps como máximo

void uiBegin(const ActionEngine* engine, const Metrics* metrics);
void uiSetConfig(const DeckConfig* cfg);  // también recarga iconos
void uiOnEvent(const UiEvent& e, uint32_t nowMs);
void uiTick(uint32_t nowMs);              // redibuja solo si algo cambió
void uiWake(uint32_t nowMs);              // cualquier entrada del usuario
bool uiAsleep();
