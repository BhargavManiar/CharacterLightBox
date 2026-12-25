#pragma once
// Shared animation state, plus the task that runs the selected animation.
#include <Arduino.h>

extern volatile int  currentAnim;   // requested by the web UI (-1 = off)
extern volatile int  runningAnim;   // what the animation task is running
extern volatile bool otaActive;     // true while a firmware update is in progress
extern volatile bool setupMode;     // true while the Wi-Fi setup network is open (matrix shows a blue pulse)

// Settings changed from the web page
extern volatile uint8_t  solidR, solidG, solidB, solidW;   // "Solid Colour" mode
extern volatile uint16_t fadeMs;                           // "Colour Fade" transition time

extern volatile int  lastAnim;      // last animation the user picked (remembered across reboots)
void selectAnimation(int n);        // use this (not currentAnim = n) when the USER picks something
void loadSavedSettings();           // at boot: restore last animation, brightness, solid colour, fade time
void settingsChanged();             // call after changing brightness/colour/fade; saved shortly after
void settingsLoop();                // call from loop(): writes pending changes to flash
void setSettingsSavingEnabled(bool enabled);

bool shouldStop();                  // true when the user has picked another animation
void wait(uint32_t ms);             // delay() replacement that returns early on shouldStop()
void startAnimationTask();
