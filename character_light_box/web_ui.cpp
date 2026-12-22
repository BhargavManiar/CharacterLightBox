#include <WebServer.h>
#include "web_ui.h"
#include "config.h"
#include "matrix.h"
#include "anim_control.h"
#include "animations.h"
#include "schedule.h"
#include "web_pages.h"

WebServer server(80);

// ---------- Pages and shared files (the HTML, CSS and icon live in web/ and are embedded by tools/embed_html.py) ----------
static void sendAsset(const char* contentType, const char* data, int maxAgeSeconds) {
  server.sendHeader("Cache-Control", String("max-age=") + maxAgeSeconds);
  server.send_P(200, contentType, data);
}

void handleRoot()    { server.send_P(200, "text/html", WEB_INDEX_HTML); }
void handleStyle()   { sendAsset("text/css", WEB_STYLE_CSS, 300); }
void handleFavicon() { sendAsset("image/svg+xml", WEB_FAVICON_SVG, 3600); }
void handleFaviconPng() {
  server.sendHeader("Cache-Control", "no-cache, no-store, must-revalidate");
  server.send_P(200, "image/png", WEB_FAVICON_PNG, sizeof(WEB_FAVICON_PNG) - 1);
}
void handleFavicon32Png() {
  server.sendHeader("Cache-Control", "no-cache, no-store, must-revalidate");
  server.send_P(200, "image/png", WEB_FAVICON32_PNG, sizeof(WEB_FAVICON32_PNG) - 1);
}
void handleAppleTouchIcon() {
  server.sendHeader("Cache-Control", "no-cache, no-store, must-revalidate");
  server.send_P(200, "image/png", WEB_APPLE_TOUCH_ICON_PNG, sizeof(WEB_APPLE_TOUCH_ICON_PNG) - 1);
}
void handleFaviconIco() {
  server.sendHeader("Cache-Control", "no-cache, no-store, must-revalidate");
  server.send_P(200, "image/x-icon", WEB_FAVICON_ICO, sizeof(WEB_FAVICON_ICO) - 1);
}

// The page builds its animation buttons from this list, so index.html stays a plain static file.
void handleAnimations() {
  String json = "[";
  for (int i = 0; i < NUM_ANIMS; i++) {
    if (i) json += ",";
    json += "\"";
    for (const char* c = animations[i].name; *c; c++) {
      if (*c == '"' || *c == '\\') json += '\\';
      json += *c;
    }
    json += "\"";
  }
  json += "]";
  server.send(200, "application/json", json);
}

void handleSet() {
  if (server.hasArg("anim")) {
    selectAnimation(server.arg("anim").toInt());
  }
  server.send(200, "text/plain", "ok");
}

void handleBrightness() {
  if (server.hasArg("v")) {
    int v = constrain(server.arg("v").toInt(), 1, 255);
    strip.setBrightness(v);
    settingsChanged();
  }
  server.send(200, "text/plain", "ok");
}

void handleColor() {
  solidR = constrain(server.arg("r").toInt(), 0, 255);
  solidG = constrain(server.arg("g").toInt(), 0, 255);
  solidB = constrain(server.arg("b").toInt(), 0, 255);
  solidW = constrain(server.arg("w").toInt(), 0, 255);
  settingsChanged();
  for (int i = 0; i < NUM_ANIMS; i++) {          // switch to the Solid Colour mode
    if (strcmp(animations[i].name, "Solid Colour") == 0) selectAnimation(i);
  }
  server.send(200, "text/plain", "ok");
}

void handleSchedule() {
  if (server.hasArg("en")) scheduleSetEnabled(server.arg("en").toInt() != 0);

  if (server.hasArg("save")) {                    // ev=HHMM:A,HHMM:A,...  (A: 1 = on, 0 = off)
    ScheduleEvent ev[SCHEDULE_MAX_EVENTS];
    int n = 0;
    String s = server.arg("ev");
    int pos = 0;
    while (pos < (int)s.length() && n < SCHEDULE_MAX_EVENTS) {
      int comma = s.indexOf(',', pos);
      if (comma < 0) comma = s.length();
      String tok = s.substring(pos, comma);
      if (tok.length() >= 6 && tok[4] == ':') {
        int hhmm = tok.substring(0, 4).toInt();
        int h = hhmm / 100, m = hhmm % 100;
        if (h < 24 && m < 60) {
          ev[n].minute = h * 60 + m;
          ev[n].on = tok[5] == '1';
          n++;
        }
      }
      pos = comma + 1;
    }
    scheduleSetEvents(ev, n);
  }

  ScheduleEvent ev[SCHEDULE_MAX_EVENTS];
  int n = scheduleGetEvents(ev);
  int now = 0;
  bool synced = scheduleNowMinute(now);
  char buf[48];
  String json = String("{\"synced\":") + (synced ? "true" : "false") +
                ",\"enabled\":" + (scheduleEnabled() ? "true" : "false") +
                ",\"state\":" + String(scheduleDesiredState());
  snprintf(buf, sizeof(buf), ",\"now\":\"%02d:%02d\",\"events\":[", now / 60, now % 60);
  json += buf;
  for (int i = 0; i < n; i++) {
    snprintf(buf, sizeof(buf), "%s{\"t\":\"%02d:%02d\",\"on\":%s}", i ? "," : "",
             ev[i].minute / 60, ev[i].minute % 60, ev[i].on ? "true" : "false");
    json += buf;
  }
  json += "]}";
  server.send(200, "application/json", json);
}

void handleFade() {
  fadeMs = constrain(server.arg("ms").toInt(), 300, 15000);
  settingsChanged();
  server.send(200, "text/plain", "ok");
}

void handleState() {
  char hex[8];
  snprintf(hex, sizeof(hex), "#%02x%02x%02x", solidR, solidG, solidB);
  String json = "{\"anim\":" + String((int)currentAnim) +
                ",\"brightness\":" + String(strip.getBrightness()) +
                ",\"color\":\"" + String(hex) + "\"" +
                ",\"fade\":" + String((int)fadeMs) + "}";
  server.send(200, "application/json", json);
}

void webRegisterRoutes() {
  server.on("/", handleRoot);
  server.on("/style.css", handleStyle);
  server.on("/favicon.svg", handleFavicon);
  server.on("/favicon.png", handleFaviconPng);
  server.on("/favicon32.png", handleFavicon32Png);
  server.on("/favicon.ico", handleFaviconIco);
  server.on("/apple-touch-icon.png", handleAppleTouchIcon);
  server.on("/animations", handleAnimations);
  server.on("/set", handleSet);
  server.on("/brightness", handleBrightness);
  server.on("/state", handleState);
  server.on("/color", handleColor);
  server.on("/fade", handleFade);
  server.on("/schedule", handleSchedule);
}

void webStart() { server.begin(); }
void webLoop()  { server.handleClient(); }
