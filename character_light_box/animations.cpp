#include "animations.h"
#include "config.h"
#include "matrix.h"
#include "anim_control.h"

// ---------- Animations ----------
// Each function runs one cycle (or one frame) and returns.
// It is called over and over until another animation is selected.

// ----- XY Matrix (ported from FastLED Example - XYMatrix.ino ) -----
void DrawOneFrame(uint8_t startHue8, int8_t yHueDelta8, int8_t xHueDelta8) {
  uint8_t lineStartHue = startHue8;
  for (uint8_t y = 0; y < kMatrixHeight; y++) {
    lineStartHue += yHueDelta8;
    uint8_t pixelHue = lineStartHue;
    for (uint8_t x = 0; x < kMatrixWidth; x++) {
      pixelHue += xHueDelta8;
      strip.setPixelColor(XY(x, y), rainbowColor(pixelHue));
    }
  }
}

void animXYMatrix() {
  uint32_t ms = millis();
  int32_t yHueDelta32 = ((int32_t)cos16(ms * (27 / 1)) * (350 / kMatrixWidth));
  int32_t xHueDelta32 = ((int32_t)cos16(ms * (39 / 1)) * (310 / kMatrixHeight));
  DrawOneFrame(ms / 65536, yHueDelta32 / 32768, xHueDelta32 / 32768);
  strip.show();
  wait(10);
}

// ----- RGBW Strand Test (Modified Adafruit NeoPixel Example - RGBWstrandtest.ino) -----
// Fill strip pixels one after another with a color.
void colorWipe(uint32_t color, int interval) {
  for (int i = 0; i < strip.numPixels() && !shouldStop(); i++) {
    strip.setPixelColor(i, color);
    strip.show();
    wait(interval);
  }
}

void whiteOverRainbow(int whiteSpeed, int whiteLength) {
  if (whiteLength >= strip.numPixels()) whiteLength = strip.numPixels() - 1;

  int      head          = whiteLength - 1;
  int      tail          = 0;
  int      loops         = 3;
  int      loopNum       = 0;
  uint32_t lastTime      = millis();
  uint32_t firstPixelHue = 0;

  for (;;) {
    if (shouldStop()) return;

    for (int i = 0; i < strip.numPixels(); i++) {
      if (((i >= tail) && (i <= head)) ||
          ((tail > head) && ((i >= tail) || (i <= head)))) {
        strip.setPixelColor(i, strip.Color(0, 0, 0, 255));   // white channel
      } else {
        int pixelHue = firstPixelHue + (i * 65536L / strip.numPixels());
        strip.setPixelColor(i, strip.gamma32(strip.ColorHSV(pixelHue)));
      }
    }

    strip.show();
    vTaskDelay(1);   // yield briefly so the web server and watchdog stay happy

    firstPixelHue += 40;

    if ((millis() - lastTime) > (uint32_t)whiteSpeed) {
      if (++head >= strip.numPixels()) {
        head = 0;
        if (++loopNum >= loops) return;
      }
      if (++tail >= strip.numPixels()) {
        tail = 0;
      }
      lastTime = millis();
    }
  }
}

void animRGBWStrandTest() {
  colorWipe(strip.Color(255,   0,   0),      50);  // Red
  colorWipe(strip.Color(  0, 255,   0),      50);  // Green
  colorWipe(strip.Color(  0,   0, 255),      50);  // Blue
  colorWipe(strip.Color(  0,   0,   0, 255), 50);  // True white (RGBW pixels only)
  whiteOverRainbow(75, 5);
}

// ----- Simple extras -----
void animRainbow() {
  for (int j = 0; j < 256 && !shouldStop(); j += 4) {
    for (int i = 0; i < NUM_LEDS; i++) {
      strip.setPixelColor(i, strip.gamma32(strip.ColorHSV((i * 65536L / NUM_LEDS) + j * 256)));
    }
    strip.show();
    wait(20);
  }
}

void animChase() {
  for (int i = 0; i < NUM_LEDS && !shouldStop(); i++) {
    strip.clear();
    strip.setPixelColor(i, strip.Color(solidR, solidG, solidB));
    strip.show();
    wait(60);
  }
}

void animPulse() {
  for (int b = 0; b < 255 && !shouldStop(); b += 5) {
    strip.fill(scaleColor(strip.Color(solidR, solidG, solidB), b));
    strip.show();
    wait(10);
  }
  for (int b = 255; b > 0 && !shouldStop(); b -= 5) {
    strip.fill(scaleColor(strip.Color(solidR, solidG, solidB), b));
    strip.show();
    wait(10);
  }
}

// ----- Solid colour (picked on the web page) -----
void animSolid() {
  strip.fill(strip.Color(solidR, solidG, solidB, solidW));
  strip.show();
  wait(50);
}

// ----- Fire -----
void animFire() {
  static uint8_t heat[kMatrixWidth][kMatrixHeight];   // [x][b], b = 0 is the bottom row
  for (int x = 0; x < kMatrixWidth; x++) {
    for (int b = 0; b < kMatrixHeight; b++) {                 // cool down
      int h = heat[x][b] - random(0, 60);
      heat[x][b] = h < 0 ? 0 : h;
    }
    for (int b = kMatrixHeight - 1; b >= 2; b--) {            // heat drifts upward
      heat[x][b] = (heat[x][b - 1] + heat[x][b - 2] + heat[x][b - 2]) / 3;
    }
    if (random(255) < 170) {                                  // new sparks near the bottom
      int sb = random(0, 2);
      int h = heat[x][sb] + random(160, 255);
      heat[x][sb] = h > 255 ? 255 : h;
    }
    for (int b = 0; b < kMatrixHeight; b++) {
      strip.setPixelColor(XY(x, b), heatColor(heat[x][b]));
    }
  }
  strip.show();
  wait(70);
}

// ----- Candle: warm flicker -----
void animCandle() {
  static uint8_t lvl[NUM_LEDS];
  for (int i = 0; i < NUM_LEDS; i++) {
    lvl[i] = (lvl[i] * 3 + random(70, 256)) / 4;
    strip.setPixelColor(i, strip.Color(lvl[i], scale8u(lvl[i], 85), scale8u(lvl[i], 6)));
  }
  strip.show();
  wait(70);
}

// ----- Twinkle: random coloured sparkles that fade out -----
void animTwinkle() {
  static uint8_t level[NUM_LEDS], hue[NUM_LEDS];
  if (random(100) < 35) {
    int i = random(NUM_LEDS);
    if (level[i] == 0) { level[i] = 255; hue[i] = random(256); }
  }
  for (int i = 0; i < NUM_LEDS; i++) {
    if (level[i] > 0) {
      level[i] = scale8u(level[i], 220);
      if (level[i] < 8) level[i] = 0;
    }
    strip.setPixelColor(i, scaleColor(rainbowColor(hue[i]), level[i]));
  }
  strip.show();
  wait(40);
}

// ----- Scanner: coloured bar sweeping left and right with a fading trail -----
void animScanner() {
  static int pos = 0, dir = 1;
  fbFade(150);
  for (int y = 0; y < kMatrixHeight; y++) fb[XY(pos, y)] = {solidR, solidG, solidB};
  fbShow();
  pos += dir;
  if (pos <= 0 || pos >= kMatrixWidth - 1) dir = -dir;
  wait(110);
}

// ----- Plasma: smooth, flowing colour blobs -----
void animPlasma() {
  float t = millis() / 1000.0f;
  for (int y = 0; y < kMatrixHeight; y++) {
    for (int x = 0; x < kMatrixWidth; x++) {
      float v = sinf(x * 1.6f + t) + sinf(y * 1.8f + t * 1.4f) + sinf((x + y) * 1.1f + t * 0.7f);
      int hue = (int)((v + 3.0f) * 42.5f) + (int)(t * 20.0f);
      strip.setPixelColor(XY(x, y), rainbowColor(hue & 255));
    }
  }
  strip.show();
  wait(20);
}

// ----- Matrix rain: green drops falling down the columns -----
// (y = 0 is the BOTTOM row on this matrix; drops start at y = kMatrixHeight - 1)
void animMatrixRain() {
  static int8_t head[kMatrixWidth];
  static bool ready = false;
  if (!ready) {
    for (int x = 0; x < kMatrixWidth; x++) head[x] = -1;
    ready = true;
  }
  fbFade(150);
  for (int x = 0; x < kMatrixWidth; x++) {
    if (head[x] < 0 && random(100) < 25) head[x] = 0;
    if (head[x] >= 0) {
      if (head[x] > 0) fb[XY(x, kMatrixHeight - 1 - (head[x] - 1))] = {0, 200, 0};
      fb[XY(x, kMatrixHeight - 1 - head[x])] = {150, 255, 150};
      if (++head[x] >= kMatrixHeight) head[x] = -1;
    }
  }
  fbShow();
  wait(130);
}

// ----- Breathing: whole matrix fades in and out, changing colour each breath -----
void animBreathe() {
  static uint8_t hue = 0;
  for (int step = 0; step < 256 && !shouldStop(); step += 2) {
    float b = (sinf(step * 2.0f * PI / 256.0f - PI / 2.0f) + 1.0f) / 2.0f;   // 0..1
    strip.fill(scaleColor(rainbowColor(hue), 15 + (int)(b * 240)));
    strip.show();
    wait(15);
  }
  hue += 32;
}

// ----- Colour fade: whole matrix slowly fades from one solid colour to the next -----
void animColourFade() {
  static const uint8_t pal[][3] = {
    {0, 0, 255},     // blue
    {0, 255, 0},     // green
    {255, 0, 0},     // red
    {160, 0, 255},   // purple
    {0, 255, 255},   // cyan
    {255, 120, 0},   // orange
    {255, 0, 120},   // pink
  };
  static int idx = 0;
  const int count = sizeof(pal) / sizeof(pal[0]);
  int next = (idx + 1) % count;

  for (int step = 0; step <= 100 && !shouldStop(); step++) {
    uint8_t r = pal[idx][0] + (pal[next][0] - pal[idx][0]) * step / 100;
    uint8_t g = pal[idx][1] + (pal[next][1] - pal[idx][1]) * step / 100;
    uint8_t b = pal[idx][2] + (pal[next][2] - pal[idx][2]) * step / 100;
    strip.fill(strip.Color(r, g, b));
    strip.show();
    uint32_t stepMs = fadeMs / 100;   // 100 steps per fade
    if (stepMs < 1) stepMs = 1;
    wait(stepMs);
  }
  idx = next;
}

// ----- Police lights: red and blue halves flashing alternately -----
void animPolice() {
  for (int side = 0; side < 2 && !shouldStop(); side++) {
    for (int f = 0; f < 3 && !shouldStop(); f++) {
      strip.clear();
      for (int y = 0; y < kMatrixHeight; y++) {
        for (int x = 0; x < kMatrixWidth; x++) {
          bool leftHalf = x < kMatrixWidth / 2;
          if (leftHalf == (side == 0)) {
            strip.setPixelColor(XY(x, y), side == 0 ? strip.Color(255, 0, 0) : strip.Color(0, 0, 255));
          }
        }
      }
      strip.show();
      wait(60);
      strip.clear();
      strip.show();
      wait(60);
    }
  }
}

// ----- Shown while the Wi-Fi setup network is open (not in the list of buttons) -----
void animSetupIndicator() {
  float b = (sinf(millis() / 1000.0f * PI) + 1.0f) / 2.0f;      // one pulse every 2 seconds
  strip.fill(strip.Color(0, 0, 30 + (int)(b * 200)));
  strip.show();
  vTaskDelay(pdMS_TO_TICKS(30));
}

// Register animations here: { "Name shown on button", functionName, colour picker enabled }
Animation animations[] = {
  { "XY Matrix",        animXYMatrix,       false },
  { "RGBW Strand Test", animRGBWStrandTest, false },
  { "Rainbow",          animRainbow,        false },
  { "Plasma",           animPlasma,         false },
  { "Fire",             animFire,           false },
  { "Candle",           animCandle,         false },
  { "Twinkle",          animTwinkle,        false },
  { "Scanner",          animScanner,        true  },
  { "Matrix Rain",      animMatrixRain,     false },
  { "Breathing",        animBreathe,        false },
  { "Colour Fade",      animColourFade,     false },
  { "Police",           animPolice,         false },
  { "Chase",            animChase,          true  },
  { "Pulse",            animPulse,          true  },
  { "Solid Colour",     animSolid,          true  },
};
const int NUM_ANIMS = sizeof(animations) / sizeof(animations[0]);
