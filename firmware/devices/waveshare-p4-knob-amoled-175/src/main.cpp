// agents deck on the Waveshare ESP32-P4-Knob-Touch-AMOLED-1.75: the spring
// carousel on the round 466 x 466 AMOLED.
//
// This file is what is particular to the board (p4_knob.h: the display, touch, knob and haptic tick).
// Everything else (Deck Link, the fleet, the layout, the touch UI) is
// panel-core's round_app.h with layout_spring.h.
#include <Arduino.h>

#include "esp_log.h"
#include "layout_spring.h"
#include "p4_knob.h"
#include "round_app.h"

#define FW_VERSION "0.1.0"

static bool boardBegin() {
#ifndef PANEL_DEBUG
  esp_log_level_set("*", ESP_LOG_NONE);   // the serial port is Deck Link's
#endif
  const bool ok = p4knob::displayBegin();
  p4knob::touchBegin();
  p4knob::knobBegin();
  return ok;
}

void setup() {
  RoundBoard b{};
  b.type = "waveshare-p4-knob-amoled-175";
  b.layout = new SpringPanel(layoutSpringKnob175());
  b.begin = boardBegin;
  b.push = p4knob::push;
  b.touch = p4knob::touch;
  b.knobSteps = p4knob::knobSteps;
  b.brightness = p4knob::brightness;
  b.bootPin = p4knob::PIN_BOOT;
  b.brightActive = 255;
  b.brightIdle = 50;
  roundAppSetup(b, FW_VERSION);
}

void loop() { roundAppLoop(); }
