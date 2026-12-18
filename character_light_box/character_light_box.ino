// ESP32-C3 LED matrix controller with web UI and OTA updates.
//
//   secrets.h       WiFi + OTA credentials (edit this first)
//   config.h        pin, pixel type, matrix size and layout
//   matrix.*        LED strip + colour/drawing helpers
//   anim_control.*  shared animation state and the animation task
//   animations.*    all animations and the animation list
//   web_ui.*        web page and control endpoints
//   ota.*           over-the-air updates
//   ble_ota.*       Bluetooth (BLE) firmware updates, used with ble_ota.html
//   schedule.*      daily on/off times (uses internet time)

#include <WiFi.h>
#include "secrets.h"
#include "config.h"
#include "matrix.h"
#include "anim_control.h"
#include "web_ui.h"
#include "ota.h"
#include "ble_ota.h"
#include "schedule.h"

void connectWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.setTxPower(WIFI_POWER_8_5dBm);   // fix for C3 boards with weak antennas
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("Connecting");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println();
  Serial.print("Connected! Open http://");
  Serial.println(WiFi.localIP());
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  matrixBegin();
  loadSavedSettings();      // last animation, brightness, colour and fade time, remembered across reboots
  connectWiFi();

  otaBegin();
  Serial.printf("Also reachable at http://%s.local\n", OTA_HOSTNAME);

  bleOtaBegin();            // Bluetooth firmware updates (see ble_ota.html)
  scheduleBegin();          // saved on/off times + internet clock

  webRegisterRoutes();
  otaRegisterRoutes();
  webStart();

  currentAnim = lastAnim;   // resume the last animation
  startAnimationTask();
}

void loop() {
  otaLoop();
  webLoop();
  settingsLoop();
  scheduleLoop();

  // Simple auto-reconnect
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi lost, reconnecting...");
    WiFi.reconnect();
    delay(2000);
  }
  delay(2);
}
