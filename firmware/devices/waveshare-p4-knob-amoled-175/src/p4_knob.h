// The Waveshare ESP32-P4-Knob-Touch-AMOLED-1.75's own parts: the CO5300
// AMOLED on MIPI-DSI (466 x 466, round), the CST9217 touch, the knob and its haptic motor. Pins and the panel's setup are
// from Waveshare's Arduino library for this board (board_display, pin_config.h).
//
// panel-core draws a 480 x 480 frame; the panel shows its middle 466 x 466
// (7 px off each side), and the glass only r <= 233 of that.
#pragma once
#include <Arduino.h>
#include <Wire.h>
#include <string.h>

#include "co5300/esp_lcd_co5300.h"
#include "co5300/esp_lcd_co5300_interface.h"
#include "esp32-hal-ldo.h"
#include "esp_heap_caps.h"
#include "esp_lcd_mipi_dsi.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"

namespace p4knob {

constexpr int kPanel = 466;
constexpr int kCrop = (480 - kPanel) / 2;   // 7
constexpr int PIN_LCD_RST = 29;
constexpr int PIN_BOOT = 35;                // low = pressed

static esp_lcd_panel_io_handle_t io = nullptr;
static esp_lcd_panel_handle_t panel = nullptr;
static uint16_t* buf = nullptr;              // the 466 x 466 crop, in PSRAM

static bool displayBegin() {
  ldo_regulator_channel_t* ldo = nullptr;   // the DSI PHY's supply, kept on
  if (ldoAcquireChannel(3, 2500, false, &ldo) != ESP_OK) return false;
  esp_lcd_dsi_bus_handle_t bus = nullptr;
  const esp_lcd_dsi_bus_config_t busConfig = {
      .bus_id = 0,
      .num_data_lanes = 1,
      .phy_clk_src = static_cast<mipi_dsi_phy_pllref_clock_source_t>(0),
      .lane_bit_rate_mbps = 480,
      .flags = {},
  };
  if (esp_lcd_new_dsi_bus(&busConfig, &bus) != ESP_OK) return false;
  const esp_lcd_dbi_io_config_t dbiConfig = {.virtual_channel = 0, .lcd_cmd_bits = 8, .lcd_param_bits = 8};
  if (esp_lcd_new_panel_io_dbi(bus, &dbiConfig, &io) != ESP_OK) return false;
  esp_lcd_dpi_panel_config_t dpi = {};
  dpi.virtual_channel = 0;
  dpi.dpi_clk_src = MIPI_DSI_DPI_CLK_SRC_DEFAULT;
  dpi.dpi_clock_freq_mhz = 16;
  dpi.pixel_format = LCD_COLOR_PIXEL_FORMAT_RGB565;
  dpi.in_color_format = LCD_COLOR_FMT_RGB565;
  dpi.out_color_format = LCD_COLOR_FMT_RGB565;
  dpi.num_fbs = 1;
  dpi.video_timing.h_size = kPanel;
  dpi.video_timing.v_size = kPanel;
  dpi.video_timing.hsync_pulse_width = 4;
  dpi.video_timing.hsync_back_porch = 32;
  dpi.video_timing.hsync_front_porch = 32;
  dpi.video_timing.vsync_pulse_width = 4;
  dpi.video_timing.vsync_back_porch = 12;
  dpi.video_timing.vsync_front_porch = 18;
  co5300_vendor_config_t vendor = {};
  vendor.mipi_config.dsi_bus = bus;
  vendor.mipi_config.dpi_config = &dpi;
  vendor.flags.use_mipi_interface = 1;
  esp_lcd_panel_dev_config_t dev = {};
  dev.reset_gpio_num = PIN_LCD_RST;
  dev.rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB;
  dev.bits_per_pixel = 16;
  dev.vendor_config = &vendor;
  if (esp_lcd_new_panel_co5300_mipi(io, &dev, &panel) != ESP_OK || esp_lcd_panel_reset(panel) != ESP_OK ||
      esp_lcd_panel_init(panel) != ESP_OK)
    return false;
  buf = (uint16_t*)heap_caps_calloc((size_t)kPanel * kPanel, 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_DMA);
  return buf != nullptr;
}

// A whole 480 x 480 frame: its middle 466 x 466 to the panel.
static void push(const uint16_t* frame) {
  if (!buf) return;
  for (int y = 0; y < kPanel; y++) memcpy(buf + y * kPanel, frame + (y + kCrop) * 480 + kCrop, kPanel * 2);
  esp_lcd_panel_draw_bitmap(panel, 0, 0, kPanel, kPanel, buf);
}

// The AMOLED's own brightness (DCS 0x51), 0..255.
static void brightness(uint8_t level) {
  if (io) esp_lcd_panel_io_tx_param(io, 0x51, &level, 1);
}

// ---------------------------------------------------------------- touch (CST9217)
constexpr int PIN_TP_SDA = 7, PIN_TP_SCL = 8, PIN_TP_INT = 26, PIN_TP_RST = 27;
constexpr uint8_t ADDR_CST9217 = 0x5A;
static bool haveTouch = false;

static bool tpWrite(const uint8_t* d, size_t n) {
  Wire.beginTransmission(ADDR_CST9217);
  Wire.write(d, n);
  return Wire.endTransmission() == 0;
}

static bool touchBegin() {
  Wire.begin(PIN_TP_SDA, PIN_TP_SCL, 400000);
  pinMode(PIN_TP_INT, INPUT_PULLUP);
  pinMode(PIN_TP_RST, OUTPUT);
  digitalWrite(PIN_TP_RST, LOW);
  delay(10);
  digitalWrite(PIN_TP_RST, HIGH);
  delay(50);
  static const uint8_t kCommandMode[] = {0xD1, 0x01, 0xD1, 0x01};
  return haveTouch = tpWrite(kCommandMode, sizeof kCommandMode);
}

// One touch point, in frame pixels (the touch's axes run opposite the panel's).
static bool touch(int& x, int& y) {
  static bool lastDown = false;
  static int lastX = 0, lastY = 0;
  static uint32_t lastPoll = 0;
  if (!haveTouch) return false;
  if (millis() - lastPoll < 15) { x = lastX; y = lastY; return lastDown; }   // ~60 Hz is plenty
  lastPoll = millis();
  static const uint8_t kPoint[] = {0xD0, 0x00};
  uint8_t d[10];
  if (!tpWrite(kPoint, sizeof kPoint) || Wire.requestFrom(ADDR_CST9217, (uint8_t)sizeof d) != sizeof d) {
    while (Wire.available()) Wire.read();
    return lastDown = false;
  }
  for (uint8_t& v : d) v = Wire.read();
  lastDown = d[6] == 0xAB && (d[5] & 0x7F) != 0 && (d[0] & 0x0F) == 0x06;
  if (lastDown) {
    const int tx = d[1] << 4 | d[3] >> 4, ty = d[2] << 4 | (d[3] & 0x0F);
    lastX = kPanel - 1 - (tx < kPanel ? tx : kPanel - 1) + kCrop;
    lastY = kPanel - 1 - (ty < kPanel ? ty : kPanel - 1) + kCrop;
  }
  x = lastX;
  y = lastY;
  return lastDown;
}

// ---------------------------------------------------------------- knob and haptic tick
// The knob is two switches to ground, one pulse per detent: GPIO20 clockwise,
// GPIO21 anticlockwise. A 1 ms task reads them (a frame takes longer than a
// pulse may last), debounced 2 ms, and runs the motor (DRV8837) for a short tick.
constexpr int PIN_KNOB_CW = 20, PIN_KNOB_CCW = 21, PIN_MOTOR_IN1 = 22, PIN_MOTOR_IN2 = 23;
#ifndef KNOB_TICK_MS
#define KNOB_TICK_MS 15
#endif
#ifndef KNOB_TICK_GAP_MS   // a fast spin: at most one tick this often, so the motor rests
#define KNOB_TICK_GAP_MS 40
#endif
static volatile int32_t knobNet = 0;   // detents, clockwise positive; written by the task only

static void knobTask(void*) {
  const int pins[2] = {PIN_KNOB_CW, PIN_KNOB_CCW};
  int raw[2] = {HIGH, HIGH}, stable[2] = {HIGH, HIGH};
  uint32_t since[2] = {0, 0}, tickUntil = 0, tickAt = 0;
  for (;;) {
    const uint32_t now = millis();
    for (int i = 0; i < 2; i++) {
      const int v = digitalRead(pins[i]);
      if (v != raw[i]) { raw[i] = v; since[i] = now; }
      else if (v != stable[i] && now - since[i] >= 2) {
        stable[i] = v;
        if (v == LOW) {
          knobNet = knobNet + (i == 0 ? 1 : -1);
          if (!tickUntil && now - tickAt >= KNOB_TICK_GAP_MS) {
            digitalWrite(PIN_MOTOR_IN1, HIGH);
            tickAt = now;
            tickUntil = now + KNOB_TICK_MS;
          }
        }
      }
    }
    if (tickUntil && (int32_t)(now - tickUntil) >= 0) {
      digitalWrite(PIN_MOTOR_IN1, LOW);
      tickUntil = 0;
    }
    vTaskDelay(1);
  }
}

static void knobBegin() {
  pinMode(PIN_KNOB_CW, INPUT_PULLUP);
  pinMode(PIN_KNOB_CCW, INPUT_PULLUP);
  pinMode(PIN_MOTOR_IN1, OUTPUT);
  pinMode(PIN_MOTOR_IN2, OUTPUT);
  digitalWrite(PIN_MOTOR_IN1, LOW);
  digitalWrite(PIN_MOTOR_IN2, LOW);
  xTaskCreate(knobTask, "knob", 2048, nullptr, 2, nullptr);
}

// Detents since the last call, clockwise positive.
static int knobSteps() {
  static int32_t seen = 0;
  const int32_t now = knobNet;
  const int d = (int)(now - seen);
  seen = now;
  return d;
}

}  // namespace p4knob
