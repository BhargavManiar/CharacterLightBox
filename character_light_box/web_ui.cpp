#include <WebServer.h>
#include "web_ui.h"
#include "config.h"
#include "matrix.h"
#include "anim_control.h"
#include "animations.h"

WebServer server(80);

// ---------- Web UI ----------
const char PAGE_HEAD[] PROGMEM = R"HTML(
<!DOCTYPE html><html><head>
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>LED Matrix</title>
<link rel="icon" href="data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 64 64'%3E%3Crect width='64' height='64' rx='10' fill='rgb(17,17,17)'/%3E%3Crect x='4' y='4' width='12' height='12' rx='3' fill='rgb(255,0,0)'/%3E%3Crect x='19' y='4' width='12' height='12' rx='3' fill='rgb(255,186,0)'/%3E%3Crect x='34' y='4' width='12' height='12' rx='3' fill='rgb(138,255,0)'/%3E%3Crect x='49' y='4' width='12' height='12' rx='3' fill='rgb(0,255,47)'/%3E%3Crect x='4' y='19' width='12' height='12' rx='3' fill='rgb(255,186,0)'/%3E%3Crect x='19' y='19' width='12' height='12' rx='3' fill='rgb(138,255,0)'/%3E%3Crect x='34' y='19' width='12' height='12' rx='3' fill='rgb(0,255,47)'/%3E%3Crect x='49' y='19' width='12' height='12' rx='3' fill='rgb(0,255,233)'/%3E%3Crect x='4' y='34' width='12' height='12' rx='3' fill='rgb(138,255,0)'/%3E%3Crect x='19' y='34' width='12' height='12' rx='3' fill='rgb(0,255,47)'/%3E%3Crect x='34' y='34' width='12' height='12' rx='3' fill='rgb(0,255,233)'/%3E%3Crect x='49' y='34' width='12' height='12' rx='3' fill='rgb(0,91,255)'/%3E%3Crect x='4' y='49' width='12' height='12' rx='3' fill='rgb(0,255,47)'/%3E%3Crect x='19' y='49' width='12' height='12' rx='3' fill='rgb(0,255,233)'/%3E%3Crect x='34' y='49' width='12' height='12' rx='3' fill='rgb(0,91,255)'/%3E%3Crect x='49' y='49' width='12' height='12' rx='3' fill='rgb(95,0,255)'/%3E%3C/svg%3E">
<style>
  body{font-family:system-ui,sans-serif;background:#111;color:#eee;text-align:center;margin:0;padding:20px}
  h1{font-size:1.4em}
  button{display:block;width:100%;max-width:320px;margin:10px auto;padding:16px;font-size:1.1em;
         border:0;border-radius:10px;background:#2a2a2a;color:#eee}
  button.active{background:#0a84ff}
  button.off{background:#5a1f1f}
  input[type=range]{width:90%;max-width:320px}
  input[type=color]{-webkit-appearance:none;appearance:none;width:90%;max-width:320px;height:48px;
                    border:0;border-radius:10px;padding:0;background:none}
  input[type=color]::-webkit-color-swatch-wrapper{padding:0}
  input[type=color]::-webkit-color-swatch{border:0;border-radius:10px}
  input[type=color]::-moz-color-swatch{border:0;border-radius:10px}
  .sw{display:inline-block;width:40px;height:40px;border-radius:50%;margin:5px;line-height:40px;
      font-weight:bold;cursor:pointer;border:2px solid #333}
</style></head><body>
<h1>LED Matrix Control</h1>
<div id="btns">
)HTML";

const char PAGE_TAIL[] PROGMEM = R"HTML(
<button class="off" onclick="setAnim(-1,this)">Off</button>
</div>
<h2 style="font-size:1.1em">Solid colour</h2>
<input type="color" id="col" value="#ff7800" oninput="hexColor(this.value)">
<div id="sw"></div>
<div id="fadebox" style="display:none">
<p>Fade time: <span id="fv"></span> s</p>
<input type="range" min="5" max="100" id="fs" oninput="setFade(this.value)">
</div>
<p>Brightness: <span id="bv"></span>%</p>
<input type="range" min="1" max="100" id="br" oninput="setBright(this.value)">
<p><a href="/update" style="color:#777">Firmware update</a></p>
<script>
function setAnim(n,el){
  fetch('/set?anim='+n);
  document.querySelectorAll('button').forEach(b=>b.classList.remove('active'));
  if(n>=0) el.classList.add('active');
  fadeVis(n>=0?el.textContent:'');
}
function markSolid(){
  document.querySelectorAll('#btns button').forEach(b=>b.classList.toggle('active',b.textContent==='Solid Colour'));
  fadeVis('');
}
function setColor(r,g,b,w){fetch('/color?r='+r+'&g='+g+'&b='+b+'&w='+w);markSolid();}
let ct;
function hexColor(h){
  clearTimeout(ct);
  ct=setTimeout(()=>{const n=parseInt(h.slice(1),16);setColor(n>>16&255,n>>8&255,n&255,0);},60);
}
[[255,0,0],[255,120,0],[255,220,0],[0,255,0],[0,255,255],[0,0,255],[160,0,255],[255,0,120],[255,255,255]]
.forEach(c=>{
  const d=document.createElement('span');d.className='sw';d.style.background='rgb('+c+')';
  d.onclick=()=>setColor(c[0],c[1],c[2],0);document.getElementById('sw').appendChild(d);
});
function fadeVis(name){
  document.getElementById('fadebox').style.display=(name==='Colour Fade')?'block':'none';
}
let ft;
function setFade(v){
  document.getElementById('fv').textContent=(v/10).toFixed(1);
  clearTimeout(ft);
  ft=setTimeout(()=>fetch('/fade?ms='+(v*100)),100);
}
let t;
function setBright(v){
  document.getElementById('bv').textContent=v;
  clearTimeout(t);
  t=setTimeout(()=>fetch('/brightness?v='+Math.max(1,Math.round(v*255/100))),100);
}
fetch('/state').then(r=>r.json()).then(s=>{
  const pct=Math.max(1,Math.round(s.brightness*100/255));
  document.getElementById('br').value=pct;
  if(s.color)document.getElementById('col').value=s.color;
  document.getElementById('bv').textContent=pct;
  if(s.fade){
    document.getElementById('fs').value=s.fade/100;
    document.getElementById('fv').textContent=(s.fade/1000).toFixed(1);
  }
  const b=document.querySelectorAll('#btns button');
  if(s.anim>=0 && b[s.anim]){ b[s.anim].classList.add('active'); fadeVis(b[s.anim].textContent); }
});
</script></body></html>
)HTML";

void handleRoot() {
  String html = FPSTR(PAGE_HEAD);
  for (int i = 0; i < NUM_ANIMS; i++) {
    html += "<button onclick=\"setAnim(" + String(i) + ",this)\">";
    html += animations[i].name;
    html += "</button>\n";
  }
  html += FPSTR(PAGE_TAIL);
  server.send(200, "text/html", html);
}

void handleSet() {
  if (server.hasArg("anim")) {
    selectAnimation(server.arg("anim").toInt());
  }
  server.send(200, "text/plain", "ok");
}

void handleBrightness() {
  if (server.hasArg("v")) {
    int v = constrain(server.arg("v").toInt(), 1, 255);
    strip.setBrightness(v);
    settingsChanged();
  }
  server.send(200, "text/plain", "ok");
}

void handleColor() {
  solidR = constrain(server.arg("r").toInt(), 0, 255);
  solidG = constrain(server.arg("g").toInt(), 0, 255);
  solidB = constrain(server.arg("b").toInt(), 0, 255);
  solidW = constrain(server.arg("w").toInt(), 0, 255);
  settingsChanged();
  for (int i = 0; i < NUM_ANIMS; i++) {          // switch to the Solid Colour mode
    if (strcmp(animations[i].name, "Solid Colour") == 0) selectAnimation(i);
  }
  server.send(200, "text/plain", "ok");
}

void handleFade() {
  fadeMs = constrain(server.arg("ms").toInt(), 300, 15000);
  settingsChanged();
  server.send(200, "text/plain", "ok");
}

void handleState() {
  char hex[8];
  snprintf(hex, sizeof(hex), "#%02x%02x%02x", solidR, solidG, solidB);
  String json = "{\"anim\":" + String((int)currentAnim) +
                ",\"brightness\":" + String(strip.getBrightness()) +
                ",\"color\":\"" + String(hex) + "\"" +
                ",\"fade\":" + String((int)fadeMs) + "}";
  server.send(200, "application/json", json);
}

void webRegisterRoutes() {
  server.on("/", handleRoot);
  server.on("/set", handleSet);
  server.on("/brightness", handleBrightness);
  server.on("/state", handleState);
  server.on("/color", handleColor);
  server.on("/fade", handleFade);
}

void webStart() { server.begin(); }
void webLoop()  { server.handleClient(); }
