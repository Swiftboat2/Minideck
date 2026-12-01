#pragma once
#include <stddef.h>
#include <stdint.h>

#include "config.h"

struct Stroke {
  uint8_t mods;
  uint8_t code;
};

// Pulsaciones necesarias para escribir `c` con el layout del host. Devuelve 0 si no se puede.
size_t strokesFor(char32_t c, Layout l, Stroke out[2]);
