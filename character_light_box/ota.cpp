#include <ArduinoOTA.h>
#include <ESPmDNS.h>
#include <Update.h>
#include "ota.h"
#include "secrets.h"
#include "config.h"
#include "matrix.h"
#include "anim_control.h"
#include "web_ui.h"
#include "credentials.h"
#include "wifi_setup.h"

// ---------- Firmware update (OTA) ----------
void enterUpdateMode() {
  otaActive = true;
  currentAnim = -1;        // makes any running animation stop
  delay(100);              // let the animation task finish its current frame
  strip.clear();
  strip.show();
}

// Green bar across the matrix shows update progress
void showProgress(unsigned int done, unsigned int total) {
  if (total == 0) return;
  int lit = (uint64_t)done * NUM_LEDS / total;
  for (int i = 0; i < NUM_LEDS; i++) {
    strip.setPixelColor(i, i < lit ? strip.Color(0, 60, 0) : strip.Color(0, 0, 0));
  }
  strip.show();
}


bool uploadAuthed = false;

static bool adminLogin() {
  if (networkViaAp()) return true;               // joined the (password-protected) setup network: that is the login
  char pw[ADMIN_PASSWORD_MAX + 1];
  adminPasswordCopy(pw, sizeof(pw));
  return server.authenticate("admin", pw);
}

void otaApplyPassword() {
  char pw[ADMIN_PASSWORD_MAX + 1];
  adminPasswordCopy(pw, sizeof(pw));
  ArduinoOTA.setPassword(pw);
}

// The firmware update form is part of the Settings page now. This keeps old bookmarks working.
void handleUpdatePage() {
  server.sendHeader("Location", "/settings#firmware"); // TODO: Consider removing this
  server.send(302, "text/plain", "");
}

void handleUpdateDone() {
  if (!uploadAuthed) {
    server.send(401, "text/plain", "Unauthorized");
    return;
  }
  bool ok = !Update.hasError();
  server.sendHeader("Connection", "close");
  server.send(ok ? 200 : 500, "text/plain",
              ok ? "Update OK, rebooting..." : "Update FAILED, the old firmware is still running.");
  uploadAuthed = false;
  if (ok) {
    delay(500);
    ESP.restart();
  } else {
    otaActive = false;
  }
}

void handleUpdateUpload() {
  HTTPUpload& up = server.upload();
  if (up.status == UPLOAD_FILE_START) {
    uploadAuthed = adminLogin();
    if (!uploadAuthed) return;
    Serial.printf("Web update: %s\n", up.filename.c_str());
    enterUpdateMode();
    if (!Update.begin(UPDATE_SIZE_UNKNOWN)) Update.printError(Serial);
  } else if (!uploadAuthed) {
    return;
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (Update.write(up.buf, up.currentSize) != up.currentSize) Update.printError(Serial);
    showProgress(up.totalSize, server.clientContentLength());
  } else if (up.status == UPLOAD_FILE_END) {
    if (!Update.end(true)) Update.printError(Serial);
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    Update.abort();
    otaActive = false;
  }
}

void otaBegin() {
  ArduinoOTA.setHostname(OTA_HOSTNAME);   // also starts mDNS: http://character-light-box.local
  otaApplyPassword();
  ArduinoOTA.onStart(enterUpdateMode);
  ArduinoOTA.onProgress([](unsigned int done, unsigned int total) { showProgress(done, total); });
  ArduinoOTA.onError([](ota_error_t err) {
    Serial.printf("OTA error %u\n", err);
    otaActive = false;
  });
  ArduinoOTA.begin();
  MDNS.addService("http", "tcp", 80);
}

void otaRegisterRoutes() {
  server.on("/update", HTTP_GET, handleUpdatePage);
  server.on("/update", HTTP_POST, handleUpdateDone, handleUpdateUpload);
}

void otaLoop() { ArduinoOTA.handle(); }
