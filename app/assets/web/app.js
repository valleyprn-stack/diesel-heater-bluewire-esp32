/* Shed Heater app v2.1 (Nov 18 2026) - the app's own screens, served from inside the APK under
   /__shedapp/ on the controller's address, so every /api/ call is same-origin and the ESP32 serves
   nothing new. Dashboard (Sample A cards), History, Settings, Diagnostics. Works with controller
   v2.0.x too; the lead-heater choice needs v2.1.
   v2.5.0 (Nov 27 2026): HOME STYLES (faces.js) - Classic (this dashboard), Ember, Big Dial, Tiles, Midnight, picked
   in Settings. With anything but Classic the Home tab is the face and this dashboard becomes the HEATERS tab.
   History: every range shows chambers, power level, room and battery (coarser the further back); the run time per
   hour, starts, light-up time, charge % and charging-split charts are gone. ShedlYnk 1.5.0 low-battery rules
   (amber at 11.8 V, no new starts at 11.5 V) show on the battery readout and as lines on the battery charts. */
(function () {
  'use strict';
  var APPV = '2.5.0';
  var NB = window.ShedApp || null;                    // the Android side (notifications, address)
  var S = {
    j: null, view: 'dash', fails: 0, pt: 0, built: 0, nh: 0,
    pend: {}, pendT: 0, arm: null, setBuilt: false,
    hist: null, histAt: 0, hour: null, hourAt: 0, day: null, dayAt: 0, range: 'day',
    diag: '', diagAt: 0, logPaused: false,
    face: 'classic', preview: null, flow: null, rRing: []      // v2.5.0
  };
  var FX = null;                                       // v2.5.0: the home styles (faces.js), set up at the bottom
  var $ = function (id) { return document.getElementById(id); };
  function esc(s) { return String(s == null ? '' : s).replace(/[&<>"]/g, function (c) { return { '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c]; }); }
  function pad2(n) { return (n < 10 ? '0' : '') + n; }
  function clamp(v, a, b) { return Math.max(a, Math.min(b, v)); }

  // ---------------------------------------------------------------- units
  function isF() { return !S.j || S.j.unit !== 'C'; }
  function U() { return isF() ? '°F' : '°C'; }
  function tNum(c, dec) {                              // a temperature (C in) as shown
    if (c === null || c === undefined || isNaN(c)) return '--';
    if (isF()) return String(Math.round(c * 9 / 5 + 32));
    return dec === 0 ? String(Math.round(c)) : (Math.round(c * 2) / 2).toFixed(1);
  }
  function tVal(c) { return c === null || c === undefined ? null : (isF() ? c * 9 / 5 + 32 : c); }
  function dNum(d) { return isF() ? String(Math.round(d * 9 / 5)) : (Math.round(d * 2) / 2).toFixed(1); }
  function cToF(c) { return c * 9 / 5 + 32; }
  function hms(s) { if (s < 0 || s == null) return '—'; var h = Math.floor(s / 3600), m = Math.floor(s % 3600 / 60); return h + ':' + pad2(m) + ':' + pad2(Math.floor(s % 60)); }
  function hrs(s) { if (s == null) return '—'; if (s < 3600) return Math.round(s / 60) + ' min'; return (s / 3600).toFixed(s < 36000 ? 1 : 0) + ' h'; }
  function mins(v) { if (v >= 60 && v % 60 === 0) return v / 60 + ' h'; if (v > 60) return Math.floor(v / 60) + ' h ' + v % 60 + ' min'; return v + ' min'; }
  function fwText(n) { if (!n) return '?'; return Math.floor(n / 100) + '.' + Math.floor(n / 10) % 10 + '.' + n % 10; }
  // v2.2.0: ShedlYnk (the S3 screen) answers with the old controller's API ("fw":221) plus its own version in "sm"
  // (its status has two "unit" keys - "shedlynk", then F/C - and JSON.parse keeps the last, so go by "sm")
  function ctlText(j) { return j.sm ? 'ShedlYnk ' + j.sm : 'controller ' + fwText(j.fw); }

  // ---------------------------------------------------------------- talking to the controller
  function get(path) {
    return fetch(path, { cache: 'no-store' }).then(function (r) {
      return r.text().then(function (t) { if (!r.ok) throw new Error(t || ('HTTP ' + r.status)); return t; });
    });
  }
  function getJSON(path) { return get(path).then(function (t) { return JSON.parse(t); }); }

  var toastT = 0;
  function toast(msg, ms) {
    var t = $('toast'); t.textContent = msg; t.classList.add('show');
    clearTimeout(toastT); toastT = setTimeout(function () { t.classList.remove('show'); }, ms || 3200);
  }
  function cap(s) { s = String(s || ''); return s.charAt(0).toUpperCase() + s.slice(1); }

  function poll() {
    clearTimeout(S.pt);
    if (document.hidden) { S.pt = setTimeout(poll, 3000); return; }
    getJSON('/api/status').then(function (j) {
      S.j = j; S.fails = 0;
      $('offline').hidden = true;
      S.flow = flowNow(j);                             // v2.5.0: once per reading (it keeps its own ring)
      if (j.room && j.room.t != null) { var rr = S.rRing, tn = Date.now(); if (!rr.length || tn - rr[rr.length - 1][0] >= 10000) rr.push([tn, j.room.t]); while (rr.length && tn - rr[0][0] > 900000) rr.shift(); }
      render();
      tellApp(j);
    }).catch(function (e) {
      S.fails++;
      if (S.fails >= 3 || !S.j) showOffline(e && e.message);
    }).then(function () {
      S.pt = setTimeout(poll, S.fails ? 3000 : (S.view === 'hist' ? 10000 : 2000));
    });
  }
  function showOffline(why) {
    $('offline').hidden = false;
    $('offTry').textContent = 'Trying again every few seconds' + (S.fails > 1 ? ' (tried ' + S.fails + ')' : '') + (why && !/fetch/i.test(why) ? ' · ' + why : '');
    $('sub').textContent = 'Not reachable';
  }
  function tellApp(j) {
    if (!NB || !NB.seen) return;
    try {
      var st = String(j.state || '');
      if (j.heaters) { var a = j.heaters.map(function (h) { return h.state; }); st = a.indexOf('RUN') >= 0 ? 'RUN' : a.indexOf('COOL') >= 0 ? 'COOL' : a.indexOf('FAULT') >= 0 ? 'FAULT' : st; }
      NB.seen(st, !!(j.safe && j.safe.ask));
    } catch (e) { /* not in the app */ }
  }

  function cmd(q, quiet) {
    if (/[?&]?c=on(&|$)/.test(q) && NB && NB.startPressed) { try { NB.startPressed(); } catch (e) { } }
    return get('/api/cmd?' + q).then(function (t) {
      if (/^waiting/.test(t)) toast(cap(t.replace(/^waiting: /, '')), 4500);
      else if (!quiet) toast(cap(t));
    }).catch(function (e) { toast(e.message, 5000); }).then(function () { setTimeout(poll, 300); });
  }

  // tap twice within 3 s for anything that changes who's in charge
  function armed(key, prompt) {
    if (S.arm && S.arm.key === key && Date.now() < S.arm.until) { S.arm = null; render(); return true; }
    S.arm = { key: key, until: Date.now() + 3000 };
    toast(prompt, 3000);
    render();
    setTimeout(function () { if (S.arm && Date.now() >= S.arm.until) { S.arm = null; render(); } }, 3100);
    return false;
  }
  function isArmed(key) { return S.arm && S.arm.key === key && Date.now() < S.arm.until; }

  // ---------------------------------------------------------------- render
  function render() {
    var j = S.j; if (!j) return;
    renderHeader(j); renderBanners(j);
    if (S.view === 'home' && FX) FX.render(j);
    if (S.view === 'dash') renderDash(j);
    if (S.view === 'set') renderSettings(j);
    if (S.view === 'diag') renderDiag(j);
  }
  function renderHeader(j) {
    var n = j.heaters ? j.heaters.filter(function (h) { return h.live; }).length : 0;
    var nh = j.nh || 1;
    $('sub').textContent = (j.ip || '') + ' · fw ' + fwText(j.fw) + ' · ' + (nh > 1 ? (n === 2 ? 'both answering' : n + ' of 2 answering') : (n ? 'answering' : 'not answering'));
    var on = true; try { on = NB && NB.notifyOn ? !!NB.notifyOn() : true; } catch (e) { }
    $('bell').classList.toggle('off', !on);
    $('bellX').style.display = on ? 'none' : '';
  }

  function renderBanners(j) {
    var b = [], sf = j.safe || {};
    if (sf.hi) b.push('<div class="banner bad notch"><b>MASTER SHUT-OFF</b>Room went over ' + tNum(sf.limit) + U() + ' - both heaters off, no starts until it\'s under ' + tNum(sf.clear) + U() + '.</div>');
    if (sf.ask) {
      var left = sf.left >= 0 ? ' Shuts off in ' + Math.floor(sf.left / 60) + ':' + pad2(sf.left % 60) + ' unless you keep it.' : '';
      b.push('<div class="banner warn notch"><b>STILL NEED THE HEAT?</b>The Manual run timer is up.' + left +
        '<div class="row"><button class="btn warn" type="button" data-act="keep">KEEP RUNNING</button><button class="btn red" type="button" data-act="alloff">TURN OFF</button></div></div>');
    }
    // the controller's banner repeats the worst heater alert (already on that heater's card) and the
    // keep-running / shut-off ones above - only show what isn't on screen yet
    var dup = sf.hi || sf.ask || (j.heaters || []).some(function (h, i) { return h.alert && (j.alert === h.alert || j.alert === 'Heater ' + (i + 1) + ': ' + h.alert); });
    var onFace = S.view === 'home' && FX && FX.sys(j).st === 'fault';                    // v2.5.0: the face already says it
    if (j.alert && !(dup && (S.view === 'dash' || onFace)) && !sf.hi && !sf.ask) b.push('<div class="banner ' + (j.alertLvl === 'bad' ? 'bad' : 'warn') + ' notch">' + esc(j.alert) + '</div>');
    var html = b.join('');
    var el = $('banners');
    if (el._h !== html) { el.innerHTML = html; el._h = html; }
  }

  // ---------------------------------------------------------------- dashboard
  var PH = {
    IDLE: ['STANDBY', 'Standby · ready to start'], START: ['STARTING', 'Start requested'], FAN: ['FAN UP', 'Fan spinning up'],
    PREHEAT: ['PREHEAT', 'Glow plug heating the burner screen'], IGNITION: ['IGNITION', 'Fuel on, lighting'], RUN: ['RUNNING', 'Burning'],
    SHUTDOWN: ['SHUTDOWN', 'Fuel off, burning out'], CLEARING: ['CLEARING', 'Glow plug clearing the chamber'],
    PURGE: ['PURGE', 'Fan cooling the chamber'], COOL: ['COOLING', 'Cooling down'], FAULT: ['FAULT', 'Stopped on a fault'], UNK: ['WAITING', 'Waiting for the heater']
  };
  var SEG = ['M15.94,54.07 A27,27 0 0 1 9.04,37.41', 'M9.04,34.59 A27,27 0 0 1 15.94,17.93', 'M17.93,15.94 A27,27 0 0 1 34.59,9.04',
    'M37.41,9.04 A27,27 0 0 1 54.07,15.94', 'M56.06,17.93 A27,27 0 0 1 62.96,34.59', 'M62.96,37.41 A27,27 0 0 1 56.06,54.07'];

  function cardHTML(n, solo) {
    var segs = SEG.map(function (d, k) { return '<path id="s' + n + '_' + (k + 1) + '" d="' + d + '" fill="none" stroke="#1f2730" stroke-width="6"></path>'; }).join('');
    return '<section class="card" id="hc' + n + '" aria-label="Heater ' + n + '"><div class="frame chamf"><div class="inner chamf-in carbon">' +
      '<div class="tabrow"><div class="tab"><h2>' + (solo ? 'HEATER' : 'HEATER ' + n) + '</h2><span class="tstate" id="hs' + n + '">[—]</span></div><span class="chip notch" id="hr' + n + '" hidden></span></div>' +
      '<p class="msg" id="hm' + n + '">—</p>' +
      '<div class="hbody"><div class="art" id="ha' + n + '"></div><div class="stats">' +
      '<div style="display:flex;flex-direction:column"><span class="k">CHAMBER</span><span class="big tn" id="hc' + n + 'v">—</span></div>' +
      '<div class="srow"><span class="k" id="htk' + n + '">THIS RUN</span><span class="v tn" id="ht' + n + '">—</span></div>' +
      '<div class="lamps"><span class="lamp" id="lf' + n + '" style="--lc:#6fd3ff"><i></i>FAN</span><span class="lamp" id="lg' + n + '" style="--lc:#ffb347"><i></i>GLOW</span><span class="lamp" id="lp' + n + '" style="--lc:#ffd36b"><i></i>FUEL</span></div>' +
      '</div></div>' +
      '<div class="ctrl"><button class="btn-main notch" type="button" id="bt' + n + '" data-h="' + n + '">' +
      '<svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.2" stroke-linecap="round" aria-hidden="true"><path d="M12 3v8"></path><path d="M6.3 6.8a8 8 0 1 0 11.4 0"></path></svg><span id="btl' + n + '">START</span></button>' +
      '<div class="dial"><svg width="72" height="72" viewBox="0 0 72 72" aria-hidden="true"><circle cx="36" cy="36" r="21" fill="#0a0e12" stroke="#1d252d"></circle>' + segs + '</svg>' +
      '<div class="c"><b class="tn" id="lv' + n + '">—</b><small>LEVEL</small></div></div></div>' +
      // v2.1.3: one button per level - tap the one you want, the controller gets it there (after it's lit)
      '<div class="lvrow" role="group" aria-label="Heater ' + n + ' fan speed">' + [1, 2, 3, 4, 5, 6].map(function (k) {
        return '<button class="lvb notch" type="button" id="lb' + n + '_' + k + '" data-h="' + n + '" data-lv="' + k + '" aria-label="Heater ' + n + ' level ' + k + '">' + k + '<i style="--h:' + (k * 2 + 2) + 'px"></i></button>';
      }).join('') + '</div>' +
      '</div></div></section>';
  }

  function buildCards(j) {
    var nh = Math.max(1, (j.heaters || []).length && (j.nh || 1));
    if (S.built === nh) return;
    var html = ''; for (var n = 1; n <= nh; n++) html += cardHTML(n, nh === 1);
    $('cards').innerHTML = html; S.built = nh;
    for (n = 1; n <= nh; n++) HeaterArt.mount($('ha' + n), { phase: 'IDLE', level: 1, chamber: 60, uid: 'h' + n, accent: '#f2a93b' });
  }

  function setAcc(el, hex, on) {
    var n = parseInt(hex.slice(1), 16);
    el.style.setProperty('--acc', hex);
    el.style.setProperty('--acc-rgb', (n >> 16) + ',' + ((n >> 8) & 255) + ',' + (n & 255));
    el.classList.toggle('on', !!on);
  }
  function txt(id, v) { var e = $(id); if (e && e.textContent !== v) e.textContent = v; }

  function lvTarget(h, n) {
    var loc = S.lvTap && S.lvTap[n];
    if (loc && Date.now() < loc.until) return loc.k === h.level && h.state === 'RUN' && h.phase === 'RUN' ? 0 : loc.k;
    return h.lvT || 0;
  }
  function heaterInfo(h, i, j) {
    var a = j.auto || {}, ph = h.phase || 'UNK', n = i + 1;
    var r = { acc: '#f2a93b', on: false, label: 'STANDBY', msg: PH.IDLE[1], cls: '', artPh: 'IDLE', running: false, lit: false };
    if (!h.seen) { r.acc = '#6f7c89'; r.label = 'NOT CONNECTED'; r.msg = 'Not connected - check its blue wire (Nano D' + (i + 2) + '), its ground and its power'; }
    else if (!h.live && h.state !== 'COOL') { r.acc = '#6f7c89'; r.label = 'NOT ANSWERING'; r.msg = 'Stopped answering - check its blue wire (Nano D' + (i + 2) + ') and its power'; }
    else if (h.state === 'FAULT') { r.acc = '#ff6b6b'; r.label = 'FAULT' + (h.ecode > 0 ? ' E-' + pad2(h.ecode) : ''); r.msg = 'Stopped on a fault' + (h.ecode > 0 ? ' (E-' + pad2(h.ecode) + ' on its display)' : '') + '. START tries again.'; }
    else if (h.state === 'RUN' || h.state === 'COOL') {
      r.acc = '#3fd0e0'; r.on = true; r.running = h.state === 'RUN'; r.lit = h.state === 'RUN' && ph === 'RUN';
      r.label = (PH[ph] || PH.UNK)[0]; r.msg = (PH[ph] || PH.UNK)[1]; r.artPh = PH[ph] ? ph : (h.state === 'RUN' ? 'RUN' : 'PURGE');
      if (r.lit) r.msg = 'Burning at level ' + h.level + (h.role === 'lead' ? (a.mode === 'frost' ? ' · frost guard' : ' · leads the warm-up') : h.role === 'helper' ? ' · helping, off at the setpoint' : '');
    }
    else if (h.state === 'UNK' && h.live) {          // v2.1.3: answering, but in a way we can't read (clock display in temp mode)
      var hot = h.chamberC != null && h.chamberC > 60;
      r.acc = '#f2a93b'; r.label = "CAN'T READ"; r.cls = hot ? 'warn' : ''; r.hot = hot; r.artPh = hot ? 'RUN' : 'IDLE'; r.on = hot;
      r.msg = hot ? "Can't read it but it's hot - probably burning. Display in temp mode? Hold its settings button."
                  : "Can't read its status right now";
    }
    var tg = lvTarget(h, n);
    if (tg && h.state === 'RUN' && !h.alert) r.msg = r.lit ? 'Going to level ' + tg + ' (now ' + h.level + ')' : (PH[ph] || PH.UNK)[1] + ' · level ' + tg + ' once it\'s burning';
    else if (tg && h.pend === 'on') r.msg = 'Start waiting · level ' + tg + ' once it\'s burning';
    if (h.pend === 'on') { r.label = 'WAITING'; r.acc = '#f2a93b'; }
    if (h.pend === 'on' && !tg) r.msg = 'Start waiting: ' + (h.pendMsg || 'next in line');
    if (h.pend === 'off') r.msg = 'Stop waiting: ' + (h.pendMsg || 'next in line');
    if (h.stale && h.live) { r.msg += ' · readings are old'; }
    if (h.alert) { r.msg = h.alert; r.cls = h.alertLvl === 'bad' ? 'bad' : 'warn'; }
    return r;
  }

  function renderDash(j) {
    buildCards(j);
    var hs = j.heaters || [];
    var auto = (j.auto || {}).mode || 'manual';
    for (var i = 0; i < S.built; i++) {
      var h = hs[i], n = i + 1; if (!h) continue;
      var r = heaterInfo(h, i, j), card = $('hc' + n);
      setAcc(card, r.acc, r.on);
      txt('hs' + n, '[' + r.label + ']');
      var rc = $('hr' + n), role = h.role === 'lead' && hs.length > 1 && auto !== 'manual' ? 'LEADS' : h.role === 'helper' ? 'HELPS' : '';
      rc.hidden = !role; txt('hr' + n, role);
      var m = $('hm' + n); if (m.textContent !== r.msg) m.textContent = r.msg; m.className = 'msg ' + r.cls;
      var c = h.chamberC;
      txt('hc' + n + 'v', c === null || c === undefined ? '—' : (h.approx ? '~' : '') + tNum(c, 0) + U());
      var ce = $('hc' + n + 'v'), cf = c == null ? null : cToF(c);
      ce.style.color = cf == null ? '' : cf > 250 ? 'var(--hot)' : cf > 140 ? 'var(--warm)' : '';
      var st = h.stats || {};
      if (st.runFor >= 0) { txt('htk' + n, 'THIS RUN'); txt('ht' + n, hms(st.runFor)); }
      else { txt('htk' + n, st.clock === false ? 'SINCE BOOT' : 'TODAY'); txt('ht' + n, st.today != null ? hrs(st.today) : '—'); }
      $('lf' + n).classList.toggle('on', r.on);
      $('lg' + n).classList.toggle('on', !!h.glow && h.live);
      $('lp' + n).classList.toggle('on', !!h.pump && h.live);
      HeaterArt.update($('ha' + n), { phase: r.artPh, level: h.level || 1, chamber: c == null ? (r.on ? 200 : 60) : cf, uid: 'h' + n, accent: r.acc });
      // main button
      var bt = $('bt' + n), lab = 'START', cls = '';
      if (h.pend) { lab = 'CANCEL'; cls = 'cancel'; }
      else if (h.state === 'RUN') { lab = 'STOP'; cls = 'stop'; }
      bt.className = 'btn-main notch ' + cls;
      bt.disabled = !h.pend && h.state !== 'RUN' && h.state !== 'COOL' && !h.live;
      if (bt.disabled) lab = 'OFFLINE';
      else if (r.hot) { bt.disabled = true; lab = 'START'; }     // can't read it but it's hot: START would be a power press on a burning heater
      txt('btl' + n, lab);
      bt.setAttribute('aria-label', cap(lab.toLowerCase()) + ' heater ' + n);
      // level
      for (var k = 1; k <= 6; k++) $('s' + n + '_' + k).setAttribute('stroke', k <= h.level && r.running ? (r.lit ? r.acc : 'rgba(63,208,224,.4)') : '#1f2730');
      txt('lv' + n, r.running && h.level ? String(h.level) : '—');
      $('lv' + n).style.color = r.lit ? r.acc : '#a7b3bf';
      // level buttons: on while it's burning or lighting (or a start is waiting); new firmware holds the level until it's lit
      var tg = lvTarget(h, n), canSet = h.live && (h.state === 'RUN' || h.pend === 'on') && ((j.fw || 0) >= 213 || r.lit);
      for (k = 1; k <= 6; k++) {
        var lb = $('lb' + n + '_' + k), cur = r.lit && h.level === k;
        lb.disabled = !canSet;
        lb.classList.toggle('cur', cur && !tg);
        lb.classList.toggle('was', cur && !!tg);
        lb.classList.toggle('tgt', tg === k);
        lb.classList.toggle('armed', isArmed('lvl' + n + '_' + k));
        lb.setAttribute('aria-pressed', tg === k || (cur && !tg) ? 'true' : 'false');
      }
    }
    renderRoom(j);
  }

  var DIAL = { lo: 40, hi: 70 };                 // setpoint dial, deg F
  function pt(a, rad) { var t = a * Math.PI / 180; return [80 + rad * Math.cos(t), 80 + rad * Math.sin(t)]; }
  function renderRoom(j) {
    var a = j.auto || {}, r = j.room || {}, sf = j.safe || {}, F = isF();
    var names = { manual: 'MANUAL', thermo: 'THERMOSTAT', frost: 'FROST GUARD' };
    txt('modeName', '[' + (names[a.mode] || '—') + ']');
    txt('roomT', r.t === null || r.t === undefined ? '--' : (F ? String(Math.round(cToF(r.t))) : r.t.toFixed(1)));
    txt('roomU', U());
    txt('roomRh', r.t === null || r.t === undefined ? (r.reads ? 'Room sensor stopped answering' : r.fails > 3 ? 'No reading - check the room sensor' : 'Waiting for the room sensor') : (r.rh != null ? Math.round(r.rh) + '% humidity' : ''));
    // v2.2.0: battery - ShedlYnk's calibrated reading to the hundredth ("batt"); an older controller only has the
    // heaters' own whole-volt readings, so show one of those (no decimals) if it's fresh
    var bb = $('battBox'), bv = typeof j.batt === 'number' ? j.batt : null, whole = false;
    if (bv === null && j.batt === undefined) {
      (j.heaters || []).forEach(function (h) { if (bv === null && h.volts > 0 && h.vage <= 120) { bv = h.volts; whole = true; } });
    }
    bb.hidden = bv === null;
    if (bv !== null) {
      txt('battV', whole ? String(Math.round(bv)) : bv.toFixed(2));
      var fw = whole ? null : S.flow, fe = $('battFlow');                // v2.4.0: which way the power is going
      var lb = (j.auto || {}).lowBatt, has = !!(lb && lb.warnV);         // v2.5.0: ShedlYnk 1.5.0 decides "low" (held 3 min, glow plug dips ignored)
      var low = has ? lb.warn && !lb.block : bv < 11.8 && bv >= 11.5, bad = has ? lb.block : bv < 11.5;
      if (fe) {
        fe.textContent = bad && has ? 'LOW · NO STARTS' : (low && has ? 'LOW · ' : '') + (fw === 'in' ? '▲ CHARGING' : fw === 'out' ? '▼ DRAINING' : fw === 'rest' ? 'RESTING' : '');
        fe.className = 'bf ' + (bad && has ? 'bad' : low && has ? 'low' : fw || '');
      }
      bb.classList.toggle('low', !!low); bb.classList.toggle('bad', !!bad);
    }
    txt('shutChip', 'SHUT-OFF AT ' + tNum(sf.limit || 23.9) + U());
    // setpoint dial (always drawn in F positions, labels in the page's unit)
    var spC = aval('sp'), spF = cToF(spC);
    var ang = function (vF) { return 135 + (clamp(vF, DIAL.lo, DIAL.hi) - DIAL.lo) / (DIAL.hi - DIAL.lo) * 270; };
    var a0 = pt(135, 56), va = ang(spF), a1 = pt(va, 56);
    $('spArc').setAttribute('d', 'M' + a0[0].toFixed(2) + ',' + a0[1].toFixed(2) + ' A56,56 0 ' + (va - 135 > 180 ? 1 : 0) + ' 1 ' + a1[0].toFixed(2) + ',' + a1[1].toFixed(2));
    $('spKnob').setAttribute('cx', a1[0].toFixed(2)); $('spKnob').setAttribute('cy', a1[1].toFixed(2));
    if (r.t != null) { var rp = pt(ang(cToF(r.t)), 56); $('spRoom').setAttribute('cx', rp[0].toFixed(2)); $('spRoom').setAttribute('cy', rp[1].toFixed(2)); }
    txt('spLo', F ? '40' : '4'); txt('spHi', F ? '70' : '21');
    txt('spT', tNum(spC) + '°');
    $('spBox').classList.toggle('dim', a.mode !== 'thermo');
    // messages
    var m1 = a.mode === 'manual' ? 'Manual. Each heater holds the level you set.' + (sf.mtOn ? ' Asks after ' + mins(sf.mtMin) + ' if you still need it.' : '')
      : a.mode === 'frost' ? 'Frost guard: starts at ' + tNum(a.frostOn) + U() + ', runs at level ' + a.frostLvl + ' until ' + tNum(a.frostOff) + U() + '.' + (a.msg ? ' ' + a.msg : '')
        : (a.msg || 'Thermostat holding ' + tNum(spC) + U() + '.');
    txt('autoMsg', m1);
    var two = (j.heaters || []).length > 1 && j.heaters[1].seen, m2 = '';
    if (two && a.mode !== 'manual') {
      var anyOn = j.heaters.some(function (h) { return h.state === 'RUN' || h.state === 'COOL'; });
      if (a.dMsg) m2 = a.dMsg;
      else if (!anyOn) m2 = 'Next ' + (a.mode === 'frost' ? 'run' : 'warm-up') + ': heater ' + a.lead + ' leads' + (a.dAlt === false ? ' (your pick)' : ' (taking turns)') +
        (a.mode === 'thermo' && a.dual ? ' · both if it\'s ' + dNum(a.dBand) + '°+ below' : '');
    }
    txt('dualMsg', m2); $('dualMsg').hidden = !m2;
    [].forEach.call($('modeSeg').children, function (b) {
      b.classList.toggle('sel', b.dataset.m === a.mode);
      b.classList.toggle('armed', isArmed('mode' + b.dataset.m));
      b.setAttribute('aria-pressed', b.dataset.m === a.mode ? 'true' : 'false');
    });
  }

  // ---------------------------------------------------------------- settings (shared values + pending edits)
  var DEF = {
    sp: { t: 'abs', lo: 4.44, hi: 21.11 }, onBand: { t: 'dlt', lo: 0.3, hi: 5 }, ease: { t: 'dlt', lo: 0.5, hi: 10 }, offBand: { t: 'dlt', lo: 0.3, hi: 6 },
    frostOn: { t: 'abs', lo: -20, hi: 15 }, frostOff: { t: 'abs', lo: -15, hi: 21.11 }, frostLvl: { t: 'lvl', lo: 1, hi: 6 },
    minRun: { t: 'min', lo: 10, hi: 180, st: 5 }, minOff: { t: 'min', lo: 5, hi: 120, st: 5 }, coldRest: { t: 'min', lo: 30, hi: 360, st: 15 },
    mtMin: { t: 'min', lo: 60, hi: 720, st: 30 }, dBand: { t: 'dlt', lo: 1, hi: 20 }, dOff: { t: 'dlt', lo: 0, hi: 5.6 }
  };
  function cfg() {
    var j = S.j || {}, a = j.auto || {}, sf = j.safe || {}, o = {};
    for (var k in a) o[k] = a[k];
    if (sf.mtMin !== undefined) { o.mtOn = sf.mtOn; o.mtMin = sf.mtMin; }
    if (sf.spMax) DEF.sp.hi = DEF.frostOff.hi = sf.spMax;
    return o;
  }
  function aval(k) { return S.pend[k] !== undefined ? S.pend[k] : cfg()[k]; }
  function fmtV(k, v) {
    if (v === undefined || v === null) return '--';
    var t = DEF[k].t;
    if (t === 'abs') return tNum(v) + U();
    if (t === 'dlt') return dNum(v) + U();
    if (t === 'lvl') return 'L' + v;
    return mins(v);
  }
  function stepVal(k, d) {
    var v = aval(k); if (v === undefined) return;
    var D = DEF[k], t = D.t, F = isF(), n;
    if (t === 'abs') n = F ? ((Math.round(cToF(v)) + d) - 32) * 5 / 9 : Math.round(v * 2) / 2 + d * 0.5;
    else if (t === 'dlt') n = F ? (Math.round(v * 9 / 5) + d) * 5 / 9 : Math.round(v * 2) / 2 + d * 0.5;
    else if (t === 'lvl') n = v + d;
    else n = v + d * (D.st || 5);
    n = clamp(n, D.lo, D.hi);
    // keep the settings consistent with each other
    var gap = 1.12;                                               // 2 F
    if (k === 'frostOff') n = Math.max(n, aval('frostOn') + gap);
    if (k === 'frostOn') n = Math.min(n, aval('frostOff') - gap);
    if (k === 'dOff') n = Math.min(n, aval('dBand') - gap);
    if (k === 'dBand') n = Math.max(n, aval('dOff') + gap);
    if (t === 'abs' || t === 'dlt') n = Math.round(n * 100) / 100;
    if (n === v) return;
    S.pend[k] = n; render();
    clearTimeout(S.pendT); S.pendT = setTimeout(flushPend, 700);
  }
  function flushPend() {
    var q = [], sent = {};
    for (var k in S.pend) { q.push(k + '=' + S.pend[k]); sent[k] = S.pend[k]; }
    if (!q.length) return;
    sendAuto(q.join('&'), function () { setTimeout(function () { for (var k in sent) if (S.pend[k] === sent[k]) delete S.pend[k]; render(); }, 2500); },
      function () { for (var k in sent) delete S.pend[k]; render(); });
  }
  function sendAuto(q, ok, bad) {
    get('/api/auto?' + q).then(function () { if (ok) ok(); setTimeout(poll, 250); })
      .catch(function (e) { toast(cap(e.message.replace(/; $/, '')), 5000); if (bad) bad(); });
  }
  function setFlag(k, on) { S.pend[k] = on; render(); sendAuto(k + '=' + (on ? 1 : 0), function () { setTimeout(function () { delete S.pend[k]; render(); }, 2500); }, function () { delete S.pend[k]; render(); }); }

  var GROUPS = [
    { id: 'th', title: 'THERMOSTAT', rows: [
      ['step', 'sp', 'Hold the room at', 'tops out at 70°F (21°C) - the master shut-off sits at 75°F (24°C)'],
      ['tog', 'thStart', 'Start a heater by itself', 'when the room cools to the restart point'],
      ['step', 'onBand', 'Restart when it\'s this far', 'below the setpoint', 'thStart'],
      ['tog', 'thFull', 'Full power to warm up', 'level 6 while the room is far off'],
      ['step', 'ease', 'Full power until within', 'of the setpoint', 'thFull'],
      ['tog', 'thSmooth', 'Smooth hold', 'eases in, then finds the level that holds the room'],
      ['tog', 'shutoff', 'Shut off when warm', 'otherwise it idles at level 1'],
      ['step', 'offBand', 'Shut off when this far', 'above the setpoint, after 5 min at idle', 'shutoff'],
      ['note', 'nOff', '']]
    },
    { id: 'two', title: 'TWO HEATERS', two: true, rows: [
      ['tog', 'dAlt', 'Take turns leading', 'heater 1 one time, heater 2 the next - even wear. Thermostat and frost guard.'],
      ['lead', 'dFix', 'Lead heater', 'the one that always goes first while taking turns is off'],
      ['tog', 'swap', 'Heater 1 is on Nano D3', 'blue wires swapped at the Nano - the numbers follow the heaters. Both heaters off to change it.'],
      ['tog', 'dual', 'Second heater on a cold start', 'thermostat only: helps until the room is up, then shuts off - and comes back if one heater can\'t keep up'],
      ['step', 'dBand', 'Both heaters when it\'s more than', 'below the setpoint', 'dual'],
      ['step', 'dOff', 'Helper shuts off', 'below the setpoint (0 = right at it) - always at least 2°F (1°C) under the line above', 'dual'],
      ['info', 'glow', 'Glow plugs never on together', 'every start and stop waits until the other heater is lit and its chamber is at 100°C (212°F), or it\'s done clearing']]
    },
    { id: 'fr', title: 'FROST GUARD', rows: [
      ['step', 'frostOn', 'Start when it drops to', ''],
      ['step', 'frostOff', 'Run until it reaches', 'then shut off - always at least 2°F (1°C) above the start'],
      ['step', 'frostLvl', 'Run at level', 'low and long is easiest on the heater'],
      ['tog', 'frBoost', 'Boost if it keeps dropping', 'level 5 when it falls well below the start temperature'],
      ['note', 'nBoost', ''],
      ['tog', 'frIdle', 'Idle on cold nights', 'if it has to restart soon after a stop, it idles at level 1 instead of cycling'],
      ['step', 'coldRest', 'Cold night if it restarts within', 'of its last stop', 'frIdle']]
    },
    { id: 'lim', title: 'RUN LIMITS · THERMOSTAT + FROST GUARD', rows: [
      ['step', 'minRun', 'Minimum run', 'before an automatic stop'],
      ['step', 'minOff', 'Minimum rest', 'before an automatic restart'],
      ['tog', 'dispManual', 'Heater display takes over', 'STOP on the leading heater\'s own display switches to Manual']]
    },
    { id: 'safe', title: 'SAFETY', rows: [
      ['hi', 'hi', 'Master shut-off', 'both heaters off in every mode, no starts until it cools back down'],
      ['tog', 'mtOn', 'Keep-running check', 'Manual only: asks if you still need it, shuts off 15 min later if nobody answers'],
      ['step', 'mtMin', 'Ask after', 'of running in Manual', 'mtOn']]
    },
    { id: 'app', title: 'APP + CONTROLLER', rows: [
      ['unit', 'unit', 'Units', ''],
      ['poll', 'poll', 'Chamber reading every', 'how often each heater is asked for its chamber temperature'],
      ['notify', 'notify', 'Notifications', 'what pops up on the phone while a heater runs'],
      ['addr', 'addr', 'Controller address', ''],
      ['ver', 'ver', 'Versions', '']]
    }
  ];
  var POLLS = [2, 5, 10, 15, 30, 60];

  function buildSettings() {
    var h = '';
    GROUPS.forEach(function (g) {
      h += '<section class="card" id="g_' + g.id + '"><div class="frame chamf"><div class="inner chamf-in carbon"><p class="sh">' + g.title + '</p><div class="rows">';
      g.rows.forEach(function (r) {
        var type = r[0], k = r[1], label = r[2], sub = r[3], lb = '<span class="lbl">' + label + (sub ? '<small>' + sub + '</small>' : '') + '</span>';
        if (type === 'step') h += '<div class="srow2" id="r_' + k + '">' + lb + '<div class="stepper"><button class="step notch" type="button" data-k="' + k + '" data-d="-1" aria-label="' + label + ' down">−</button><b class="tn" id="v_' + k + '">--</b><button class="step notch" type="button" data-k="' + k + '" data-d="1" aria-label="' + label + ' up">+</button></div></div>';
        else if (type === 'tog') h += '<div class="srow2" id="r_' + k + '">' + lb + '<input type="checkbox" class="tog" data-t="' + k + '" id="g_' + k + '" aria-label="' + label + '"></div>';
        else if (type === 'note') h += '<div class="srow2 note" id="r_' + k + '" hidden></div>';
        else if (type === 'info') h += '<div class="srow2" id="r_' + k + '">' + lb + '<span class="info">ALWAYS</span></div>';
        else if (type === 'hi') h += '<div class="srow2" id="r_' + k + '">' + lb + '<span class="info tn" id="v_hi">--</span></div>';
        else if (type === 'lead') h += '<div class="srow2" id="r_' + k + '">' + lb + '<div class="minis" role="group" aria-label="Lead heater"><button type="button" data-fix="1" class="notch">H1</button><button type="button" data-fix="2" class="notch">H2</button></div></div><div class="srow2 note" id="n_lead" hidden></div>';
        else if (type === 'unit') h += '<div class="srow2">' + lb + '<div class="minis" role="group" aria-label="Units"><button type="button" data-u="F" class="notch">°F</button><button type="button" data-u="C" class="notch">°C</button></div></div>';
        else if (type === 'poll') h += '<div class="srow2">' + lb + '<div class="stepper"><button class="step notch" type="button" data-poll="-1" aria-label="Read less often">−</button><b class="tn" id="v_poll">--</b><button class="step notch" type="button" data-poll="1" aria-label="Read more often">+</button></div></div>';
        else if (type === 'notify') h += '<div class="srow2">' + lb + '<button class="link" type="button" data-act="notify">Open ›</button></div>';
        else if (type === 'addr') h += '<div class="srow2">' + lb + '<button class="link" type="button" data-act="addr" id="v_addr">--</button></div>';
        else if (type === 'ver') h += '<div class="srow2">' + lb + '<span class="info tn" id="v_ver" style="font-size:13px;text-align:right">--</span></div>';
      });
      h += '</div></div></div></section>';
    });
    $('v-set').innerHTML = (FX ? FX.pickerHTML() : '') + h; S.setBuilt = true;
  }

  function renderSettings(j) {
    if (!S.setBuilt) buildSettings();
    if (FX) FX.pickerUpd();
    var c = cfg(), a = j.auto || {}, sf = j.safe || {};
    var two = (j.heaters || []).length > 1 && j.heaters[1].seen;
    $('g_two').hidden = !two;
    for (var k in DEF) { var e = $('v_' + k); if (e) txt('v_' + k, fmtV(k, aval(k))); }
    document.querySelectorAll('#v-set .tog').forEach(function (t) {
      var k = t.dataset.t, v = S.pend[k] !== undefined ? S.pend[k] : c[k];
      if (t.checked !== !!v) t.checked = !!v;
      t.disabled = v === undefined;
    });
    // rows that only matter when their toggle is on
    GROUPS.forEach(function (g) { g.rows.forEach(function (r) { if (r[4]) { var on = S.pend[r[4]] !== undefined ? S.pend[r[4]] : c[r[4]]; $('r_' + r[1]).classList.toggle('off', !on); } }); });
    // stepper ends
    document.querySelectorAll('#v-set [data-k]').forEach(function (b) {
      var k = b.dataset.k, v = aval(k), D = DEF[k]; if (v === undefined) { b.disabled = true; return; }
      var lo = D.lo, hi = D.hi;
      if (k === 'frostOff') lo = Math.max(lo, aval('frostOn') + 1.1);
      if (k === 'frostOn') hi = Math.min(hi, aval('frostOff') - 1.1);
      if (k === 'dOff') hi = Math.min(hi, aval('dBand') - 1.1);
      if (k === 'dBand') lo = Math.max(lo, aval('dOff') + 1.1);
      b.disabled = b.dataset.d < 0 ? v <= lo + 0.01 : v >= hi - 0.01;
    });
    // lead heater
    var hasFix = a.dFix !== undefined, alt = S.pend.dAlt !== undefined ? S.pend.dAlt : a.dAlt, fix = S.pend.dFix !== undefined ? S.pend.dFix : a.dFix;
    document.querySelectorAll('#v-set [data-fix]').forEach(function (b) {
      var n = +b.dataset.fix;
      b.classList.toggle('sel', hasFix && !alt && fix === n);
      b.disabled = !hasFix || alt;
      b.setAttribute('aria-pressed', hasFix && !alt && fix === n ? 'true' : 'false');
    });
    $('r_dFix').classList.toggle('off', !hasFix || !!alt);
    var nl = $('n_lead');
    var lt = !hasFix ? 'Picking the lead heater needs controller v2.1 (you\'re on ' + fwText(j.fw) + ') - until then heater 1 leads whenever taking turns is off.'
      : alt ? 'Taking turns: heater ' + a.lead + ' leads next.' : '';
    nl.hidden = !lt; if (nl.textContent !== lt) nl.textContent = lt;
    // notes that flag settings working against each other
    var nOff = $('r_nOff'), so = S.pend.shutoff !== undefined ? S.pend.shutoff : c.shutoff;
    var t1 = so && aval('sp') + aval('offBand') >= (sf.limit || 23.9) - 0.1 ? 'With the setpoint at ' + tNum(aval('sp')) + U() + ' the master shut-off (' + tNum(sf.limit || 23.9) + U() + ') gets there first.' : '';
    nOff.hidden = !t1; if (nOff.textContent !== t1) nOff.textContent = t1;
    var nB = $('r_nBoost'), fb = S.pend.frBoost !== undefined ? S.pend.frBoost : c.frBoost;
    var t2 = fb && aval('frostLvl') >= 5 ? 'Boost does nothing while frost guard already runs at level ' + aval('frostLvl') + '.' : '';
    nB.hidden = !t2; if (nB.textContent !== t2) nB.textContent = t2;
    txt('v_hi', tNum(sf.limit || 23.9) + U() + ' · clears ' + tNum(sf.clear || 21.1) + U() + (sf.trips ? ' · tripped ' + sf.trips + '×' : ''));
    document.querySelectorAll('#v-set [data-u]').forEach(function (b) { b.classList.toggle('sel', b.dataset.u === (j.unit || 'F')); });
    var p0 = (j.heaters && j.heaters[0] && j.heaters[0].poll) || 0;
    txt('v_poll', p0 ? p0 + ' s' : 'off');
    txt('v_addr', location.host + ' ›');
    txt('v_ver', 'app ' + APPV + ' · ' + ctlText(j) + ' · Nano bridge ' + (j.bridge ? (j.bridge / 10).toFixed(1) : '?'));
  }

  // ---------------------------------------------------------------- history
  // Data: /api/history (last hour, 15 s; levels from fw 2.1.1), /api/history?span=day (fw 2.1.1: 24 h a minute
  // at a time - chamber, level, state per heater + room), /api/hist (hours for 7 days, days for a year, per-heater
  // split, and from 2.1.1 "cham": chamber + level per heater per day).
  var C1 = '#d4732c', C2 = '#1a9fae', CR = '#9cb8d2';
  var LVC = ['#6b3a1a', '#8c4c1f', '#ad5f24', '#cc732c', '#e68f45', '#f7b37a'];      // level mix L1..L6 (ordinal, checked)
  var DAYN = ['Sun', 'Mon', 'Tue', 'Wed', 'Thu', 'Fri', 'Sat'], MON = ['Jan', 'Feb', 'Mar', 'Apr', 'May', 'Jun', 'Jul', 'Aug', 'Sep', 'Oct', 'Nov', 'Dec'];
  function dayDate(d) { return new Date(d * 86400000); }                       // local day number -> read with UTC getters
  function dayLabel(d, long) { var x = dayDate(d); return long ? DAYN[x.getUTCDay()] + ' ' + MON[x.getUTCMonth()] + ' ' + x.getUTCDate() : MON[x.getUTCMonth()] + ' ' + x.getUTCDate(); }
  function clock(ms) { var x = new Date(ms), h = x.getHours(); return (h % 12 || 12) + ':' + pad2(x.getMinutes()) + (h < 12 ? 'a' : 'p'); }
  function hourLabel(ms) { var h = new Date(ms).getHours(); return (h % 12 || 12) + (h < 12 ? 'a' : 'p'); }
  function niceMax(v, steps) {
    if (!(v > 0)) return steps[0];
    for (var i = 0; i < steps.length; i++) if (v <= steps[i]) return steps[i];
    return Math.ceil(v / steps[steps.length - 1]) * steps[steps.length - 1];
  }
  function tf(v) { return v == null ? '—' : (isF() ? Math.round(v) : (Math.round(v * 10) / 10).toFixed(1)) + U(); }   // a value already in the page's unit

  // One chart: stacked bars, lines (optionally stepped), low-high ranges (one set per heater, side by side) and
  // state strips. Tap / drag reads the values out in the header.
  var GEO = { w: 340, h: 168, x0: 36, x1: 334, y0: 10, y1: 134 };
  var CH = {};
  function chart(o) {
    var G = GEO, n = o.n, sw = (G.x1 - G.x0) / n, sv = '', i;
    var Y = function (v) { return G.y1 - (G.y1 - G.y0) * (v - o.yMin) / (o.yMax - o.yMin); };
    var X = function (k) { return G.x0 + sw * (k + 0.5); };
    o.yTicks.forEach(function (t) { var y = Y(t).toFixed(1); sv += '<line class="gl" x1="' + G.x0 + '" x2="' + G.x1 + '" y1="' + y + '" y2="' + y + '"></line><text class="ax" x="' + (G.x0 - 6) + '" y="' + (+y + 3.5) + '" text-anchor="end">' + o.yFmt(t) + '</text>'; });
    if (o.ref != null && o.ref >= o.yMin && o.ref <= o.yMax) {
      var yr = Y(o.ref).toFixed(1);
      sv += '<line x1="' + G.x0 + '" x2="' + G.x1 + '" y1="' + yr + '" y2="' + yr + '" stroke="#ffd2a8" stroke-width="1.5" stroke-dasharray="5 4" opacity=".8"></line><text class="ax" x="' + G.x1 + '" y="' + (+yr - 4) + '" text-anchor="end" style="fill:#ffd2a8">' + o.refLabel + '</text>';
    }
    (o.refs || []).forEach(function (rf) {                // v2.5.0: e.g. the low-battery lines
      if (rf.v < o.yMin || rf.v > o.yMax) return;
      var yy = Y(rf.v).toFixed(1);
      sv += '<line x1="' + G.x0 + '" x2="' + G.x1 + '" y1="' + yy + '" y2="' + yy + '" stroke="' + rf.c + '" stroke-width="1.2" stroke-dasharray="4 4" opacity=".75"></line><text class="ax" x="' + (G.x0 + 4) + '" y="' + (rf.below ? +yy + 10 : +yy - 3) + '" text-anchor="start" style="fill:' + rf.c + '">' + rf.label + '</text>';
    });
    if (o.bars) {
      var bw = Math.max(1.5, Math.min(18, sw * (sw < 4 ? 0.8 : 0.64)));
      for (i = 0; i < n; i++) {
        var segs = o.bars[i] || [], base = 0, tot = segs.reduce(function (a, s) { return a + (s.v > 0 ? s.v : 0); }, 0), drawn = 0, first = true;
        segs.forEach(function (s) {
          if (!(s.v > 0)) return;
          var yb = Y(base), yt = Y(base + s.v); base += s.v; drawn += s.v;
          var top = drawn >= tot - 1e-9, gap = first ? 0 : 2; first = false;
          var x = X(i) - bw / 2, hgt = Math.max(1, yb - yt - gap), rr = top ? Math.min(4, bw / 2, hgt) : 0, y = yt;
          if (rr) sv += '<path fill="' + s.c + '" d="M' + x.toFixed(1) + ',' + (y + hgt).toFixed(1) + ' V' + (y + rr).toFixed(1) + ' Q' + x.toFixed(1) + ',' + y.toFixed(1) + ' ' + (x + rr).toFixed(1) + ',' + y.toFixed(1) + ' H' + (x + bw - rr).toFixed(1) + ' Q' + (x + bw).toFixed(1) + ',' + y.toFixed(1) + ' ' + (x + bw).toFixed(1) + ',' + (y + rr).toFixed(1) + ' V' + (y + hgt).toFixed(1) + ' Z"></path>';
          else sv += '<rect fill="' + s.c + '" x="' + x.toFixed(1) + '" y="' + y.toFixed(1) + '" width="' + bw.toFixed(1) + '" height="' + hgt.toFixed(1) + '"></rect>';
        });
      }
    }
    (o.ranges || []).forEach(function (set) {
      var off = (set.off || 0) * sw, w = Math.max(2, Math.min(7, sw * (o.ranges.length > 1 ? 0.24 : 0.4)));
      set.v.forEach(function (r, k) {
        if (!r) return;
        var x = (X(k) + off).toFixed(1);
        if (r.lo != null && r.hi != null) sv += '<line x1="' + x + '" x2="' + x + '" y1="' + Y(clamp(r.lo, o.yMin, o.yMax)).toFixed(1) + '" y2="' + Y(clamp(r.hi, o.yMin, o.yMax)).toFixed(1) + '" stroke="' + set.c + '" stroke-width="' + w.toFixed(1) + '" stroke-linecap="round" opacity="' + (set.op || 0.55) + '"></line>';
        if (r.mid != null) sv += '<circle cx="' + x + '" cy="' + Y(clamp(r.mid, o.yMin, o.yMax)).toFixed(1) + '" r="3.2" fill="' + (set.dot || '#e6edf3') + '" stroke="#0b0f14" stroke-width="1.5"></circle>';
      });
    });
    (o.lines || []).forEach(function (L) {
      var segs = [], cur = null;
      for (i = 0; i < n; i++) {
        var v = L.v[i];
        if (v === null || v === undefined || isNaN(v)) { cur = null; continue; }
        if (!cur) { cur = []; segs.push(cur); }
        var y = Y(clamp(v, o.yMin, o.yMax));
        if (L.step && cur.length) cur.push([X(i) - sw / 2, cur[cur.length - 1][1]], [X(i) - sw / 2, y]);
        cur.push([X(i), y]);
      }
      segs.forEach(function (sg) {
        if (sg.length === 1) sv += '<circle cx="' + sg[0][0].toFixed(1) + '" cy="' + sg[0][1].toFixed(1) + '" r="2.5" fill="' + L.c + '"></circle>';
        else sv += '<polyline fill="none" stroke="' + L.c + '" stroke-width="2" stroke-linejoin="round" stroke-linecap="round" points="' + sg.map(function (q) { return q[0].toFixed(1) + ',' + q[1].toFixed(1); }).join(' ') + '"></polyline>';
      });
      if (L.dots) for (i = 0; i < n; i++) if (L.v[i] != null) sv += '<circle cx="' + X(i).toFixed(1) + '" cy="' + Y(clamp(L.v[i], o.yMin, o.yMax)).toFixed(1) + '" r="4" fill="' + L.c + '" stroke="#0b0f14" stroke-width="2"></circle>';
    });
    (o.strips || []).forEach(function (st, k) {
      var y = G.y1 + 5 + k * 7, run = null;
      for (i = 0; i <= n; i++) {
        var ch = i < n ? st.s.charAt(i) : '', col = ch === 'R' ? st.c : ch === 'C' ? st.cc : ch === 'F' ? '#ff6b6b' : null;
        if (run && col !== run.c) { sv += '<rect x="' + (G.x0 + sw * run.i).toFixed(1) + '" y="' + y + '" width="' + Math.max(1, sw * (i - run.i)).toFixed(1) + '" height="5" rx="1" fill="' + run.c + '"></rect>'; run = null; }
        if (col && !run) run = { i: i, c: col };
      }
    });
    var yl = G.y1 + (o.strips ? 5 + o.strips.length * 7 : 0) + 14;
    o.xTicks.forEach(function (t) { var x = t[0] === 'end' ? G.x1 : t[0] === 'start' ? G.x0 : X(t[0]); var an = t[0] === 'end' ? 'end' : t[0] === 'start' ? 'start' : 'middle'; sv += '<text class="ax" x="' + x.toFixed(1) + '" y="' + yl + '" text-anchor="' + an + '">' + t[1] + '</text>'; });
    if (o.empty) sv += '<text class="ax" x="' + ((G.x0 + G.x1) / 2) + '" y="' + ((G.y0 + G.y1) / 2) + '" text-anchor="middle" style="font-size:12px">' + esc(o.empty) + '</text>';
    sv += '<line class="cur" id="cur_' + o.id + '" x1="-9" x2="-9" y1="' + G.y0 + '" y2="' + G.y1 + '" style="display:none"></line>';
    sv += '<rect x="' + G.x0 + '" y="0" width="' + (G.x1 - G.x0) + '" height="' + yl + '" fill="transparent" data-ch="' + o.id + '"></rect>';
    var H = yl + 6;
    var legend = o.legend ? '<div class="legend">' + o.legend.map(function (l) { return '<span><i class="' + (l.dash ? 'dash' : '') + '" style="--c:' + l.c + '"></i>' + l.t + '</span>'; }).join('') + '</div>' : '';
    CH[o.id] = { o: o, n: n, sw: sw };
    return '<section class="card"><div class="frame chamf"><div class="inner chamf-in carbon"><div class="hhead"><h3>' + o.title + '</h3><span class="read tn" id="rd_' + o.id + '">' + esc(o.summary || '') + '</span></div>' +
      (o.note ? '<p class="msg" style="padding-top:4px">' + esc(o.note) + '</p>' : '') +
      '<div class="chart"><svg viewBox="0 0 ' + G.w + ' ' + H + '" role="img" aria-label="' + esc(o.title) + '">' + sv + '</svg></div>' + legend + '</div></div></section>';
  }
  function chartPoint(id, clientX, svg) {
    var c = CH[id]; if (!c || !svg) return;
    var r = svg.getBoundingClientRect(), x = (clientX - r.left) / r.width * GEO.w;
    var i = clamp(Math.floor((x - GEO.x0) / c.sw), 0, c.n - 1);
    var cx = GEO.x0 + c.sw * (i + 0.5), l = $('cur_' + id);
    l.setAttribute('x1', cx.toFixed(1)); l.setAttribute('x2', cx.toFixed(1)); l.style.display = '';
    txt('rd_' + id, c.o.read(i));
  }
  function tiles(list) { return '<section class="card"><div class="frame chamf"><div class="inner chamf-in carbon"><div class="tiles">' + list.map(function (t) { return '<div class="tile notch"><span class="k">' + t[0] + '</span><span class="v tn">' + t[1] + '</span>' + (t[2] ? '<small>' + t[2] + '</small>' : '') + '</div>'; }).join('') + '</div></div></div></section>'; }
  function emptyCard(msg) { return '<section class="card"><div class="frame chamf"><div class="inner chamf-in carbon"><p class="empty">' + esc(msg) + '</p></div></div></section>'; }
  function noteCard(title, msg) { return '<section class="card"><div class="frame chamf"><div class="inner chamf-in carbon"><div class="hhead"><h3>' + title + '</h3></div><p class="empty">' + esc(msg) + '</p></div></div></section>'; }

  function loadHist(force) {
    var now = Date.now(), r = S.range, p = [];
    if (r === 'hour' && (force || now - S.hourAt > 14000)) p.push(getJSON('/api/history').then(function (h) { S.hour = h; S.hourAt = Date.now(); }));
    if (r === 'day' && (force || now - S.dayAt > 55000)) p.push(getJSON('/api/history?span=day').then(function (h) { S.day = h && h.step === 60 ? h : null; S.dayAt = Date.now(); }));
    if (r !== 'hour' && (force || now - S.histAt > 60000)) p.push(getJSON('/api/hist').then(function (h) { S.hist = h; S.histAt = Date.now(); }));
    if (!p.length) { renderHist(); return; }
    var have = r === 'hour' ? S.hour : r === 'day' ? (S.hist && S.dayAt) : S.hist;
    if (!have) $('histBody').innerHTML = emptyCard('Loading…');
    Promise.all(p).then(renderHist).catch(function (e) { if (!have) $('histBody').innerHTML = emptyCard('Couldn\'t load the history: ' + e.message); });
  }

  function renderHist() {
    [].forEach.call($('histSeg').children, function (b) { b.classList.toggle('sel', b.dataset.r === S.range); b.setAttribute('aria-pressed', b.dataset.r === S.range ? 'true' : 'false'); });
    CH = {};
    var y = window.scrollY;
    var html = S.range === 'hour' ? histHour() : S.range === 'day' ? histDay() : S.range === 'year' ? histYear() : histDays(S.range === 'week' ? 7 : 30);
    var b = $('histBody'); if (b._h !== html) { b.innerHTML = html; b._h = html; window.scrollTo(0, y); }
  }
  function two() { var j = S.j; return !!(j && j.heaters && j.heaters[1] && j.heaters[1].seen) || (S.hist && S.hist.nh > 1); }
  function spRef() { var a = (S.j || {}).auto || {}; return a.mode === 'thermo' && a.sp != null ? tVal(a.sp) : null; }
  function tempAxis(vals, pad) {
    var v = vals.filter(function (x) { return x != null && !isNaN(x); });
    if (!v.length) return { lo: isF() ? 30 : 0, hi: isF() ? 80 : 25, ticks: isF() ? [30, 55, 80] : [0, 10, 20] };
    var st = isF() ? 10 : 5, lo = Math.floor((Math.min.apply(null, v) - pad) / st) * st, hi = Math.ceil((Math.max.apply(null, v) + pad) / st) * st;
    if (hi - lo < 2 * st) hi = lo + 2 * st;
    var ticks = [], step = (hi - lo) / st > 5 ? st * 2 : st; for (var t = lo; t <= hi + 1e-9; t += step) ticks.push(t);
    return { lo: lo, hi: hi, ticks: ticks };
  }
  function chamAxis() { return isF() ? { lo: 0, hi: 500, ticks: [0, 250, 500] } : { lo: 0, hi: 260, ticks: [0, 125, 250] }; }
  function lvlVals(str) { return String(str || '').split('').map(function (ch) { var n = +ch; return n >= 1 && n <= 6 ? n : null; }); }
  function leg2(a, b) { return two() ? [{ t: a || 'Heater 1', c: C1 }, { t: b || 'Heater 2', c: C2 }] : null; }
  function strips(h) {
    var s = [{ s: h.s || '', c: C1, cc: 'rgba(212,115,44,.45)' }];
    if (two()) s.push({ s: h.s2 || '', c: C2, cc: 'rgba(26,159,174,.45)' });
    return s;
  }
  function avgLit(c, l) { var s = 0, k = 0; for (var i = 0; i < c.length; i++) if (c[i] != null && l[i] != null) { s += c[i]; k++; } return k ? s / k : null; }

  // the short-range charts (hour and 24 h): chambers, power level, room
  function shortCharts(id, h, n, ago, xt, note) {
    var u = U(), have2 = two();
    var c1 = (h.c || []).map(tVal), c2 = (h.c2 || []).map(tVal), room = (h.r || []).map(tVal);
    var l1 = lvlVals(h.l), l2 = lvlVals(h.l2), hasL = h.l !== undefined;
    var ca = chamAxis(), peak = Math.max.apply(null, c1.concat(have2 ? c2 : []).filter(function (v) { return v != null; }).concat([-999]));
    var lines = [{ v: c1, c: C1 }]; if (have2) lines.push({ v: c2, c: C2 });
    var leg = leg2(); if (leg) leg.push({ t: 'bars: running · faded = cooling', c: '#3a4652' });
    var out = chart({ id: id + 'c', title: 'CHAMBERS', n: n, lines: lines, strips: strips(h), yMin: ca.lo, yMax: ca.hi, yTicks: ca.ticks, yFmt: function (t) { return t + '°'; },
      xTicks: xt, legend: leg || [{ t: 'bars: running · faded = cooling', c: '#3a4652' }], summary: peak > -999 ? 'peak ' + Math.round(peak) + u : '', note: note,
      read: function (i) { var a = ago(i) + ': ' + (have2 ? 'H1 ' : '') + (c1[i] == null ? '—' : Math.round(c1[i]) + u) + (l1[i] ? ' L' + l1[i] : ''); if (have2) a += ' · H2 ' + (c2[i] == null ? '—' : Math.round(c2[i]) + u) + (l2[i] ? ' L' + l2[i] : ''); return a; },
      empty: peak <= -999 ? 'No chamber readings - they log while a heater runs' : '' });
    if (hasL) {
      var ll = [{ v: l1, c: C1, step: true }]; if (have2) ll.push({ v: l2, c: C2, step: true });
      var anyL = l1.concat(have2 ? l2 : []).some(function (v) { return v != null; });
      out += chart({ id: id + 'l', title: 'POWER LEVEL', n: n, lines: ll, yMin: 0.5, yMax: 6.5, yTicks: [1, 3, 6], yFmt: function (t) { return 'L' + t; },
        xTicks: xt, legend: leg2(), summary: 'while lit',
        read: function (i) { return ago(i) + ': ' + (have2 ? 'H1 ' + (l1[i] ? 'L' + l1[i] : 'off') + ' · H2 ' + (l2[i] ? 'L' + l2[i] : 'off') : (l1[i] ? 'L' + l1[i] : 'off')); },
        empty: anyL ? '' : 'No heater lit in this window' });
    }
    var ref = spRef(), ax = tempAxis(room.concat(ref != null ? [ref] : []), 2);
    var lastR = room.filter(function (v) { return v != null; }).pop();
    out += chart({ id: id + 'r', title: 'ROOM', n: n, lines: [{ v: room, c: CR }], yMin: ax.lo, yMax: ax.hi, yTicks: ax.ticks, yFmt: function (t) { return Math.round(t) + '°'; },
      ref: ref, refLabel: ref != null ? 'set ' + Math.round(ref) + '°' : '', xTicks: xt, summary: lastR != null ? 'now ' + tf(lastR) : '',
      read: function (i) { return ago(i) + ': ' + (room[i] == null ? 'no reading' : tf(room[i])); }, empty: lastR == null ? 'No room readings in this window' : '' });
    return { html: out, c1: c1, c2: c2, l1: l1, l2: l2, room: room, peak: peak };
  }


  // ---------------------------------------------------------------- battery history (v2.4.0)
  // /api/history "b" (last hour, 15 s) and ?span=day "b" (24 h, a minute) in volts; /api/hist "bh" hours
  // [hr, low, high, avg, resting|null] and "bd" days [day, low, high, avg, rest low|null, rest high|null,
  // minutes on charge], centivolts.
  // v2.4.0: every range reads like the HOUR chart - one voltage line, with a bar under it that says which way the
  // power is going. There's no current sensor, so the direction comes from the voltage:
  //   CHARGING  13.1 V or more (a lead-acid battery only sits that high while current goes in - solar / charger),
  //             or climbing 0.03 V+ in 5 min with the heaters off
  //   DRAINING  a heater running and the battery under 13.1 V, or falling 0.03 V+ in 5 min
  //   RESTING   neither
  var CB = '#8fd694', CIN = '#8fd694', COUT = '#ffb347', CREST = '#4a5866';
  function cvv(v) { return v == null ? null : v / 100; }
  function vAxis(vals) {
    var v = vals.filter(function (x) { return x != null && !isNaN(x); });
    if (!v.length) return { lo: 11, hi: 14, ticks: [11, 12.5, 14] };
    var lo = Math.floor((Math.min.apply(null, v) - 0.1) * 2) / 2, hi = Math.ceil((Math.max.apply(null, v) + 0.1) * 2) / 2;
    if (hi - lo < 1) hi = lo + 1;
    if (Math.round((hi - lo) * 2) % 2) hi += 0.5;              // whole-volt span, so the middle tick is a half volt
    return { lo: lo, hi: hi, ticks: [lo, (lo + hi) / 2, hi] };
  }
  function vFmt(t) { return (t % 1 ? t.toFixed(1) : String(t)) + 'V'; }
  var FLOW_TXT = { 'in': 'charging', out: 'draining', rest: 'resting' };
  function flowOf(v, dv5, heaterOn) {
    if (v == null) return null;
    if (v >= 13.1) return 'in';
    if (heaterOn) return 'out';
    if (dv5 != null && dv5 >= 0.03) return 'in';
    if (dv5 != null && dv5 <= -0.03) return 'out';
    return 'rest';
  }
  // per-sample flow for a volts array + the heaters' state strips; per5 = samples in 5 minutes
  function flowList(b, s, s2, per5) {
    var out = [];
    for (var i = 0; i < b.length; i++) {
      var v = b[i], dv = null;
      for (var k = Math.max(0, i - per5); k < i; k++) if (b[k] != null) { if (v != null) dv = v - b[k]; break; }
      var on = (s && s.charAt(i) === 'R') || (s2 && s2.charAt(i) === 'R');
      out.push(flowOf(v, dv, on));
    }
    return out;
  }
  function flowStr(f) { return f.map(function (x) { return x === 'in' ? 'R' : x === 'out' ? 'C' : '-'; }).join(''); }
  function flowLegend(heaters) {             // 'colors' = the run bars are in each heater's colour (hour / 24 h)
    var l = [{ t: 'charging', c: CIN }, { t: 'draining', c: COUT }];
    if (heaters === 'colors') { l.push({ t: 'H1 running', c: C1 }); if (two()) l.push({ t: 'H2 running', c: C2 }); }
    else if (heaters) l.push({ t: 'heaters running', c: '#3a4652' });
    return l;
  }
  // the dashboard's arrow: last few status readings (kept as they come in) + heaters running now
  function flowNow(j) {
    var v = typeof j.batt === 'number' ? j.batt : null; if (v == null) return null;
    var t = Date.now(), r = S.bRing || (S.bRing = []);
    r.push([t, v]); while (r.length && t - r[0][0] > 600000) r.shift();
    var old = null; for (var i = 0; i < r.length; i++) if (t - r[i][0] <= 330000) { if (t - r[i][0] >= 240000) old = r[i][1]; break; }
    var on = (j.heaters || []).some(function (h) { return h.state === 'RUN'; });
    return flowOf(v, old == null ? null : v - old, on);
  }
  // v2.5.0: ShedlYnk 1.5.0's low-battery rules as dashed lines on every battery chart (only drawn when they're in view)
  function battRefs() {
    var lb = ((S.j || {}).auto || {}).lowBatt || {}, w = lb.warnV || 11.8, b = lb.blockV || 11.5;
    return [{ v: w, label: w.toFixed(1) + ' V low', c: '#f2a93b' }, { v: b, label: b.toFixed(1) + ' V no new starts', c: '#ff6b6b', below: true }];
  }
  function battNowTile() {
    var j = S.j || {}, v = typeof j.batt === 'number' ? j.batt : null, lb = (j.auto || {}).lowBatt || {};
    return ['BATTERY NOW', v == null ? '—' : v.toFixed(2) + ' V', lb.block ? 'low · no new starts' : lb.warn ? 'low · under ' + (lb.warnV || 11.8).toFixed(1) + ' V' : S.flow ? FLOW_TXT[S.flow] : ''];
  }
  // HOUR and 24 H: the line, the charge / drain bar under it, then the heaters' run bars
  function battShort(id, h, n, ago, xt, per5) {
    if (!h || !h.b) return '';
    var b = h.b.map(function (v) { return v == null ? null : +v; }), have = b.filter(function (v) { return v != null; });
    if (!have.length) return noteCard('BATTERY', 'No battery readings in this window - check the voltage module on IO2.');
    var ax = vAxis(have), lo = Math.min.apply(null, have), last = have[have.length - 1];
    var f = flowList(b, h.s, h.s2, per5), fl = f[f.length - 1];
    var st = [{ s: flowStr(f), c: CIN, cc: COUT }].concat(strips(h));
    return chart({ id: id + 'b', title: 'BATTERY', n: n, lines: [{ v: b, c: CB }], strips: st, refs: battRefs(), yMin: ax.lo, yMax: ax.hi, yTicks: ax.ticks, yFmt: vFmt, xTicks: xt,
      legend: flowLegend('colors'), summary: 'now ' + last.toFixed(2) + ' V' + (fl ? ' · ' + FLOW_TXT[fl] : '') + ' · low ' + lo.toFixed(2),
      read: function (i) { return ago(i) + ': ' + (b[i] == null ? 'no reading' : b[i].toFixed(2) + ' V' + (f[i] ? ' · ' + FLOW_TXT[f[i]] : '')); } });
  }
  function battDayTiles(d, t0) {
    if (!d || !d.b) return '';
    var b = d.b, lo = null, li = -1, hi = null;
    b.forEach(function (v, i) { if (v == null) return; if (lo == null || v < lo) { lo = v; li = i; } if (hi == null || v > hi) hi = v; });
    if (lo == null) return '';
    var f = flowList(b, d.s, d.s2, 5), cin = 0, cout = 0;
    f.forEach(function (x) { if (x === 'in') cin++; else if (x === 'out') cout++; });
    return tiles([['BATTERY LOW', lo.toFixed(2) + ' V', 'at ' + clock(t0 + li * 60000) + ' · high ' + hi.toFixed(2)],
      ['CHARGING', hrs(cin * 60), 'in the last 24 h'], ['DRAINING', hrs(cout * 60), 'in the last 24 h']]);
  }
  // one hour from the controller's log: [hr, low, high, avg, rest] + its run seconds (either heater)
  function hourFlow(r, runS) {
    if (!r) return null;
    var avg = r[3] / 100, hi = r[2] / 100;
    if (avg >= 13.1 || (hi >= 13.3 && runS < 900)) return 'in';
    if (runS >= 600) return 'out';
    return 'rest';
  }
  function localDay(ms) { var d = new Date(ms); return Date.UTC(d.getFullYear(), d.getMonth(), d.getDate()) / 86400000; }
  // hours charging / draining / resting for each day row: counted hour by hour where the hourly log has it (7 days),
  // otherwise from the day's totals (minutes at 13 V+, heater run time)
  function daySplit(rows) {
    var h = S.hist, bm = {}, rm = {}, per = {};
    (h.bh || []).forEach(function (r) { bm[r[0]] = r; });
    (h.hours || []).forEach(function (r) { rm[r[0]] = r[1]; });
    Object.keys(bm).forEach(function (k) {
      var f = hourFlow(bm[k], rm[k] || 0); if (!f) return;
      var d = localDay(+k * 3600000), o = per[d] || (per[d] = { 'in': 0, out: 0, rest: 0, n: 0 });
      o[f]++; o.n++;
    });
    var bdm = {}; (h.bd || []).forEach(function (r) { bdm[r[0]] = r; });
    return rows.map(function (x) {
      var o = per[x.day];
      if (o && o.n) return { 'in': o['in'], out: o.out, rest: o.rest, n: o.n };
      var bd = bdm[x.day]; if (!bd) return null;
      var cin = bd[6] / 60, out = x.d ? x.d[1] / 3600 : 0; if (cin + out > 24) out = Math.max(0, 24 - cin);
      return { 'in': cin, out: out, rest: Math.max(0, 24 - cin - out), n: 24 };
    });
  }
  function battLong(N, rows, xt, lab) {
    var h = S.hist, out = '', bdm = {};
    (h.bd || []).forEach(function (r) { bdm[r[0]] = r; });
    var dr = rows.map(function (x) { return bdm[x.day] || null; });
    var lows = dr.filter(Boolean).map(function (r) { return r[1]; });
    var sp = daySplit(rows), tin = 0, tout = 0; sp.forEach(function (o) { if (o) { tin += o['in']; tout += o.out; } });
    var minLo = lows.length ? Math.min.apply(null, lows) / 100 : null, minI = minLo == null ? -1 : dr.findIndex(function (r) { return r && r[1] / 100 === minLo; });
    out += tiles([battNowTile(), ['BATTERY LOW', minLo == null ? '—' : minLo.toFixed(2) + ' V', minI >= 0 ? dayLabel(rows[minI].day) : 'no readings yet'],
      ['CHARGING', hrs(tin * 3600), 'vs ' + hrs(tout * 3600) + ' draining']]);
    if (N <= 7) {
      // the week: hourly average as one line, the charge / drain bar and the heaters' run bar under it
      var hm = {}; (h.bh || []).forEach(function (r) { hm[r[0]] = r; });
      var rm = {}; (h.hours || []).forEach(function (r) { rm[r[0]] = r[1]; });
      var hn = h.hrNow || 0, n = N * 24, hr = []; for (var k = hn - n + 1; k <= hn; k++) hr.push({ hr: k, r: hm[k] || null, run: rm[k] || 0 });
      var avg = hr.map(function (x) { return x.r ? cvv(x.r[3]) : null; });
      var fl = hr.map(function (x) { return hourFlow(x.r, x.run); });
      var runS = hr.map(function (x) { return x.run >= 300 ? 'R' : '-'; }).join('');
      var have = avg.filter(function (v) { return v != null; });
      var ax = vAxis(have);
      var xth = hr.map(function (x, i) { var dd = new Date(x.hr * 3600000); return dd.getHours() === 12 ? [i, DAYN[dd.getDay()].slice(0, 2)] : null; }).filter(Boolean);
      var labh = function (i) { var ms = hr[i].hr * 3600000; return DAYN[new Date(ms).getDay()] + ' ' + hourLabel(ms); };
      out += chart({ id: 'wbv', title: 'BATTERY · HOURLY', n: n, lines: [{ v: avg, c: CB }], refs: battRefs(),
        strips: [{ s: flowStr(fl), c: CIN, cc: COUT }, { s: runS, c: '#3a4652', cc: '#3a4652' }], yMin: ax.lo, yMax: ax.hi, yTicks: ax.ticks, yFmt: vFmt, xTicks: xth,
        legend: flowLegend(true), summary: have.length ? 'now ' + have[have.length - 1].toFixed(2) + ' V' : '',
        read: function (i) { var x = hr[i]; return labh(i) + ': ' + (x.r ? avg[i].toFixed(2) + ' V (' + cvv(x.r[1]).toFixed(2) + '–' + cvv(x.r[2]).toFixed(2) + ') · ' + FLOW_TXT[fl[i]] : 'no reading'); },
        empty: have.length ? '' : 'Battery history starts with ShedlYnk 1.3.4' });
    } else {
      // the month: each day lowest to highest, dot = the day's average (same look as the room chart)
      var rg = dr.map(function (r) { return r ? { lo: cvv(r[1]), hi: cvv(r[2]), mid: cvv(r[3]) } : null; });
      var all = []; rg.forEach(function (r) { if (r) all.push(r.lo, r.hi); });
      var axd = vAxis(all);
      out += chart({ id: 'wbv', title: 'BATTERY · PER DAY', n: N, ranges: [{ v: rg, c: CB }], refs: battRefs(), yMin: axd.lo, yMax: axd.hi, yTicks: axd.ticks, yFmt: vFmt, xTicks: xt,
        legend: [{ t: 'lowest to highest', c: CB }, { t: 'dot = day average', c: '#e6edf3' }],
        read: function (i) { var r = dr[i]; return lab(i) + ': ' + (r ? cvv(r[1]).toFixed(2) + '–' + cvv(r[2]).toFixed(2) + ' V · avg ' + cvv(r[3]).toFixed(2) : 'no readings'); },
        empty: all.length ? '' : 'Battery history starts with ShedlYnk 1.3.4' });
    }
    return out;
  }
  function battYear(months, idx, xt, lab) {
    var bd = (S.hist && S.hist.bd) || []; if (!bd.length) return '';
    var m = months.map(function () { return { lo: null, hi: null, s: 0, n: 0, chg: 0 }; });
    bd.forEach(function (r) {
      var d = dayDate(r[0]), k = idx[d.getUTCFullYear() + '-' + d.getUTCMonth()]; if (k == null) return;
      var o = m[k];
      o.lo = o.lo == null ? r[1] : Math.min(o.lo, r[1]); o.hi = o.hi == null ? r[2] : Math.max(o.hi, r[2]); o.s += r[3]; o.n++; o.chg += r[6];
    });
    var rg = m.map(function (o) { return o.n ? { lo: o.lo / 100, hi: o.hi / 100, mid: o.s / o.n / 100 } : null; });
    var all = []; rg.forEach(function (r) { if (r) all.push(r.lo, r.hi); });
    var lo = null, li = -1; m.forEach(function (o, i) { if (o.lo != null && (lo == null || o.lo < lo)) { lo = o.lo; li = i; } });
    var tot = m.reduce(function (a, o) { return a + o.chg; }, 0) / 60, ax = vAxis(all);
    var out = tiles([battNowTile(), ['BATTERY LOW', lo == null ? '—' : (lo / 100).toFixed(2) + ' V', li >= 0 ? lab(li) : ''], ['CHARGING', hrs(tot * 3600), 'at 13 V or more']]);
    out += chart({ id: 'ybv', title: 'BATTERY · PER MONTH', n: 12, ranges: [{ v: rg, c: CB }], refs: battRefs(), yMin: ax.lo, yMax: ax.hi, yTicks: ax.ticks, yFmt: vFmt, xTicks: xt,
      legend: [{ t: 'lowest to highest', c: CB }, { t: 'dot = month average', c: '#e6edf3' }],
      read: function (i) { var r = rg[i]; return lab(i) + ': ' + (r ? r.lo.toFixed(2) + '–' + r.hi.toFixed(2) + ' V · avg ' + r.mid.toFixed(2) : 'no readings'); } });
    return out;
  }

  function histHour() {
    var h = S.hour; if (!h) return emptyCard('Loading…');
    var n = (h.r || []).length || 240, step = h.step || 15;
    var ago = function (i) { var m = Math.round((n - 1 - i) * step / 60); return m ? m + ' min ago' : 'now'; };
    var xt = [['start', '-60 min'], [Math.floor(n / 2), '-30'], ['end', 'now']];
    var r = shortCharts('h', h, n, ago, xt, '');
    r.html += battShort('h', h, n, ago, xt, Math.round(300 / step));
    var note = h.l === undefined ? noteCard('POWER LEVEL', 'Level graphs need controller 2.1.1 - flash it and they show up here.') : '';
    return r.html + note;
  }

  function hourRows(N) {
    var h = S.hist, map = {}; (h.hours || []).forEach(function (r) { map[r[0]] = r; });
    var rows = []; for (var k = h.hrNow - N + 1; k <= h.hrNow; k++) rows.push({ hr: k, r: map[k] || null });
    return rows;
  }
  function dayRows(N) {
    var h = S.hist, dm = {}, sm = {}, cm = {};
    (h.days || []).forEach(function (r) { dm[r[0]] = r; }); (h.split || []).forEach(function (r) { sm[r[0]] = r; }); (h.cham || []).forEach(function (r) { cm[r[0]] = r; });
    var rows = []; for (var k = h.dayNow - N + 1; k <= h.dayNow; k++) rows.push({ day: k, d: dm[k] || null, s: sm[k] || null, c: cm[k] || null });
    return rows;
  }
  function noClock() { return !S.hist || !S.hist.clock || !S.hist.hrNow ? emptyCard(!S.hist ? 'Loading…' : 'History starts once the controller has the time from the internet.') : ''; }

  function histDay() {
    var nc = noClock(); if (nc) return nc;
    var rows = hourRows(24), have2 = two(), u = U();
    var starts = rows.reduce(function (a, x) { return a + (x.r ? x.r[4] : 0); }, 0);
    var d = S.day;
    if (d && d.c) {
      var n = d.c.length, now = S.dayAt || Date.now(), t0 = now - (n - 1) * 60000;
      var ago = function (i) { return clock(t0 + i * 60000); };
      var xt = []; for (var i = 0; i < n; i++) { var tm = new Date(t0 + i * 60000); if (tm.getMinutes() === 0 && tm.getHours() % 6 === 0) xt.push([i, hourLabel(tm.getTime())]); }
      var sc = shortCharts('d', d, n, ago, xt, '');
      var run1 = (d.s || '').split('R').length - 1, run2 = (d.s2 || '').split('R').length - 1;
      var a1 = avgLit(sc.c1, sc.l1), a2 = avgLit(sc.c2, sc.l2);
      var t = [['HEATER 1', hrs(run1 * 60), a1 != null ? 'avg ' + Math.round(a1) + u + ' lit' : 'no burn']];
      if (have2) t.push(['HEATER 2', hrs(run2 * 60), a2 != null ? 'avg ' + Math.round(a2) + u + ' lit' : 'no burn']);
      t.push(['STARTS', String(starts), sc.peak > -999 ? 'peak ' + Math.round(sc.peak) + u : 'both heaters']);
      var since = d.r.findIndex ? d.r.findIndex(function (v) { return v != null; }) : 0;
      var note = since > 30 ? 'Starts at ' + clock(t0 + since * 60000) + (+String((S.j || {}).sm || '0').split('.').slice(0, 2).join('.') >= 1.5 ? ' - nothing was recorded before that (ShedlYnk off, or before 1.5.0 kept the 24 h through restarts).' : ' - the controller keeps these 24 h in memory, so they start over after a restart.') : '';
      return tiles(t) + (note ? '<p class="msg" style="padding:0 6px">' + esc(note) + '</p>' : '') + sc.html +
        battDayTiles(d, t0) + battShort('d', d, n, ago, xt, 5);
    }
    // older controller: hourly totals only
    var runM = rows.map(function (x) { return x.r ? x.r[1] / 60 : 0; });
    var room = rows.map(function (x) { return x.r && x.r[5] != null ? tVal(x.r[5] / 10) : null; });
    var lvl = rows.map(function (x) { return x.r && x.r[2] ? x.r[3] / 10 : null; });
    var xt2 = rows.map(function (x, i) { var hh = new Date(x.hr * 3600000).getHours(); return hh % 6 === 0 ? [i, hourLabel(x.hr * 3600000)] : null; }).filter(Boolean);
    var lab = function (x) { var dd = new Date(x.hr * 3600000); return hourLabel(x.hr * 3600000) + ' ' + DAYN[dd.getDay()]; };
    var totRun = rows.reduce(function (a, x) { return a + (x.r ? x.r[1] : 0); }, 0);
    var lit = 0, lv = 0; rows.forEach(function (x) { if (x.r && x.r[2]) { lit += x.r[2]; lv += x.r[3] / 10 * x.r[2]; } });
    var out = tiles([['RUN TIME', hrs(totRun), 'last 24 h · either heater'], ['STARTS', String(starts), 'both heaters'], ['AVG LEVEL', lit ? 'L' + (lv / lit).toFixed(1) : '—', 'while lit']]);
    out += noteCard('CHAMBERS · 24 H', 'Chamber and level graphs for each heater need controller 2.1.1 - flash it and they show up here (the 24 h fills in from then).');
    out += chart({ id: 'dr', title: 'RUN TIME · PER HOUR', n: 24, bars: runM.map(function (v) { return [{ v: v, c: C1 }]; }), yMin: 0, yMax: 60, yTicks: [0, 30, 60], yFmt: function (t) { return t + 'm'; },
      xTicks: xt2, summary: 'either heater', read: function (i) { var x = rows[i]; return lab(x) + ': ' + Math.round(runM[i]) + ' min' + (x.r && x.r[4] ? ' · ' + x.r[4] + ' start' + (x.r[4] > 1 ? 's' : '') : ''); } });
    out += chart({ id: 'dv', title: 'AVERAGE LEVEL · PER HOUR', n: 24, lines: [{ v: lvl, c: C1, dots: true }], yMin: 0.5, yMax: 6.5, yTicks: [1, 3, 6], yFmt: function (t) { return 'L' + t; },
      xTicks: xt2, summary: 'while lit', read: function (i) { return lab(rows[i]) + ': ' + (lvl[i] == null ? 'not lit' : 'L' + lvl[i].toFixed(1)); } });
    var ax = tempAxis(room.concat(spRef() != null ? [spRef()] : []), 2);
    out += chart({ id: 'dt', title: 'ROOM · HOURLY AVERAGE', n: 24, lines: [{ v: room, c: CR }], yMin: ax.lo, yMax: ax.hi, yTicks: ax.ticks, yFmt: function (t) { return Math.round(t) + '°'; },
      ref: spRef(), refLabel: spRef() != null ? 'set ' + Math.round(spRef()) + '°' : '', xTicks: xt2,
      read: function (i) { return lab(rows[i]) + ': ' + (room[i] == null ? 'no reading' : tf(room[i])); }, empty: room.every(function (v) { return v == null; }) ? 'No room readings yet' : '' });
    return out;
  }

  // v2.5.0: every range has the same lineup, coarser the further back it goes - CHAMBERS, POWER LEVEL, ROOM, BATTERY.
  // WEEK: chambers per day (that's the finest the files keep), level / room / battery hour by hour. MONTH: per day.
  // YEAR: per month. Then run time + level mix at the bottom. (Gone: starts, light-up time, charge %, charging split.)
  var CLV = '#ffb066';                                   // the hourly level line is either heater
  function chamDays(rows, N, xt, lab, have2, leg, u) {
    var hasC = rows.some(function (x) { return x.c && (x.c[1] || x.c[6]); });
    if (!hasC) return noteCard('CHAMBERS · PER DAY', 'Each heater\'s daily chamber average, hottest and coolest start recording once the controller is on 2.1.1.');
    var cr = function (x, o) { if (!x.c || !x.c[o]) return null; return { lo: x.c[o + 3] != null ? tVal(x.c[o + 3]) : null, hi: x.c[o + 2] != null ? tVal(x.c[o + 2]) : null, mid: x.c[o + 1] != null ? tVal(x.c[o + 1] / 10) : null }; };
    var r1 = rows.map(function (x) { return cr(x, 1); }), r2 = rows.map(function (x) { return cr(x, 6); });
    var ca = chamAxis(), sets = [{ v: r1, c: C1, dot: '#f2c39b', off: have2 ? -0.18 : 0 }]; if (have2) sets.push({ v: r2, c: C2, dot: '#a6e6ee', off: 0.18 });
    var rs = function (r) { return r ? (r.mid != null ? 'avg ' + Math.round(r.mid) + u : '') + (r.lo != null ? ' · ' + Math.round(r.lo) + '–' + Math.round(r.hi) + u : r.hi != null ? ' · peak ' + Math.round(r.hi) + u : '') : 'not lit'; };
    return chart({ id: 'wc', title: 'CHAMBERS · PER DAY', n: N, ranges: sets, yMin: ca.lo, yMax: ca.hi, yTicks: ca.ticks, yFmt: function (v) { return v + '°'; }, xTicks: xt,
      legend: (leg || [{ t: 'Chamber', c: C1 }]).concat([{ t: 'line = coolest to hottest once warmed up · dot = average incl. warm-up', c: '#3a4652' }]),
      read: function (i) { return lab(i) + ': ' + (have2 ? 'H1 ' + rs(r1[i]) + ' | H2 ' + rs(r2[i]) : rs(r1[i])); } });
  }
  function histDays(N) {
    var nc = noClock(); if (nc) return nc;
    var rows = dayRows(N), u = U(), have2 = two();
    var h1 = rows.map(function (x) { return x.s ? x.s[1] / 3600 : x.d ? x.d[1] / 3600 : 0; });
    var h2 = rows.map(function (x) { return x.s ? x.s[2] / 3600 : 0; });
    var s1 = rows.map(function (x) { return x.s ? x.s[3] : x.d ? x.d[2] : 0; }), s2 = rows.map(function (x) { return x.s ? x.s[4] : 0; });
    var sum = function (a) { return a.reduce(function (p, v) { return p + v; }, 0); };
    var cnt = function (idx) { return rows.reduce(function (p, x) { return p + (x.d ? x.d[idx] || 0 : 0); }, 0); };
    var xt = rows.map(function (x, i) { var dd = dayDate(x.day); return N <= 7 ? [i, DAYN[dd.getUTCDay()].slice(0, 2)] : (i % 7 === (N - 1) % 7 ? [i, dayLabel(x.day)] : null); }).filter(Boolean);
    var lab = function (i) { return dayLabel(rows[i].day, true); };
    var t = [['HEATER 1', sum(h1).toFixed(1) + ' h', sum(s1) + ' starts']];
    if (have2) t.push(['HEATER 2', sum(h2).toFixed(1) + ' h', sum(s2) + ' starts']);
    var f = cnt(11), fo = cnt(12), so = cnt(9), ks = cnt(10);
    t.push(['TROUBLE', String(f + fo), f + ' fault' + (f === 1 ? '' : 's') + ', ' + fo + ' flame-out' + (fo === 1 ? '' : 's')]);
    if (!have2) t.push(['SHUT-OFFS', String(so + ks), so + ' master, ' + ks + ' keep-running']);
    var out = tiles(t), leg = leg2();
    // 1 chambers
    out += chamDays(rows, N, xt, lab, have2, leg, u);
    if (N <= 7) {
      // 2 + 3: power level and room, hour by hour (the hourly file: either heater's level while lit, room average)
      var hr = hourRows(N * 24);
      var xth = hr.map(function (x, i) { var dd = new Date(x.hr * 3600000); return dd.getHours() === 12 ? [i, DAYN[dd.getDay()].slice(0, 2)] : null; }).filter(Boolean);
      var labh = function (i) { var ms = hr[i].hr * 3600000; return DAYN[new Date(ms).getDay()] + ' ' + hourLabel(ms); };
      var lvh = hr.map(function (x) { return x.r && x.r[2] ? x.r[3] / 10 : null; });
      var runS = hr.map(function (x) { return x.r && x.r[1] >= 300 ? 'R' : '-'; }).join('');
      out += chart({ id: 'wl', title: 'POWER LEVEL · HOURLY', n: hr.length, lines: [{ v: lvh, c: CLV }], strips: [{ s: runS, c: '#3a4652', cc: '#3a4652' }], yMin: 0.5, yMax: 6.5, yTicks: [1, 3, 6], yFmt: function (v) { return 'L' + v; },
        xTicks: xth, legend: [{ t: 'average while lit' + (have2 ? ' · either heater' : ''), c: CLV }, { t: 'bar = a heater ran 5 min+', c: '#3a4652' }], summary: 'while lit',
        read: function (i) { var x = hr[i]; return labh(i) + ': ' + (lvh[i] == null ? 'not lit' : 'L' + lvh[i].toFixed(1)) + (x.r && x.r[1] ? ' · ran ' + Math.round(x.r[1] / 60) + ' min' : ''); },
        empty: lvh.some(function (v) { return v != null; }) ? '' : 'No heater lit this week' });
      var rmh = hr.map(function (x) { return x.r && x.r[5] != null ? tVal(x.r[5] / 10) : null; });
      var ref = spRef(), axr = tempAxis(rmh.concat(ref != null ? [ref] : []), 2), lastR = rmh.filter(function (v) { return v != null; }).pop();
      out += chart({ id: 'wt', title: 'ROOM · HOURLY', n: hr.length, lines: [{ v: rmh, c: CR }], yMin: axr.lo, yMax: axr.hi, yTicks: axr.ticks, yFmt: function (v) { return Math.round(v) + '°'; },
        ref: ref, refLabel: ref != null ? 'set ' + Math.round(ref) + '°' : '', xTicks: xth, summary: lastR != null ? 'now ' + tf(lastR) : '',
        read: function (i) { return labh(i) + ': ' + (rmh[i] == null ? 'no reading' : tf(rmh[i])); }, empty: lastR == null ? 'No room readings yet' : '' });
    } else {
      // 2 + 3: power level per heater per day, room low to high per day
      var v1 = rows.map(function (x) { return x.c && x.c[1] ? x.c[5] / 10 : null; }), v2 = rows.map(function (x) { return x.c && x.c[6] ? x.c[10] / 10 : null; });
      var vl = [{ v: v1, c: C1, dots: true }]; if (have2) vl.push({ v: v2, c: C2, dots: true });
      out += chart({ id: 'wl', title: 'POWER LEVEL · PER DAY', n: N, lines: vl, yMin: 0.5, yMax: 6.5, yTicks: [1, 3, 6], yFmt: function (v) { return 'L' + v; }, xTicks: xt, legend: leg, summary: 'average while lit',
        read: function (i) { var f2 = function (v) { return v == null ? 'not lit' : 'L' + v.toFixed(1); }; return lab(i) + ': ' + (have2 ? 'H1 ' + f2(v1[i]) + ' · H2 ' + f2(v2[i]) : f2(v1[i])); },
        empty: v1.concat(v2).some(function (v) { return v != null; }) ? '' : 'Starts recording once the controller is on 2.1.1' });
      var rg = rows.map(function (x) { return x.d && x.d[4] != null && x.d[5] != null ? { lo: tVal(x.d[4] / 10), hi: tVal(x.d[5] / 10), mid: x.d[6] != null ? tVal(x.d[6] / 10) : null } : null; });
      var all = []; rg.forEach(function (r) { if (r) all.push(r.lo, r.hi); });
      var ax = tempAxis(all, 2);
      out += chart({ id: 'wt', title: 'ROOM · PER DAY', n: N, ranges: [{ v: rg, c: CR }], yMin: ax.lo, yMax: ax.hi, yTicks: ax.ticks, yFmt: function (v) { return Math.round(v) + '°'; },
        xTicks: xt, legend: [{ t: 'low to high', c: CR }, { t: 'dot = day average', c: '#e6edf3' }],
        read: function (i) { var r = rg[i]; return lab(i) + ': ' + (r ? Math.round(r.lo) + '–' + Math.round(r.hi) + u + (r.mid != null ? ' · avg ' + Math.round(r.mid) + u : '') : 'no readings'); },
        empty: all.length ? '' : 'No room readings yet' });
    }
    // 4 battery (ShedlYnk's own log; the whole-volt chart is for older controllers)
    if (S.hist.bd) out += battLong(N, rows, xt, lab);
    else {
      var vb = rows.map(function (x) { return x.d && x.d[7] ? x.d[7] : null; });
      if (vb.some(function (v) { return v != null; })) {
        var vlo = Math.min(10, Math.min.apply(null, vb.filter(function (v) { return v != null; })) - 1);
        out += chart({ id: 'wb', title: 'LOWEST BATTERY AT REST', n: N, lines: [{ v: vb, c: '#c9d4de', dots: true }], yMin: vlo, yMax: 14, yTicks: [vlo, 12, 14], yFmt: function (v) { return v + 'V'; },
          xTicks: xt, summary: 'whole volts', read: function (i) { return lab(i) + ': ' + (vb[i] == null ? 'no reading' : vb[i] + ' V'); } });
      }
    }
    // extras: run time and the level mix
    var mx = niceMax(Math.max.apply(null, rows.map(function (x, i) { return h1[i] + h2[i]; })), [2, 4, 6, 8, 12, 16, 24, 36, 48]);
    out += chart({ id: 'wr', title: 'RUN TIME · PER DAY', n: N, bars: rows.map(function (x, i) { return [{ v: h1[i], c: C1 }, { v: h2[i], c: C2 }]; }), yMin: 0, yMax: mx, yTicks: [0, mx / 2, mx], yFmt: function (v) { return v + 'h'; },
      xTicks: xt, legend: leg, summary: 'hours', read: function (i) { return lab(i) + ': ' + (have2 ? 'H1 ' + h1[i].toFixed(1) + ' h · H2 ' + h2[i].toFixed(1) + ' h' : h1[i].toFixed(1) + ' h'); } });
    var mixRows = rows.map(function (x) { var a = x.d ? x.d[8] || [] : [], tot = a.reduce(function (p, v) { return p + v; }, 0); return tot ? a.map(function (v) { return v / tot * 100; }) : null; });
    if (mixRows.some(Boolean)) {
      out += chart({ id: 'wm', title: 'LEVEL MIX · PER DAY', n: N, bars: mixRows.map(function (m) { return m ? m.map(function (v, k) { return { v: v, c: LVC[k] }; }) : []; }), yMin: 0, yMax: 100, yTicks: [0, 50, 100], yFmt: function (v) { return v + '%'; },
        xTicks: xt, legend: LVC.map(function (c, k) { return { t: 'L' + (k + 1), c: c }; }), summary: 'share of lit time',
        read: function (i) { var m = mixRows[i]; if (!m) return lab(i) + ': not lit'; return lab(i) + ': ' + m.map(function (v, k) { return v >= 1 ? 'L' + (k + 1) + ' ' + Math.round(v) + '%' : ''; }).filter(Boolean).reverse().join(' · '); } });
    }
    return out;
  }

  function histYear() {
    var nc = noClock(); if (nc) return nc;
    var rows = dayRows(366), have2 = two(), u = U(), months = [], idx = {};
    var last = dayDate(S.hist.dayNow), y = last.getUTCFullYear(), m = last.getUTCMonth();
    for (var k = 11; k >= 0; k--) { var mm = (m - k + 12) % 12, yy = y - (m - k < 0 ? 1 : 0); idx[yy + '-' + mm] = months.length; months.push({ y: yy, m: mm, h1: 0, h2: 0, s1: 0, s2: 0, lo: null, hi: null, f: 0, cs: [0, 0], cn: [0, 0], ls: [0, 0] }); }
    rows.forEach(function (x) {
      var d = dayDate(x.day), mo = months[idx[d.getUTCFullYear() + '-' + d.getUTCMonth()]]; if (!mo) return;
      if (x.s) { mo.h1 += x.s[1] / 3600; mo.h2 += x.s[2] / 3600; mo.s1 += x.s[3]; mo.s2 += x.s[4]; }
      else if (x.d) { mo.h1 += x.d[1] / 3600; mo.s1 += x.d[2]; }
      if (x.d) {
        if (x.d[4] != null) mo.lo = mo.lo == null ? x.d[4] : Math.min(mo.lo, x.d[4]);
        if (x.d[5] != null) mo.hi = mo.hi == null ? x.d[5] : Math.max(mo.hi, x.d[5]);
        mo.f += (x.d[11] || 0) + (x.d[12] || 0);
      }
      if (x.c) [0, 1].forEach(function (hh) { var o = hh ? 6 : 1; if (x.c[o] && x.c[o + 1] != null) { mo.cs[hh] += x.c[o + 1] / 10 * x.c[o]; mo.cn[hh] += x.c[o]; mo.ls[hh] += (x.c[o + 4] || 0) / 10 * x.c[o]; } });
    });
    var xt = months.map(function (mo, i) { return [i, MON[mo.m].charAt(0)]; });
    var lab = function (i) { return MON[months[i].m] + ' ' + months[i].y; };
    var tot1 = months.reduce(function (a, mo) { return a + mo.h1; }, 0), tot2 = months.reduce(function (a, mo) { return a + mo.h2; }, 0);
    var t = [['HEATER 1', tot1.toFixed(0) + ' h', months.reduce(function (a, mo) { return a + mo.s1; }, 0) + ' starts']];
    if (have2) t.push(['HEATER 2', tot2.toFixed(0) + ' h', months.reduce(function (a, mo) { return a + mo.s2; }, 0) + ' starts']);
    t.push(['TROUBLE', String(months.reduce(function (a, mo) { return a + mo.f; }, 0)), 'faults + flame-outs']);
    var out = tiles(t), leg = leg2();
    // 1 chambers
    var c1 = months.map(function (mo) { return mo.cn[0] ? tVal(mo.cs[0] / mo.cn[0]) : null; }), c2 = months.map(function (mo) { return mo.cn[1] ? tVal(mo.cs[1] / mo.cn[1]) : null; });
    if (c1.concat(c2).some(function (v) { return v != null; })) {
      var ca = chamAxis(), cl = [{ v: c1, c: C1, dots: true }]; if (have2) cl.push({ v: c2, c: C2, dots: true });
      out += chart({ id: 'yc', title: 'CHAMBERS · MONTHLY AVERAGE', n: 12, lines: cl, yMin: ca.lo, yMax: ca.hi, yTicks: ca.ticks, yFmt: function (v) { return v + '°'; }, xTicks: xt, legend: leg, summary: 'while lit',
        read: function (i) { return lab(i) + ': ' + (have2 ? 'H1 ' + (c1[i] == null ? '—' : Math.round(c1[i]) + u) + ' · H2 ' + (c2[i] == null ? '—' : Math.round(c2[i]) + u) : (c1[i] == null ? '—' : Math.round(c1[i]) + u)); } });
    } else out += noteCard('CHAMBERS · MONTHLY AVERAGE', 'Starts recording once the controller is on 2.1.1.');
    // 2 power level
    var l1 = months.map(function (mo) { return mo.cn[0] ? mo.ls[0] / mo.cn[0] : null; }), l2 = months.map(function (mo) { return mo.cn[1] ? mo.ls[1] / mo.cn[1] : null; });
    var ll = [{ v: l1, c: C1, dots: true }]; if (have2) ll.push({ v: l2, c: C2, dots: true });
    out += chart({ id: 'yl', title: 'POWER LEVEL · MONTHLY AVERAGE', n: 12, lines: ll, yMin: 0.5, yMax: 6.5, yTicks: [1, 3, 6], yFmt: function (v) { return 'L' + v; }, xTicks: xt, legend: leg, summary: 'while lit',
      read: function (i) { var f2 = function (v) { return v == null ? 'not lit' : 'L' + v.toFixed(1); }; return lab(i) + ': ' + (have2 ? 'H1 ' + f2(l1[i]) + ' · H2 ' + f2(l2[i]) : f2(l1[i])); },
      empty: l1.concat(l2).some(function (v) { return v != null; }) ? '' : 'Starts recording once the controller is on 2.1.1' });
    // 3 room
    var rg = months.map(function (mo) { return mo.lo != null && mo.hi != null ? { lo: tVal(mo.lo / 10), hi: tVal(mo.hi / 10), mid: null } : null; });
    var all = []; rg.forEach(function (r) { if (r) all.push(r.lo, r.hi); });
    var ax = tempAxis(all, 2);
    out += chart({ id: 'yt', title: 'ROOM · PER MONTH', n: 12, ranges: [{ v: rg, c: CR }], yMin: ax.lo, yMax: ax.hi, yTicks: ax.ticks, yFmt: function (v) { return Math.round(v) + '°'; }, xTicks: xt,
      legend: [{ t: 'low to high', c: CR }],
      read: function (i) { var r = rg[i]; return lab(i) + ': ' + (r ? Math.round(r.lo) + '–' + Math.round(r.hi) + u : 'no readings'); }, empty: all.length ? '' : 'No room readings yet' });
    // 4 battery
    out += battYear(months, idx, xt, lab);
    // extra: run time
    var mx = niceMax(Math.max.apply(null, months.map(function (mo) { return mo.h1 + mo.h2; })), [10, 20, 50, 100, 200, 300, 400, 600]);
    out += chart({ id: 'yr', title: 'RUN TIME · PER MONTH', n: 12, bars: months.map(function (mo) { return [{ v: mo.h1, c: C1 }, { v: mo.h2, c: C2 }]; }), yMin: 0, yMax: mx, yTicks: [0, mx / 2, mx], yFmt: function (v) { return v + 'h'; },
      xTicks: xt, legend: leg, summary: 'hours', read: function (i) { var mo = months[i]; return lab(i) + ': ' + (have2 ? 'H1 ' + mo.h1.toFixed(1) + ' h · H2 ' + mo.h2.toFixed(1) + ' h' : mo.h1.toFixed(1) + ' h'); } });
    return out;
  }

  // ---------------------------------------------------------------- diagnostics
  var LINK = { PB: 'Piggyback (its display runs the bus)', OVL: 'Overlay (rides the display\'s frames)', SA: 'Standalone (Nano runs the bus)' };
  function buildDiag() {
    $('v-diag').innerHTML =
      '<section class="card"><div class="frame chamf"><div class="inner chamf-in carbon"><div class="lhead"><h3>LIVE LOG</h3><span class="live" id="logState">newest first</span></div>' +
      '<div class="logbox" id="logBox" tabindex="0" aria-label="Controller log"></div></div></div></section>' +
      '<div id="diagLinks" class="view"></div>' +
      '<section class="card"><div class="frame chamf"><div class="inner chamf-in carbon"><p class="sh">CONTROLLER</p><dl class="kv" id="ctlKv"></dl></div></div></section>' +
      '<section class="card"><div class="frame chamf"><div class="inner chamf-in carbon"><details class="bb" id="bbBox"><summary>BLACK BOX</summary>' +
      '<p class="msg" style="padding-top:0">Restarts, crashes and WiFi drops the controller kept through power cuts.</p><div class="logbox" id="bbLog" style="height:260px"></div></details></div></div></section>' +
      '<div class="btnrow" style="padding:0"><button class="btn ghost notch" type="button" data-act="oldpage">OPEN THE CONTROLLER\'S OWN PAGE</button><button class="btn ghost notch" type="button" data-act="raw">RAW STATUS</button></div>';
    $('logBox').addEventListener('scroll', function () { S.logPaused = this.scrollTop > 12; txt('logState', S.logPaused ? 'paused · scroll to the top for live' : 'newest first'); });
  }
  function logHTML(t) {
    return esc(t).split('\n').filter(Boolean).map(function (l) {
      var m = /^(\d\d:\d\d:\d\d) (.*)$/.exec(l), time = m ? m[1] : '', rest = m ? m[2] : l;
      var cls = /^&gt; /.test(rest) ? 'cmd' : /^DUAL/.test(rest) ? 'du' : /FAULT|fault|ERR|error|flame-out|SAFE|shut-off/i.test(rest) ? 'er' : /AUTO|GUARD/.test(rest) ? 'au' : '';
      return (time ? '<span class="t">' + time + '</span> ' : '') + (cls ? '<span class="' + cls + '">' + rest + '</span>' : rest);
    }).join('\n');
  }
  function renderDiag(j) {
    if (!$('logBox')) buildDiag();
    if (!S.logPaused) { var lb = $('logBox'), lh = logHTML(j.log || ''); if (lb._h !== lh) { lb.innerHTML = lh || '<span class="t">(nothing logged yet)</span>'; lb._h = lh; } }
    var hs = j.heaters || [], o = '';
    hs.forEach(function (h, i) {
      if (i === 1 && !h.seen && j.nh < 2) return;
      var st = h.stats || {};
      o += '<section class="card"><div class="frame chamf"><div class="inner chamf-in carbon"><p class="sh">HEATER ' + (i + 1) + ' LINK</p><dl class="kv">' +
        '<dt>ANSWERING</dt><dd>' + (h.live ? 'yes' : h.seen ? 'no - stopped answering' : 'never heard') + (h.stale ? ' (old readings)' : '') + '</dd>' +
        '<dt>LINK</dt><dd>' + esc(LINK[h.mode] || h.mode || '—') + '</dd>' +
        '<dt>LAST HEARD</dt><dd>' + (h.age >= 999 ? '—' : h.age + ' s ago') + '</dd>' +
        '<dt>STATUS WORD</dt><dd>' + esc(h.word || '—') + ' · ' + esc(h.state) + ' / ' + esc(h.phase) + '</dd>' +
        '<dt>SEND SLOT</dt><dd>' + (h.slot >= 0 ? h.slot + ' ms quiet' : '—') + (h.missed ? ' · ' + h.missed + ' missed' : '') + '</dd>' +
        '<dt>CHAMBER</dt><dd>' + (h.chamberC == null ? '—' : tNum(h.chamberC, 0) + U() + ' (raw ' + h.chamber + ')') + '</dd>' +
        '<dt>BATTERY AT REST</dt><dd>' + (h.volts > 0 && h.vage < 900 ? h.volts + ' V (' + h.vage + ' s ago)' : '—') + '</dd>' +
        '<dt>ERROR CODE</dt><dd>' + (h.ecode > 0 ? 'E-' + pad2(h.ecode) : 'none') + '</dd>' +
        '<dt>RUN HOURS</dt><dd>' + (st.total != null ? (st.total / 3600).toFixed(1) + ' h total · ' + hrs(st.today) + ' today' : '—') + '</dd>' +
        '<dt>STARTS</dt><dd>' + (st.starts != null ? st.starts : '—') + (st.light > 0 ? ' · last lit after ' + st.light + ' s' : '') + '</dd>' +
        '</dl></div></div></section>';
    });
    var dl = $('diagLinks'); if (dl._h !== o) { dl.innerHTML = o; dl._h = o; }
    var r = j.room || {}, kv = '<dt>FIRMWARE</dt><dd>' + ctlText(j) + '</dd><dt>NANO BRIDGE</dt><dd>' + (j.bridge ? (j.bridge / 10).toFixed(1) : '—') + '</dd>' +
      '<dt>ADDRESS</dt><dd>' + esc(j.ip || location.host) + '</dd>' +
      '<dt>ROOM SENSOR</dt><dd>' + (r.reads || 0) + ' reads · ' + (r.fails || 0) + ' misses' + (r.age >= 0 ? ' · ' + r.age + ' s ago' : '') + '</dd>' +
      '<dt>BUS JUNK LINES</dt><dd>' + (j.junk != null ? j.junk : '—') + '</dd>';
    var head = S.diag.split('--- log')[0].split('\n').slice(1).filter(function (l) { return l.trim(); });
    if (head.length) kv += '<dt style="grid-column:1/-1;padding-top:6px">FROM /DIAG</dt>';
    head.forEach(function (l) { kv += '<dd style="grid-column:1/-1;text-align:left;font-weight:500;font-size:13px;color:#c9d4de">' + esc(l) + '</dd>'; });
    var ck = $('ctlKv'); if (ck._h !== kv) { ck.innerHTML = kv; ck._h = kv; }
    if (Date.now() - S.diagAt > 15000) {
      S.diagAt = Date.now();
      get('/diag').then(function (t) {
        S.diag = t;
        var bb = t.split('--- log, newest first ---')[1] || '';
        var b = $('bbLog'); if (b) b.textContent = bb.trim() || '(empty)';
        if (S.view === 'diag') renderDiag(S.j);
      }).catch(function () { });
    }
  }

  // ---------------------------------------------------------------- tabs + taps
  // v2.5.0: Classic = the four tabs as before. Any other home style = Home (the face), Heaters (the dashboard
  // above: heater cards, levels, modes), History, Diagnostics, Settings.
  var NAVI = {
    home: ['Home', '<path d="M3 11l9-7 9 7"></path><path d="M5 10v10h14V10"></path>'],
    dashC: ['Dashboard', '<path d="M4.5 18a9 9 0 1 1 15 0"></path><path d="M12 13l4-5"></path><circle cx="12" cy="13" r="1.4"></circle>'],
    heat: ['Heaters', '<path d="M12 3c.5 3.5 5 5.5 5 10.5a5 5 0 0 1-10 0c0-2.6 1.5-4 2.3-6 1.2 1 2 2.3 2.2 3.8C12.9 9.2 12.6 6 12 3z"></path>'],
    hist: ['History', '<path d="M4 20V10"></path><path d="M10 20V4"></path><path d="M16 20v-7"></path><path d="M22 20H2"></path>'],
    set: ['Settings', '<path d="M4 6h10"></path><path d="M18 6h2"></path><circle cx="16" cy="6" r="2"></circle><path d="M4 12h4"></path><path d="M12 12h8"></path><circle cx="10" cy="12" r="2"></circle><path d="M4 18h12"></path><circle cx="18" cy="18" r="2"></circle>'],
    diag: ['Diagnostics', '<path d="M14.7 6.3a4 4 0 0 0-5.4 5.4L3 18l3 3 6.3-6.3a4 4 0 0 0 5.4-5.4l-2.6 2.6-2.4-.6-.6-2.4z"></path>']
  };
  var VIEWS = ['home', 'dash', 'hist', 'set', 'diag'];
  function faceOn() { return !!FX && (S.preview || S.face) !== 'classic'; }
  function buildNav() {
    var f = faceOn(), items = f ? [['home', 'home'], ['dash', 'heat'], ['hist', 'hist'], ['diag', 'diag'], ['set', 'set']] : [['dash', 'dashC'], ['hist', 'hist'], ['set', 'set'], ['diag', 'diag']];
    var nav = $('tabs'), key = items.map(function (x) { return x[0]; }).join();
    if (nav._k === key) return;
    nav._k = key; nav.className = 'tabs' + (f ? ' five' : '');
    nav.innerHTML = items.map(function (x) { var d = NAVI[x[1]]; return '<button type="button" data-v="' + x[0] + '"><svg width="24" height="24" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">' + d[1] + '</svg>' + d[0] + '</button>'; }).join('');
  }
  function markNav() {
    [].forEach.call(document.querySelectorAll('.tabs button'), function (b) { var on = b.dataset.v === S.view; b.classList.toggle('sel', on); if (on) b.setAttribute('aria-current', 'page'); else b.removeAttribute('aria-current'); });
  }
  function show(v) {
    if (v !== 'home' && S.preview) { S.preview = null; if (FX) FX.reset(); }
    if (VIEWS.indexOf(v) < 0) v = 'home';
    if (v === 'home' && !faceOn()) v = 'dash';
    buildNav();
    S.view = v;
    VIEWS.forEach(function (k) { $('v-' + k).hidden = k !== v; });
    document.body.classList.toggle('fx-home', v === 'home');
    if (v !== 'home') { delete document.body.dataset.fx; delete document.body.dataset.fxs; }
    markNav();
    window.scrollTo(0, 0);
    if (v === 'hist') loadHist(false);
    render();
    if (!S.preview) try { localStorage.setItem('shedView', v); } catch (e) { }
  }

  document.addEventListener('click', function (e) {
    var t = e.target.closest ? e.target.closest('button, input') : null;
    if (!t || t.disabled) return;
    var j = S.j || {}, a = j.auto || {};
    if (t.parentNode && t.parentNode.classList && t.parentNode.classList.contains('tabs')) { show(t.dataset.v); return; }
    if (FX && FX.click(t)) return;                     // v2.5.0: the faces + the HOME STYLE picker
    if (t.id === 'bell' || t.dataset.act === 'notify' || t.id === 'offNotify') { if (NB && NB.openNotifications) NB.openNotifications(); else toast('Notifications are set in the phone app'); return; }
    if (t.id === 'offNow') { S.fails = 0; poll(); return; }
    if (t.id === 'offAddr' || t.dataset.act === 'addr') { if (NB && NB.changeAddress) NB.changeAddress(); else toast('Open the app to change the address'); return; }
    if (t.dataset.act === 'keep') { get('/api/keep').then(function () { toast('Keeping it running'); poll(); }).catch(function (er) { toast(er.message); }); return; }
    if (t.dataset.act === 'alloff') { cmd('c=off&h=all'); return; }
    if (t.dataset.act === 'oldpage') { location.href = '/'; return; }
    if (t.dataset.act === 'raw') { location.href = '/api/status'; return; }
    if (t.classList.contains('btn-main')) {
      var n = +t.dataset.h, h = (j.heaters || [])[n - 1]; if (!h) return;
      if (h.pend) cmd('c=cancel&h=' + n);
      else if (h.state === 'RUN') cmd('c=off&h=' + n, true);
      else cmd('c=on&h=' + n, true);
      return;
    }
    if (t.dataset.h && t.dataset.lv) {
      var hn = +t.dataset.h, k = +t.dataset.lv, key = 'lvl' + hn + '_' + k;
      if (a.mode && a.mode !== 'manual' && !armed(key, 'Changing a level by hand switches to Manual - tap again')) return;
      S.lvTap = S.lvTap || {}; S.lvTap[hn] = { k: k, until: Date.now() + 4000 };   // show it pressed right away
      render();
      cmd('c=level&n=' + k + '&h=' + hn, true);
      return;
    }
    if (t.parentNode && t.parentNode.id === 'modeSeg') {
      var m = t.dataset.m; if (m === a.mode) return;
      var nm = { thermo: 'Thermostat', frost: 'Frost guard' }[m];
      if (m !== 'manual' && !armed('mode' + m, 'Tap again to switch to ' + nm)) return;
      sendAuto('mode=' + m); return;
    }
    if (t.id === 'spDown' || t.id === 'spUp') { stepVal('sp', t.id === 'spUp' ? 1 : -1); return; }
    if (t.dataset.k) { stepVal(t.dataset.k, +t.dataset.d); return; }
    if (t.dataset.t) { setFlag(t.dataset.t, t.checked); return; }
    if (t.dataset.fix) { S.pend.dFix = +t.dataset.fix; render(); sendAuto('dFix=' + t.dataset.fix, function () { toast('Heater ' + t.dataset.fix + ' leads every time now'); setTimeout(function () { delete S.pend.dFix; render(); }, 2500); }, function () { delete S.pend.dFix; render(); }); return; }
    if (t.dataset.u) { get('/api/unit?u=' + t.dataset.u).then(function () { poll(); S.hourAt = 0; }).catch(function (er) { toast(er.message); }); return; }
    if (t.dataset.poll) {
      var cur = (j.heaters && j.heaters[0] && j.heaters[0].poll) || 5, i = POLLS.indexOf(cur); if (i < 0) i = 1;
      var nx = POLLS[clamp(i - (+t.dataset.poll), 0, POLLS.length - 1)];            // + = more often
      if (nx !== cur) cmd('c=chamber&n=' + nx); return;
    }
    if (t.parentNode && t.parentNode.id === 'histSeg') { S.range = t.dataset.r; renderHist(); loadHist(false); return; }
  });
  // chart read-outs: tap or drag across a chart
  function chartEv(e) {
    var r = e.target; if (!r.dataset || !r.dataset.ch) return;
    chartPoint(r.dataset.ch, e.clientX, r.ownerSVGElement);
  }
  document.addEventListener('pointerdown', chartEv);
  document.addEventListener('pointermove', function (e) { if (e.buttons || e.pointerType === 'mouse') chartEv(e); });

  document.addEventListener('visibilitychange', function () { if (!document.hidden) { poll(); if (S.view === 'hist') loadHist(false); } });
  setInterval(function () { if (S.view === 'hist' && !document.hidden) loadHist(false); }, 15000);

  // v2.5.0: the home styles
  if (window.ShedFaces) FX = window.ShedFaces({ S: S, $: $, esc: esc, txt: txt, tNum: tNum, U: U, isF: isF, cToF: cToF, aval: aval, stepVal: stepVal,
    cmd: cmd, sendAuto: sendAuto, get: get, getJSON: getJSON, toast: toast, PH: PH, show: show, navChanged: function () { buildNav(); markNav(); } });
  try { var sf = localStorage.getItem('shedFace'); if (sf && FX && FX.ids.indexOf(sf) >= 0) S.face = sf; } catch (e) { }
  try { var sv = localStorage.getItem('shedView'); if (sv && $('v-' + sv)) S.view = sv; } catch (e) { }
  if (S.view === 'dash' && faceOn() && !sv) S.view = 'home';
  show(S.view);
  poll();
  window.__shedBellSet = function () { if (S.j) renderHeader(S.j); };   // the app calls this when notifications change
  window.__shed = S;                                   // for the tests
})();
