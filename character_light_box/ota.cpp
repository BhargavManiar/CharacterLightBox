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

const char UPDATE_PAGE[] PROGMEM = R"HTML(
<!DOCTYPE html><html><head>
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Firmware update</title>
<link rel="icon" href="data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 64 64'%3E%3Crect width='64' height='64' rx='10' fill='rgb(17,17,17)'/%3E%3Crect x='4' y='4' width='12' height='12' rx='3' fill='rgb(255,0,0)'/%3E%3Crect x='19' y='4' width='12' height='12' rx='3' fill='rgb(255,186,0)'/%3E%3Crect x='34' y='4' width='12' height='12' rx='3' fill='rgb(138,255,0)'/%3E%3Crect x='49' y='4' width='12' height='12' rx='3' fill='rgb(0,255,47)'/%3E%3Crect x='4' y='19' width='12' height='12' rx='3' fill='rgb(255,186,0)'/%3E%3Crect x='19' y='19' width='12' height='12' rx='3' fill='rgb(138,255,0)'/%3E%3Crect x='34' y='19' width='12' height='12' rx='3' fill='rgb(0,255,47)'/%3E%3Crect x='49' y='19' width='12' height='12' rx='3' fill='rgb(0,255,233)'/%3E%3Crect x='4' y='34' width='12' height='12' rx='3' fill='rgb(138,255,0)'/%3E%3Crect x='19' y='34' width='12' height='12' rx='3' fill='rgb(0,255,47)'/%3E%3Crect x='34' y='34' width='12' height='12' rx='3' fill='rgb(0,255,233)'/%3E%3Crect x='49' y='34' width='12' height='12' rx='3' fill='rgb(0,91,255)'/%3E%3Crect x='4' y='49' width='12' height='12' rx='3' fill='rgb(0,255,47)'/%3E%3Crect x='19' y='49' width='12' height='12' rx='3' fill='rgb(0,255,233)'/%3E%3Crect x='34' y='49' width='12' height='12' rx='3' fill='rgb(0,91,255)'/%3E%3Crect x='49' y='49' width='12' height='12' rx='3' fill='rgb(95,0,255)'/%3E%3C/svg%3E">
<style>
  body{font-family:system-ui,sans-serif;background:#111;color:#eee;text-align:center;padding:20px}
  button{padding:14px 24px;font-size:1.1em;border:0;border-radius:10px;background:#0a84ff;color:#fff;margin-top:14px}
  progress{width:90%;max-width:320px;margin-top:14px}
  a{color:#777}
</style></head><body>
<h1>Firmware update</h1>
<p>Choose the compiled <b>.bin</b> file (Arduino IDE: Sketch &rarr; Export Compiled Binary).</p>
<input type="file" id="f" accept=".bin"><br>
<button onclick="up()">Upload</button><br>
<progress id="p" value="0" max="100"></progress>
<p id="s"></p>
<p><a href="/">Back</a></p>
<script>
function up(){
  const f=document.getElementById('f').files[0];
  if(!f){document.getElementById('s').textContent='Pick a file first';return;}
  const d=new FormData(); d.append('firmware',f);
  const x=new XMLHttpRequest();
  x.upload.onprogress=e=>{if(e.lengthComputable)document.getElementById('p').value=e.loaded/e.total*100};
  x.onload=()=>{document.getElementById('s').textContent=x.responseText;
                if(x.status==200)setTimeout(()=>location.href='/',10000);};
  x.onerror=()=>{document.getElementById('s').textContent='Upload failed (connection lost)'};
  x.open('POST','/update'); x.send(d);
}
</script></body></html>
)HTML";

bool uploadAuthed = false;

static bool adminLogin() {
  char pw[ADMIN_PASSWORD_MAX + 1];
  adminPasswordCopy(pw, sizeof(pw));
  return server.authenticate("admin", pw);
}

void otaApplyPassword() {
  char pw[ADMIN_PASSWORD_MAX + 1];
  adminPasswordCopy(pw, sizeof(pw));
  ArduinoOTA.setPassword(pw);
}

void handleUpdatePage() {
  if (!adminLogin()) return server.requestAuthentication();
  server.send_P(200, "text/html", UPDATE_PAGE);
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
