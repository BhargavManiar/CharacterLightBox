// ESP32-C3 LED matrix controller with web UI and OTA updates.
//
//   secrets.h       default Wi-Fi, hostname and admin password (edit this first)
//   credentials.*   saved Wi-Fi login and admin password (changeable from the web page)
//   wifi_setup.*    Wi-Fi connection + the setup network for first-time Wi-Fi setup
//   settings_ui.*   Settings page: choose Wi-Fi, change the admin password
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
#include "credentials.h"
#include "wifi_setup.h"
#include "settings_ui.h"
#include "ota.h"
#include "ble_ota.h"
#include "schedule.h"

void setup() {
  Serial.begin(115200);
  delay(1000);

  matrixBegin();
  credentialsBegin();       // saved admin password
  loadSavedSettings();      // last animation, brightness, colour and fade time, remembered across reboots

  if (!networkConnect()) {  // no Wi-Fi saved, or it didn't work: open the setup network
    networkStartSetupMode();
  }

  otaBegin();
  Serial.printf("Also reachable at http://%s.local\n", OTA_HOSTNAME);

  bleOtaBegin();            // Bluetooth firmware updates (see ble_ota.html)
  scheduleBegin();          // saved on/off times + internet clock

  webRegisterRoutes();
  settingsUiRegisterRoutes();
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

  networkLoop();            // reconnects, serves the setup network when needed
  delay(2);
}
