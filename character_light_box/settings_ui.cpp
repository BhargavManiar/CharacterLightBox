#include <WiFi.h>
#include <WebServer.h>
#include "settings_ui.h"
#include "web_ui.h"
#include "anim_control.h"
#include "wifi_setup.h"
#include "credentials.h"
#include "ota.h"
#include "secrets.h"
#include "config.h"
#include "web_pages.h"

// ---------- helpers ----------
static String jsonEscape(const String& s) {
  String out;
  for (unsigned i = 0; i < s.length(); i++) {
    unsigned char c = s[i];
    if (c == '"')       out += "\\\"";
    else if (c == '\\') out += "\\\\";
    else if (c < 0x20)  { char b[8]; snprintf(b, sizeof(b), "\\u%04x", c); out += b; }
    else                out += (char)c;
  }
  return out;
}

// On the setup network, being connected (it has the admin password) is the login.
// Elsewhere protected endpoints require HTTP Basic auth with user "admin".
static bool requireAuth() {
  if (networkViaAp()) return true;
  char pw[ADMIN_PASSWORD_MAX + 1];
  adminPasswordCopy(pw, sizeof(pw));
  if (server.authenticate("admin", pw)) return true;
  server.send(401, "text/plain", "Unauthorized");
  return false;
}

// ---------- handlers ----------
static void handleSettingsPage() {
  // Serve the shell first so it can show its own styled login dialog.
  server.send_P(200, "text/html", WEB_SETTINGS_HTML);
}

static void handleAuthStatus() {
  server.send(200, "application/json", networkViaAp() ? "{\"required\":false}" : "{\"required\":true}");
}

static void handleAdminLogin() {
  if (!adminPasswordMatches(server.arg("pw"))) {
    delay(1500);
    server.send(403, "text/plain", "The admin password is wrong.");
    return;
  }
  server.send(204, "text/plain", "");
}

static void handleNetInfo() {
  if (!requireAuth()) return;
  bool connected = WiFi.status() == WL_CONNECTED;
  String json = String("{\"setup\":") + (networkInSetupMode() ? "true" : "false") +
                ",\"connected\":" + (connected ? "true" : "false") +
                ",\"host\":\"" + jsonEscape(String(OTA_HOSTNAME)) + "\"" +
                ",\"ssid\":\"" + jsonEscape(connected ? WiFi.SSID() : wifiSsid()) + "\"" +
                ",\"ip\":\"" + (connected ? WiFi.localIP().toString() : String("")) + "\"}";
  server.send(200, "application/json", json);
}

static void handleScan() {
  if (!requireAuth()) return;
  int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_FAILED) {                       // no scan yet: start one in the background
    WiFi.scanNetworks(true);
    server.send(200, "application/json", "{\"scanning\":true}");
    return;
  }
  if (n == WIFI_SCAN_RUNNING) {
    server.send(200, "application/json", "{\"scanning\":true}");
    return;
  }
  String json = "{\"scanning\":false,\"networks\":[";
  for (int i = 0; i < n; i++) {
    if (i) json += ",";
    json += "{\"ssid\":\"" + jsonEscape(WiFi.SSID(i)) + "\",\"rssi\":" + String(WiFi.RSSI(i)) +
            ",\"open\":" + (WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? "true" : "false") + "}";
  }
  json += "]}";
  WiFi.scanDelete();
  server.send(200, "application/json", json);
}

static void handleWifiSave() {
  if (!requireAuth()) return;
  String ssid = server.arg("ssid");
  String pw = server.arg("pw");
  if (ssid.length() < 1 || ssid.length() > 32) {
    server.send(400, "text/plain", "The network name must be 1 to 32 characters.");
    return;
  }
  if (pw.length() != 0 && (pw.length() < 8 || pw.length() > 63)) {
    server.send(400, "text/plain", "A WiFi password must be 8 to 63 characters (or blank for an open network).");
    return;
  }
  wifiSave(ssid, pw);
  server.send(200, "text/plain", "Saved. The Character Light Box is restarting to join the network.");
  delay(800);                                         // let the reply go out
  ESP.restart();
}

static void handlePassword() {
  if (!requireAuth()) return;
  if (!adminPasswordMatches(server.arg("cur"))) {
    delay(1500);                                      // slow down guessing
    server.send(403, "text/plain", "The current password is wrong.");
    return;
  }
  String np = server.arg("new");
  if (!adminPasswordSet(np)) {
    server.send(400, "text/plain", "The new password must be 8 to 63 characters.");
    return;
  }
  otaApplyPassword();                                 // Arduino IDE updates use the new one straight away
  server.send(200, "text/plain", "Password changed. Use the new one from now on. "
                                 "The setup network switches to it after the next restart.");
}

static void handleFactoryReset() {
  if (!requireAuth()) return;
  setSettingsSavingEnabled(false);
  if (!clearLedPreferences()) {
    setSettingsSavingEnabled(true);
    server.send(500, "text/plain", "Could not clear saved data.");
    return;
  }
  server.send(200, "text/plain", "Saved data cleared. The board is restarting.");
  delay(800);
  ESP.restart();
}

static void handleNotFound() {
  if (networkInSetupMode()) {                         // captive portal: send any address to the setup page
    server.sendHeader("Location", String("http://") + WiFi.softAPIP().toString() + "/settings");
    server.send(302, "text/plain", "");
    return;
  }
  server.send(404, "text/plain", "Not found");
}

void settingsUiRegisterRoutes() {
  server.on("/settings", handleSettingsPage);
  server.on("/auth", HTTP_GET, handleAuthStatus);
  server.on("/auth", HTTP_POST, handleAdminLogin);
  server.on("/netinfo", handleNetInfo);
  server.on("/scan", handleScan);
  server.on("/wifi/save", HTTP_POST, handleWifiSave);
  server.on("/password", HTTP_POST, handlePassword);
  server.on("/factory-reset", HTTP_POST, handleFactoryReset);
  server.onNotFound(handleNotFound);
}
