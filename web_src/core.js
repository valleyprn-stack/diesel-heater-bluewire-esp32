/* Shed Heaters page core v2.0 - the twin page: two heaters side by side, room + auto modes, graphs, log.
Lives in window.TW (not window.H) on purpose: the v1.3 app adds its 3D model to pages that have
window.H + window.derive, and that model only knows one heater. */
(function(){
var W=window,doc=document;
function $(i){return doc.getElementById(i)}
var TW=W.TW={j:null,unit:'C',unitHold:0,hist:null,gUnit:'',fail:0,pend:{},pendT:null,tog:{},armMode:null,armUntil:0,hold:{}};
var PH={IDLE:['OFF','Standby'],START:['STARTING','Start requested'],FAN:['FAN UP','Fan spinning up'],
PREHEAT:['PREHEAT','Glow plug heating'],IGNITION:['IGNITION','Fuel on, lighting'],RUN:['RUN','Burning'],
SHUTDOWN:['SHUTDOWN','Fuel off, burning out'],CLEARING:['CLEARING','Glow plug clearing the chamber'],
PURGE:['PURGE','Fan cooling the chamber'],COOL:['COOLING','Cooling down'],FAULT:['FAULT','Stopped on a fault'],
UNK:['WAITING','Waiting for the heater']};
var HC=['#ff8c32','#3fc1c9'];          // heater 1 / heater 2 colours (graph, balance bar)
var FONT='system-ui,-apple-system,"Segoe UI",Roboto,sans-serif';
var css=':root{--bg:#0d1117;--panel:#161c24;--line:#2a323d;--fg:#e8edf2;--fg2:#c5cdd6;--dim:#9aa3ad;--acc:#ff8c32;--accFg:#1a0b00;'+
'--warn:#ffb000;--warnBg:#2e2306;--warnFg:#ffe0a0;--bad:#ff5a4d;--badBg:#3a1210;--badFg:#ffc4be;--logBg:#0a0e13;--logFg:#a9b4c0;'+
'--gLine:#ffb347;--gRun:#ff8c32;--gCool:#4aa8e8;--grid:#232a33;--h1:'+HC[0]+';--h2:'+HC[1]+';color-scheme:dark}'+
'body{margin:0;background:var(--bg);color:var(--fg);font-family:'+FONT+'}'+
'.wrap{max-width:560px;margin:0 auto;padding:14px;box-sizing:border-box;display:flex;flex-direction:column;gap:12px}'+
'.c-top{display:flex;justify-content:space-between;align-items:center;gap:8px}'+
'.c-top h1{margin:0;font-size:20px;font-weight:700;white-space:nowrap}'+
'.c-sub{font-size:12px;color:var(--dim);margin-top:2px}'+
'.c-seg{display:flex;background:var(--panel);border:1px solid var(--line);border-radius:10px;overflow:hidden}'+
'.c-seg button{padding:8px 11px;border:0;font-size:15px;font-weight:700;background:transparent;color:var(--dim);cursor:pointer}'+
'.c-seg button.sel{background:var(--acc);color:var(--accFg)}'+
'.c-alert{display:none;gap:10px;align-items:flex-start;border-radius:12px;padding:10px 12px;font-size:14px;font-weight:600;line-height:1.35;border:1px solid}'+
'.c-alert svg{flex:none;margin-top:1px}.c-alert .c-atx{flex:1}'+
'.c-keep{display:none;flex:none;align-self:center;border:0;border-radius:9px;padding:8px 12px;font:800 14px '+FONT+';background:var(--warn);color:#1a1200;cursor:pointer}'+
'.c-alert.warn{display:flex;background:var(--warnBg);border-color:var(--warn);color:var(--warnFg)}'+
'.c-alert.bad{display:flex;background:var(--badBg);border-color:var(--bad);color:var(--badFg)}'+
'.c-toast{display:none;font-size:13px;font-weight:600;color:var(--warnFg);background:var(--warnBg);border:1px solid var(--warn);border-radius:10px;padding:8px 10px}'+
'.c-toast.on{display:block}'+
// ---- the two heater cards ----
'.tw{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:8px}'+
'@media (max-width:330px){.tw{grid-template-columns:1fr}}'+
'.hc{background:var(--panel);border:1px solid var(--line);border-radius:14px;padding:10px 9px;display:flex;flex-direction:column;gap:7px;min-width:0;position:relative}'+
'.hc.lead{border-color:#6b3f17}.hc.helper{border-color:#1c4a5c}'+
'.hc-top{display:flex;justify-content:space-between;align-items:center;gap:4px;min-height:20px}'+
'.hc-name{display:flex;align-items:center;gap:6px;font-size:12px;font-weight:800;letter-spacing:.12em;color:var(--fg2)}'+
'.hc-name i{width:9px;height:9px;border-radius:3px;display:inline-block}'+
'.hc-role{display:none;font-size:10px;font-weight:800;letter-spacing:.08em;padding:3px 7px;border-radius:999px;white-space:nowrap}'+
'.hc-role.lead{display:inline-block;background:#2b1a0b;color:#ffb37a}.hc-role.helper{display:inline-block;background:#0b2a3d;color:#8fd3ff}'+
'.hc-t{display:flex;align-items:baseline;gap:2px;white-space:nowrap}'+
'.hc-t b{font-size:32px;font-weight:800;line-height:1;font-variant-numeric:tabular-nums;color:#f4f6f8}'+
'.hc-t small{font-size:15px;font-weight:700;color:var(--gLine)}'+
'.hc-t span{font-size:11px;color:var(--dim);margin-left:4px}'+
'.hc-chip{align-self:flex-start;padding:4px 9px;border-radius:999px;font-size:11px;font-weight:800;letter-spacing:.06em;white-space:nowrap;max-width:100%;overflow:hidden;text-overflow:ellipsis;box-sizing:border-box}'+
'.hc-desc{font-size:12px;color:var(--dim);min-height:15px;line-height:1.3}'+
'.hc-bar{height:6px;border-radius:3px;background:#1a2029;overflow:hidden}.hc-bar div{height:6px;border-radius:3px;width:0;transition:width .4s}'+
'.hc-ind{display:flex;gap:4px}'+
'.hc-ind span{flex:1;min-width:0;display:flex;align-items:center;justify-content:center;gap:4px;font-size:10px;font-weight:700;color:#6b7683;border:1px solid #222a35;border-radius:8px;padding:5px 1px;background:#10151c;white-space:nowrap}'+
'.hc-ind span i{flex:none;width:7px;height:7px;border-radius:50%;background:#3a4452}'+
'.hc-ind span.on{color:#e8edf2;border-color:var(--c)}.hc-ind span.on i{background:var(--c);box-shadow:0 0 6px var(--c)}'+
'.hc-pend{display:none;font-size:12px;font-weight:600;color:var(--warnFg);background:var(--warnBg);border:1px solid var(--warn);border-radius:9px;padding:6px 8px;line-height:1.3}'+
'.hc-pend.on{display:block}'+
'.hc-main{height:48px;border-radius:12px;border:0;font:800 15px '+FONT+';letter-spacing:.05em;display:flex;align-items:center;justify-content:center;gap:7px;cursor:pointer;padding:0 4px}'+
'.hc-main:disabled{cursor:default}'+
'.hc-lv{display:flex;align-items:center;gap:5px}'+
'.hc-lv button{flex:none;width:42px;height:40px;border-radius:10px;border:1px solid var(--line);background:var(--bg);color:var(--fg);font-size:22px;font-weight:700;cursor:pointer;padding:0}'+
'.hc-lv button:disabled{opacity:.3;cursor:default}'+
'.hc-lvm{flex:1;min-width:0;display:flex;flex-direction:column;align-items:center;gap:3px}'+
'.hc-bars{display:flex;align-items:flex-end;gap:3px;height:22px}'+
'.hc-bars i{width:7px;border-radius:2px;background:#2a323d}.hc-bars i.on{background:var(--acc)}'+
'.hc-lvt{font-size:11px;font-weight:800;color:var(--dim);letter-spacing:.06em}'+
'.hc-st{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:4px;font-size:9px;color:var(--dim);text-transform:uppercase;letter-spacing:.06em;font-weight:700;border-top:1px solid var(--line);padding-top:7px}'+
'.hc-st b{display:block;margin-top:2px;font-size:13px;color:var(--fg);letter-spacing:0;text-transform:none;font-variant-numeric:tabular-nums;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}'+
'.hc-g{font-size:11px;color:var(--dim);line-height:1.3}.hc-g:empty{display:none}'+
'.hc-nc{display:none;position:absolute;left:8px;right:8px;top:44px;background:#10151cee;border:1px dashed #3a4452;border-radius:10px;padding:10px;font-size:12px;line-height:1.4;color:var(--fg2);z-index:2}'+
'.hc-nc b{display:block;color:var(--fg);font-size:13px;margin-bottom:3px}'+
'.hc.nc .hc-nc{display:block}.hc.nc>*:not(.hc-top):not(.hc-nc){opacity:.22;pointer-events:none}'+
// ---- cutaway (one per heater, so it's all classes) ----
'svg.cut{width:100%;height:auto;display:block}'+
'.ln{fill:none;stroke:currentColor;stroke-width:2.2;stroke-linecap:round;stroke-linejoin:round}'+
'.fuel{fill:none;stroke:#7a6420;stroke-width:3;stroke-linecap:round;stroke-linejoin:round}'+
'.pipe{fill:none;stroke:#4b5563;stroke-width:9;stroke-linecap:round;stroke-linejoin:round}'+
'.plabel{font:700 10px '+FONT+';letter-spacing:.12em;fill:#9aa3ad;text-anchor:middle}'+
'.fin{fill:var(--heat,#2a313c);transition:fill 1s}.wall{stroke:var(--heat,#2a313c);transition:stroke 1s}'+
'.hot{stroke:var(--hot,#4b5563)}.blade{fill:#3a4452}.fan-on .blade{fill:#8fa3b8}'+
'.fan{transform-box:fill-box;transform-origin:center}.fan-on .fan{animation:spin var(--fd,1s) linear infinite}'+
'.air{opacity:.15}.fan-on .air{opacity:1}.fan-on .air path{animation:drift 1.1s linear infinite}'+
'.flm{opacity:0;transform-origin:130px 120px;transition:transform .6s,opacity .4s}.burn .flm{opacity:1}'+
'.flk,.flk2{transform-origin:130px 120px}.burn .flk{animation:flk .22s ease-in-out infinite alternate}.burn .flk2{animation:flk2 .17s ease-in-out infinite alternate}'+
'.halo{opacity:0}.glow-on .halo{animation:pulse 1.1s ease-in-out infinite}'+
'.tip{fill:#3a3f47}.glow-on .tip{fill:#ffe2b0}'+
'.drops{opacity:0}.pump-on .drops{opacity:1}.pump-on .drop{animation:drip .8s linear infinite}'+
'.pled{fill:#3a3f47}.pump-on .pled{fill:#ffcc33;animation:blink .7s steps(1) infinite}'+
'.shimg{opacity:0}.shim .shimg{opacity:1}.shim .shimg path{animation:rise 1.4s ease-out infinite}'+
'@keyframes spin{to{transform:rotate(360deg)}}@keyframes flk{from{transform:scale(1,1)}to{transform:scale(1.05,.86)}}'+
'@keyframes flk2{from{transform:scale(.94,1.06)}to{transform:scale(1.04,.92)}}@keyframes pulse{0%,100%{opacity:.35}50%{opacity:.7}}'+
'@keyframes blink{50%{opacity:.2}}@keyframes drift{from{transform:translateX(-5px);opacity:0}30%{opacity:1}to{transform:translateX(6px);opacity:0}}'+
'@keyframes drip{from{transform:translateX(-8px);opacity:0}25%{opacity:1}to{transform:translateX(10px);opacity:0}}'+
'@keyframes rise{from{transform:translateY(4px);opacity:0}40%{opacity:.8}to{transform:translateY(-10px);opacity:0}}'+
// ---- room / modes / settings (as v1.9.5) ----
'.c-common{display:flex;flex-direction:column;gap:12px}'+
'.c-card{background:var(--panel);border:1px solid var(--line);border-radius:12px;padding:10px 12px}'+
'.c-gh{display:flex;justify-content:space-between;align-items:baseline;font-size:12px;font-weight:700;letter-spacing:.06em;color:var(--dim);text-transform:uppercase}'+
'.c-gh b{color:var(--fg);font-weight:700;letter-spacing:0;text-transform:none}'+
'#cGraph{width:100%;height:auto;display:block;margin-top:6px;touch-action:pan-y}'+
'.g-grid{stroke:var(--grid);stroke-width:1}.g-ax{font:600 10px '+FONT+';fill:var(--dim)}'+
'.g-line{fill:none;stroke-width:2;stroke-linejoin:round;stroke-linecap:round}'+
'.g-x{stroke:var(--dim);stroke-width:1;stroke-dasharray:3 3}.g-dot{stroke:var(--panel);stroke-width:2}'+
'.g-tip{font:700 11px '+FONT+';fill:var(--fg)}.g-empty{font:600 12px '+FONT+';fill:var(--dim)}'+
'.c-leg{display:flex;flex-wrap:wrap;gap:4px 12px;align-items:center;margin-top:6px;font-size:11px;color:var(--dim)}'+
'.c-leg i{display:inline-block;width:12px;height:5px;border-radius:2px;margin-right:4px;vertical-align:middle}'+
'.c-btn.c-hist{display:flex;align-items:center;justify-content:center;box-sizing:border-box;text-decoration:none;font-weight:700;color:var(--acc)}'+
'.c-btn{height:40px;border-radius:10px;border:1px solid var(--line);background:var(--panel);color:var(--fg2);font-size:13px;cursor:pointer;width:100%}'+
'.c-log{background:var(--logBg);border:1px solid var(--line);border-radius:12px;padding:10px 12px;font-family:ui-monospace,"SF Mono",Menlo,Consolas,monospace;font-size:12px;line-height:1.45;color:var(--logFg);white-space:pre-wrap;max-height:200px;overflow-y:auto}'+
'.c-th{display:flex;flex-direction:column;gap:10px}'+
'.c-thh{display:flex;justify-content:space-between;align-items:flex-end;gap:8px}'+
'.c-k{display:block;font-size:11px;font-weight:700;letter-spacing:.1em;color:var(--dim);text-transform:uppercase}'+
'.c-room{font-size:34px;font-weight:800;line-height:1.05;font-variant-numeric:tabular-nums;color:var(--fg)}'+
'.c-room small{font-size:16px;font-weight:700;color:var(--dim);margin-left:2px}'+
'.c-rh{font-size:13px;font-weight:700;color:var(--dim);text-align:right}'+
'.c-mode{display:grid;grid-template-columns:repeat(3,minmax(0,1fr))}.c-mode button{padding:9px 4px;font-size:13px}'+
'.c-mode button.arm{background:var(--warn);color:#1a1200}'+
'.c-tmsg{font-size:13px;font-weight:600;color:var(--fg2);min-height:17px}.c-tmsg:empty{min-height:0}'+
'.c-dual{font-size:13px;font-weight:600;color:#8fd3ff}.c-dual:empty{display:none}'+
'.c-tset{display:flex;flex-direction:column;gap:8px}'+
'.c-row{display:flex;justify-content:space-between;align-items:center;gap:8px;font-size:14px;color:var(--fg2)}'+
'.c-row small{display:block;font-size:11px;color:var(--dim)}'+
'.c-step{display:flex;align-items:center;gap:6px}'+
'.c-step button{width:38px;height:36px;border-radius:9px;border:1px solid var(--line);background:var(--bg);color:var(--fg);font-size:20px;font-weight:700;cursor:pointer;padding:0}'+
'.c-step b{min-width:64px;text-align:center;font-size:18px;font-variant-numeric:tabular-nums;color:var(--fg)}'+
'.c-more summary{cursor:pointer;font-size:13px;font-weight:700;color:var(--dim);padding:4px 0}.c-more[open] summary{margin-bottom:8px}'+
'.c-tog{-webkit-appearance:none;appearance:none;flex:none;width:46px;height:28px;margin:0;border-radius:14px;background:var(--line);position:relative;cursor:pointer;transition:background .15s}'+
'.c-tog::before{content:"";position:absolute;top:3px;left:3px;width:22px;height:22px;border-radius:50%;background:var(--fg2);transition:transform .15s,background .15s}'+
'.c-tog:checked{background:var(--acc)}.c-tog:checked::before{transform:translateX(18px);background:#fff}'+
'.c-tog:focus-visible{outline:2px solid var(--acc);outline-offset:2px}'+
'.c-sh{font-size:11px;font-weight:800;letter-spacing:.08em;text-transform:uppercase;color:var(--dim);border-top:1px solid var(--line);padding-top:8px;margin-top:2px}'+
'.c-row.dis{opacity:.45}.c-hiv{font-size:18px;color:var(--fg)}'+
'#rGraph{width:100%;height:auto;display:block;margin-top:4px}'+
'.g-sp{stroke:var(--acc);stroke-width:1.5;stroke-dasharray:5 4}.g-spl{font:700 10px '+FONT+';fill:var(--acc)}'+
'.g-room{fill:none;stroke:var(--fg2);stroke-width:2;stroke-linejoin:round;stroke-linecap:round}'+
'.c-bal{display:flex;height:10px;border-radius:5px;overflow:hidden;background:#10151c;margin:8px 0 6px}.c-bal div{height:100%}'+
'.c-balt{display:flex;justify-content:space-between;gap:8px;font-size:12px;color:var(--fg2);font-variant-numeric:tabular-nums}'+
'.c-balt span i{display:inline-block;width:8px;height:8px;border-radius:2px;margin-right:5px}'+
'@media (prefers-reduced-motion:reduce){*{animation:none!important;transition:none!important}}';
var st=doc.createElement('style');st.textContent=css;doc.head.insertBefore(st,doc.head.firstChild);
// ---------------------------------------------------------------- heater card markup
function cut(){
var fins='';[120,135,172,187,202,217,232,247,262,277].forEach(function(x){fins+='<rect class="fin" x="'+x+'" y="44" width="7" height="28" rx="2"/>'});
var blade='<path class="blade" d="M60 120C55 108 58 94 66 89C69 99 67 111 60 120Z"';
return '<svg class="cut" viewBox="0 0 358 240" role="img" aria-label="Heater cutaway">'+fins+
'<rect x="14" y="70" width="320" height="100" rx="50" fill="#121820" stroke="#3a4452" stroke-width="2"/>'+
'<rect x="104" y="82" width="190" height="76" rx="38" fill="#0e1319" stroke="#2a323d" stroke-width="2"/>'+
'<rect class="wall" x="116" y="92" width="166" height="56" rx="28" fill="#07090c" stroke-width="3"/>'+
'<rect x="118" y="112" width="12" height="16" rx="3" fill="#4b5563"/>'+
'<g class="flm"><g class="flk"><path d="M130 120C152 99 200 101 262 120C200 139 152 141 130 120Z" fill="#ff6a13"/><path d="M131 120C150 106 186 108 230 120C186 132 150 134 131 120Z" fill="#ffa531"/></g>'+
'<g class="flk2"><path d="M132 120C146 112 166 114 190 120C166 126 146 128 132 120Z" fill="#fff1b8"/></g></g>'+
'<circle class="halo" cx="155" cy="99" r="15" fill="#ff7a1a"/>'+
'<rect x="146" y="54" width="18" height="10" rx="2" fill="#7a8594"/><rect x="151" y="62" width="8" height="33" fill="#5d6673"/>'+
'<circle class="tip" cx="155" cy="99" r="5"/><text x="155" y="36" class="plabel">GLOW PLUG</text>'+
'<circle cx="60" cy="120" r="36" fill="#0b0f14" stroke="#3a4452" stroke-width="2"/>'+
'<g class="fan"><circle cx="60" cy="120" r="31" fill="none"/>'+blade+'/>'+blade+' transform="rotate(90 60 120)"/>'+blade+' transform="rotate(180 60 120)"/>'+blade+' transform="rotate(270 60 120)"/></g>'+
'<circle cx="60" cy="120" r="6" fill="#2a323d" stroke="#4b5563" stroke-width="1.5"/>'+
'<g class="air" style="color:#6cc4ff"><path class="ln" d="M1 104h10M7 100l4 4-4 4"/><path class="ln" style="animation-delay:.35s" d="M1 120h10M7 116l4 4-4 4"/><path class="ln" style="animation-delay:.7s" d="M1 136h10M7 132l4 4-4 4"/></g>'+
'<g class="air"><path class="ln hot" d="M339 104h10M345 100l4 4-4 4"/><path class="ln hot" style="animation-delay:.35s" d="M339 120h10M345 116l4 4-4 4"/><path class="ln hot" style="animation-delay:.7s" d="M339 136h10M345 132l4 4-4 4"/></g>'+
'<path class="fuel" d="M102 203H124V128"/>'+
'<g class="drops"><circle class="drop" cx="110" cy="203" r="3" fill="#e8c547"/><circle class="drop" cx="110" cy="203" r="3" fill="#e8c547" style="animation-delay:.27s"/><circle class="drop" cx="110" cy="203" r="3" fill="#e8c547" style="animation-delay:.53s"/></g>'+
'<rect x="52" y="188" width="50" height="30" rx="7" fill="#161c24" stroke="#3a4452" stroke-width="2"/><text x="71" y="207" class="plabel">PUMP</text><circle class="pled" cx="93" cy="196" r="3.5"/>'+
'<path class="pipe" d="M296 170V206H340"/>'+
'<g class="shimg" style="color:#9aa3ad"><path class="ln" style="stroke-width:1.5" d="M348 200q3-5 0-10q-3-5 0-10"/><path class="ln" style="stroke-width:1.5;animation-delay:.5s" d="M354 202q3-5 0-10q-3-5 0-10"/></g>'+
'</svg>';
}
var PWR='<svg viewBox="0 0 24 24" width="20" height="20" aria-hidden="true"><path class="ln" d="M12 3v8M6.3 6.8a8 8 0 1 0 11.4 0"/></svg>';
function card(n){
var p='h'+n+'_',bars='';for(var i=1;i<=6;i++)bars+='<i style="height:'+(6+i*3)+'px"></i>';
return '<div class="hc" id="'+p+'card">'+
'<div class="hc-top"><span class="hc-name"><i style="background:'+HC[n-1]+'"></i>HEATER '+n+'</span><span class="hc-role" id="'+p+'role"></span></div>'+
'<div class="hc-nc" id="'+p+'nc"></div>'+
'<div class="hc-t"><b id="'+p+'t">--</b><small id="'+p+'u">&deg;C</small><span>chamber</span></div>'+
'<div class="hc-bar"><div id="'+p+'bar"></div></div>'+
'<span class="hc-chip" id="'+p+'chip" style="background:#1c232d;color:#cdd5df">...</span>'+
'<div class="hc-desc" id="'+p+'desc"></div>'+
'<div id="'+p+'cut">'+cut()+'</div>'+
'<div class="hc-ind"><span id="'+p+'fan" style="--c:#6cc4ff"><i></i>Fan</span><span id="'+p+'glow" style="--c:#ff9a3c"><i></i>Glow</span><span id="'+p+'pump" style="--c:#e8c547"><i></i>Fuel</span></div>'+
'<div class="hc-pend" id="'+p+'pend"></div>'+
'<button class="hc-main" id="'+p+'main" disabled style="background:#1c232d;color:#8b96a3">'+PWR+'<span id="'+p+'mt">WAITING</span></button>'+
'<div class="hc-lv"><button id="'+p+'dn" aria-label="Heater '+n+' level down">&minus;</button><div class="hc-lvm"><div class="hc-bars" id="'+p+'bars">'+bars+'</div><span class="hc-lvt" id="'+p+'lvt">LEVEL -</span></div>'+
'<button id="'+p+'up" aria-label="Heater '+n+' level up">+</button></div>'+
'<div class="hc-st"><div>This run<b id="'+p+'run">--</b></div><div id="'+p+'tdl">Today<b id="'+p+'today">--</b></div><div>Total<b id="'+p+'tot">--</b></div></div>'+
'</div>';
}
function build(){
var h=$('hdr');
if(h)h.innerHTML='<div class="c-top"><h1>Shed Heaters</h1>'+
'<div class="c-seg"><button id="uC" aria-label="Show Celsius">&deg;C</button><button id="uF" aria-label="Show Fahrenheit">&deg;F</button></div>'+
'</div><div class="c-sub" id="cSub">connecting...</div>';
var a=$('alert');
if(a){a.className='c-alert';a.setAttribute('role','status');
a.innerHTML='<svg viewBox="0 0 24 24" width="20" height="20" aria-hidden="true"><path d="M12 3L22 20H2Z M12 9v5 M12 17.2v.1" fill="none" stroke="currentColor" stroke-width="2.2" stroke-linecap="round" stroke-linejoin="round"/></svg><span id="cAlertT" class="c-atx"></span><button id="cKeep" class="c-keep">Keep running</button>';}
var t=$('twin');if(t){t.className='tw';t.innerHTML=card(1)+card(2)}
var c=$('common');
if(c){c.className='c-common';c.innerHTML=
'<div class="c-card c-th">'+
'<div class="c-thh"><div><span class="c-k">Room</span><div class="c-room" id="tRoom">--</div></div><div class="c-rh" id="tRh"></div></div>'+
'<div class="c-seg c-mode" id="tMode"><button data-m="manual">Manual</button><button data-m="thermo">Thermostat</button><button data-m="frost">Frost guard</button></div>'+
'<div class="c-tmsg" id="tMsg"></div>'+
'<div class="c-dual" id="tDual"></div>'+
'<div class="c-tset" id="tThermo">'+stepRow('sp','Hold the room at','')+'</div>'+
'<div class="c-tset" id="tFrost">'+stepRow('frostOn','Start when it drops to','')+stepRow('frostOff','Run until it reaches','then shut off')+stepRow('frostLvl','Run at level','low and long is easiest on the heater')+'</div>'+
'<details class="c-more"><summary>More settings</summary><div class="c-tset">'+
'<div class="c-tset" id="mDual"><div class="c-sh">Two heaters (thermostat)</div>'+
togRow('dual','Second heater on a cold start','helps until the room\'s up to temperature, then shuts off - and comes back if one heater can\'t keep up')+
stepRow('dBand','Both heaters when it\'s more than','below the setpoint')+
stepRow('dOff','Helper shuts off','below the setpoint (0 = right at it)')+
togRow('dAlt','Take turns leading','heater 1 one warm-up, heater 2 the next - even wear (frost guard too)')+
'<div class="c-row"><span>Glow plugs never on together<small>every start and stop waits until the other heater is lit at 100&deg;C, or done clearing - always on</small></span></div>'+
'</div>'+
'<div class="c-tset" id="mThermo"><div class="c-sh">Thermostat</div>'+
togRow('thStart','Start a heater on its own','when the room cools to the restart point')+
stepRow('onBand','Restart when this far','below the setpoint')+
togRow('thFull','Full power to warm up','level 6 until close, then it steps down')+
stepRow('ease','Full power until within','of the setpoint')+
togRow('thSmooth','Smooth hold','eases in, then finds the level that holds the room')+
togRow('shutoff','Shut off when warm','otherwise it idles at level 1')+
stepRow('offBand','Shut off when this far','above the setpoint (5 min at idle)')+
'</div>'+
'<div class="c-tset" id="mFrost"><div class="c-sh">Frost guard</div>'+
togRow('frBoost','Boost if it keeps dropping','level 5 when it falls well below the start temp')+
togRow('frIdle','Idle on cold nights','if it needs to restart soon after a stop, it idles at level 1 instead of cycling')+
stepRow('coldRest','Cold night if it restarts within','of the last stop')+
'</div>'+
'<div class="c-tset"><div class="c-sh">Both modes</div>'+
togRow('dispManual','Heater display takes over','STOP on the leading heater\'s own display switches to Manual')+
stepRow('minRun','Minimum run','before an auto stop')+stepRow('minOff','Minimum rest','before an auto restart')+
'</div>'+
'<div class="c-tset"><div class="c-sh">Safety</div>'+
'<div class="c-row"><span>Master shut-off<small id="tHiSub">both heaters off in every mode; no starts until it cools</small></span><b id="tHiV" class="c-hiv">--</b></div>'+
togRow('mtOn','Keep-running check (Manual)','asks if you still need them, shuts them off 15 min later if nobody answers')+
stepRow('mtMin','Ask after','of running in Manual')+
'</div>'+
'</div></details>'+
'<div><div class="c-gh"><span>Room &middot; last hour</span><b id="rNow"></b></div><svg id="rGraph" viewBox="0 0 340 110" role="img" aria-label="Room temperature over the last hour"></svg></div>'+
'</div>'+
'<div class="c-card" id="balCard"><div class="c-gh"><span>Run hours &middot; total</span><b id="balV"></b></div><div class="c-bal" id="bal"></div><div class="c-balt" id="balT"></div></div>'+
'<a class="c-btn c-hist" href="/history">History &middot; run time by hour, day and month &rsaquo;</a>'+
'<div class="c-card"><div class="c-gh"><span>Chambers &middot; last hour</span><b id="gPeak"></b></div>'+
'<svg id="cGraph" viewBox="0 0 340 132" role="img" aria-label="Chamber temperatures over the last hour"></svg>'+
'<div class="c-leg"><span><i style="background:var(--h1)"></i>Heater 1</span><span><i style="background:var(--h2)"></i>Heater 2</span><span><i style="background:var(--gRun);opacity:.55"></i>running</span><span><i style="background:var(--gCool);opacity:.55"></i>cooling</span><span><i style="background:var(--bad)"></i>fault</span></div></div>'+
'<button class="c-btn" id="cPoll">Chamber poll: -</button>'+
'<div class="c-log" id="cLog"></div>';}
if($('uC')){$('uC').onclick=function(){setUnit('C')};$('uF').onclick=function(){setUnit('F')};}
if($('cPoll'))$('cPoll').onclick=function(){var p=TW.j?TW.j.heaters[0].poll:-1;if(p<0)return;cmd('chamber',1,p==5?30:(p==30?0:5))};
if($('cKeep'))$('cKeep').onclick=function(){this.style.display='none';fetch('/api/keep').then(function(){setTimeout(tick,300)}).catch(function(){})};
[1,2].forEach(function(n){var p='h'+n+'_';
$(p+'main').onclick=function(){mainTap(n)};
$(p+'up').onclick=function(){cmd('up',n)};$(p+'dn').onclick=function(){cmd('down',n)};
[].forEach.call($(p+'bars').children,function(b,i){b.onclick=function(){var d=TW.d&&TW.d[n-1];if(d&&d.run)cmd('level',n,i+1)}});
});
var tm=$('tMode');
if(tm)[].forEach.call(tm.children,function(b){b.onclick=function(){modeTap(b.getAttribute('data-m'))}});
[].forEach.call(doc.querySelectorAll('.c-step button'),function(b){b.onclick=function(){stepTap(b.getAttribute('data-k'),+b.getAttribute('data-d'))}});
[].forEach.call(doc.querySelectorAll('.c-tog'),function(b){b.onchange=function(){var k=b.getAttribute('data-t');TW.tog[k]=[b.checked,Date.now()+4000];renderTh();sendAuto(k+'='+(b.checked?1:0))}});
var g=$('cGraph');
if(g){g.addEventListener('pointermove',hover);g.addEventListener('pointerdown',hover);g.addEventListener('pointerleave',function(){hover(null)});}
}
function toast(t){var e=$('toast');if(!e)return;e.textContent=t;e.className='c-toast on';clearTimeout(TW.toastT);TW.toastT=setTimeout(function(){e.className='c-toast'},7000)}
function cmd(c,h,n){
var u='/api/cmd?c='+c+'&h='+h+(n!==undefined?'&n='+n:'');
TW.hold[h]=Date.now()+2500;
fetch(u).then(function(r){return r.text().then(function(t){if(!r.ok||/^waiting/.test(t))toast(t.replace(/^waiting: /,'Waiting: '));setTimeout(tick,300)})}).catch(function(){toast('Couldn\'t reach the controller')});
}
W.cmd=cmd;
function mainTap(n){
var d=TW.d&&TW.d[n-1];if(!d)return;
if(d.pend)return cmd('cancel',n);
if(d.action)cmd(d.action,n);
}
W.setUnit=function(u){TW.unit=u;TW.unitHold=Date.now()+4000;render();fetch('/api/unit?u='+u).catch(function(){})};
function T(c){return TW.unit=='F'?c*9/5+32:c}
function fmtT(c,ap){return (c===null||c===undefined)?'--':(ap?'~':'')+Math.round(T(c))}
function rgb(c){return 'rgb('+c[0]+','+c[1]+','+c[2]+')'}
function mix(stops,x){
if(x<=stops[0][0])return rgb(stops[0][1]);
for(var i=1;i<stops.length;i++){if(x<=stops[i][0]){var a=stops[i-1],b=stops[i],f=(x-a[0])/(b[0]-a[0]);
return rgb([0,1,2].map(function(k){return Math.round(a[1][k]+(b[1][k]-a[1][k])*f)}))}}
return rgb(stops[stops.length-1][1]);
}
function pad(n){return n<10?'0'+n:''+n}
function dur(s){if(s<60)return s+' s';if(s<600)return Math.floor(s/60)+'m '+pad(s%60)+'s';if(s<3600)return Math.floor(s/60)+' min';return Math.floor(s/3600)+'h '+pad(Math.floor(s%3600/60))+'m'}
function hrs(s){return s<36000?(s/3600).toFixed(1)+' h':Math.round(s/3600)+' h'}
function isF(){return TW.unit=='F'}
// one heater's status -> what the card shows
function derive(h,j){
var d={};
d.nc=!h.seen;d.ok=h.ok!==false;
d.dead=h.stale?'NO LINK':(h.age>5?'NO REPLY':'');
var st=d.dead?'':h.state;d.st=st;
d.off=st=='OFF';d.run=st=='RUN';d.cool=st=='COOL';d.fault=st=='FAULT';
d.fan=!d.dead&&!!h.run;d.glow=!d.dead&&!!h.glow;d.pump=!d.dead&&!!h.pump;
var ph=d.dead?'UNK':(h.phase||'UNK');d.phase=ph;
d.starting=d.run&&ph!='RUN';d.burn=d.run&&d.pump;
d.level=d.run?h.level:0;
d.c=(d.dead||h.chamberC===null||h.chamberC===undefined)?null:h.chamberC;d.approx=!!h.approx;
d.ecode=(d.fault&&h.ecode>=0)?h.ecode:-1;d.ecodeStr=d.ecode>=0?'E-'+pad(d.ecode):'';
var p=PH[ph]||PH.UNK;
d.label=d.dead?d.dead:ph=='RUN'?'RUN · L'+d.level:(d.fault&&d.ecodeStr)?'FAULT '+d.ecodeStr:p[0];
d.desc=d.dead?(h.stale?'No data from the Nano':'Not answering'):ph=='RUN'?'Burning at level '+d.level:
d.fault?(d.ecodeStr?d.ecodeStr+' · ':'')+'tap START to clear':p[1];
d.pend=h.pend||'';d.pendMsg=h.pendMsg||'';
d.action=d.dead?null:d.off?'on':d.run?'off':d.fault?'on':d.cool?'on':null;    // START while cooling waits for the cool-down
d.actionText=d.dead?d.dead:d.off?'START':d.run?'STOP':d.fault?'CLEAR + START':d.cool?'START':'WAITING';
if(d.pend)d.actionText=d.pend=='on'?'CANCEL START':'CANCEL STOP';
d.volts=h.volts>0?h.volts:null;
return d;
}
var HEAT=[[20,[42,49,60]],[90,[90,36,24]],[150,[168,58,20]],[200,[255,106,19]]];
var BAR=[[20,[56,120,200]],[90,[230,160,40]],[200,[255,90,20]]];
var HOTS=[[25,[75,85,99]],[150,[255,154,60]]];
function onOff(id,on){var e=$(id);if(e)e.className=on?'on':''}
function drawCard(n,h,d,j){
var p='h'+n+'_',cd=$(p+'card');if(!cd)return;
var a=j.auto||{};
cd.className='hc'+(d.nc||!d.ok?' nc':'')+(h.role?' '+h.role:'');
var nc=$(p+'nc');
if(!d.ok)nc.innerHTML='<b>Nano needs bridge v2.0</b>The Nano is still on bridge v1.2, which only runs heater 1. Flash heater_bridge_nano_v20 to the Nano.';
else if(d.nc)nc.innerHTML='<b>Not connected</b>'+(n==2?'Heater 2\'s blue wire goes to Nano D3, its black to Nano GND. Nothing heard from it yet.':'Heater 1\'s blue wire goes to Nano D2, its black to Nano GND. Nothing heard from it yet.');
var r=$(p+'role');r.className='hc-role'+(h.role?' '+h.role:'');r.textContent=h.role=='lead'?(a.mode=='frost'?'IN USE':'LEADS'):h.role=='helper'?'HELPING':'';
var c=d.c,cc=c===null?20:c;
$(p+'t').textContent=fmtT(c,d.approx);$(p+'u').innerHTML='&deg;'+TW.unit;
var b=$(p+'bar');b.style.width=(c===null?0:Math.max(2,Math.min(100,(c-20)/210*100)))+'%';b.style.background=mix(BAR,cc);
var ch=d.dead||d.fault?['#3d0b0e','#ff8a8a']:d.starting?['#3b2a07','#ffcc66']:d.run?['#3d1c06','#ffb37a']:d.cool?['#0b2a3d','#8fd3ff']:['#1c232d','#cdd5df'];
var e=$(p+'chip');e.style.background=ch[0];e.style.color=ch[1];e.textContent=d.label;
$(p+'desc').textContent=h.alert?h.alert:d.desc;
$(p+'desc').style.color=h.alertLvl=='bad'?'var(--bad)':h.alertLvl=='warn'?'var(--warn)':'';
var s=$(p+'cut').firstChild,lv=d.run&&d.level?d.level:3;
s.setAttribute('class','cut'+(d.fan?' fan-on':'')+(d.glow?' glow-on':'')+(d.pump?' pump-on':'')+(d.burn?' burn':'')+(d.fan&&cc>60?' shim':''));
s.style.setProperty('--heat',mix(HEAT,cc));s.style.setProperty('--hot',mix(HOTS,cc));s.style.setProperty('--fd',(1.3-lv*0.16).toFixed(2)+'s');
s.querySelector('.flm').style.transform=d.burn?'scale('+(0.5+lv*0.085).toFixed(2)+','+(0.65+lv*0.06).toFixed(2)+')':'scale(.3)';
s.setAttribute('aria-label','Heater '+n+' '+d.label+', '+d.desc);
onOff(p+'fan',d.fan);onOff(p+'glow',d.glow);onOff(p+'pump',d.pump);
var pe=$(p+'pend');
if(d.pend){pe.className='hc-pend on';pe.textContent=(d.pend=='on'?'Start waiting: ':'Stop waiting: ')+(d.pendMsg||'next in line')}
else pe.className='hc-pend';
var hold=TW.hold[n]&&Date.now()<TW.hold[n];
var m=d.pend?['#8a5a00','#fff']:!d.action?(d.fault||d.dead?['#3d0b0e','#ff8a8a']:['#1c232d','#8b96a3']):
d.off||d.cool?['#1f8a4c','#fff']:d.run?['#b3261e','#fff']:['#8a5a00','#fff'];
if(d.cool&&!d.pend)m=['#183a2a','#9fe2bf'];
var mb=$(p+'main');mb.disabled=(!d.action&&!d.pend)||hold||d.nc||!d.ok;mb.style.background=m[0];mb.style.color=m[1];
$(p+'mt').textContent=d.actionText;
mb.setAttribute('aria-label','Heater '+n+' '+$(p+'mt').textContent);
var canLv=d.run&&!d.dead;
$(p+'up').disabled=!canLv||d.level>=6;$(p+'dn').disabled=!canLv||d.level<=1;
[].forEach.call($(p+'bars').children,function(x,i){x.className=d.run&&d.level>=i+1?'on':''});
$(p+'lvt').textContent=d.run?(d.starting?'LEVEL '+d.level+' · '+(PH[d.phase]||PH.UNK)[0]:'LEVEL '+d.level):'LEVEL -';
var sx=h.stats||{};
$(p+'run').textContent=sx.runFor>=0?dur(sx.runFor):'--';
$(p+'tdl').firstChild.nodeValue=sx.clock?'Today':'Since boot';
$(p+'today').textContent=sx.today!==undefined?dur(sx.today):'--';
$(p+'tot').textContent=sx.total!==undefined?hrs(sx.total):'--';
}
// ---- room sensor + auto modes ----
var SPMAX=21.11;   // 70 F - matches SP_MAX_C on the ESP32
var TS={sp:['abs',0,SPMAX],frostOn:['abs',-20,15],frostOff:['abs',-15,SPMAX],frostLvl:['lvl',1,6],mtMin:['min',60,720,30],
ease:['dlt',0.5,10],onBand:['dlt',0.3,5],offBand:['dlt',0.3,6],minRun:['min',10,180],minOff:['min',5,120],coldRest:['min',30,360,15],
dBand:['dlt',1,20],dOff:['dlt',0,5.6]};
// toggle -> the setting rows it controls (dimmed when it's off)
var TOG={thStart:['onBand'],thFull:['ease'],thSmooth:[],shutoff:['offBand'],frBoost:[],frIdle:['coldRest'],dispManual:[],mtOn:['mtMin'],dual:['dBand','dOff'],dAlt:[]};
function cfgAll(){var j=TW.j||{},a=j.auto||{},sf=j.safe||{},o={};for(var k in a)o[k]=a[k];
if(sf.mtMin!==undefined){o.mtOn=sf.mtOn;o.mtMin=sf.mtMin}return o}
function togRow(k,label,sub){return '<div class="c-row"><span>'+label+(sub?'<small>'+sub+'</small>':'')+'</span><input type="checkbox" class="c-tog" data-t="'+k+'" id="g_'+k+'" aria-label="'+label+'"></div>'}
function tval(k){var t=TW.tog[k];if(t&&Date.now()<t[1])return t[0];return cfgAll()[k]}
function stepRow(k,label,sub){return '<div class="c-row" id="r_'+k+'"><span>'+label+(sub?'<small>'+sub+'</small>':'')+'</span><div class="c-step"><button data-k="'+k+'" data-d="-1" aria-label="'+label+' down">&minus;</button><b id="v_'+k+'">--</b><button data-k="'+k+'" data-d="1" aria-label="'+label+' up">+</button></div></div>'}
function aval(k){return TW.pend[k]!==undefined?TW.pend[k]:cfgAll()[k]}
function fmtV(k,v){
if(v===undefined||v===null)return '--';
var t=TS[k][0],F=isF();
if(t=='min'&&v>=120&&v%60==0)return v/60+' h';
if(t=='min'&&v>90)return Math.floor(v/60)+'h '+pad(v%60)+'m';
if(t=='abs')return F?Math.round(v*9/5+32)+'°':(Math.round(v*2)/2).toFixed(1)+'°';
if(t=='dlt')return F?Math.round(v*9/5)+'°':(Math.round(v*2)/2).toFixed(1)+'°';
if(t=='lvl')return 'L'+v;
if(t=='cha')return F?Math.round(v*9/5+32)+'°':Math.round(v)+'°';
return v+' min';
}
function stepTap(k,d){
var v=aval(k);if(v===undefined)return;
var t=TS[k][0],F=isF(),n;
if(t=='abs')n=F?((Math.round(v*9/5+32)+d)-32)*5/9:Math.round(v*2)/2+d*0.5;
else if(t=='dlt')n=F?(Math.round(v*9/5)+d)*5/9:Math.round(v*2)/2+d*0.5;
else if(t=='lvl')n=v+d;else if(t=='cha')n=Math.round(v/5)*5+d*5;else n=v+d*(TS[k][3]||5);
n=Math.max(TS[k][1],Math.min(TS[k][2],n));
if(t=='abs'||t=='dlt')n=Math.round(n*100)/100;
if(k=='frostOff'&&n<aval('frostOn')+1)n=aval('frostOn')+1;
if(k=='frostOn'&&n>aval('frostOff')-1)n=aval('frostOff')-1;
TW.pend[k]=n;renderTh();
clearTimeout(TW.pendT);TW.pendT=setTimeout(flushPend,700);
}
function flushPend(){
var q=[];for(var k in TW.pend)q.push(k+'='+TW.pend[k]);
if(!q.length)return;
sendAuto(q.join('&'),function(){setTimeout(function(){TW.pend={};},2500)});
}
function sendAuto(q,done){fetch('/api/auto?'+q).then(function(r){if(!r.ok)return r.text().then(function(t){$('tMsg').textContent=t})}).then(function(){if(done)done();setTimeout(tick,300)}).catch(function(){})}
function modeTap(m){
var cur=(TW.j&&TW.j.auto&&TW.j.auto.mode)||'manual';
if(m==cur)return;
if(m!='manual'&&!(TW.armMode==m&&Date.now()<TW.armUntil)){TW.armMode=m;TW.armUntil=Date.now()+3000;renderTh();setTimeout(renderTh,3100);return}
TW.armMode=null;sendAuto('mode='+m);
}
function two(){var j=TW.j;return !!(j&&j.heaters&&j.heaters[1]&&j.heaters[1].seen)}
function renderTh(){
var j=TW.j;if(!j||!$('tRoom'))return;
var r=j.room||{},a=j.auto||{},F=isF(),u=F?'°F':'°C';
$('tRoom').innerHTML=r.t===null||r.t===undefined?'--':(F?Math.round(r.t*9/5+32):r.t.toFixed(1))+'<small>'+u+'</small>';
$('tRh').textContent=r.rh!==null&&r.rh!==undefined?Math.round(r.rh)+'% humidity':(r.reads?'sensor stopped answering':(r.fails>3?'no reading - check the sensor wiring (GPIO32)':'waiting for the room sensor'));
var mode=a.mode||'manual';
[].forEach.call($('tMode').children,function(b){var m=b.getAttribute('data-m'),arm=TW.armMode==m&&Date.now()<TW.armUntil;
b.className=(m==mode?'sel':'')+(arm?' arm':'');b.textContent=arm?'Tap to confirm':{manual:'Manual',thermo:'Thermostat',frost:'Frost guard'}[m]});
var sf=j.safe||{},tC=function(c){return c===undefined||c===null?'--':(F?Math.round(c*9/5+32):(Math.round(c*10)/10).toFixed(1))+u};
var msg=mode=='manual'?(two()?'You control the heaters.':'You control the heater.'):a.msg||'';
if(mode=='manual'&&sf.ask)msg='Waiting on you - tap Keep running or it shuts off in '+(Math.floor(sf.left/60)+1)+' min.';
else if(mode=='manual'&&sf.left>=0)msg+=' Keep-running check in '+dur(sf.left)+'.';
if(sf.hi)msg='Master shut-off holding - no starts until the room is under '+tC(sf.clear)+'.'+(mode=='manual'?'':' '+msg);
if(mode!='manual'&&two()&&a.prim>0&&msg)msg='Heater '+a.prim+': '+msg;
$('tMsg').textContent=TW.armMode&&Date.now()<TW.armUntil?'This lets the controller start the heaters on its own.':msg;
var dl='';
if(two()&&mode=='thermo'){
if(a.dMsg)dl=a.dMsg;
else if(a.dual){var anyOn=j.heaters.some(function(h){return h.state=='RUN'||h.state=='COOL'});
dl=anyOn?'':'Next warm-up: heater '+a.lead+' leads'+' · both if it\'s '+fmtV('dBand',a.dBand)+(F?'F':'C')+'+ below';}
} else if(two()&&mode=='frost'){var on2=j.heaters.some(function(h){return h.state=='RUN'||h.state=='COOL'});if(!on2&&a.dAlt)dl='Next run: heater '+a.lead}
$('tDual').textContent=dl;
if($('tHiV')){$('tHiV').textContent=tC(sf.limit);$('tHiSub').textContent=(two()?'both heaters':'heater')+' off in every mode, no starts until under '+tC(sf.clear)+(sf.hi?' - holding now':'')}
$('tThermo').style.display=mode=='thermo'?'':'none';
$('tFrost').style.display=mode=='frost'?'':'none';
for(var k in TS){var e=$('v_'+k);if(e)e.textContent=fmtV(k,aval(k))}
for(var g in TOG){var cb=$('g_'+g);if(!cb)continue;var on=tval(g);if(on!==undefined)cb.checked=!!on;
TOG[g].forEach(function(rk){var row=$('r_'+rk);if(row)row.classList.toggle('dis',on===false)})}
if($('mThermo')){$('mThermo').style.display=mode=='frost'?'none':'';$('mFrost').style.display=mode=='thermo'?'none':''}
$('rNow').textContent=r.t===null||r.t===undefined?'':(F?Math.round(r.t*9/5+32):r.t.toFixed(1))+u;
}
function niceStep(span){var c=[1,2,5,10,20];for(var i=0;i<c.length;i++)if(span/c[i]<=4)return c[i];return 50}
function drawRoom(){
var g=$('rGraph');if(!g)return;
var h=TW.hist,j=TW.j,F=isF();
if(!h||!h.r){g.innerHTML='<text class="g-empty" x="170" y="58" text-anchor="middle">Waiting for room readings</text>';return}
var r=h.r,n=r.length,a=(j&&j.auto)||{},cv=function(c){return F?c*9/5+32:c};
var lines=[];if(a.mode=='thermo')lines.push(['set',a.sp]);if(a.mode=='frost'){lines.push(['start',a.frostOn]);lines.push(['stop',a.frostOff])}
var vals=[];r.forEach(function(v){if(v!==null)vals.push(cv(v))});
if(!vals.length){g.innerHTML='<text class="g-empty" x="170" y="58" text-anchor="middle">No room readings yet - they log every 15 s</text>';return}
var all=vals.concat(lines.map(function(l){return cv(l[1])}));
var lo=Math.min.apply(null,all),hi=Math.max.apply(null,all),minSpan=F?8:4;
if(hi-lo<minSpan){var m=(hi+lo)/2;lo=m-minSpan/2;hi=m+minSpan/2}
var step=niceStep(hi-lo);lo=Math.floor(lo/step)*step;hi=Math.ceil(hi/step)*step;
var x0=34,x1=334,y0=8,y1=88,o='';
function X(k){return x0+(x1-x0)*k/(n-1)}
function Y(v){return y1-(y1-y0)*(v-lo)/(hi-lo)}
for(var t=lo;t<=hi+0.001;t+=step){var y=Y(t).toFixed(1);o+='<line class="g-grid" x1="'+x0+'" x2="'+x1+'" y1="'+y+'" y2="'+y+'"/><text class="g-ax" x="'+(x0-6)+'" y="'+(+y+3.5)+'" text-anchor="end">'+Math.round(t)+'</text>'}
lines.forEach(function(l){var y=Y(cv(l[1])).toFixed(1);o+='<line class="g-sp" x1="'+x0+'" x2="'+x1+'" y1="'+y+'" y2="'+y+'"/><text class="g-spl" x="'+(x1-2)+'" y="'+(+y-4)+'" text-anchor="end">'+l[0]+' '+(F?Math.round(cv(l[1])):(Math.round(l[1]*2)/2).toFixed(1))+'°</text>'});
var seg=null,segs=[];
for(var i=0;i<n;i++){if(r[i]===null){seg=null;continue}if(!seg){seg=[];segs.push(seg)}seg.push(X(i).toFixed(1)+','+Y(cv(r[i])).toFixed(1))}
segs.forEach(function(sg){o+=sg.length>1?'<polyline class="g-room" points="'+sg.join(' ')+'"/>':'<circle class="g-dot" fill="var(--fg2)" r="2.5" cx="'+sg[0].split(',')[0]+'" cy="'+sg[0].split(',')[1]+'"/>'});
o+='<text class="g-ax" x="'+x0+'" y="106">-60 min</text><text class="g-ax" x="'+((x0+x1)/2)+'" y="106" text-anchor="middle">-30</text><text class="g-ax" x="'+x1+'" y="106" text-anchor="end">now</text>';
g.innerHTML=o;
}
function render(){
if($('cSub')&&!TW.fail)$('cSub').style.color='';
if($('uC')){$('uC').className=TW.unit=='C'?'sel':'';$('uF').className=TW.unit=='F'?'sel':'';}
if(TW.gUnit!=TW.unit){drawGraph();drawRoom()}
var j=TW.j;if(!j||!j.heaters)return;
TW.d=j.heaters.map(function(h){return derive(h,j)});
var hs=j.heaters,mode=function(h){return h.mode=='PB'?'piggyback':h.mode=='SA'?'standalone':'--'};
if($('cSub'))$('cSub').textContent=(two()&&!(j.bridge&&j.bridge<20)?'H1 '+mode(hs[0])+' · H2 '+mode(hs[1]):mode(hs[0]))+' · '+j.ip+
(j.bridge&&j.bridge<20?' · Nano on bridge v1.2':'')+
(j.room&&j.room.t!==null&&j.room.t!==undefined?' · room '+(isF()?Math.round(j.room.t*9/5+32)+'°F':j.room.t.toFixed(1)+'°C'):'');
hs.forEach(function(h,i){drawCard(i+1,h,TW.d[i],j)});
renderTh();drawRoom();
var a=$('alert');
if(a){if(j.alert){a.className='c-alert '+(j.alertLvl=='bad'?'bad':'warn');$('cAlertT').textContent=j.alert}else a.className='c-alert';
if($('cKeep'))$('cKeep').style.display=(j.alert&&j.safe&&j.safe.ask)?'block':'none'}
// run hours balance
var t1=(hs[0].stats||{}).total||0,t2=(hs[1].stats||{}).total||0,tt=t1+t2;
if($('balCard')){
$('balCard').style.display=two()?'':'none';
$('bal').innerHTML=tt?'<div style="width:'+(t1/tt*100).toFixed(1)+'%;background:var(--h1)"></div><div style="width:'+(t2/tt*100).toFixed(1)+'%;background:var(--h2)"></div>':'';
var vs=hs.map(function(h,i){return TW.d[i].volts}).filter(Boolean);
$('balT').innerHTML='<span><i style="background:var(--h1)"></i>Heater 1 '+hrs(t1)+' · '+((hs[0].stats||{}).starts||0)+' starts</span><span><i style="background:var(--h2)"></i>Heater 2 '+hrs(t2)+' · '+((hs[1].stats||{}).starts||0)+' starts</span>';
$('balV').textContent=vs.length?'idle '+Math.min.apply(null,vs)+' V':'';
}
var poll=hs[0].poll;
if($('cPoll'))$('cPoll').textContent=poll<0?'Chamber poll: needs bridge v1.1+':'Chamber poll: '+(poll>0?'every '+poll+'s':'off')+' (tap to change)';
if($('cLog'))$('cLog').textContent=j.log;
}
W.render=render;
// ---- chamber graph: both heaters, fixed scale, state strips underneath ----
var G={x0:34,x1:334,y0:8,y1:92};
function gy(t,max){return G.y1-(G.y1-G.y0)*Math.max(0,Math.min(max,t))/max}
function drawGraph(){
var g=$('cGraph');TW.gUnit=TW.unit;if(!g||!TW.hist)return;
var h=TW.hist,F=TW.unit=='F',ser=[h.c||[],h.c2||[]],strips=[h.s||'',h.s2||''],n=ser[0].length;
if(n<2)return;
var max=F?500:250,ticks=F?[0,200,400]:[0,100,200],o='',i;
function X(k){return G.x0+(G.x1-G.x0)*k/(n-1)}
ticks.forEach(function(t){var y=gy(t,max).toFixed(1);
o+='<line class="g-grid" x1="'+G.x0+'" x2="'+G.x1+'" y1="'+y+'" y2="'+y+'"/><text class="g-ax" x="'+(G.x0-6)+'" y="'+(+y+3.5)+'" text-anchor="end">'+t+'</text>'});
var cols={R:'var(--gRun)',C:'var(--gCool)',F:'var(--bad)'},bw=(G.x1-G.x0)/(n-1),peak=null,have2=two()||ser[1].some(function(v){return v!==null});
strips.forEach(function(sb,k){if(k==1&&!have2)return;
for(i=0;i<n;i++){var col=cols[sb.charAt(i)];if(col)o+='<rect x="'+(X(i)-bw/2).toFixed(1)+'" y="'+(G.y1+4+k*7)+'" width="'+(bw+0.4).toFixed(2)+'" height="5" fill="'+col+'" opacity="'+(k?0.75:1)+'"/>'}
o+='<rect x="'+(G.x0-6)+'" y="'+(G.y1+4+k*7)+'" width="4" height="5" rx="1" fill="'+HC[k]+'"/>';});
ser.forEach(function(c,k){
var segs=[],cur=null;
for(i=0;i<n;i++){if(c[i]===null||c[i]===undefined){cur=null;continue}
var t=F?c[i]*9/5+32:c[i];if(peak===null||c[i]>peak)peak=c[i];
if(!cur){cur=[];segs.push(cur)}cur.push([X(i),gy(t,max)])}
segs.forEach(function(sg){
if(sg.length==1){o+='<circle class="g-dot" fill="'+HC[k]+'" cx="'+sg[0][0].toFixed(1)+'" cy="'+sg[0][1].toFixed(1)+'" r="2.5"/>';return}
o+='<polyline class="g-line" stroke="'+HC[k]+'" points="'+sg.map(function(q){return q[0].toFixed(1)+','+q[1].toFixed(1)}).join(' ')+'"/>'});
});
if(peak===null)o+='<text class="g-empty" x="'+((G.x0+G.x1)/2)+'" y="'+((G.y0+G.y1)/2+4)+'" text-anchor="middle">No chamber readings yet - they log while a heater runs</text>';
o+='<text class="g-ax" x="'+G.x0+'" y="128">-60 min</text><text class="g-ax" x="'+((G.x0+G.x1)/2)+'" y="128" text-anchor="middle">-30</text><text class="g-ax" x="'+G.x1+'" y="128" text-anchor="end">now</text>';
o+='<g id="gHov" style="display:none"><line class="g-x" id="gX" y1="'+G.y0+'" y2="'+G.y1+'"/><circle class="g-dot" fill="'+HC[0]+'" id="gD1" r="4"/><circle class="g-dot" fill="'+HC[1]+'" id="gD2" r="4"/><text class="g-tip" id="gT" y="'+(G.y0+9)+'"></text></g>';
g.innerHTML=o;
$('gPeak').textContent=peak===null?'':'peak '+Math.round(F?peak*9/5+32:peak)+'°'+TW.unit;
}
function hover(e){
var hv=$('gHov');if(!hv||!TW.hist)return;
if(!e){hv.style.display='none';return}
var g=$('cGraph'),r=g.getBoundingClientRect(),ser=[TW.hist.c||[],TW.hist.c2||[]],n=ser[0].length;
var x=(e.clientX-r.left)*340/r.width,k=Math.round((x-G.x0)/(G.x1-G.x0)*(n-1));
if(k<0||k>=n){hv.style.display='none';return}
var F=TW.unit=='F',px=G.x0+(G.x1-G.x0)*k/(n-1),ago=Math.round((n-1-k)*(TW.hist.step||15)/60),txt=(ago?'-'+ago+' min':'now');
ser.forEach(function(c,i){var v=c[k],d=$('gD'+(i+1));
if(v===null||v===undefined){d.style.display='none';if(i==0||two())txt+='  H'+(i+1)+' --';return}
d.style.display='';d.setAttribute('cx',px);d.setAttribute('cy',gy(F?v*9/5+32:v,F?500:250));txt+='  H'+(i+1)+' '+Math.round(F?v*9/5+32:v)+'°'});
hv.style.display='';$('gX').setAttribute('x1',px);$('gX').setAttribute('x2',px);
var t=$('gT');t.textContent=txt;var right=px>G.x1-130;t.setAttribute('x',right?px-6:px+6);t.setAttribute('text-anchor',right?'end':'start');
}
function tick(){var ac=W.AbortController?new AbortController():null,to=setTimeout(function(){if(ac)ac.abort()},6000);
fetch('/api/status',ac?{signal:ac.signal,cache:'no-store'}:{cache:'no-store'}).then(function(r){return r.json()}).then(function(j){clearTimeout(to);TW.fail=0;TW.j=j;if(Date.now()>TW.unitHold&&j.unit)TW.unit=j.unit;render()})
.catch(function(){clearTimeout(to);TW.fail++;if(TW.fail>=3&&$('cSub')){$('cSub').textContent='can\'t reach the controller - retrying ('+TW.fail+')';$('cSub').style.color='var(--warn)'}})}
function hist(){fetch('/api/history').then(function(r){return r.json()}).then(function(h){TW.hist=h;drawGraph();drawRoom()}).catch(function(){})}
W.tick=tick;
build();render();tick();hist();
setInterval(tick,2000);setInterval(hist,15000);
})();
