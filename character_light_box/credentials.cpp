#include <Preferences.h>
#include <string.h>
#include "credentials.h"
#include "secrets.h"
#include "config.h"

#ifndef WIFI_SSID
#define WIFI_SSID ""
#endif
#ifndef WIFI_PASSWORD
#define WIFI_PASSWORD ""
#endif

static char adminPw[ADMIN_PASSWORD_MAX + 1];

static void setAdminPw(const char* s) {
  strncpy(adminPw, s, sizeof(adminPw) - 1);
  adminPw[sizeof(adminPw) - 1] = 0;
}

void credentialsBegin() {
  Preferences p;
  p.begin("led", false);
#if RESET_SAVED_DATA_ON_BOOT
  p.clear();  
  Serial.println("Saved Wi-Fi, admin password and preferences cleared (RESET_CREDENTIALS_ON_BOOT)");
#endif
  String pw = p.getString("adminpw", OTA_PASSWORD);
  p.end();
  setAdminPw(pw.c_str());
}

String wifiSsid() {
  Preferences p;
  p.begin("led", false);
  String s = p.getString("wssid", "");
  p.end();
  return s.length() ? s : String(WIFI_SSID);
}

String wifiPassword() {
  Preferences p;
  p.begin("led", false);
  String s = p.getString("wssid", "");
  String pw = p.getString("wpass", "");
  p.end();
  return s.length() ? pw : String(WIFI_PASSWORD);        // the password belongs to whichever network is in use
}

void wifiSave(const String& ssid, const String& password) {
  Preferences p;
  p.begin("led", false);
  p.putString("wssid", ssid);
  p.putString("wpass", password);
  p.end();
}

bool clearLedPreferences() {
  Preferences p;
  if (!p.begin("led", false)) return false;
  bool cleared = p.clear();
  p.end();
  return cleared;
}

void adminPasswordCopy(char* out, size_t outSize) {
  strncpy(out, adminPw, outSize - 1);
  out[outSize - 1] = 0;
}

bool adminPasswordMatches(const String& candidate) {
  size_t n = strlen(adminPw);
  uint8_t diff = (candidate.length() != n);
  for (size_t i = 0; i < n; i++) {
    diff |= (uint8_t)adminPw[i] ^ (uint8_t)(i < candidate.length() ? candidate[i] : 0);
  }
  return diff == 0;
}

bool adminPasswordSet(const String& newPassword) {
  if ((int)newPassword.length() < ADMIN_PASSWORD_MIN || (int)newPassword.length() > ADMIN_PASSWORD_MAX) return false;
  Preferences p;
  p.begin("led", false);
  p.putString("adminpw", newPassword);
  p.end();
  setAdminPw(newPassword.c_str());
  return true;
}
