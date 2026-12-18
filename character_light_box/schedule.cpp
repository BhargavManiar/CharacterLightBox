#include <Preferences.h>
#include <time.h>
#include "schedule.h"
#include "config.h"
#include "anim_control.h"

static ScheduleEvent events[SCHEDULE_MAX_EVENTS];
static int           eventCount = 0;
static bool          enabled = false;
static int           lastMinute = -1;       // last minute we processed (-1 = needs a fresh sync with the schedule)

bool scheduleEnabled() { return enabled; }

bool scheduleNowMinute(int& minute) {
  time_t t = time(nullptr);
  if (t < 1700000000) return false;         // clock not set yet
  struct tm tmNow;
  localtime_r(&t, &tmNow);
  minute = tmNow.tm_hour * 60 + tmNow.tm_min;
  return true;
}

bool scheduleTimeSynced() { int m; return scheduleNowMinute(m); }

int scheduleGetEvents(ScheduleEvent* out) {
  for (int i = 0; i < eventCount; i++) out[i] = events[i];
  return eventCount;
}

// What the schedule says the state should be at minute 'now': the most recent event
// at or before that time, wrapping back to yesterday's last event if none yet today.
static int desiredAt(int now) {
  if (eventCount == 0) return -1;
  int state = events[eventCount - 1].on ? 1 : 0;        // yesterday's last event
  for (int i = 0; i < eventCount; i++) {
    if (events[i].minute <= now) state = events[i].on ? 1 : 0;
  }
  return state;
}

int scheduleDesiredState() {
  int now;
  if (!scheduleNowMinute(now)) return -1;
  return desiredAt(now);
}

// Action of the event scheduled at exactly this minute, or -1 if none (the last one wins).
static int eventAt(int minute) {
  int action = -1;
  for (int i = 0; i < eventCount; i++) {
    if (events[i].minute == minute) action = events[i].on ? 1 : 0;
  }
  return action;
}

static void applyState(int on) {
  if (on < 0 || otaActive) return;
  if (on) {
    if (currentAnim < 0) currentAnim = lastAnim;          // resume what was playing before
    Serial.println("Schedule: lights on");
  } else {
    currentAnim = -1;
    Serial.println("Schedule: lights off");
  }
}

static void save() {
  uint16_t mins[SCHEDULE_MAX_EVENTS];
  uint8_t  acts[SCHEDULE_MAX_EVENTS];
  for (int i = 0; i < eventCount; i++) { mins[i] = events[i].minute; acts[i] = events[i].on ? 1 : 0; }
  Preferences p;
  p.begin("led", false);
  p.putBool("sch_en", enabled);
  p.putUChar("sch_n", eventCount);
  if (eventCount) {
    p.putBytes("sch_m", mins, eventCount * sizeof(uint16_t));
    p.putBytes("sch_a", acts, eventCount);
  }
  p.end();
}

void scheduleSetEnabled(bool on) {
  enabled = on;
  lastMinute = -1;                                        // match the schedule straight away
  save();
}

void scheduleSetEvents(const ScheduleEvent* in, int n) {
  if (n > SCHEDULE_MAX_EVENTS) n = SCHEDULE_MAX_EVENTS;
  eventCount = n;
  for (int i = 0; i < n; i++) events[i] = in[i];
  for (int i = 1; i < n; i++) {                           // insertion sort by time (stable)
    ScheduleEvent e = events[i];
    int j = i - 1;
    while (j >= 0 && events[j].minute > e.minute) { events[j + 1] = events[j]; j--; }
    events[j + 1] = e;
  }
  lastMinute = -1;                                        // match the schedule straight away
  save();
}

void scheduleBegin() {
  Preferences p;
  p.begin("led", false);
  enabled = p.getBool("sch_en", false);
  int n = p.getUChar("sch_n", 0);
  if (n > SCHEDULE_MAX_EVENTS) n = 0;
  uint16_t mins[SCHEDULE_MAX_EVENTS];
  uint8_t  acts[SCHEDULE_MAX_EVENTS];
  if (n && p.getBytes("sch_m", mins, n * sizeof(uint16_t)) == n * sizeof(uint16_t) &&
      p.getBytes("sch_a", acts, n) == (size_t)n) {
    eventCount = n;
    for (int i = 0; i < n; i++) { events[i].minute = mins[i] % 1440; events[i].on = acts[i] != 0; }
  } else {
    eventCount = 0;
  }
  p.end();

  configTzTime(SCHEDULE_TZ, SCHEDULE_NTP_SERVER1, SCHEDULE_NTP_SERVER2);
}

void scheduleLoop() {
  static uint32_t lastCheckMs = 0;
  if (millis() - lastCheckMs < 1000) return;
  lastCheckMs = millis();

  int now;
  if (!scheduleNowMinute(now)) return;                    // waiting for the internet time
  if (!enabled || eventCount == 0) { lastMinute = -1; return; }

  if (lastMinute < 0) {                                   // first run, or the schedule just changed
    applyState(desiredAt(now));
    lastMinute = now;
    return;
  }
  if (now == lastMinute) return;

  int delta = (now - lastMinute + 1440) % 1440;
  if (delta > 5) {
    applyState(desiredAt(now));                           // clock jumped (daylight saving, time sync): re-sync
  } else {
    for (int i = 1; i <= delta; i++) {                    // act on any event we just passed
      int a = eventAt((lastMinute + i) % 1440);
      if (a >= 0) applyState(a);
    }
  }
  lastMinute = now;
}
