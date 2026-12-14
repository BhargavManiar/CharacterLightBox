#pragma once
// The LED strip object plus drawing helpers shared by all animations.
#include <Arduino.h>
#include <Adafruit_NeoPixel.h>
#include "config.h"

extern Adafruit_NeoPixel strip;

void matrixBegin();                       // start the strip at START_BRIGHTNESS

uint16_t XY(uint8_t x, uint8_t y);        // x,y -> LED index (y = 0 is the bottom row)
int16_t  cos16(uint16_t angle);           // stand-in for FastLED's cos16()

static inline uint8_t scale8u(uint8_t i, uint8_t scale) {
  return ((uint16_t)i * (1 + (uint16_t)scale)) >> 8;
}

uint32_t rainbowColor(uint8_t hue);       // FastLED-style rainbow hue (0-255) -> packed colour
uint32_t scaleColor(uint32_t c, uint8_t s);
uint32_t heatColor(uint8_t temp);         // black -> red -> orange -> yellow -> white

// Small frame buffer so animations can fade trails smoothly
struct RGB8 { uint8_t r, g, b; };
extern RGB8 fb[NUM_LEDS];
void fbFade(uint8_t keep);                // keep: 255 = no fade, lower = faster fade
void fbShow();                            // copy the frame buffer to the strip and show it
