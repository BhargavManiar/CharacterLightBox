#pragma once
// Private settings. Keep this file out of version control and don't share it.

// Wi-Fi network the ESP32-C3 joins (must be 2.4 GHz). OPTIONAL: leave both "" and the board
// creates its own "<hostname>-setup" network the first time, where you pick your Wi-Fi from a web page.
// A network saved from that page always takes priority over these two.
#define WIFI_SSID      ""
#define WIFI_PASSWORD  ""

// The hostname gives you http://<hostname>.local, the Bluetooth name and the name of the setup network.
#define OTA_HOSTNAME   "character-light-box"

// DEFAULT admin password (at least 8 characters). It protects Settings (including firmware updates), Arduino IDE
// and Bluetooth updates, and the setup network. You can change it from the web page (Settings);
// the changed one is stored on the board and replaces this default.
// Web page login: user "admin" plus this password.
#define OTA_PASSWORD   "changeme"
