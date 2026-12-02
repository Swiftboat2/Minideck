#pragma once
#include <stdint.h>

// Waveshare ESP32-S3-LCD-1.47B. Único lugar donde se definen pines.
// Header expuesto: GPIO 1..11. Si un pin no responde, cambiarlo por 11 (evitar 3: es de arranque)
// y anotarlo en el spec (3.3).
namespace pins {
// Fila 0 = fila de atrás (junto a la pantalla). Índice de tecla = fila * 3 + columna.
// Fila 0 en GPIO 11 (no 1): así quedó soldado el prototipo.
constexpr uint8_t ROWS[3] = {11, 2, 4};
constexpr uint8_t COLS[3] = {5, 6, 7};
// Sentido de los diodos. En el prototipo quedaron con la banda hacia las columnas (medido: las 9 teclas
// solo responden con la corriente de fila a columna), así que se manejan las columnas y se leen las filas.
// Si se arma otro con la banda hacia las filas, poner false.
constexpr bool DIODES_TO_COLS = true;
// Si el encoder cuenta al revés, intercambiar ENC_A y ENC_B.
constexpr uint8_t ENC_A = 8;
constexpr uint8_t ENC_B = 9;
constexpr uint8_t ENC_SW = 10;

// LCD ST7789 (placa)
constexpr int8_t LCD_MOSI = 45, LCD_SCLK = 40, LCD_CS = 42, LCD_DC = 41, LCD_RST = 39, LCD_BL = 46;
}  // namespace pins

constexpr uint8_t kEncSwBit = 9;  // el botón del encoder usa el bit 9 del antirrebote
