#include "anim_control.h"
#include "matrix.h"
#include "animations.h"

// ---------- Animation control ----------
volatile int currentAnim = 0;   // requested by web UI (-1 = off)
volatile int runningAnim = 0;   // what the animation task is running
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

void startAnimationTask() {
  xTaskCreate(animTask, "anim", 4096, NULL, 1, NULL);
}
