#include <Preferences.h>
#include "anim_control.h"
#include "matrix.h"
#include "animations.h"

// ---------- Animation control ----------
volatile int currentAnim = 0;   // requested by web UI (-1 = off)
volatile int runningAnim = 0;   // what the animation task is running
volatile bool setupMode = false;
volatile bool otaActive  = false;  // true while a firmware update is in progress

// Colour used by the "Solid Colour" mode (set from the web page)
volatile uint8_t solidR = 255, solidG = 120, solidB = 30, solidW = 0;

// Time for one Colour Fade transition, in milliseconds (set from the web page)
volatile uint16_t fadeMs = 2500;

// Call inside animations to bail out quickly when the user picks another one.
bool shouldStop() { return currentAnim != runningAnim; }

// Use instead of delay() in your animations so switching stays responsive.
void wait(uint32_t ms) {
  uint32_t start = millis();
  while (millis() - start < ms && !shouldStop()) vTaskDelay(pdMS_TO_TICKS(5));
}

// ---------- Animation task ----------
void animTask(void*) {
  for (;;) {
    if (otaActive) {               // firmware update running: leave the LEDs alone
      vTaskDelay(pdMS_TO_TICKS(50));
      continue;
    }
    if (setupMode) {                // Wi-Fi setup network open: show the blue pulse instead of any animation
      animSetupIndicator();
      continue;
    }
    int a = currentAnim;
    runningAnim = a;
    if (a < 0 || a >= NUM_ANIMS) {
      strip.clear();
      strip.show();
      vTaskDelay(pdMS_TO_TICKS(50));
    } else {
      animations[a].fn();
    }
    vTaskDelay(1);
  }
}

volatile int lastAnim = 0;

void selectAnimation(int n) {
  currentAnim = n;
  if (n >= 0 && n != lastAnim) {   // remember the last real selection, including across reboots
    lastAnim = n;
    Preferences p;
    p.begin("led", false);
    p.putInt("anim", n);
    p.end();
  }
}

void loadSavedSettings() {
  Preferences p;
  p.begin("led", false);
  lastAnim = p.getInt("anim", 0);
  uint8_t  bri  = p.getUChar("bri", START_BRIGHTNESS);
  solidR        = p.getUChar("sr", solidR);
  solidG        = p.getUChar("sg", solidG);
  solidB        = p.getUChar("sb", solidB);
  uint16_t fade = p.getUShort("fade", fadeMs);
  p.end();

  if (lastAnim < 0 || lastAnim >= NUM_ANIMS) lastAnim = 0;
  if (bri < 1) bri = 1;
  strip.setBrightness(bri);
  fadeMs = constrain(fade, 300, 15000);
}

// Sliders send many updates while being dragged, so wait until things settle
// for 2 seconds before writing to flash (keeps flash wear down).
static volatile bool     settingsDirty = false;
static volatile uint32_t settingsChangedMs = 0;
static volatile bool     settingsSavingEnabled = true;

void settingsChanged() {
  settingsChangedMs = millis();
  settingsDirty = true;
}

void setSettingsSavingEnabled(bool enabled) {
  settingsSavingEnabled = enabled;
}

void settingsLoop() {
  if (!settingsSavingEnabled || !settingsDirty || millis() - settingsChangedMs < 2000) return;
  settingsDirty = false;
  Preferences p;
  p.begin("led", false);
  p.putUChar("bri", strip.getBrightness());
  p.putUChar("sr", solidR);
  p.putUChar("sg", solidG);
  p.putUChar("sb", solidB);
  p.putUShort("fade", fadeMs);
  p.end();
}

void startAnimationTask() {
  xTaskCreate(animTask, "anim", 4096, NULL, 1, NULL);
}
