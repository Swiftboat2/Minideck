#include "layout.h"

namespace {

constexpr uint8_t S = MOD_LSHIFT;
constexpr uint8_t G = MOD_RALT;  // AltGr

constexpr uint8_t K_ENTER = 0x28, K_TAB = 0x2B, K_SPACE = 0x2C;

size_t one(Stroke out[2], uint8_t mods, uint8_t code) {
  out[0] = {mods, code};
  return 1;
}
size_t deadThen(Stroke out[2], uint8_t mods, uint8_t code, uint8_t mods2, uint8_t code2) {
  out[0] = {mods, code};
  out[1] = {mods2, code2};
  return 2;
}

// Letras, dígitos y control: iguales en los tres layouts.
size_t common(char32_t c, Stroke out[2]) {
  if (c >= U'a' && c <= U'z') return one(out, 0, uint8_t(0x04 + (c - U'a')));
  if (c >= U'A' && c <= U'Z') return one(out, S, uint8_t(0x04 + (c - U'A')));
  if (c >= U'1' && c <= U'9') return one(out, 0, uint8_t(0x1E + (c - U'1')));
  if (c == U'0') return one(out, 0, 0x27);
  if (c == U'\n') return one(out, 0, K_ENTER);
  if (c == U'\t') return one(out, 0, K_TAB);
  if (c == U' ') return one(out, 0, K_SPACE);
  return 0;
}

size_t us(char32_t c, Stroke out[2], bool intl) {
  if (intl) {
    // teclas muertas en US-Internacional: carácter + espacio
    switch (c) {
      case U'\'': return deadThen(out, 0, 0x34, 0, K_SPACE);
      case U'"': return deadThen(out, S, 0x34, 0, K_SPACE);
      case U'`': return deadThen(out, 0, 0x35, 0, K_SPACE);
      case U'~': return deadThen(out, S, 0x35, 0, K_SPACE);
      case U'^': return deadThen(out, S, 0x23, 0, K_SPACE);
      default: break;
    }
  }
  switch (c) {
    case U'!': return one(out, S, 0x1E);
    case U'@': return one(out, S, 0x1F);
    case U'#': return one(out, S, 0x20);
    case U'$': return one(out, S, 0x21);
    case U'%': return one(out, S, 0x22);
    case U'^': return one(out, S, 0x23);
    case U'&': return one(out, S, 0x24);
    case U'*': return one(out, S, 0x25);
    case U'(': return one(out, S, 0x26);
    case U')': return one(out, S, 0x27);
    case U'-': return one(out, 0, 0x2D);
    case U'_': return one(out, S, 0x2D);
    case U'=': return one(out, 0, 0x2E);
    case U'+': return one(out, S, 0x2E);
    case U'[': return one(out, 0, 0x2F);
    case U'{': return one(out, S, 0x2F);
    case U']': return one(out, 0, 0x30);
    case U'}': return one(out, S, 0x30);
    case U'\\': return one(out, 0, 0x31);
    case U'|': return one(out, S, 0x31);
    case U';': return one(out, 0, 0x33);
    case U':': return one(out, S, 0x33);
    case U'\'': return one(out, 0, 0x34);
    case U'"': return one(out, S, 0x34);
    case U'`': return one(out, 0, 0x35);
    case U'~': return one(out, S, 0x35);
    case U',': return one(out, 0, 0x36);
    case U'<': return one(out, S, 0x36);
    case U'.': return one(out, 0, 0x37);
    case U'>': return one(out, S, 0x37);
    case U'/': return one(out, 0, 0x38);
    case U'?': return one(out, S, 0x38);
    default: return 0;
  }
}

// Español Latinoamérica (Windows). Posiciones según los códigos HID de un teclado US/ISO.
size_t esla(char32_t c, Stroke out[2]) {
  constexpr uint8_t K_ACUTE = 0x2F;  // tecla muerta ´ (Shift: ¨)
  switch (c) {
    case U'|': return one(out, 0, 0x35);
    case U'°': return one(out, S, 0x35);
    case U'¬': return one(out, G, 0x35);
    case U'!': return one(out, S, 0x1E);
    case U'"': return one(out, S, 0x1F);
    case U'#': return one(out, S, 0x20);
    case U'$': return one(out, S, 0x21);
    case U'%': return one(out, S, 0x22);
    case U'&': return one(out, S, 0x23);
    case U'/': return one(out, S, 0x24);
    case U'(': return one(out, S, 0x25);
    case U')': return one(out, S, 0x26);
    case U'=': return one(out, S, 0x27);
    case U'\'': return one(out, 0, 0x2D);
    case U'?': return one(out, S, 0x2D);
    case U'\\': return one(out, G, 0x2D);
    case U'¿': return one(out, 0, 0x2E);
    case U'¡': return one(out, S, 0x2E);
    case U'@': return one(out, G, 0x14);
    case U'+': return one(out, 0, 0x30);
    case U'*': return one(out, S, 0x30);
    case U'~': return one(out, G, 0x30);
    case U'ñ': return one(out, 0, 0x33);
    case U'Ñ': return one(out, S, 0x33);
    case U'{': return one(out, 0, 0x34);
    case U'[': return one(out, S, 0x34);
    case U'^': return deadThen(out, G, 0x34, 0, K_SPACE);
    case U'}': return one(out, 0, 0x31);
    case U']': return one(out, S, 0x31);
    case U'`': return deadThen(out, G, 0x31, 0, K_SPACE);
    case U'<': return one(out, 0, 0x64);
    case U'>': return one(out, S, 0x64);
    case U',': return one(out, 0, 0x36);
    case U';': return one(out, S, 0x36);
    case U'.': return one(out, 0, 0x37);
    case U':': return one(out, S, 0x37);
    case U'-': return one(out, 0, 0x38);
    case U'_': return one(out, S, 0x38);
    // vocales acentuadas: tecla muerta + vocal
    case U'á': return deadThen(out, 0, K_ACUTE, 0, 0x04);
    case U'é': return deadThen(out, 0, K_ACUTE, 0, 0x08);
    case U'í': return deadThen(out, 0, K_ACUTE, 0, 0x0C);
    case U'ó': return deadThen(out, 0, K_ACUTE, 0, 0x12);
    case U'ú': return deadThen(out, 0, K_ACUTE, 0, 0x18);
    case U'Á': return deadThen(out, 0, K_ACUTE, S, 0x04);
    case U'É': return deadThen(out, 0, K_ACUTE, S, 0x08);
    case U'Í': return deadThen(out, 0, K_ACUTE, S, 0x0C);
    case U'Ó': return deadThen(out, 0, K_ACUTE, S, 0x12);
    case U'Ú': return deadThen(out, 0, K_ACUTE, S, 0x18);
    case U'ü': return deadThen(out, S, K_ACUTE, 0, 0x18);
    case U'Ü': return deadThen(out, S, K_ACUTE, S, 0x18);
    default: return 0;
  }
}

}  // namespace

size_t strokesFor(char32_t c, Layout l, Stroke out[2]) {
  if (size_t n = common(c, out)) return n;
  switch (l) {
    case Layout::EsLa: return esla(c, out);
    case Layout::Us: return us(c, out, false);
    case Layout::UsIntl: return us(c, out, true);
  }
  return 0;
}
