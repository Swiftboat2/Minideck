#pragma once
#define LGFX_USE_V1
#include <LovyanGFX.hpp>

#include "pins.h"

// ST7789 172x320 de la Waveshare ESP32-S3-LCD-1.47B, usado en horizontal (320x172).
class LGFX : public lgfx::LGFX_Device {
 public:
  LGFX() {
    {
      auto cfg = bus_.config();
      cfg.spi_host = SPI2_HOST;
      cfg.spi_mode = 0;
      cfg.freq_write = 40000000;
      cfg.freq_read = 16000000;
      cfg.pin_sclk = pins::LCD_SCLK;
      cfg.pin_mosi = pins::LCD_MOSI;
      cfg.pin_miso = -1;
      cfg.pin_dc = pins::LCD_DC;
      cfg.dma_channel = SPI_DMA_CH_AUTO;
      bus_.config(cfg);
      panel_.setBus(&bus_);
    }
    {
      auto cfg = panel_.config();
      cfg.pin_cs = pins::LCD_CS;
      cfg.pin_rst = pins::LCD_RST;
      cfg.pin_busy = -1;
      cfg.panel_width = 172;
      cfg.panel_height = 320;
      cfg.offset_x = 34;
      cfg.offset_y = 0;
      cfg.invert = true;
      cfg.rgb_order = false;
      cfg.readable = false;
      cfg.bus_shared = false;
      panel_.config(cfg);
    }
    {
      auto cfg = light_.config();
      cfg.pin_bl = pins::LCD_BL;
      cfg.invert = false;
      cfg.freq = 12000;
      cfg.pwm_channel = 7;
      light_.config(cfg);
      panel_.setLight(&light_);
    }
    setPanel(&panel_);
  }

 private:
  lgfx::Bus_SPI bus_;
  lgfx::Panel_ST7789 panel_;
  lgfx::Light_PWM light_;
};

// Rotación para que la pantalla quede derecha con el USB-C a la izquierda. Si se ve al revés, usar 3.
constexpr uint8_t kDisplayRotation = 3;  // probado en el prototipo: con 1 quedaba al revés
