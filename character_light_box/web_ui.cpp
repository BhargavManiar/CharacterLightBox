#include <WebServer.h>
#include "web_ui.h"
#include "config.h"
#include "matrix.h"
#include "anim_control.h"
#include "animations.h"
#include "schedule.h"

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
  input[type=checkbox]{width:20px;height:20px;vertical-align:middle}
  .srow{display:flex;gap:8px;justify-content:center;align-items:center;margin:8px 0}
  .srow input[type=time],.srow select{background:#2a2a2a;color:#eee;border:0;border-radius:8px;padding:10px;font-size:1.05em}
  .x{cursor:pointer;color:#d66;font-size:1.4em;padding:0 8px}
  input[type=color]{-webkit-appearance:none;appearance:none;width:90%;max-width:320px;height:48px;
                    border:0;border-radius:10px;padding:0;background:none}
  input[type=color]::-webkit-color-swatch-wrapper{padding:0}
  input[type=color]::-webkit-color-swatch{border:0;border-radius:10px}
  input[type=color]::-moz-color-swatch{border:0;border-radius:10px}
  .sw{display:inline-block;width:40px;height:40px;border-radius:50%;margin:5px;line-height:40px;
      font-weight:bold;cursor:pointer;border:2px solid #333}
  button,.sw,.x{transition:transform .12s ease,filter .12s ease,background-color .25s ease,box-shadow .3s ease;-webkit-tap-highlight-color:transparent;user-select:none}
  button:active,.sw:active{transform:scale(.95);filter:brightness(1.3)}
  .x:active{transform:scale(.8)}
  .busy{opacity:.7}
  .chk{display:inline-block;padding:6px 12px;border-radius:8px}
  @keyframes ring-ok{0%{box-shadow:0 0 0 0 rgba(48,209,88,.9)}100%{box-shadow:0 0 0 16px rgba(48,209,88,0)}}
  @keyframes ring-err{0%{box-shadow:0 0 0 0 rgba(255,69,58,.9)}100%{box-shadow:0 0 0 16px rgba(255,69,58,0)}}
  .ok{animation:ring-ok .7s ease-out}
  .err{animation:ring-err .7s ease-out}
  @media (prefers-reduced-motion:reduce){
    button,.sw,.x{transition:none}
    button:active,.sw:active,.x:active{transform:none}
    .ok{animation:none;outline:3px solid #30d158}
    .err{animation:none;outline:3px solid #ff453a}
  }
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
<h2 style="font-size:1.1em">Schedule</h2>
<label class="chk"><input type="checkbox" id="sch_en" onchange="schEnable(this.checked,this.parentElement)"> Use schedule</label>
<p id="sch_status" style="color:#aaa"></p>
<div id="sch_rows"></div>
<button onclick="schAdd(this)">+ Add a time</button>
<button onclick="schSave(this)">Save schedule</button>
<p><a href="/settings" style="color:#777">Settings</a> &middot; <a href="/update" style="color:#777">Firmware update</a></p>
<script>
function flash(el,cls){                       // brief green/red ring around an element
  if(!el||!el.classList)return;
  el.classList.remove('ok','err');void el.offsetWidth;
  el.classList.add(cls);setTimeout(()=>el.classList.remove(cls),800);
}
function ack(el,url){                         // request a URL: dim while waiting, green ring = board accepted it, red = failed
  if(el&&el.classList)el.classList.add('busy');
  return fetch(url).then(r=>{if(!r.ok)throw new Error('HTTP '+r.status);flash(el,'ok');return r;})
    .catch(()=>{flash(el,'err');loadState();return null;})
    .finally(()=>{if(el&&el.classList)el.classList.remove('busy');});
}
function setAnim(n,el){
  ack(el,'/set?anim='+n);
  document.querySelectorAll('button').forEach(b=>b.classList.remove('active'));
  if(n>=0) el.classList.add('active');
  fadeVis(n>=0?el.textContent:'');
}
function markSolid(){
  document.querySelectorAll('#btns button').forEach(b=>b.classList.toggle('active',b.textContent==='Solid Colour'));
  fadeVis('');
}
function setColor(r,g,b,w,el){ack(el,'/color?r='+r+'&g='+g+'&b='+b+'&w='+w);markSolid();}
let ct;
function hexColor(h){
  clearTimeout(ct);
  ct=setTimeout(()=>{const n=parseInt(h.slice(1),16);setColor(n>>16&255,n>>8&255,n&255,0);},60);
}
[[255,0,0],[255,120,0],[255,220,0],[0,255,0],[0,255,255],[0,0,255],[160,0,255],[255,0,120],[255,255,255]]
.forEach(c=>{
  const d=document.createElement('span');d.className='sw';d.style.background='rgb('+c+')';
  d.onclick=()=>setColor(c[0],c[1],c[2],0,d);document.getElementById('sw').appendChild(d);
});
let schEvents=[],schDirty=false;
function schRender(){
  const c=document.getElementById('sch_rows');c.innerHTML='';
  schEvents.forEach((e,i)=>{
    const r=document.createElement('div');r.className='srow';
    const t=document.createElement('input');t.type='time';t.value=e.t;
    t.onchange=()=>{schEvents[i].t=t.value;schDirty=true;};
    const s=document.createElement('select');
    [['1','Turn on'],['0','Turn off']].forEach(([v,l])=>{
      const o=document.createElement('option');o.value=v;o.textContent=l;if((e.on?'1':'0')===v)o.selected=true;s.appendChild(o);
    });
    s.onchange=()=>{schEvents[i].on=s.value==='1';schDirty=true;};
    const x=document.createElement('span');x.className='x';x.textContent='\u2715';
    x.onclick=()=>{schEvents.splice(i,1);schDirty=true;schRender();};
    r.append(t,s,x);c.appendChild(r);
  });
}
function schAdd(el){schEvents.push({t:'18:00',on:true});schDirty=true;schRender();flash(el,'ok');}
function schShow(p,full){
  document.getElementById('sch_en').checked=p.enabled;
  let t;
  if(!p.synced) t='Waiting for the time from the internet...';
  else {
    t='Time now: '+p.now;
    if(!p.enabled) t+=' (schedule is off)';
    else if(p.state===1) t+=' - should be on';
    else if(p.state===0) t+=' - should be off';
    else t+=' - add some times below';
  }
  document.getElementById('sch_status').textContent=t;
  if(full||!schDirty){schEvents=p.events;schDirty=false;schRender();}
}
function schLoad(full){fetch('/schedule').then(r=>r.json()).then(p=>schShow(p,full)).catch(()=>{});}
function schEnable(on,el){ack(el,'/schedule?en='+(on?1:0)).then(r=>r?r.json():null).then(p=>{if(p)schShow(p,false);});}
function schSave(el){
  const ev=schEvents.filter(e=>/^\d\d:\d\d$/.test(e.t)).map(e=>e.t.replace(':','')+':'+(e.on?1:0)).join(',');
  ack(el,'/schedule?save=1&ev='+encodeURIComponent(ev)).then(r=>r?r.json():null).then(p=>{if(p){schDirty=false;schShow(p,true);}});
}
schLoad(true);setInterval(()=>schLoad(false),10000);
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
function loadState(){fetch('/state').then(r=>r.json()).then(s=>{
  const pct=Math.max(1,Math.round(s.brightness*100/255));
  document.getElementById('br').value=pct;
  if(s.color)document.getElementById('col').value=s.color;
  document.getElementById('bv').textContent=pct;
  if(s.fade){
    document.getElementById('fs').value=s.fade/100;
    document.getElementById('fv').textContent=(s.fade/1000).toFixed(1);
  }
  const b=document.querySelectorAll('#btns button');
  b.forEach(x=>x.classList.remove('active'));
  if(s.anim>=0 && b[s.anim]){ b[s.anim].classList.add('active'); fadeVis(b[s.anim].textContent); }
}).catch(()=>{});}
loadState();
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

void handleSchedule() {
  if (server.hasArg("en")) scheduleSetEnabled(server.arg("en").toInt() != 0);

  if (server.hasArg("save")) {                    // ev=HHMM:A,HHMM:A,...  (A: 1 = on, 0 = off)
    ScheduleEvent ev[SCHEDULE_MAX_EVENTS];
    int n = 0;
    String s = server.arg("ev");
    int pos = 0;
    while (pos < (int)s.length() && n < SCHEDULE_MAX_EVENTS) {
      int comma = s.indexOf(',', pos);
      if (comma < 0) comma = s.length();
      String tok = s.substring(pos, comma);
      if (tok.length() >= 6 && tok[4] == ':') {
        int hhmm = tok.substring(0, 4).toInt();
        int h = hhmm / 100, m = hhmm % 100;
        if (h < 24 && m < 60) {
          ev[n].minute = h * 60 + m;
          ev[n].on = tok[5] == '1';
          n++;
        }
      }
      pos = comma + 1;
    }
    scheduleSetEvents(ev, n);
  }

  ScheduleEvent ev[SCHEDULE_MAX_EVENTS];
  int n = scheduleGetEvents(ev);
  int now = 0;
  bool synced = scheduleNowMinute(now);
  char buf[48];
  String json = String("{\"synced\":") + (synced ? "true" : "false") +
                ",\"enabled\":" + (scheduleEnabled() ? "true" : "false") +
                ",\"state\":" + String(scheduleDesiredState());
  snprintf(buf, sizeof(buf), ",\"now\":\"%02d:%02d\",\"events\":[", now / 60, now % 60);
  json += buf;
  for (int i = 0; i < n; i++) {
    snprintf(buf, sizeof(buf), "%s{\"t\":\"%02d:%02d\",\"on\":%s}", i ? "," : "",
             ev[i].minute / 60, ev[i].minute % 60, ev[i].on ? "true" : "false");
    json += buf;
  }
  json += "]}";
  server.send(200, "application/json", json);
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
  server.on("/schedule", handleSchedule);
}

void webStart() { server.begin(); }
void webLoop()  { server.handleClient(); }
