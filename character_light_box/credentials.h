#pragma once
// Wi-Fi login and admin password. Values saved from the web page live in flash and win over secrets.h.
#include <Arduino.h>

const int ADMIN_PASSWORD_MIN = 8;
const int ADMIN_PASSWORD_MAX = 63;

void   credentialsBegin();                              // call once at boot, before anything else uses a password
String wifiSsid();                                      // saved network, else WIFI_SSID from secrets.h ("" = none)
String wifiPassword();
void   wifiSave(const String& ssid, const String& password);
bool   clearLedPreferences();                            // clears all saved data in the "led" namespace

void   adminPasswordCopy(char* out, size_t outSize);    // the current admin password
bool   adminPasswordMatches(const String& candidate);   // constant-time comparison
bool   adminPasswordSet(const String& newPassword);     // false if the length is not allowed; saves otherwise
