#pragma once
// Private settings. Keep this file out of version control and don't share it.

// WiFi network the ESP32-C3 joins (must be 2.4 GHz)
#define WIFI_SSID      "YOUR_WIFI_NAME"
#define WIFI_PASSWORD  "YOUR_WIFI_PASSWORD"

// Over-the-air update settings.
// The hostname gives you http://<hostname>.local and the name shown in the Arduino IDE port list.
// The password protects Arduino IDE network uploads and the web update page
// (web page login: user "admin", this password). CHANGE IT.
#define OTA_HOSTNAME   "ledmatrix"
#define OTA_PASSWORD   "changeme"
