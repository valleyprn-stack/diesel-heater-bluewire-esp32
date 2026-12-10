/* Shed Heater app v2.5.0 (Nov 27 2026) - HOME STYLES. JR picked these on the Nov 26 design canvas:
   CLASSIC   the v2.4 carbon cards (unchanged - it's still the first choice and the default)
   EMBER     the whole screen glows the state colour (Nest-style ring)
   BIG DIAL  matches the ShedlYnk screen (gauge, two heater cards, battery strip)
   TILES     the most info, colourful blocks
   MIDNIGHT  black and dim, for checking at night
   (THERMAL was left out on purpose.) Only the Home tab changes. With any face but Classic the heater cards and
   the room card (modes, levels, START / STOP) move to a HEATERS tab. The state colours mean the same thing on
   every face, the ShedlYnk screen and its LED: off / starting / heating / holding / cooling, and FAULT (an error
   code or a heater that stopped answering) overrides everything. Saved on this phone only (localStorage).
   K = the bits of app.js the faces need. */
window.ShedFaces = function (K) {
  'use strict';
  var S = K.S, $ = K.$, esc = K.esc, txt = K.txt, tNum = K.tNum, U = K.U;

  var FACES = [
    { id: 'classic', name: 'CLASSIC', desc: 'Today\'s carbon cards (Sample A)', thumb: 'linear-gradient(180deg,#0f141a 0 30%,#3fd0e0 30% 33%,#0f141a 33% 62%,#f2a93b 62% 65%,#0f141a 65%)' },
    { id: 'ember', name: 'EMBER', desc: 'Whole screen glows the state color', thumb: 'radial-gradient(circle at 50% 40%,#ff8a4c,#b52418 60%,#560c0c)' },
    { id: 'dial', name: 'BIG DIAL', desc: 'Matches the ShedlYnk screen', thumb: 'radial-gradient(circle at 50% 36%,transparent 9px,#f2a93b 9px 12px,transparent 12px),#0b0f14' },
    { id: 'tiles', name: 'TILES', desc: 'Most info, colorful blocks', thumb: 'linear-gradient(180deg,#e8461f 0 34%,#0d1014 34% 38%,transparent 38%),linear-gradient(90deg,#ffd9b3 0 46%,#0d1014 46% 54%,#c3f2cf 54%)' },
    { id: 'midnight', name: 'MIDNIGHT', desc: 'Black and dim, for checking at night', thumb: 'radial-gradient(circle at 50% 45%,#ec6a44 0 3px,transparent 4px),#000' }
  ];
  var IDS = FACES.map(function (f) { return f.id; });
  function faceName(id) { for (var i = 0; i < FACES.length; i++) if (FACES[i].id === id) return FACES[i].name; return id; }

  // ------------------------------------------------------------ shared state (same meaning on every face)
  var ORDER = ['off', 'starting', 'heating', 'holding', 'cooling', 'fault'];   // 'standby' draws as 'off'
  var WORD = { off: 'OFF', standby: 'STANDBY', starting: 'STARTING', heating: 'HEATING', holding: 'HOLDING', cooling: 'COOLING', fault: 'FAULT' };
  var EMBER = {
    off: ['radial-gradient(120% 70% at 50% 34%,#2f3842 0%,#171c22 58%,#0c0f13 100%)', '#20262d'],
    starting: ['radial-gradient(120% 70% at 50% 34%,#a3740e 0%,#5a3f07 52%,#1d1403 100%)', '#6b4b07'],
    heating: ['radial-gradient(120% 75% at 50% 32%,#e8461f 0%,#b52418 46%,#560c0c 100%)', '#a8200f'],
    holding: ['radial-gradient(120% 75% at 50% 32%,#e2711d 0%,#b9520f 48%,#5a2207 100%)', '#a9480c'],
    cooling: ['radial-gradient(120% 75% at 50% 32%,#2a86d1 0%,#1b5aa3 50%,#0a2140 100%)', '#1b5aa3'],
    fault: ['radial-gradient(120% 75% at 50% 32%,#e0393f 0%,#b3121b 46%,#4a0508 100%)', '#8a0d14']
  };
  var TILEBG = {
    off: 'linear-gradient(135deg,#3a4450,#1c2229)', starting: 'linear-gradient(135deg,#a8780f,#5a3f07)', heating: 'linear-gradient(135deg,#e8461f,#9c1c14)',
    holding: 'linear-gradient(135deg,#e2711d,#a9480c)', cooling: 'linear-gradient(135deg,#2a86d1,#164c8c)', fault: 'linear-gradient(135deg,#e0393f,#8a0d14)'
  };
  var DIALACC = { off: '#9fb1c2', starting: '#ffd65a', heating: '#ff6a2c', holding: '#ff9a3c', cooling: '#4cb4ff', fault: '#ff5a5a' };
  var NIGHT = { off: '#7c8791', starting: '#d8b04a', heating: '#ec6a44', holding: '#e09450', cooling: '#5f9fd8', fault: '#e05252' };
  // one heater: dot / text colour, and its tile on TILES
  var HCOL = { heating: '#ff8a4c', holding: '#ffb066', start: '#ffd65a', cool: '#7cc8ff', fault: '#ff7b7b', off: '#8d9aa7' };
  var HTILE = {
    heating: ['#ffb38a', '#4a1500'], holding: ['#ffcf96', '#4a2400'], start: ['#ffe08a', '#3a2a00'], cool: ['#bfe3ff', '#06263f'],
    fault: ['#ffb3b3', '#4a0508'], off: ['#262d35', '#dfe6ec']
  };
  function draw(st) { return st === 'standby' ? 'off' : st; }
  function rgba(hex, a) { var n = parseInt(hex.slice(1), 16); return 'rgba(' + (n >> 16) + ',' + ((n >> 8) & 255) + ',' + (n & 255) + ',' + a + ')'; }

  var START_PH = { START: 1, FAN: 1, PREHEAT: 1, IGNITION: 1 }, STOP_PH = { SHUTDOWN: 1, CLEARING: 1, PURGE: 1, COOL: 1 };
  function kindOf(h) {
    if (!h || !h.seen) return 'none';
    if (h.state === 'FAULT') return 'fault';
    if (!h.live && h.state !== 'COOL') return 'gone';
    if (h.pend === 'on') return 'wait';
    if (h.state === 'RUN') return START_PH[h.phase] ? 'start' : STOP_PH[h.phase] ? 'cool' : 'lit';
    if (h.state === 'COOL') return 'cool';
    if (h.state === 'UNK') return h.chamberC != null && h.chamberC > 60 ? 'lit' : 'off';   // can't read it but it's hot
    return 'off';
  }
  function sys(j) {
    var a = j.auto || {}, mode = a.mode || 'manual';
    var list = (j.heaters || []).map(function (h, i) { return { h: h, i: i, k: kindOf(h) }; }).filter(function (x) { return x.k !== 'none'; });
    var cnt = function (k) { return list.filter(function (x) { return x.k === k; }).length; };
    var lit = cnt('lit'), room = j.room && j.room.t != null ? j.room.t : null, sp = K.aval('sp');
    var st;
    if (cnt('fault') || cnt('gone')) st = 'fault';
    else if (lit) st = mode === 'thermo' && room != null && sp != null && lit < 2 && room >= sp - 1.12 ? 'holding' : 'heating';
    else if (cnt('start') || cnt('wait')) st = 'starting';
    else if (cnt('cool')) st = 'cooling';
    else st = mode === 'manual' ? 'off' : 'standby';
    var running = list.some(function (x) { return x.k === 'lit' || x.k === 'start' || x.k === 'wait'; });
    return { st: st, d: draw(st), list: list, lit: lit, mode: mode, room: room, sp: sp, a: a, lb: a.lowBatt || null, running: running,
      on: mode !== 'manual' || running, two: list.length > 1 };
  }
  // one heater, worded for each face
  function hv(x, s) {
    var h = x.h, k = x.k, n = x.i + 1, other = s.list.filter(function (y) { return y !== x; })[0];
    var o = { n: n, k: k, lv: 0, fan: false, col: HCOL.off, tile: HTILE.off, chip: 'Off', big: 'STANDBY', word: 'Standby' };
    var c = h.chamberC; o.ch = c == null ? '—' : (h.approx ? '~' : '') + tNum(c, 0) + U();
    var ph = (K.PH[h.phase] || K.PH.UNK)[0];
    if (k === 'lit') {
      var hc = s.st === 'holding' ? 'holding' : 'heating';
      o.lv = h.level || 0; o.fan = true; o.col = HCOL[hc]; o.tile = HTILE[hc]; o.chip = h.level ? 'Level ' + h.level : 'Running';
      var role = s.lit > 1 ? (h.role === 'lead' ? 'Leads' : h.role === 'helper' ? 'Helps' : 'Running') : (s.st === 'holding' ? 'Holding' : 'Running');
      o.word = role; o.big = s.lit > 1 && role !== 'Running' ? 'RUNNING · ' + role.toUpperCase() : role.toUpperCase();
    } else if (k === 'start') {
      o.fan = true; o.col = HCOL.start; o.tile = HTILE.start;
      var glow = h.glow || h.phase === 'PREHEAT';
      o.chip = glow ? 'Glow plug' : 'Starting'; o.word = glow ? 'Glow plug' : 'Starting'; o.big = glow ? 'GLOW PLUG' : ph;
    } else if (k === 'wait') {
      o.col = HCOL.start; o.tile = HTILE.start; o.chip = 'Waits'; o.word = 'Waiting';
      o.big = other ? 'WAITS FOR H' + (other.i + 1) : 'WAITING';
    } else if (k === 'cool') {
      o.fan = true; o.col = HCOL.cool; o.tile = HTILE.cool; o.chip = 'Cooling'; o.word = 'Cooling'; o.big = ph === 'RUNNING' ? 'COOLING' : ph;
    } else if (k === 'fault') {
      var e = h.ecode > 0 ? ' E-' + (h.ecode < 10 ? '0' : '') + h.ecode : '';
      o.col = HCOL.fault; o.tile = HTILE.fault; o.chip = 'Fault' + e; o.word = 'Fault' + e; o.big = 'FAULT' + e;
    } else if (k === 'gone') {
      o.col = HCOL.fault; o.tile = HTILE.fault; o.chip = 'No reply'; o.word = 'No reply'; o.big = 'NO REPLY';
    } else if (other && other.k === 'lit' && s.mode !== 'manual') { o.word = 'Helper off'; o.big = 'HELPER OFF'; }
    return o;
  }

  // ------------------------------------------------------------ battery, room trend, the line under the number
  function batt(j, s) {
    var v = typeof j.batt === 'number' ? j.batt : null, lb = s.lb || {};
    var glow = (j.heaters || []).some(function (h) { return h.live && h.glow; });
    var f = S.flow, dir = glow ? '▼ glow plug' : f === 'in' ? '▲ charging' : f === 'out' ? '▼ draining' : f === 'rest' ? 'resting' : '';
    var lvl = lb.block ? 'bad' : lb.warn ? 'low' : '';
    if (!lb.warnV && v != null) lvl = v < 11.5 ? 'bad' : v < 11.8 ? 'low' : '';     // firmware before 1.5.0
    return { v: v, v1: v == null ? '--' : v.toFixed(1), v2: v == null ? '--' : v.toFixed(2), dir: dir, up: !glow && f === 'in', lvl: lvl,
      tag: lb.block ? 'LOW · NO STARTS' : lb.warn ? 'LOW' : '' };
  }
  function lowWhy(s) {
    var lb = s.lb || {}, v = lb.low != null ? lb.low : null;
    return 'Battery low' + (v != null ? ' (' + v.toFixed(2) + ' V)' : '') + ' - no new starts until it\'s back above ' + (lb.clearV || 12).toFixed(1) + ' V';
  }
  // room trend, C per minute, over the last 10 min: ShedlYnk's 15 s ring (fetched for the faces) + the status polls since
  function rate() {
    var pts = [], now = Date.now(), h = S.hour, t0 = S.hourAt || 0;
    if (h && h.r && t0 && now - t0 < 300000) {
      var n = h.r.length, stp = (h.step || 15) * 1000;
      for (var i = 0; i < n; i++) { var t = t0 - (n - 1 - i) * stp; if (h.r[i] != null && now - t <= 600000) pts.push([t, h.r[i]]); }
    }
    (S.rRing || []).forEach(function (p) { if (p[0] > t0 && now - p[0] <= 600000) pts.push(p); });
    if (pts.length < 5 || pts[pts.length - 1][0] - pts[0][0] < 180000) return null;
    var mt = 0, mv = 0; pts.forEach(function (p) { mt += p[0]; mv += p[1]; }); mt /= pts.length; mv /= pts.length;
    var nu = 0, de = 0; pts.forEach(function (p) { var dt = (p[0] - mt) / 60000; nu += dt * (p[1] - mv); de += dt * dt; });
    return de > 0 ? nu / de : null;
  }
  function inMin(m) { m = Math.round(m); return m < 60 ? m + ' min' : Math.floor(m / 60) + ' h' + (m % 60 ? ' ' + m % 60 + ' min' : ''); }
  // short = Midnight's quieter wording; returns [text, tappable-to-diagnostics]
  function eta(s, j, short) {
    var a = s.a, sp = tNum(s.sp) + '°', who = function (x) { return 'Heater ' + (x.i + 1); };
    var lit = s.list.filter(function (x) { return x.k === 'lit'; });
    if (s.st === 'fault') {
      // short here - the whole message is on the banner, the heater's card and in Diagnostics (a tap away)
      var f = s.list.filter(function (x) { return x.k === 'fault' || x.k === 'gone'; })[0], h = f.h;
      var code = h.ecode > 0 ? ' E-' + (h.ecode < 10 ? '0' : '') + h.ecode : '';
      if (f.k === 'gone') return [short ? who(f) + ' not answering ›' : who(f) + ' stopped answering · details ›', true];
      return [short ? who(f) + ' fault' + code + ' ›' : who(f) + ' fault' + code + ' · tap for details ›', true];
    }
    if (s.st === 'heating') {
      var r = rate(), tail = lit.length > 1 ? ' · both heaters' : ' · ' + who(lit[0]) + ' at level ' + (lit[0].h.level || '?');
      if (s.mode === 'thermo' && s.room != null && s.room < s.sp && r != null && r > 0.01) {
        var m = (s.sp - s.room) / r;
        if (m <= 240) return [(short ? sp + ' in about ' + inMin(m) : sp + ' in about ' + inMin(m) + tail), false];
      }
      if (s.mode === 'manual') return [short ? 'Heating' : (lit.length > 1 ? 'Both heaters · manual' : who(lit[0]) + ' at level ' + (lit[0].h.level || '?') + ' · manual'), false];
      if (s.mode === 'frost') return [short ? 'Frost guard' : 'Frost guard' + tail, false];
      return [short ? 'Warming up' : 'Warming up' + tail, false];
    }
    if (s.st === 'holding') return [short ? 'Holding ' + sp : 'Holding ' + sp + ' · ' + who(lit[0]) + ' at level ' + (lit[0].h.level || '?'), false];
    if (s.st === 'starting') {
      var x = s.list.filter(function (y) { return y.k === 'start'; })[0] || s.list.filter(function (y) { return y.k === 'wait'; })[0];
      var ph = (K.PH[x.h.phase] || K.PH.UNK)[1];
      if (x.k === 'wait') return [short ? 'Waiting to start' : who(x) + ' waiting: ' + (x.h.pendMsg || 'next in line'), false];
      var waits = s.list.some(function (y) { return y.k === 'wait'; });
      return [short ? (x.h.glow ? 'Glow plug heating' : 'Starting') : (x.h.glow ? 'Glow plug heating' : ph) + ' · ' + who(x) + (waits ? ' lights first' : ''), false];
    }
    if (s.st === 'cooling') return [short ? 'Cooling down' : (s.list.filter(function (y) { return y.k === 'cool'; }).length > 1 ? 'Fans clearing the chambers' : 'Fan clearing the chamber'), false];
    if (s.lb && s.lb.block) return [short ? 'Battery low · no starts' : 'Battery low · no new starts until ' + (s.lb.clearV || 12).toFixed(1) + ' V', false];
    if (s.st === 'standby') {
      if (s.mode === 'frost') return [short ? 'Frost guard' : 'Frost guard · starts at ' + tNum(a.frostOn) + '°', false];
      return [short ? 'Holding ' + sp : 'Thermostat on · ' + (a.thStart ? 'starts below ' + tNum(s.sp - a.onBand) + '°' : 'holding ' + sp), false];
    }
    return [short ? 'Heaters off' : 'Tap ON to warm the shed', false];
  }
  function modeTxt(s) { return s.mode === 'thermo' ? 'THERMOSTAT ' + tNum(s.sp) + U() : s.mode === 'frost' ? 'FROST GUARD' : 'MANUAL'; }

  // ------------------------------------------------------------ ON / OFF (single tap - they're the big buttons)
  // ON = thermostat at the setpoint. If the thermostat won't start a heater by itself (room within the restart
  // band, or "start by itself" is off) and the room is under the setpoint, start the lead heater too.
  // OFF = Manual + both heaters off (frost guard too - OFF means off).
  function turnOn() {
    var j = S.j; if (!j) return;
    var s = sys(j), a = s.a;
    if (s.lb && s.lb.block) K.toast(lowWhy(s), 6000);
    if (s.mode === 'thermo') { K.toast(s.running ? 'Already on · thermostat holding ' + tNum(s.sp) + U() : eta(s, j)[0]); return; }
    var kick = !s.running && !(s.lb && s.lb.block) && s.room != null && s.room < s.sp - 0.25 && (!a.thStart || s.room > s.sp - (a.onBand || 0));
    var lead = a.lead || 1;
    K.sendAuto('mode=thermo', function () {
      if (kick) K.cmd('c=on&h=' + lead, true);
      if (!(s.lb && s.lb.block)) K.toast('Thermostat on · holding ' + tNum(s.sp) + U());
    });
  }
  function turnOff() {
    var j = S.j; if (!j) return;
    var s = sys(j);
    if (s.mode === 'manual' && !s.running) { K.toast(s.st === 'cooling' ? 'Already off · fans are clearing the chambers' : 'Already off'); return; }
    K.get('/api/auto?mode=manual').then(function () { return K.cmd('c=off&h=all', !s.running); })
      .then(function () { if (!s.running) K.toast('Off · thermostat stopped'); })
      .catch(function (e) { K.toast(e.message, 5000); });
  }

  // ------------------------------------------------------------ the faces
  var built = null;
  function svgEl(id) { return $(id); }
  function attr(id, k, v) { var e = $(id); if (e && e.getAttribute(k) !== String(v)) e.setAttribute(k, v); }
  function css(id, k, v) { var e = $(id); if (e && e.style[k] !== v) e.style[k] = v; }
  function cls(id, c) { var e = $(id); if (e && e.className !== c) e.className = c; }
  function html(id, h) { var e = $(id); if (e && e._h !== h) { e.innerHTML = h; e._h = h; } }
  var IC = {
    batt: '<svg width="18" height="18" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><rect x="2" y="7" width="17" height="10" rx="2"></rect><path d="M22 11v2"></path></svg>',
    wifi: '<svg width="16" height="16" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" aria-hidden="true"><path d="M2 8.5a15 15 0 0 1 20 0"></path><path d="M5 12a10 10 0 0 1 14 0"></path><path d="M8.5 15.5a5 5 0 0 1 7 0"></path><circle cx="12" cy="19" r="1" fill="currentColor"></circle></svg>',
    power: '<svg width="18" height="18" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.4" stroke-linecap="round" aria-hidden="true"><path d="M12 3v8"></path><path d="M6.3 6.8a8 8 0 1 0 11.4 0"></path></svg>',
    stop: '<svg width="18" height="18" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.4" stroke-linecap="round" aria-hidden="true"><rect x="6" y="6" width="12" height="12" rx="1"></rect></svg>',
    fan: function (c, spin) { return '<svg width="22" height="22" viewBox="0 0 24 24" fill="none" stroke="' + c + '" stroke-width="1.8" stroke-linecap="round" aria-hidden="true"><g class="' + (spin ? 'fx-spin' : '') + '"><circle cx="12" cy="12" r="2"></circle><path d="M12 10C11 6 12 3 15 3c3 0 3 4-1 7"></path><path d="M12 10C11 6 12 3 15 3c3 0 3 4-1 7" transform="rotate(120 12 12)"></path><path d="M12 10C11 6 12 3 15 3c3 0 3 4-1 7" transform="rotate(240 12 12)"></path></g></svg>'; }
  };
  function layers(map) {          // one full-screen layer per state colour; the current one fades in
    return ORDER.map(function (k) { return '<div class="fx-layer" id="fxL_' + k + '" style="background:' + map[k] + '"></div>'; }).join('');
  }
  function showLayer(d) { ORDER.forEach(function (k) { var e = $('fxL_' + k); if (e) e.classList.toggle('on', k === d); }); }

  // ---- EMBER
  var RING = { lo: 40, hi: 90 };   // drawn in F positions whatever the unit
  function emberBuild() {
    return '<div class="fx fx-ember">' +
      '<header class="fxh"><span class="fxbrand">SHED</span><span class="fxbatt" id="fe_bt">' + IC.batt + '<span class="tn" id="fe_bv">--</span> V <span class="fxdir" id="fe_bd"></span></span></header>' +
      '<div class="fe-ring"><div class="fe-pulse" id="fe_pu"></div>' +
      '<svg viewBox="0 0 340 340" aria-hidden="true"><path id="fe_td" stroke="rgba(255,255,255,.28)" stroke-width="2" stroke-linecap="round" fill="none"></path>' +
      '<path id="fe_tl" stroke="#fff" stroke-width="2.6" stroke-linecap="round" fill="none"></path>' +
      '<path id="fe_tr" stroke="#fff" stroke-width="5" stroke-linecap="round" fill="none" opacity=".9"></path>' +
      '<circle id="fe_k1" r="10" fill="#fff"></circle><circle id="fe_k2" r="4"></circle></svg>' +
      '<div class="fe-c"><span class="fe-word" id="fe_w">--</span><span class="fe-num"><b class="tn" id="fe_rt">--</b><i>°</i></span><span class="fe-sub" id="fe_rs">inside the shed</span></div></div>' +
      '<button type="button" class="fe-eta" id="fe_eta" data-fx="eta"></button>' +
      '<div class="fe-sp"><button type="button" class="fe-rb" data-fx="spDown" aria-label="Lower the setpoint">−</button><span class="fe-spv"><small>SET TO</small><b class="tn" id="fe_sp">--</b></span>' +
      '<button type="button" class="fe-rb" data-fx="spUp" aria-label="Raise the setpoint">+</button></div>' +
      '<div class="fe-chips" id="fe_ch"></div>' +
      '<div class="fx-onoff fe-oo"><button type="button" data-fx="on" id="fe_on">ON</button><button type="button" data-fx="off" id="fe_off">OFF</button></div></div>';
  }
  function emberUpd(s, j) {
    var P = EMBER[s.d], b = batt(j, s), F = K.isF();
    txt('fe_bv', b.v1); txt('fe_bd', b.tag || b.dir); cls('fe_bt', 'fxbatt ' + b.lvl);
    var ang = function (vF) { return 135 + (Math.max(RING.lo, Math.min(RING.hi, vF)) - RING.lo) / (RING.hi - RING.lo) * 270; };
    var pt = function (a, r) { var q = a * Math.PI / 180; return [(170 + r * Math.cos(q)).toFixed(1), (170 + r * Math.sin(q)).toFixed(1)]; };
    var rF = s.room == null ? null : K.cToF(s.room), sF = K.cToF(s.sp);
    var run = s.running || s.st === 'heating' || s.st === 'holding';
    var lo = rF == null ? sF : Math.min(rF, sF), hi = rF == null ? sF : Math.max(rF, sF), dim = '', lit = '';
    for (var i = 0; i <= 100; i++) {
      var v = RING.lo + i * 0.5, an = ang(v), p0 = pt(an, 140), p1 = pt(an, 156), seg = 'M' + p0[0] + ',' + p0[1] + 'L' + p1[0] + ',' + p1[1];
      if (run && v >= lo && v <= hi) lit += seg; else dim += seg;
    }
    attr('fe_td', 'd', dim || 'M0,0'); attr('fe_tl', 'd', lit || 'M0,0');
    if (rF != null) { var r0 = pt(ang(rF), 130), r1 = pt(ang(rF), 162); attr('fe_tr', 'd', 'M' + r0[0] + ',' + r0[1] + 'L' + r1[0] + ',' + r1[1]); } else attr('fe_tr', 'd', 'M0,0');
    var k = pt(ang(sF), 148); attr('fe_k1', 'cx', k[0]); attr('fe_k1', 'cy', k[1]); attr('fe_k2', 'cx', k[0]); attr('fe_k2', 'cy', k[1]); attr('fe_k2', 'fill', P[1]);
    $('fe_pu').classList.toggle('on', s.st === 'starting');
    txt('fe_w', WORD[s.st]);
    txt('fe_rt', s.room == null ? '--' : F ? String(Math.round(rF)) : s.room.toFixed(1));
    txt('fe_rs', s.room == null ? 'no room reading' : 'inside the shed');
    var e = eta(s, j); txt('fe_eta', e[0]); $('fe_eta').disabled = !e[1]; $('fe_eta').classList.toggle('tap', e[1]);
    txt('fe_sp', tNum(s.sp) + '°');
    html('fe_ch', s.list.map(function (x) { var o = hv(x, s); return '<button type="button" class="fe-chip" data-fx="heaters"><i style="background:' + (o.k === 'off' ? '#6f7c89' : o.col) + '"></i>Heater ' + o.n + ' · ' + esc(o.chip) + '</button>'; }).join(''));
    var on = s.on;
    $('fe_on').setAttribute('aria-pressed', on); $('fe_off').setAttribute('aria-pressed', !on);
    css('fe_on', 'background', on ? '#fff' : 'transparent'); css('fe_on', 'color', on ? P[1] : '#fff');
    css('fe_off', 'background', on ? 'transparent' : '#fff'); css('fe_off', 'color', on ? '#fff' : P[1]);
  }

  // ---- BIG DIAL
  function dialRange() { return K.isF() ? { lo: 40, hi: 90, big: 10, small: 2 } : { lo: 5, hi: 30, big: 5, small: 1 }; }
  function dialBuild() {
    var R = dialRange(), cx = 170, cy = 165, minor = '', major = '', lab = '';
    var ang = function (v) { return 135 + (Math.max(R.lo, Math.min(R.hi, v)) - R.lo) / (R.hi - R.lo) * 270; };
    var pt = function (a, r) { var q = a * Math.PI / 180; return [(cx + r * Math.cos(q)).toFixed(1), (cy + r * Math.sin(q)).toFixed(1)]; };
    for (var v = R.lo; v <= R.hi; v += R.small) {
      var a = ang(v), big = (v - R.lo) % R.big === 0, p0 = pt(a, big ? 104 : 110), p1 = pt(a, 116), seg = 'M' + p0[0] + ',' + p0[1] + 'L' + p1[0] + ',' + p1[1];
      if (big) { major += seg; var lp = pt(a, 90); lab += '<text x="' + lp[0] + '" y="' + (parseFloat(lp[1]) + 4).toFixed(1) + '" text-anchor="middle" font-size="12" fill="#8d9aa7">' + v + '</text>'; } else minor += seg;
    }
    var p0 = pt(135, 128), p1 = pt(405, 128);
    var track = 'M' + p0[0] + ',' + p0[1] + ' A128,128 0 1 1 ' + p1[0] + ',' + p1[1];
    return '<div class="fx fx-dial">' +
      '<header class="fxh"><span class="fxbrand">SHED HEATERS</span><span class="fd-hv"><b class="tn" id="fd_hv">--</b> V ' + IC.wifi + '</span></header>' +
      '<div class="fd-chip notch" id="fd_chip">--</div>' +
      '<section class="fd-card chamf" id="fd_edge"><div class="fd-in chamf carbon">' +
      '<svg width="340" height="300" viewBox="0 0 340 300" aria-hidden="true" class="fd-g"><defs><linearGradient id="fdFill" gradientUnits="userSpaceOnUse" x1="40" y1="0" x2="300" y2="0"><stop offset="0" stop-color="#8fa9c2"></stop><stop offset="1" id="fd_fc" stop-color="#ff6a2c"></stop></linearGradient></defs>' +
      '<path d="' + track + '" fill="none" stroke="#1a222b" stroke-width="16"></path><path id="fd_fill" fill="none" stroke="url(#fdFill)" stroke-width="16"></path>' +
      '<path d="' + minor + '" stroke="#3a4652" stroke-width="1.4" fill="none"></path><path d="' + major + '" stroke="#8d9aa7" stroke-width="2" fill="none"></path>' + lab +
      '<path id="fd_mk" fill="#f2a93b"></path></svg>' +
      '<div class="fd-c"><span class="fd-num"><b class="tn" id="fd_rt">--</b><i id="fd_ru">°F</i></span><span class="fd-k">ROOM</span><button type="button" class="fd-eta" id="fd_eta" data-fx="eta"></button></div>' +
      '<div class="fd-sp"><button type="button" class="notch fd-sb" data-fx="spDown" aria-label="Lower the setpoint">−</button><span><small>SETPOINT</small><b class="tn" id="fd_sp">--</b></span><button type="button" class="notch fd-sb" data-fx="spUp" aria-label="Raise the setpoint">+</button></div>' +
      '</div></section>' +
      '<div class="fd-hs" id="fd_hs"></div>' +
      '<div class="fx-onoff fd-oo"><button type="button" class="notch" data-fx="on" id="fd_on">' + IC.power + 'ON</button><button type="button" class="notch" data-fx="off" id="fd_off">' + IC.stop + 'OFF</button></div>' +
      '<div class="fd-bat notch" id="fd_bat"><span class="k">BATTERY</span><b class="tn" id="fd_bv">--</b><span class="fd-bd" id="fd_bd"></span></div></div>';
  }
  function dialUpd(s, j) {
    var R = dialRange(), acc = DIALACC[s.d], b = batt(j, s), cx = 170, cy = 165;
    if (built.unit !== K.isF()) { built = null; return render(j); }        // units changed: redraw the scale
    var ang = function (v) { return 135 + (Math.max(R.lo, Math.min(R.hi, v)) - R.lo) / (R.hi - R.lo) * 270; };
    var pt = function (a, r) { var q = a * Math.PI / 180; return [(cx + r * Math.cos(q)).toFixed(1), (cy + r * Math.sin(q)).toFixed(1)]; };
    var tv = function (c) { return c == null ? null : K.isF() ? K.cToF(c) : c; };
    txt('fd_hv', b.v1); cls('fd_hv', 'tn ' + b.lvl);
    var chip = $('fd_chip'); txt('fd_chip', WORD[s.st] + ' · ' + modeTxt(s)); chip.style.color = acc; chip.style.borderColor = acc; chip.style.background = rgba(acc, 0.1);
    var run = s.running || s.lit > 0;
    css('fd_edge', 'background', 'linear-gradient(135deg,' + acc + ' 0%,' + rgba(acc, 0.3) + ' 25%,' + rgba(acc, 0.08) + ' 60%,' + rgba(acc, 0.45) + ' 100%)');
    css('fd_edge', 'filter', 'drop-shadow(0 0 12px ' + rgba(acc, run ? 0.4 : 0.18) + ')');
    attr('fd_fc', 'stop-color', acc);
    var rv = tv(s.room), a1 = rv == null ? 136 : Math.max(136, ang(rv)), q0 = pt(135, 128), q1 = pt(a1, 128);
    attr('fd_fill', 'd', 'M' + q0[0] + ',' + q0[1] + ' A128,128 0 ' + (a1 - 135 > 180 ? 1 : 0) + ' 1 ' + q1[0] + ',' + q1[1]);
    var sa = ang(tv(s.sp)), m0 = pt(sa, 140), m1 = pt(sa - 4, 154), m2 = pt(sa + 4, 154);
    attr('fd_mk', 'd', 'M' + m0[0] + ',' + m0[1] + ' L' + m1[0] + ',' + m1[1] + ' L' + m2[0] + ',' + m2[1] + ' Z');
    txt('fd_rt', s.room == null ? '--' : K.isF() ? String(Math.round(rv)) : rv.toFixed(1)); txt('fd_ru', U());
    var e = eta(s, j, true); txt('fd_eta', e[0]);                        // short: the heater cards say the rest css('fd_eta', 'color', acc); $('fd_eta').disabled = !e[1]; $('fd_eta').classList.toggle('tap', e[1]);
    txt('fd_sp', tNum(s.sp) + U());
    html('fd_hs', s.list.map(function (x) {
      var o = hv(x, s), on = o.k !== 'off';
      var edge = on ? 'linear-gradient(135deg,' + o.col + ',' + rgba(o.col, 0.15) + ' 55%,' + rgba(o.col, 0.5) + ')' : '#2c3742';
      return '<button type="button" class="fd-h chamf" data-fx="heaters" aria-label="Heater ' + o.n + ' details" style="background:' + edge + '"><span class="chamf carbon">' +
        '<span class="r1"><b>HEATER ' + o.n + '</b>' + IC.fan(o.col, o.fan) + '</span><span class="st" style="color:' + o.col + '">' + esc(o.big) + '</span>' +
        '<span class="r3"><span class="k">LEVEL <b>' + (o.lv || '—') + '</b></span><span class="tn ch">' + esc(o.ch) + '</span></span></span></button>';
    }).join(''));
    $('fd_hs').classList.toggle('one', s.list.length < 2);
    var on = s.on;
    $('fd_on').setAttribute('aria-pressed', on); $('fd_off').setAttribute('aria-pressed', !on);
    $('fd_on').classList.toggle('sel', on); $('fd_off').classList.toggle('sel', !on);
    txt('fd_bv', b.v2 + ' V'); cls('fd_bv', 'tn ' + b.lvl);
    txt('fd_bd', (b.tag ? b.tag + (b.dir ? ' · ' : '') : '') + b.dir.toUpperCase());
    css('fd_bd', 'color', b.lvl === 'bad' ? '#ff8a8a' : b.lvl === 'low' ? '#ffd79a' : b.up ? '#5fd38a' : '#ffb066');
    cls('fd_bat', 'fd-bat notch ' + b.lvl);
  }

  // ---- TILES
  function spark(j) {
    var v = [];
    if (S.hour && S.hour.b) v = S.hour.b.map(function (x) { return x == null ? null : +x; });
    else v = (S.bRing || []).map(function (p) { return p[1]; });
    v = v.filter(function (x) { return x != null; });
    if (v.length < 2) return 'M2,17 L158,17';
    var lo = Math.min.apply(null, v), hi = Math.max.apply(null, v); if (hi - lo < 0.2) { var m = (hi + lo) / 2; lo = m - 0.1; hi = m + 0.1; }
    var step = Math.max(1, Math.floor(v.length / 60)), pts = [];
    for (var i = 0; i < v.length; i += step) pts.push(v[i]);
    if (pts[pts.length - 1] !== v[v.length - 1]) pts.push(v[v.length - 1]);
    return pts.map(function (x, i) { return (i ? 'L' : 'M') + (2 + 156 * i / (pts.length - 1)).toFixed(1) + ',' + (30 - 26 * (x - lo) / (hi - lo)).toFixed(1); }).join(' ');
  }
  function tilesBuild() {
    return '<div class="fx fx-tiles">' +
      '<header class="fxh"><span class="ft-brand">Shed</span><span class="ft-link"><i id="ft_dot"></i><span id="ft_lk">ShedlYnk connected</span></span></header>' +
      '<section class="ft-room" aria-label="Room"><div class="ft-layers">' + ORDER.map(function (k) { return '<div class="fx-layer" id="ftL_' + k + '" style="background:' + TILEBG[k] + '"></div>'; }).join('') + '</div>' +
      '<div class="ft-rin"><div class="ft-r1"><span class="ft-w" id="ft_w">--</span><span id="ft_md">Room</span></div>' +
      '<div class="ft-num"><b class="tn" id="ft_rt">--</b><i id="ft_ru">°F</i></div><button type="button" class="ft-eta" id="ft_eta" data-fx="eta"></button></div></section>' +
      '<div class="ft-grid" id="ft_grid">' +
      '<section class="ft-t ft-sp" aria-label="Setpoint"><span class="k">Set to</span><b class="tn" id="ft_sp">--</b><span class="ft-pm"><button type="button" data-fx="spDown" aria-label="Lower the setpoint">−</button><button type="button" data-fx="spUp" aria-label="Raise the setpoint">+</button></span></section>' +
      '<button type="button" class="ft-t ft-bat" id="ft_bat" data-fx="hist" aria-label="Battery history"><span class="k"><span>Battery</span><span id="ft_bd"></span></span><b class="tn" id="ft_bv">--</b>' +
      '<svg width="100%" height="34" viewBox="0 0 160 34" preserveAspectRatio="none" aria-hidden="true"><path id="ft_spk" fill="none" stroke="currentColor" stroke-width="2.4" stroke-linecap="round" stroke-linejoin="round"></path></svg></button>' +
      '<div id="ft_hs" class="ft-hs"></div>' +
      '<button type="button" class="ft-t ft-mode" data-fx="heaters" aria-label="Mode"><span class="k">Mode</span><b id="ft_mode">--</b></button>' +
      '<button type="button" class="ft-t ft-hum" data-fx="hist" aria-label="Humidity"><span class="k">Humidity</span><b id="ft_hum">--</b></button>' +
      '</div>' +
      '<div class="fx-onoff ft-oo"><button type="button" data-fx="on" id="ft_on">ON</button><button type="button" data-fx="off" id="ft_off">OFF</button></div></div>';
  }
  function tilesUpd(s, j) {
    var b = batt(j, s), F = K.isF(), r = j.room || {};
    ORDER.forEach(function (k) { var e = $('ftL_' + k); if (e) e.classList.toggle('on', k === s.d); });
    var ok = S.fails === 0;
    css('ft_dot', 'background', ok ? '#5fd38a' : '#ff7b7b'); txt('ft_lk', ok ? (j.sm ? 'ShedlYnk connected' : 'Controller connected') : 'Not answering');
    txt('ft_w', WORD[s.st]); txt('ft_md', 'Room · ' + (s.mode === 'thermo' ? 'thermostat' : s.mode === 'frost' ? 'frost guard' : 'manual'));
    txt('ft_rt', s.room == null ? '--' : F ? String(Math.round(K.cToF(s.room))) : s.room.toFixed(1)); txt('ft_ru', U());
    var e = eta(s, j); txt('ft_eta', e[0]); $('ft_eta').disabled = !e[1]; $('ft_eta').classList.toggle('tap', e[1]);
    txt('ft_sp', tNum(s.sp) + '°');
    txt('ft_bv', b.v2 + ' V'); txt('ft_bd', b.lvl === 'bad' ? 'No starts' : b.lvl === 'low' ? 'Low' : b.dir); cls('ft_bat', 'ft-t ft-bat ' + b.lvl); attr('ft_spk', 'd', spark(j));
    html('ft_hs', s.list.map(function (x) {
      var o = hv(x, s), bars = [1, 2, 3, 4, 5, 6].map(function (n) { return '<i style="background:' + (n <= o.lv ? o.tile[1] : o.k === 'off' ? '#3a434d' : 'rgba(0,0,0,.14)') + '"></i>'; }).join('');
      return '<button type="button" class="ft-t ft-h" data-fx="heaters" aria-label="Heater ' + o.n + ' details" style="background:' + o.tile[0] + ';color:' + o.tile[1] + '">' +
        '<span class="k"><span>Heater ' + o.n + '</span><span class="tn">' + esc(o.ch) + '</span></span><b>' + esc(o.word) + '</b><span class="ft-bars" aria-hidden="true">' + bars + '</span>' +
        '<small>Level ' + (o.lv || '—') + '</small></button>';
    }).join(''));
    $('ft_grid').classList.toggle('one', s.list.length < 2);
    txt('ft_mode', s.mode === 'thermo' ? 'Thermostat' : s.mode === 'frost' ? 'Frost guard' : 'Manual');
    txt('ft_hum', r.rh != null ? Math.round(r.rh) + '%' : '--');
    var on = s.on;
    $('ft_on').setAttribute('aria-pressed', on); $('ft_off').setAttribute('aria-pressed', !on);
    $('ft_on').classList.toggle('sel', on); $('ft_off').classList.toggle('sel', !on);
  }

  // ---- MIDNIGHT
  function nightBuild() {
    return '<div class="fx fx-night">' +
      '<header class="fxh"><span>SHED</span><span class="tn fn-bt" id="fn_bt">--</span></header>' +
      '<div class="fn-mid"><span class="fn-w" id="fn_w"><i id="fn_dot"></i><span id="fn_wt">--</span></span><b class="fn-num tn" id="fn_rt">--</b>' +
      '<div class="fn-bar"><div id="fn_bar"></div></div><button type="button" class="fn-eta" id="fn_eta" data-fx="eta"></button></div>' +
      '<div class="fn-sp"><button type="button" data-fx="spDown" aria-label="Lower the setpoint">−</button><span><small>SET</small><b class="tn" id="fn_sp">--</b></span><button type="button" data-fx="spUp" aria-label="Raise the setpoint">+</button></div>' +
      '<div class="fx-onoff fn-oo"><button type="button" data-fx="on" id="fn_on">ON</button><button type="button" data-fx="off" id="fn_off">OFF</button></div></div>';
  }
  function nightUpd(s, j) {
    var acc = NIGHT[s.d], b = batt(j, s), F = K.isF();
    txt('fn_bt', b.v1 + ' V ' + (b.lvl ? (b.lvl === 'bad' ? 'LOW · NO STARTS' : 'LOW') : b.dir ? b.dir.charAt(0) === '▲' || b.dir.charAt(0) === '▼' ? b.dir.charAt(0) : '' : ''));
    css('fn_bt', 'color', b.lvl === 'bad' ? '#c26060' : b.lvl === 'low' ? '#b8944e' : '');
    css('fn_w', 'color', acc); css('fn_dot', 'background', acc); css('fn_rt', 'color', acc); css('fn_bar', 'background', acc);
    $('fn_w').classList.toggle('fx-breathe', s.st === 'starting');
    txt('fn_wt', WORD[s.st]);
    txt('fn_rt', s.room == null ? '--' : F ? String(Math.round(K.cToF(s.room))) : s.room.toFixed(1));
    var base = 4.44, pct = s.room == null ? 0 : Math.max(0, Math.min(100, (s.room - base) / Math.max(0.5, s.sp - base) * 100));
    css('fn_bar', 'width', pct.toFixed(1) + '%');
    var e = eta(s, j, true); txt('fn_eta', e[0]); $('fn_eta').disabled = !e[1]; $('fn_eta').classList.toggle('tap', e[1]);
    txt('fn_sp', tNum(s.sp) + '°');
    var on = s.on;
    $('fn_on').setAttribute('aria-pressed', on); $('fn_off').setAttribute('aria-pressed', !on);
    css('fn_on', 'color', on ? acc : '#78818a'); css('fn_on', 'borderColor', on ? acc : '#2a2f35');
    css('fn_off', 'color', on ? '#78818a' : '#c3cad1'); css('fn_off', 'borderColor', on ? '#2a2f35' : '#5a636c');
  }

  var IMPL = {
    ember: { build: emberBuild, upd: emberUpd, bg: function () { return layers({ off: EMBER.off[0], starting: EMBER.starting[0], heating: EMBER.heating[0], holding: EMBER.holding[0], cooling: EMBER.cooling[0], fault: EMBER.fault[0] }); } },
    dial: { build: dialBuild, upd: dialUpd, bg: function () { return '<div class="fx-layer on" style="background:#06080b radial-gradient(ellipse 120% 38% at 50% -4%,rgba(63,208,224,.10),transparent 70%)"></div>'; } },
    tiles: { build: tilesBuild, upd: tilesUpd, bg: function () { return '<div class="fx-layer on" style="background:#0d1014"></div>'; } },
    midnight: { build: nightBuild, upd: nightUpd, bg: function () { return '<div class="fx-layer on" style="background:#000"></div>'; } }
  };

  // the 15 s ring for the trend + sparkline (History shares it)
  var hourBusy = false;
  function feed() {
    if (hourBusy || (S.hourAt && Date.now() - S.hourAt < 60000)) return;
    hourBusy = true;
    K.getJSON('/api/history').then(function (h) { S.hour = h; S.hourAt = Date.now(); }).catch(function () { }).then(function () { hourBusy = false; });
  }

  function current() { return S.preview || S.face; }
  function render(j) {
    var id = current(), I = IMPL[id], host = $('v-home');
    if (!I || !j) return;
    if (!built || built.id !== id) {
      host.innerHTML = previewBar(id) + I.build();
      $('faceBg').innerHTML = I.bg();
      built = { id: id, unit: K.isF(), pv: S.preview };
    } else if (built.pv !== S.preview) { built = null; return render(j); }
    var s = sys(j);
    showLayer(s.d);
    var fl = $('fxL_fault'); if (fl) fl.classList.toggle('flash', s.st === 'fault');
    document.body.dataset.fx = id; document.body.dataset.fxs = s.d;
    I.upd(s, j);
    feed();
  }
  function previewBar(id) {
    if (!S.preview) return '';
    return '<div class="fx-pv"><span>PREVIEW · ' + esc(faceName(id)) + '</span><button type="button" data-fx="use">USE THIS</button><button type="button" data-fx="unprev" aria-label="Close the preview">✕</button></div>';
  }
  function reset() { built = null; }

  // ------------------------------------------------------------ Settings card
  function pickerHTML() {
    return '<section class="card" id="g_face"><div class="frame chamf"><div class="inner chamf-in carbon"><div class="hhead" style="padding-bottom:6px"><h3 style="color:var(--cyan)">HOME STYLE</h3><span class="read">Only the Home tab changes</span></div>' +
      '<div class="fx-pick" role="radiogroup" aria-label="Home style">' + FACES.map(function (f) {
        return '<div class="fx-row notch" id="fxr_' + f.id + '"><button type="button" role="radio" data-face="' + f.id + '" aria-checked="false"><span class="th" style="background:' + f.thumb + '"></span>' +
          '<span class="tx"><b>' + f.name + '</b><small>' + esc(f.desc) + '</small></span><span class="dot"></span></button>' +
          (f.id === 'classic' ? '<span class="eye" aria-hidden="true"></span>' : '<button type="button" class="eye notch" data-prev="' + f.id + '" aria-label="Preview ' + f.name + '"><svg width="18" height="18" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M2 12s3.6-7 10-7 10 7 10 7-3.6 7-10 7S2 12 2 12z"></path><circle cx="12" cy="12" r="3"></circle></svg></button>') +
          '</div>';
      }).join('') + '</div><p class="msg" style="padding:10px 16px 14px">Saved on this phone. ShedlYnk and your other settings aren\'t touched. With any style but Classic, the heater cards, modes and levels are on the HEATERS tab.</p></div></div></section>';
  }
  function pickerUpd() {
    FACES.forEach(function (f) {
      var r = $('fxr_' + f.id); if (!r) return;
      var on = f.id === S.face;
      r.classList.toggle('sel', on);
      r.querySelector('[data-face]').setAttribute('aria-checked', on ? 'true' : 'false');
    });
  }
  function setFace(id) {
    if (IDS.indexOf(id) < 0) id = 'classic';
    S.face = id; S.preview = null; built = null;
    try { localStorage.setItem('shedFace', id); } catch (e) { }
  }

  // taps; true = handled
  function click(t) {
    var a = t.dataset || {};
    if (a.face) { if (a.face !== S.face) { setFace(a.face); K.toast('Home style: ' + faceName(a.face)); K.navChanged(); } pickerUpd(); return true; }
    if (a.prev) { S.preview = a.prev; built = null; K.show('home'); return true; }
    if (!a.fx) return false;
    var f = a.fx;
    if (f === 'spDown' || f === 'spUp') { K.stepVal('sp', f === 'spUp' ? 1 : -1); return true; }
    if (f === 'on') { turnOn(); return true; }
    if (f === 'off') { turnOff(); return true; }
    if (f === 'heaters') { K.show('dash'); return true; }
    if (f === 'hist') { K.show('hist'); return true; }
    if (f === 'eta') { K.show('diag'); return true; }
    if (f === 'use') { var id = S.preview; setFace(id); K.toast('Home style: ' + faceName(id)); K.navChanged(); K.show('home'); return true; }
    if (f === 'unprev') { S.preview = null; built = null; K.navChanged(); K.show('set'); return true; }
    return false;
  }

  return { ids: IDS, render: render, reset: reset, pickerHTML: pickerHTML, pickerUpd: pickerUpd, click: click, setFace: setFace, sys: sys, current: current };
};
