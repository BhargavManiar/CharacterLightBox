#pragma once
// Daily on/off schedule. Each entry is a time of day plus "turn on" or "turn off".
// At that time the lights switch (on = resume the last animation, off = dark).
// Time comes from the internet (NTP), so Wi-Fi must be connected.
#include <Arduino.h>

struct ScheduleEvent {
  uint16_t minute;   // minutes since midnight, local time (0-1439)
  bool     on;       // true = turn on, false = turn off
};
const int SCHEDULE_MAX_EVENTS = 16;

void scheduleBegin();                                      // load saved schedule and start NTP (call once Wi-Fi is up)
void scheduleLoop();                                       // call from loop()

bool scheduleTimeSynced();                                 // has the clock been set from the internet yet?
bool scheduleNowMinute(int& minute);                       // current local time as minutes since midnight
bool scheduleEnabled();
void scheduleSetEnabled(bool on);
int  scheduleGetEvents(ScheduleEvent* out);                // returns how many events there are
void scheduleSetEvents(const ScheduleEvent* events, int n);  // sorts, saves and applies
int  scheduleDesiredState();                               // what the schedule says right now: 1 on, 0 off, -1 no events
