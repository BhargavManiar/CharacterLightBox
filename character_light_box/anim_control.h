#pragma once
// Shared animation state, plus the task that runs the selected animation.
#include <Arduino.h>

extern volatile int  currentAnim;   // requested by the web UI (-1 = off)
extern volatile int  runningAnim;   // what the animation task is running
extern volatile bool otaActive;     // true while a firmware update is in progress

// Settings changed from the web page
extern volatile uint8_t  solidR, solidG, solidB, solidW;   // "Solid Colour" mode
extern volatile uint16_t fadeMs;                           // "Colour Fade" transition time

bool shouldStop();                  // true when the user has picked another animation
void wait(uint32_t ms);             // delay() replacement that returns early on shouldStop()
void startAnimationTask();
