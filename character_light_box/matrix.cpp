#include "matrix.h"

Adafruit_NeoPixel strip(NUM_LEDS, LED_PIN, PIXEL_TYPE);

void matrixBegin() {
  strip.begin();
  strip.setBrightness(START_BRIGHTNESS);
  strip.show();
}

// Converts x,y coordinates to an LED index (no bounds checking).
uint16_t XY(uint8_t x, uint8_t y) {
  uint16_t i;
  if (kMatrixSerpentineLayout == false) {
    if (kMatrixVertical == false) {
      i = (y * kMatrixWidth) + x;
    } else {
      i = kMatrixHeight * (kMatrixWidth - (x + 1)) + y;
    }
  } else {
    if (kMatrixVertical == false) {
      if (y & 0x01) {
        uint8_t reverseX = (kMatrixWidth - 1) - x;   // odd rows run backwards
        i = (y * kMatrixWidth) + reverseX;
      } else {
        i = (y * kMatrixWidth) + x;                  // even rows run forwards
      }
    } else {
      if (x & 0x01) {
        i = kMatrixHeight * (kMatrixWidth - (x + 1)) + y;
      } else {
        i = kMatrixHeight * (kMatrixWidth - x) - (y + 1);
      }
    }
  }
  return i;
}

// Stand-in for FastLED's cos16(): angle 0..65535 -> -32767..32767
int16_t cos16(uint16_t angle) {
  return (int16_t)(32767.0f * cosf(angle * (2.0f * PI / 65536.0f)));
}

// Port of FastLED's hsv2rgb_rainbow() (full saturation/value) plus the
// TypicalSMD5050 colour correction your original sketch used.
uint32_t rainbowColor(uint8_t hue) {
  const uint8_t K255 = 255, K171 = 171, K170 = 170, K85 = 85;
  uint8_t offset8   = (hue & 0x1F) << 3;
  uint8_t third     = scale8u(offset8, 256 / 3);
  uint8_t twothirds = scale8u(offset8, (256 * 2) / 3);
  uint8_t r, g, b;
  switch (hue >> 5) {
    case 0:  r = K255 - third;      g = third;            b = 0;                break;
    case 1:  r = K171;              g = K85 + third;      b = 0;                break;
    case 2:  r = K171 - twothirds;  g = K170 + third;     b = 0;                break;
    case 3:  r = 0;                 g = K255 - third;     b = third;            break;
    case 4:  r = 0;                 g = K171 - twothirds; b = K85 + twothirds;  break;
    case 5:  r = third;             g = 0;                b = K255 - third;     break;
    case 6:  r = K85 + third;       g = 0;                b = K171 - third;     break;
    default: r = K170 + third;      g = 0;                b = K85 - third;      break;
  }
  r = scale8u(r, 255);   // TypicalSMD5050 correction = (255, 176, 240)
  g = scale8u(g, 176);
  b = scale8u(b, 240);
  return strip.Color(r, g, b);
}

RGB8 fb[NUM_LEDS];   // small frame buffer so trails can fade smoothly

uint32_t scaleColor(uint32_t c, uint8_t s) {
  return strip.Color(scale8u((c >> 16) & 255, s), scale8u((c >> 8) & 255, s), scale8u(c & 255, s));
}

void fbFade(uint8_t keep) {   // keep: 255 = no fade, lower = faster fade
  for (int i = 0; i < NUM_LEDS; i++) {
    fb[i].r = scale8u(fb[i].r, keep);
    fb[i].g = scale8u(fb[i].g, keep);
    fb[i].b = scale8u(fb[i].b, keep);
  }
}

void fbShow() {
  for (int i = 0; i < NUM_LEDS; i++) strip.setPixelColor(i, fb[i].r, fb[i].g, fb[i].b);
  strip.show();
}

// Black -> red -> orange -> yellow -> white
uint32_t heatColor(uint8_t temp) {
  uint8_t t192 = scale8u(temp, 191);
  uint8_t ramp = (t192 & 0x3F) << 2;
  if (t192 & 0x80) return strip.Color(255, 255, ramp);
  if (t192 & 0x40) return strip.Color(255, ramp, 0);
  return strip.Color(ramp, 0, 0);
}

