#pragma once
#include <Arduino.h>

// ---------- Hardware ----------
#define LED_PIN           0
#define START_BRIGHTNESS  50    // 0-255

// Pixel type: NEO_GRB for plain RGB pixels (WS2812/WS2811).
// If your matrix is RGBW (SK6812 RGBW etc.), change to NEO_GRBW.
#define PIXEL_TYPE (NEO_GRB + NEO_KHZ800)

// ---------- Matrix layout ----------
const uint8_t kMatrixWidth  = 4;
const uint8_t kMatrixHeight = 4;
const bool    kMatrixSerpentineLayout = true;
const bool    kMatrixVertical = false;

#define NUM_LEDS (kMatrixWidth * kMatrixHeight)

// ---------- Bluetooth firmware updates ----------
// Set to 0 to leave Bluetooth out completely (Wi-Fi updates still work).
// Uses OTA_HOSTNAME as the Bluetooth name and OTA_PASSWORD (both from secrets.h).
#define BLE_OTA_ENABLED  1
#define BLE_OTA_DEBUG    1   // log Bluetooth update activity to the Serial Monitor (set 0 when it works)

// ---------- Schedule (times the lights turn on/off) ----------
// POSIX timezone string. This one is the UK (GMT in winter, BST in summer).
// Other regions: https://github.com/nayarsystems/posix_tz_db
#define SCHEDULE_TZ           "GMT0BST,M3.5.0/1,M10.5.0"
#define SCHEDULE_NTP_SERVER1  "pool.ntp.org"
#define SCHEDULE_NTP_SERVER2  "time.google.com"

// ---------- Wi-Fi setup and passwords ----------
// Forget the saved Wi-Fi network and admin password (back to the defaults in secrets.h).
// Set to 1, upload once, then set back to 0. Handy if you forget the password or want to reset data on device.
#define RESET_SAVED_DATA_ON_BOOT   0
#define WIFI_CONNECT_TIMEOUT_MS    20000    // how long to try at boot before opening the setup network
#define WIFI_OFFLINE_SETUP_MS      120000   // Wi-Fi lost for this long while running: open the setup network
