#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include "wifi_setup.h"
#include "credentials.h"
#include "config.h"
#include "secrets.h"
#include "anim_control.h"
#include "web_ui.h"

static DNSServer dns;
static uint32_t  offlineSince = 0;
static uint32_t  lastRetry = 0;
static bool      apSecured = false;   // true if the setup network has a password

String networkApSsid() { return String(OTA_HOSTNAME) + "-setup"; }
bool   networkInSetupMode() { return setupMode; }

bool networkViaAp() {
  return setupMode && apSecured && server.client().localIP() == WiFi.softAPIP();   // an open network proves nothing, so it still asks for the password
}

bool networkConnect() {
  WiFi.mode(WIFI_STA);
  WiFi.setTxPower(WIFI_POWER_8_5dBm);   // fix for C3 boards with weak antennas
  String ssid = wifiSsid();
  if (ssid.length() == 0) {
    Serial.println("No WiFi network saved.");
    return false;
  }
  Serial.printf("Connecting to \"%s\"", ssid.c_str());
  WiFi.begin(ssid.c_str(), wifiPassword().c_str());
  uint32_t start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < WIFI_CONNECT_TIMEOUT_MS) {
    delay(250);
    Serial.print(".");
  }
  Serial.println();
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("Could not connect.");
    return false;
  }
  Serial.print("Connected! Open http://");
  Serial.println(WiFi.localIP());
  return true;
}

void networkStartSetupMode() {
  if (setupMode) return;
  setupMode = true;                                   // the matrix shows a blue pulse while this is on

  WiFi.mode(WIFI_AP_STA);
  WiFi.setTxPower(WIFI_POWER_8_5dBm);

  char pw[ADMIN_PASSWORD_MAX + 1];
  adminPasswordCopy(pw, sizeof(pw));
  String ap = networkApSsid();
  apSecured = strlen(pw) >= 8;
  if (apSecured) WiFi.softAP(ap.c_str(), pw);         // protected with the admin password
  else           WiFi.softAP(ap.c_str());             // WPA2 needs 8+ characters, so this one has to be open
  dns.start(53, "*", WiFi.softAPIP());                // every web address leads to the setup page

  Serial.printf("Setup network \"%s\" is open: join it and a setup page appears (or go to http://%s/settings)\n",
                ap.c_str(), WiFi.softAPIP().toString().c_str());

  lastRetry = millis();
  if (wifiSsid().length()) WiFi.begin(wifiSsid().c_str(), wifiPassword().c_str());   // keep trying the saved network too
}

static void leaveSetupMode() {
  dns.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  setupMode = false;
  offlineSince = 0;
  Serial.print("Back online, setup network closed. Open http://");
  Serial.println(WiFi.localIP());
}

void networkLoop() {
  uint32_t now = millis();

  if (setupMode) {
    dns.processNextRequest();
    if (WiFi.status() == WL_CONNECTED) {
      leaveSetupMode();
    } else if (wifiSsid().length() && now - lastRetry > 60000) {   // router may just have been slow to start
      lastRetry = now;
      WiFi.reconnect();
    }
    return;
  }

  if (WiFi.status() == WL_CONNECTED) {
    offlineSince = 0;
    return;
  }
  if (offlineSince == 0) {
    offlineSince = now ? now : 1;
    lastRetry = now;
    Serial.println("WiFi lost, reconnecting...");
  }
  if (now - lastRetry > 10000) {
    lastRetry = now;
    WiFi.reconnect();
  }
  if (now - offlineSince > WIFI_OFFLINE_SETUP_MS) networkStartSetupMode();   // can't get back: let the user fix it
}
