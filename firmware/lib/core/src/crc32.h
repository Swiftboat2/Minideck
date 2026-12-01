#pragma once
#include <stddef.h>
#include <stdint.h>

// CRC-32 (IEEE 802.3, polinomio reflejado 0xEDB88320). seed = CRC previo para cálculo incremental.
uint32_t crc32(const uint8_t* d, size_t n, uint32_t seed = 0);
