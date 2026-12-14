#pragma once
#include <Arduino.h>

// ---------- Hardware ----------
#define LED_PIN           0
#define START_BRIGHTNESS  50    // 0-255

// Pixel type: NEO_GRB for plain RGB pixels (WS2812/WS2811).
// If your matrix is RGBW (SK6812 RGBW etc.), change to NEO_GRBW.
#define PIXEL_TYPE (NEO_GRB + NEO_KHZ800)

// ---------- Matrix layout ----------
const uint8_t kMatrixWidth  = 4;
const uint8_t kMatrixHeight = 4;
const bool    kMatrixSerpentineLayout = true;
const bool    kMatrixVertical = false;

#define NUM_LEDS (kMatrixWidth * kMatrixHeight)
