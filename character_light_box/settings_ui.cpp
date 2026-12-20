#include <WiFi.h>
#include <WebServer.h>
#include "settings_ui.h"
#include "web_ui.h"
#include "wifi_setup.h"
#include "credentials.h"
#include "ota.h"
#include "secrets.h"
#include "config.h"

static const char SETTINGS_PAGE[] PROGMEM = R"HTML(
<!DOCTYPE html><html><head>
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Settings</title>
<link rel="icon" href="data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 64 64'%3E%3Crect width='64' height='64' rx='10' fill='rgb(17,17,17)'/%3E%3Crect x='4' y='4' width='12' height='12' rx='3' fill='rgb(255,0,0)'/%3E%3Crect x='19' y='4' width='12' height='12' rx='3' fill='rgb(255,186,0)'/%3E%3Crect x='34' y='4' width='12' height='12' rx='3' fill='rgb(138,255,0)'/%3E%3Crect x='49' y='4' width='12' height='12' rx='3' fill='rgb(0,255,47)'/%3E%3Crect x='4' y='19' width='12' height='12' rx='3' fill='rgb(255,186,0)'/%3E%3Crect x='19' y='19' width='12' height='12' rx='3' fill='rgb(138,255,0)'/%3E%3Crect x='34' y='19' width='12' height='12' rx='3' fill='rgb(0,255,47)'/%3E%3Crect x='49' y='19' width='12' height='12' rx='3' fill='rgb(0,255,233)'/%3E%3Crect x='4' y='34' width='12' height='12' rx='3' fill='rgb(138,255,0)'/%3E%3Crect x='19' y='34' width='12' height='12' rx='3' fill='rgb(0,255,47)'/%3E%3Crect x='34' y='34' width='12' height='12' rx='3' fill='rgb(0,255,233)'/%3E%3Crect x='49' y='34' width='12' height='12' rx='3' fill='rgb(0,91,255)'/%3E%3Crect x='4' y='49' width='12' height='12' rx='3' fill='rgb(0,255,47)'/%3E%3Crect x='19' y='49' width='12' height='12' rx='3' fill='rgb(0,255,233)'/%3E%3Crect x='34' y='49' width='12' height='12' rx='3' fill='rgb(0,91,255)'/%3E%3Crect x='49' y='49' width='12' height='12' rx='3' fill='rgb(95,0,255)'/%3E%3C/svg%3E">
<style>
  :root{color-scheme:dark}
  body{font-family:system-ui,sans-serif;background:#111;color:#eee;text-align:center;margin:0;padding:20px}
  h1{font-size:1.4em} h2{font-size:1.1em;margin-top:28px}
  input,select{display:block;width:100%;max-width:320px;box-sizing:border-box;margin:10px auto;padding:12px;font-size:1em;
               background:#2a2a2a;color:#eee;border:0;border-radius:8px}
  button{display:block;width:100%;max-width:320px;margin:10px auto;padding:14px;font-size:1.05em;
         border:0;border-radius:10px;background:#0a84ff;color:#fff}
  button.grey{background:#2a2a2a}
  p.m{color:#aaa;min-height:1.2em} a{color:#777} small{color:#888}
  progress{display:block;width:100%;max-width:320px;margin:10px auto}
  button{transition:transform .12s ease,filter .12s ease,background-color .25s ease,box-shadow .3s ease;-webkit-tap-highlight-color:transparent;user-select:none}
  button:active{transform:scale(.95);filter:brightness(1.3)}
  .busy{opacity:.7}
  .chk{display:inline-block;padding:6px 12px;border-radius:8px}
  @keyframes ring-ok{0%{box-shadow:0 0 0 0 rgba(48,209,88,.9)}100%{box-shadow:0 0 0 16px rgba(48,209,88,0)}}
  @keyframes ring-err{0%{box-shadow:0 0 0 0 rgba(255,69,58,.9)}100%{box-shadow:0 0 0 16px rgba(255,69,58,0)}}
  .ok{animation:ring-ok .7s ease-out}
  .err{animation:ring-err .7s ease-out}
  @media (prefers-reduced-motion:reduce){
    button{transition:none}
    button:active{transform:none}
    .ok{animation:none;outline:3px solid #30d158}
    .err{animation:none;outline:3px solid #ff453a}
  }
</style></head><body>
<h1>Settings</h1>
<p id="net" class="m"></p>

<h2>WiFi</h2>
<select id="ssid" onchange="ssidChanged()"></select>
<input id="ssid2" placeholder="Network name" style="display:none" autocapitalize="none" autocorrect="off">
<input id="wpw" type="password" placeholder="WiFi password (leave blank if open)" autocomplete="off">
<button class="grey" onclick="scan(this)">Rescan</button>
<button onclick="saveWifi(this)">Save WiFi and restart</button>
<p id="wmsg" class="m"></p>

<h2>Admin password</h2>
<small>Password needs to have at least 8 characters.</small>
<input id="cur" type="password" placeholder="Current password" autocomplete="off">
<input id="np1" type="password" placeholder="New password" autocomplete="off">
<input id="np2" type="password" placeholder="Repeat new password" autocomplete="off">
<button onclick="savePw(this)">Change password</button>
<p id="pmsg" class="m"></p>

<h2 id="firmware">Firmware update</h2>
<small>Choose the compiled <b>.ino.bin</b> file. The board will restarts when it finishes.<br> Updates over bluetooth are also available with ble_ota.html.</small>
<input id="fw" type="file" accept=".bin">
<progress id="fbar" value="0" max="100"></progress>
<button onclick="uploadFw(this)">Upload firmware</button>
<p id="fmsg" class="m"></p>

<p><a href="/">Back to the lights</a></p>
<script>
const $=id=>document.getElementById(id);
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
let host='character-light-box';
async function netinfo(){
  try{
    const n=await (await fetch('/netinfo')).json();
    host=n.host||host;
    $('net').textContent=n.connected?('Connected to '+n.ssid+' ('+n.ip+')')
      :(n.setup?'Setup mode: not connected to a WiFi network yet':'Not connected to WiFi');
  }catch(e){}
}
async function scan(el){
  busy(el,true);
  $('wmsg').textContent='Scanning for networks...';
  for(let i=0;i<25;i++){
    let r;
    try{r=await (await fetch('/scan')).json();}catch(e){await sleep(1000);continue;}
    if(!r.scanning){fill(r.networks);$('wmsg').textContent='';busy(el,false);return;}
    await sleep(1000);
  }
  busy(el,false);;
  $('wmsg').textContent='Scan timed out. Press Rescan.';
}
function fill(list){
  const seen={},sel=$('ssid');sel.innerHTML='';
  list.sort((a,b)=>b.rssi-a.rssi).forEach(n=>{
    if(!n.ssid||seen[n.ssid])return;seen[n.ssid]=1;
    const o=document.createElement('option');o.value=n.ssid;
    o.textContent=n.ssid+(n.open?' (open)':'')+'   '+n.rssi+' dBm';sel.appendChild(o);
  });
  const o=document.createElement('option');o.value='__other__';o.textContent='Other network...';sel.appendChild(o);
  ssidChanged();
}
function ssidChanged(){$('ssid2').style.display=$('ssid').value==='__other__'?'block':'none';}
async function post(url,params){
  const r=await fetch(url,{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:new URLSearchParams(params)});
  return {ok:r.ok,text:await r.text()};
}
async function saveWifi(el){
  const ssid=$('ssid').value==='__other__'?$('ssid2').value:$('ssid').value;
  if(!ssid){$('wmsg').textContent='Choose or type a network name.';;return;}
  busy(el,true);
  $('wmsg').textContent='Saving...';
  try{
    const r=await post('/wifi/save',{ssid:ssid,pw:$('wpw').value});
    $('wmsg').textContent=r.ok?(r.text+' Then reconnect your phone to your normal WiFi and open http://'+host+'.local'):r.text;
    flash(el,r.ok?'ok':'err');
  }catch(e){
                                       // the board restarted before replying: that means it worked
    $('wmsg').textContent='The board is restarting. Reconnect your phone to your normal WiFi, then open http://'+host+'.local';
  }
  busy(el,false);
}
async function savePw(el){
  if($('np1').value!==$('np2').value){$('pmsg').textContent='The new passwords do not match.';;return;}
  busy(el,true);
  try{
    const r=await post('/password',{cur:$('cur').value,new:$('np1').value});
    $('pmsg').textContent=r.text;
    if(r.ok){$('cur').value=$('np1').value=$('np2').value='';}
    flash(el,r.ok?'ok':'err');
  }catch(e){$('pmsg').textContent='Could not reach the board.';;}
  busy(el,false);
}
function uploadFw(el){
  const f=$('fw').files[0];
  if(!f){$('fmsg').textContent='Pick a firmware (.bin) file first.';;return;}
  const d=new FormData();d.append('firmware',f);
  const x=new XMLHttpRequest();
  busy(el,true);$('fbar').value=0;$('fmsg').textContent='Uploading...';
  x.upload.onprogress=e=>{if(e.lengthComputable)$('fbar').value=e.loaded/e.total*100;};
  x.onload=()=>{
    busy(el,false);
    $('fmsg').textContent=x.responseText;
    if(x.status===200){$('fmsg').textContent+=' Reloading in 10 seconds...';setTimeout(()=>{location.href='/';},10000);}
    else ;
  };
  x.onerror=()=>{busy(el,false);;$('fmsg').textContent='Upload failed (connection lost).';};
  x.open('POST','/update');x.send(d);
}
netinfo();scan();
</script></body></html>
)HTML";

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
// Everywhere else the browser asks for user "admin" and the admin password.
static bool requireAuth() {
  if (networkViaAp()) return true;
  char pw[ADMIN_PASSWORD_MAX + 1];
  adminPasswordCopy(pw, sizeof(pw));
  if (server.authenticate("admin", pw)) return true;
  server.requestAuthentication();
  return false;
}

// ---------- handlers ----------
static void handleSettingsPage() {
  if (!requireAuth()) return;
  server.send_P(200, "text/html", SETTINGS_PAGE);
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
  server.send(200, "text/plain", "Saved. The board is restarting to join the network.");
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
  server.send(200, "text/plain", "Password changed. Use the new one from now on (your browser will ask for it again). "
                                 "The setup network switches to it after the next restart.");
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
  server.on("/netinfo", handleNetInfo);
  server.on("/scan", handleScan);
  server.on("/wifi/save", HTTP_POST, handleWifiSave);
  server.on("/password", HTTP_POST, handlePassword);
  server.onNotFound(handleNotFound);
}
