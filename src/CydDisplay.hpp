// ESP32-2432S028R (CYD) の液晶・タッチ・バックライト定義。
//
// データシートに GPIO 番号の記載がないため、ピン番号・タッチ補正値・回転補正は
// LovyanGFX の Sunton_ESP32_2432S028 定義に合わせている。
// ILI9341 の初期化コマンド列は LovyanGFX (FreeBSD License, (c) lovyan03) 由来。
#pragma once
#include <M5GFX.h>
#include <lgfx/v1/panel/Panel_LCD.hpp>
#include <lgfx/v1/panel/Panel_ST7789.hpp>
#include "TouchFilter.hpp"

namespace cyd {

constexpr int PIN_LCD_SCLK = 14, PIN_LCD_MOSI = 13, PIN_LCD_MISO = 12;
constexpr int PIN_LCD_CS = 15, PIN_LCD_DC = 2, PIN_LCD_BL = 21;
constexpr int PIN_TP_SCLK = 25, PIN_TP_MOSI = 32, PIN_TP_MISO = 39, PIN_TP_CS = 33;
constexpr int PIN_BOOT = 0;
constexpr int PIN_LED_R = 4, PIN_LED_G = 16, PIN_LED_B = 17;  // LOWで点灯

// M5GFX には ILI9341 (240x320) のパネルクラスが無いので用意する
struct PanelILI9341 : public lgfx::Panel_LCD {
  PanelILI9341() {
    _cfg.memory_width = _cfg.panel_width = 240;
    _cfg.memory_height = _cfg.panel_height = 320;
  }

 protected:
  const uint8_t* getInitCommands(uint8_t listno) const override {
    static constexpr uint8_t list0[] = {
        0xEF, 3, 0x03, 0x80, 0x02,
        0xCF, 3, 0x00, 0xC1, 0x30,
        0xED, 4, 0x64, 0x03, 0x12, 0x81,
        0xE8, 3, 0x85, 0x00, 0x78,
        0xCB, 5, 0x39, 0x2C, 0x00, 0x34, 0x02,
        0xF7, 1, 0x20,
        0xEA, 2, 0x00, 0x00,
        0xC0, 1, 0x23,        // Power control 1
        0xC1, 1, 0x10,        // Power control 2
        0xC5, 2, 0x3E, 0x28,  // VCOM control 1
        0xC7, 1, 0x86,        // VCOM control 2
        0xB1, 2, 0x00, 0x13,  // Frame rate
        0xF2, 1, 0x00,
        0x26, 1, 0x01,        // Gamma curve
        0xE0, 15, 0x0F, 0x31, 0x2B, 0x0C, 0x0E, 0x08, 0x4E, 0xF1, 0x37, 0x07,
        0x10, 0x03, 0x0E, 0x09, 0x00,
        0xE1, 15, 0x00, 0x0E, 0x14, 0x03, 0x11, 0x07, 0x31, 0xC1, 0x48, 0x08,
        0x0F, 0x0C, 0x31, 0x36, 0x0F,
        0xB6, 3, 0x08, 0xC2, 0x27,  // Display function control
        CMD_SLPOUT, 0 + CMD_INIT_DELAY, 120,
        CMD_IDMOFF, 0,
        CMD_DISPON, 0 + CMD_INIT_DELAY, 100,
        0xFF, 0xFF,
    };
    return listno == 0 ? list0 : nullptr;
  }
};

// XPT2046 抵抗膜タッチ。液晶とは別ピンなのでソフトウェアSPIで読む
struct TouchXPT2046 : public lgfx::ITouch {
  bool init() override {
    pinMode(_cfg.pin_cs, OUTPUT);
    digitalWrite(_cfg.pin_cs, HIGH);
    pinMode(_cfg.pin_sclk, OUTPUT);
    digitalWrite(_cfg.pin_sclk, LOW);
    pinMode(_cfg.pin_mosi, OUTPUT);
    pinMode(_cfg.pin_miso, INPUT);
    _inited = true;
    return true;
  }
  void wakeup() override {}
  void sleep() override {}

  uint_fast8_t getTouchRaw(lgfx::touch_point_t* tp, uint_fast8_t count) override {
    if (!_inited || count == 0) return 0;
    tp->size = 0;
    TouchSample s[TouchFilter::kSamples];
    digitalWrite(_cfg.pin_cs, LOW);
    for (TouchSample& v : s) v = xptRead(*this);
    xptMeasure(*this, 0x80);  // 省電力状態へ戻す
    digitalWrite(_cfg.pin_cs, HIGH);
    const TouchSample& m = s[TouchFilter::kSamples / 2];
    if (!hasPeak_ || m.z1 - m.z2 > peak_.z1 - peak_.z2) peak_ = m;
    hasPeak_ = true;

    int x, y;
    if (!TouchFilter::decide(s, x, y)) return 0;
    tp->x = x;
    tp->y = y;
    tp->size = 1;
    return 1;
  }
  // 診断用: 前回呼んでから最も強く押された時の生値
  TouchSample takePeak() {
    hasPeak_ = false;
    return peak_;
  }

  // xptMeasure() から使うピン操作
  void mosi(bool v) { digitalWrite(_cfg.pin_mosi, v); }
  bool miso() { return digitalRead(_cfg.pin_miso); }
  void clock() {
    digitalWrite(_cfg.pin_sclk, HIGH);
    delayMicroseconds(1);
    digitalWrite(_cfg.pin_sclk, LOW);
    delayMicroseconds(1);
  }

 private:
  TouchSample peak_ = {};
  bool hasPeak_ = false;
};

class Display : public lgfx::LGFX_Device {
#ifdef CYD_PANEL_ST7789
  lgfx::Panel_ST7789 panel_;
#else
  PanelILI9341 panel_;
#endif
  lgfx::Bus_SPI bus_;
  lgfx::Light_PWM light_;
  TouchXPT2046 touch_;

 public:
  TouchSample takeTouchPeak() { return touch_.takePeak(); }

  Display() {
    {
      auto c = bus_.config();
      c.spi_host = HSPI_HOST;
      c.spi_mode = 0;
      c.freq_write = 40000000;
      c.freq_read = 16000000;
      c.spi_3wire = false;
      c.dma_channel = SPI_DMA_CH_AUTO;
      c.pin_sclk = PIN_LCD_SCLK;
      c.pin_mosi = PIN_LCD_MOSI;
      c.pin_miso = PIN_LCD_MISO;
      c.pin_dc = PIN_LCD_DC;
      bus_.config(c);
      panel_.setBus(&bus_);
    }
    {
      auto c = panel_.config();
      c.pin_cs = PIN_LCD_CS;
      c.pin_rst = -1;
      c.bus_shared = false;
#ifndef CYD_PANEL_ST7789
      c.offset_rotation = 2;
#endif
      panel_.config(c);
    }
    {
      auto c = light_.config();
      c.pin_bl = PIN_LCD_BL;
      c.freq = 12000;
      c.pwm_channel = 7;
      c.invert = false;
      light_.config(c);
      panel_.setLight(&light_);
    }
    {
      auto c = touch_.config();
      c.x_min = 300;
      c.x_max = 3900;
      c.y_min = 3700;
      c.y_max = 200;
      c.bus_shared = false;
      c.spi_host = -1;
      c.pin_sclk = PIN_TP_SCLK;
      c.pin_mosi = PIN_TP_MOSI;
      c.pin_miso = PIN_TP_MISO;
      c.pin_cs = PIN_TP_CS;
#ifdef CYD_PANEL_ST7789
      c.offset_rotation = 2;
#endif
      touch_.config(c);
      panel_.setTouch(&touch_);
    }
    setPanel(&panel_);
  }
};

}  // namespace cyd
