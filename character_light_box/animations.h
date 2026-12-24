#pragma once
// The list of animations shown as buttons on the web page.
// To add one: write animXxx() in animations.cpp and add a line to the animations[] table at the bottom.
#include <Arduino.h>

struct Animation {
  const char* name;      // text on the web page button
  void (*fn)();          // called repeatedly while selected; should return after one frame or cycle
  bool colorSelectable;  // whether the web page exposes the colour picker for this animation
};

void animSetupIndicator();        // slow blue pulse shown while the Wi-Fi setup network is open

extern Animation animations[];
extern const int NUM_ANIMS;
