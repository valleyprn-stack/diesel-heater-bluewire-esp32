// ============================================================================
//  SHEDLYNK - SD card files over WiFi:  http://shedlynk.local/files
//  list / download / upload / new folder / delete, and "reload" so new art shows
//  without a restart. Everything stays inside the card; ".." is refused.
// ============================================================================
#pragma once
#include "ui_anim.h"

void smReloadArt();     // ui.h

bool sdPathOk(const String &p) {
    return p.length() > 0 && p.length() < 200 && p[0] == '/' && p.indexOf("..") < 0 && p.indexOf('\\') < 0 && p.indexOf("//") < 0;
}
String jsonQ(const String &s) { String o = "\""; for (char c : s) { if (c == '"' || c == '\\') o += '\\'; if ((uint8_t)c >= 0x20) o += c; } return o + "\""; }

void hSdList() {
    if (!smSdOk) { server.send(503, "text/plain", "No SD card"); return; }
    String dir = server.hasArg("dir") ? server.arg("dir") : String("/");
    if (!sdPathOk(dir)) { server.send(400, "text/plain", "bad path"); return; }
    File d = SD_MMC.open(dir);
    if (!d || !d.isDirectory()) { server.send(404, "text/plain", "not a folder"); return; }
    String j = "{\"dir\":" + jsonQ(dir) + ",\"total\":" + String((double)SD_MMC.totalBytes(), 0) + ",\"used\":" + String((double)SD_MMC.usedBytes(), 0) + ",\"items\":[";
    bool first = true; int count = 0;
    for (File f = d.openNextFile(); f && count < 400; f = d.openNextFile(), count++) {
        String n = f.name(); int sl = n.lastIndexOf('/'); if (sl >= 0) n = n.substring(sl + 1);
        if (!first) j += ','; first = false;
        j += "{\"n\":" + jsonQ(n) + ",\"d\":" + (f.isDirectory() ? "1" : "0") + ",\"s\":" + String((uint32_t)f.size()) + "}";
        f.close();
        if ((count & 15) == 0) esp_task_wdt_reset();
    }
    d.close();
    server.send(200, "application/json", j + "]}");
}
void hSdGet() {
    String p = server.arg("path");
    if (!smSdOk || !sdPathOk(p)) { server.send(400, "text/plain", "bad path"); return; }
    File f = SD_MMC.open(p, FILE_READ);
    if (!f || f.isDirectory()) { server.send(404, "text/plain", "no such file"); return; }
    String n = p.substring(p.lastIndexOf('/') + 1);
    server.sendHeader("Content-Disposition", "attachment; filename=\"" + n + "\"");
    server.streamFile(f, "application/octet-stream");
    f.close();
}
bool sdRmTree(const String &p, int depth) {
    File f = SD_MMC.open(p);
    if (!f) return false;
    if (!f.isDirectory()) { f.close(); return SD_MMC.remove(p); }
    if (depth > 6) { f.close(); return false; }
    for (File c = f.openNextFile(); c; c = f.openNextFile()) {
        String n = c.name(); int sl = n.lastIndexOf('/'); if (sl >= 0) n = n.substring(sl + 1);
        c.close(); esp_task_wdt_reset();
        if (!sdRmTree(p + "/" + n, depth + 1)) { f.close(); return false; }
    }
    f.close();
    return SD_MMC.rmdir(p);
}
void hSdDel() {
    String p = server.arg("path");
    if (!smSdOk || !sdPathOk(p) || p == "/") { server.send(400, "text/plain", "bad path"); return; }
    packBig.drop(); packSmall.drop();          // never delete a file we're reading
    bool ok = sdRmTree(p, 0);
    addLog("  (web) SD delete " + p + (ok ? "" : " - FAILED"));
    server.send(ok ? 200 : 500, "text/plain", ok ? "deleted" : "couldn't delete");
}
void hSdMkdir() {
    String p = server.arg("path");
    if (!smSdOk || !sdPathOk(p)) { server.send(400, "text/plain", "bad path"); return; }
    server.send(SD_MMC.mkdir(p) ? 200 : 500, "text/plain", "ok");
}
File upFile; String upPath; bool upOk = false; uint32_t upBytes = 0;
void hSdUploadData() {
    HTTPUpload &u = server.upload();
    if (u.status == UPLOAD_FILE_START) {
        String dir = server.arg("dir"); if (!dir.length()) dir = "/";
        String fn = u.filename; int sl = max(fn.lastIndexOf('/'), fn.lastIndexOf('\\')); if (sl >= 0) fn = fn.substring(sl + 1);
        upPath = (dir.endsWith("/") ? dir : dir + "/") + fn;
        upOk = smSdOk && sdPathOk(upPath) && fn.length();
        upBytes = 0;
        if (upOk) { packBig.drop(); packSmall.drop(); if (SD_MMC.exists(upPath)) SD_MMC.remove(upPath); upFile = SD_MMC.open(upPath, FILE_WRITE); upOk = (bool)upFile; }
    } else if (u.status == UPLOAD_FILE_WRITE) {
        if (upOk && upFile.write(u.buf, u.currentSize) != u.currentSize) upOk = false;
        upBytes += u.currentSize;
        esp_task_wdt_reset();
    } else if (u.status == UPLOAD_FILE_END) {
        if (upFile) upFile.close();
        addLog("  (web) SD upload " + upPath + " " + String(upBytes / 1024) + " KB" + (upOk ? "" : " - FAILED"));
    } else if (u.status == UPLOAD_FILE_ABORTED) {
        if (upFile) upFile.close();
        if (upPath.length()) SD_MMC.remove(upPath);
        upOk = false;
    }
}
void hSdUploadDone() { server.send(upOk ? 200 : 500, "text/plain", upOk ? "saved " + upPath : "upload failed: " + upPath); }
void hSdReload() { smReloadArt(); server.send(200, "text/plain", "reloaded: " + String(nStyles) + " styles, " + styleName(animStyle) + " " + String(animOnCard) + " of " + String(ANIM_COUNT) + " animations on the card"); }

const char FILES_PAGE[] PROGMEM = R"HTML(<!doctype html><html><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>ShedlYnk files</title><style>
body{font:15px system-ui,sans-serif;background:#06080b;color:#e6edf3;margin:0;padding:14px;max-width:760px}
h1{font-size:18px;margin:0 0 8px;letter-spacing:.08em}a{color:#3fd0e0;text-decoration:none}small{color:#8d9aa7}
table{border-collapse:collapse;width:100%;margin:10px 0}td{padding:6px 6px;border-bottom:1px solid #1a222b}
td.s{color:#8d9aa7;text-align:right;white-space:nowrap}button,input{font:inherit;padding:7px 10px;border-radius:4px;border:1px solid #2c3742;background:#10161c;color:#e6edf3;margin:2px}
button.x{color:#ff6b6b;padding:3px 8px}#msg{color:#f2a93b;min-height:1.4em}progress{width:100%}
</style></head><body><h1>ShedlYnk &middot; CARD</h1><div id="path"></div><small id="space"></small>
<table id="t"></table>
<p><input type="file" id="f" multiple> <button onclick="up()">Upload files here</button></p>
<p><input type="file" id="fd" webkitdirectory multiple> <button onclick="upd()">Upload folder here</button><br>
<small>A whole folder keeps its sub-folders. Files already here at the same size are skipped, preview GIFs are left out, and the screen reloads its art at the end.</small></p>
<p><progress id="pr" value="0" max="100" hidden></progress></p>
<p><input id="nd" placeholder="new folder name" size="16"> <button onclick="mk()">New folder</button>
<button onclick="rl()">Reload art on the screen</button></p><div id="msg"></div>
<p><small>Animations live in /shedlynk/anim. A JPEG named bg_home.jpg (480x320) in /shedlynk/theme replaces that screen's background after a reload.
<a href="/">&larr; back</a></small></p>
<script>
let dir=new URLSearchParams(location.search).get('dir')||'/shedlynk';
const $=i=>document.getElementById(i), kb=b=>b>1048576?(b/1048576).toFixed(1)+' MB':Math.ceil(b/1024)+' KB';
function say(t){$('msg').textContent=t}
function go(d){dir=d;history.replaceState(null,'','?dir='+encodeURIComponent(d));load()}
function load(){fetch('/sd/list?dir='+encodeURIComponent(dir)).then(r=>r.ok?r.json():r.text().then(t=>{throw t})).then(j=>{
 let p=j.dir.split('/').filter(x=>x),h='<a href="#" onclick="go(\'/\');return false">card</a>',acc='';
 p.forEach(x=>{acc+='/'+x;h+=' / <a href="#" onclick="go(\''+acc+'\');return false">'+x+'</a>'});$('path').innerHTML=h;
 $('space').textContent=kb(j.used)+' used of '+kb(j.total);
 let rows='';j.items.sort((a,b)=>b.d-a.d||a.n.localeCompare(b.n)).forEach(e=>{const full=(dir=='/'?'':dir)+'/'+e.n;
  rows+='<tr><td>'+(e.d?'<a href="#" onclick="go(\''+full+'\');return false">'+e.n+'/</a>':'<a href="/sd/get?path='+encodeURIComponent(full)+'">'+e.n+'</a>')+
  '</td><td class="s">'+(e.d?'':kb(e.s))+'</td><td><button class="x" onclick="del(\''+full+'\','+e.d+')">delete</button></td></tr>'});
 $('t').innerHTML=rows||'<tr><td><small>empty</small></td></tr>'}).catch(e=>say(String(e)))}
function del(p,d){if(!confirm('Delete '+p+(d?' and everything in it':'')+'?'))return;fetch('/sd/del?path='+encodeURIComponent(p),{method:'POST'}).then(r=>r.text()).then(t=>{say(t);load()})}
function mk(){const n=$('nd').value.trim();if(!n)return;fetch('/sd/mkdir?path='+encodeURIComponent((dir=='/'?'':dir)+'/'+n),{method:'POST'}).then(()=>{$('nd').value='';load()})}
function rl(){fetch('/sd/reload',{method:'POST'}).then(r=>r.text()).then(say)}
async function up(){const fs=[...$('f').files];if(!fs.length){say('Pick a file first');return}$('pr').hidden=false;
 for(const f of fs){await new Promise(res=>{const x=new XMLHttpRequest(),fd=new FormData();fd.append('f',f,f.name);
  x.upload.onprogress=e=>{$('pr').value=e.loaded/e.total*100;say('Sending '+f.name+' '+Math.round(e.loaded/e.total*100)+'%')};
  x.onload=()=>{say(x.responseText);res()};x.onerror=()=>{say('Upload failed: '+f.name);res()};
  x.open('POST','/sd/upload?dir='+encodeURIComponent(dir));x.send(fd)})}
 $('pr').hidden=true;load()}
function send(f,d,lab){return new Promise(res=>{const x=new XMLHttpRequest(),fd=new FormData();fd.append('f',f,f.name);
 x.upload.onprogress=e=>{say(lab+' '+Math.round(e.loaded/e.total*100)+'%')};x.onload=()=>res(x.status==200);x.onerror=()=>res(false);
 x.open('POST','/sd/upload?dir='+encodeURIComponent(d));x.send(fd)})}
async function upd(){
 const all=[...$('fd').files].filter(f=>{const r=f.webkitRelativePath||f.name;return !/(^|\/)preview\//i.test(r)&&!/(^|\/)\./.test(r)&&!/thumbs\.db$|desktop\.ini$/i.test(r)});
 if(!all.length){say('Pick a folder first');return}
 const base=dir=='/'?'':dir,made={},have={};let sent=0,skip=0,bad=0,i=0;$('pr').hidden=false;
 for(const f of all){i++;$('pr').value=i/all.length*100;
  const parts=(f.webkitRelativePath||f.name).split('/');parts.pop();let d=base;
  for(const p of parts){d+='/'+p;if(!made[d]){made[d]=1;await fetch('/sd/mkdir?path='+encodeURIComponent(d),{method:'POST'}).catch(()=>{})}}
  d=d||'/';
  if(!have[d]){have[d]={};try{const j=await fetch('/sd/list?dir='+encodeURIComponent(d)).then(r=>r.json());j.items.forEach(e=>{if(!e.d)have[d][e.n]=e.s})}catch(e){}}
  if(have[d][f.name]===f.size){skip++;continue}
  (await send(f,d,'Sending '+i+' of '+all.length+': '+f.name))?sent++:bad++}
 const r=await fetch('/sd/reload',{method:'POST'}).then(r=>r.text()).catch(()=>'');
 $('pr').hidden=true;say('Done: '+sent+' sent, '+skip+' already there'+(bad?', '+bad+' FAILED':'')+'. '+r);load()}
load();
</script></body></html>)HTML";

void sdWebRoutes() {
    server.on("/files", []() { server.send_P(200, "text/html", FILES_PAGE); });
    server.on("/sd/list", hSdList);
    server.on("/sd/get", hSdGet);
    server.on("/sd/del", HTTP_POST, hSdDel);
    server.on("/sd/mkdir", HTTP_POST, hSdMkdir);
    server.on("/sd/upload", HTTP_POST, hSdUploadDone, hSdUploadData);
    server.on("/sd/reload", HTTP_POST, hSdReload);
}
