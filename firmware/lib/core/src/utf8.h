#pragma once

// Decodifica el siguiente código UTF-8 en [p, end). Avanza p. Devuelve false al final.
// Secuencias inválidas se saltean byte a byte y devuelven U+FFFD.
inline bool utf8Next(const char*& p, const char* end, char32_t& out) {
  if (p >= end) return false;
  const unsigned char c = static_cast<unsigned char>(*p);
  int len = c < 0x80 ? 1 : (c >> 5) == 0x6 ? 2 : (c >> 4) == 0xE ? 3 : (c >> 3) == 0x1E ? 4 : 0;
  if (len == 0 || p + len > end) { ++p; out = 0xFFFD; return true; }
  char32_t v = len == 1 ? c : len == 2 ? (c & 0x1F) : len == 3 ? (c & 0x0F) : (c & 0x07);
  for (int i = 1; i < len; ++i) {
    const unsigned char cc = static_cast<unsigned char>(p[i]);
    if ((cc & 0xC0) != 0x80) { ++p; out = 0xFFFD; return true; }
    v = (v << 6) | (cc & 0x3F);
  }
  p += len;
  out = v;
  return true;
}
