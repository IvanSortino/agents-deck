// The Waveshare ESP32-P4-Knob-Touch-AMOLED-1.75's own parts: the CO5300
// AMOLED on MIPI-DSI (466 x 466, round). Pins and the panel's setup are
// from Waveshare's Arduino library for this board (board_display, pin_config.h).
//
// panel-core draws a 480 x 480 frame; the panel shows its middle 466 x 466
// (7 px off each side), and the glass only r <= 233 of that.
#pragma once
#include <Arduino.h>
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

}  // namespace p4knob
