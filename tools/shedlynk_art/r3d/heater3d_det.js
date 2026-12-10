/* Shed Heater app v1.3 - 3D heater view (Nov 7 2026).
 *
 * The app injects this (and three.js) into the controller's main page, whichever style it's on.
 * It reads the page's own live status every frame - window.H.j (the /api/status answer) and
 * window.H.d (core.js derive()) - so it costs the controller nothing extra.
 *
 *  Live from the heater:  fan on/off, glow plug on/off, pump on/off, phase, level, chamber temp.
 *  Estimated:             fan speed and pump rate (follow the phase and level; no sensor for them).
 *
 *  Burner style: the 3D view replaces the flat cutaway. LCD / Dash: it sits above their display.
 *  "2D" on the card turns it off (remembered on the phone); "Show 3D heater" brings it back.
 */
(function () {
  'use strict';
  if (window.__shed3d) return;
  var THREE = window.THREE, H = window.H, doc = document;
  if (!THREE || !H || !window.derive) return;
  window.__shed3d = 1;

  var KEY = 'shed3d';
  function want3d() { try { return localStorage.getItem(KEY) !== '0'; } catch (e) { return true; } }
  function setWant(v) { try { localStorage.setItem(KEY, v ? '1' : '0'); } catch (e) { /* private mode */ } }
  function el(tag, css, txt) { var e = doc.createElement(tag); if (css) e.style.cssText = css; if (txt) e.textContent = txt; return e; }

  // ---------- page placement ----------
  var cut = doc.getElementById('cut');                      // burner style's flat cutaway
  var anchor = cut || doc.getElementById('alert') || doc.getElementById('hdr');
  if (!anchor || !anchor.parentNode) return;

  var card = el('div', 'position:relative;width:100%;aspect-ratio:1/0.9;border-radius:14px;overflow:hidden;border:1px solid var(--line,#2a323d);' +
    'background:radial-gradient(ellipse at 50% 38%,#1d2735 0%,#121821 55%,#0d1117 100%);touch-action:pan-y;user-select:none;-webkit-user-select:none');
  card.id = 'h3d';
  var canvas = el('canvas', 'position:absolute;left:0;top:0;width:100%;height:100%;display:block;touch-action:pan-y');
  canvas.setAttribute('role', 'img');
  canvas.setAttribute('aria-label', '3D heater. Drag sideways to spin it.');
  card.appendChild(canvas);
  var hint = el('div', 'position:absolute;left:10px;bottom:10px;padding:4px 9px;border-radius:999px;background:rgba(13,17,23,.72);' +
    'font:600 11px system-ui,-apple-system,"Segoe UI",Roboto,sans-serif;color:#c5cdd6;pointer-events:none;transition:opacity .6s', 'Drag sideways to spin');
  card.appendChild(hint);
  var est = el('div', 'position:absolute;right:10px;bottom:10px;padding:4px 8px;border-radius:999px;background:rgba(13,17,23,.72);' +
    'font:600 10px system-ui,-apple-system,"Segoe UI",Roboto,sans-serif;color:#9aa3ad;pointer-events:none', 'fan + pump speed est.');
  card.appendChild(est);
  var off2d = el('button', 'position:absolute;right:10px;top:10px;height:30px;padding:0 11px;border-radius:9px;border:1px solid #2a323d;' +
    'background:rgba(22,28,36,.85);color:#c5cdd6;font:700 12px system-ui,-apple-system,"Segoe UI",Roboto,sans-serif;cursor:pointer', '2D');
  off2d.type = 'button';
  off2d.setAttribute('aria-label', 'Switch to the flat 2D picture');
  card.appendChild(off2d);
  var msg = el('div', 'position:absolute;left:0;right:0;top:44%;text-align:center;font:600 13px system-ui,sans-serif;color:#c5cdd6;display:none');
  card.appendChild(msg);

  var back3d = el('button', 'width:100%;height:40px;border-radius:10px;border:1px solid var(--line,#2a323d);background:var(--panel,#161c24);' +
    'color:var(--fg2,#c5cdd6);font:700 13px system-ui,-apple-system,"Segoe UI",Roboto,sans-serif;cursor:pointer;display:none', 'Show 3D heater');
  back3d.type = 'button';

  if (cut) { anchor.parentNode.insertBefore(card, anchor); anchor.parentNode.insertBefore(back3d, anchor); }
  else { anchor.parentNode.insertBefore(back3d, anchor.nextSibling); anchor.parentNode.insertBefore(card, anchor.nextSibling); }

  var gl = null;
  function show(v) {
    setWant(v);
    card.style.display = v ? '' : 'none';
    back3d.style.display = v ? 'none' : 'block';
    if (cut) cut.style.display = v ? 'none' : '';
    if (v && !gl) start(); else if (gl) gl.active(v);
  }
  off2d.onclick = function (e) { e.preventDefault(); show(false); };
  back3d.onclick = function (e) { e.preventDefault(); show(true); };

  function fail() {
    if (gl) { try { gl.dispose(); } catch (e) { /* already gone */ } gl = null; }
    card.style.display = 'none';
    back3d.style.display = 'none';
    if (cut) cut.style.display = '';
  }

  function start() {
    try { gl = build(); } catch (e) { fail(); }
  }

  // ---------- the model ----------
  function build() {
    var renderer = new THREE.WebGLRenderer({ canvas: canvas, antialias: true, alpha: true });
    renderer.setPixelRatio(Math.min(2, window.devicePixelRatio || 1));
    renderer.toneMapping = THREE.ACESFilmicToneMapping;
    renderer.toneMappingExposure = 1.15;
    renderer.localClippingEnabled = true;
    var scene = new THREE.Scene();
    var camera = new THREE.PerspectiveCamera(30, 1, 0.1, 100);
    var target = new THREE.Vector3(0.05, -0.75, 0.2);
    var disposables = [];
    function keep(o) { disposables.push(o); return o; }

    function size() {
      var w = card.clientWidth || 358, h = card.clientHeight || 322;
      renderer.setSize(w, h, false);
      camera.aspect = w / h;
      camera.updateProjectionMatrix();
    }
    size();

    scene.add(new THREE.HemisphereLight(0xc8d8ff, 0x20160f, 1.1));
    var key = new THREE.DirectionalLight(0xffffff, 2.4); key.position.set(-4, 7, 6); scene.add(key);
    var rim = new THREE.DirectionalLight(0x7fa6ff, 1.1); rim.position.set(6, 3, -5); scene.add(rim);
    var flameLight = new THREE.PointLight(0xff7a2a, 0, 0, 2); flameLight.position.set(0.4, 0, 0); scene.add(flameLight);
    var plugLight = new THREE.PointLight(0xff8a3a, 0, 0, 2); plugLight.position.set(-0.85, 0.2, -0.1); scene.add(plugLight);

    function mkTex(n, fn) {
      var d = new Uint8Array(n * n * 4);
      for (var y = 0; y < n; y++) for (var x = 0; x < n; x++) {
        var dx = (x + 0.5) / n * 2 - 1, dy = (y + 0.5) / n * 2 - 1;
        var a = Math.max(0, Math.min(1, fn(Math.sqrt(dx * dx + dy * dy))));
        var i = (y * n + x) * 4; d[i] = d[i + 1] = d[i + 2] = 255; d[i + 3] = Math.round(255 * a);
      }
      var t = new THREE.DataTexture(d, n, n); t.needsUpdate = true; return keep(t);
    }
    var dotTex = mkTex(64, function (r) { return Math.pow(Math.max(0, 1 - r), 2.2); });
    var shadowTex = mkTex(64, function (r) { return Math.pow(Math.max(0, 1 - r), 1.6); });

    function mat(o) { return keep(new THREE.MeshStandardMaterial(o)); }
    var aluMat = mat({ color: 0xc2cad2, roughness: 0.32, metalness: 0.45, emissive: 0xff4a14, emissiveIntensity: 0 });
    var finMat = mat({ color: 0xd2d8de, roughness: 0.3, metalness: 0.5, emissive: 0xff4a14, emissiveIntensity: 0, side: THREE.DoubleSide });
    var chamberMat = mat({ color: 0x80848a, roughness: 0.5, metalness: 0.35, emissive: 0xff4a10, emissiveIntensity: 0, side: THREE.DoubleSide });
    var fanMat = mat({ color: 0xff7a1e, roughness: 0.45, metalness: 0.05 });
    var darkMat = mat({ color: 0x2f353c, roughness: 0.5, metalness: 0.3 });
    var copperMat = mat({ color: 0xb87333, roughness: 0.35, metalness: 0.7 });
    var pcbMat = mat({ color: 0x1f7a3a, roughness: 0.6, metalness: 0.1 });
    var chipMat = mat({ color: 0x15171a, roughness: 0.4, metalness: 0.2 });
    var steelMat = mat({ color: 0x9aa3ad, roughness: 0.35, metalness: 0.6 });
    var pipeMat = mat({ color: 0x6b737c, roughness: 0.4, metalness: 0.55 });
    var exMat = mat({ color: 0x8d959e, roughness: 0.35, metalness: 0.6, emissive: 0xff4a14, emissiveIntensity: 0 });
    var fuelMat = mat({ color: 0x22c55e, roughness: 0.3, metalness: 0.05, emissive: 0x0b5d2a, emissiveIntensity: 0.5 });
    var ceramicMat = mat({ color: 0xe9e3d8, roughness: 0.6, metalness: 0.0 });
    var tipMat = mat({ color: 0xd9d3c7, roughness: 0.5, metalness: 0.0, emissive: 0xff5a1a, emissiveIntensity: 0 });
    var goldMat = mat({ color: 0xc9a227, roughness: 0.3, metalness: 0.8 });
    var wireMat = mat({ color: 0xc62828, roughness: 0.5, metalness: 0.0 });
    var meshMat = keep(new THREE.MeshBasicMaterial({ color: 0x9aa3ad, wireframe: true }));

    var heater = new THREE.Group(); scene.add(heater);
    function add(geo, m, x, y, z, parent) { keep(geo); var me = new THREE.Mesh(geo, m); me.position.set(x || 0, y || 0, z || 0); (parent || heater).add(me); return me; }
    var thetaC = -0.52;
    function cylX(rTop, rBot, len, seg, open, wedge) {
      var g = wedge ? new THREE.CylinderGeometry(rTop, rBot, len, seg, 1, open, thetaC + wedge / 2, Math.PI * 2 - wedge)
                    : new THREE.CylinderGeometry(rTop, rBot, len, seg, 1, open);
      g.rotateZ(-Math.PI / 2); return g;
    }
    function ringX(r0, r1, faceNeg) { var g = new THREE.RingGeometry(r0, r1, 64); g.rotateY(faceNeg ? -Math.PI / 2 : Math.PI / 2); return g; }

    // case: two-piece rounded body (carbon-look top cover, black lower housing), cut away at the front-top
    var cutPlanes = [new THREE.Plane(new THREE.Vector3(-1, 0, 0), -2.55), new THREE.Plane(new THREE.Vector3(1, 0, 0), -2.95),
                     new THREE.Plane(new THREE.Vector3(0, -1, 0), -0.25), new THREE.Plane(new THREE.Vector3(0, 0, -1), -0.2)];
    var cd = new Uint8Array(32 * 32 * 4);
    for (var cy = 0; cy < 32; cy++) for (var cx = 0; cx < 32; cx++) {
      var warp = (Math.floor(cx / 4) + Math.floor(cy / 4)) % 2 === 0;
      var v = warp ? 40 + 34 * Math.sin(Math.PI * ((cx % 4) + 0.5) / 4) : 34 + 26 * Math.sin(Math.PI * ((cy % 4) + 0.5) / 4);
      var ci = (cy * 32 + cx) * 4; cd[ci] = v; cd[ci + 1] = v + 2; cd[ci + 2] = v + 6; cd[ci + 3] = 255;
    }
    var carbonTex = keep(new THREE.DataTexture(cd, 32, 32));
    carbonTex.wrapS = carbonTex.wrapT = THREE.RepeatWrapping; carbonTex.repeat.set(2, 2);
    carbonTex.magFilter = THREE.LinearFilter; carbonTex.minFilter = THREE.LinearMipmapLinearFilter; carbonTex.generateMipmaps = true;
    carbonTex.colorSpace = THREE.SRGBColorSpace; carbonTex.needsUpdate = true;
    var carbonMat = mat({ map: carbonTex, roughness: 0.3, metalness: 0.35, side: THREE.DoubleSide, clippingPlanes: cutPlanes, clipIntersection: true });
    var caseMat = mat({ color: 0x262a30, roughness: 0.62, metalness: 0.1, side: THREE.DoubleSide, clippingPlanes: cutPlanes, clipIntersection: true });
    var capMat = mat({ color: 0x23272c, roughness: 0.55, metalness: 0.1, side: THREE.DoubleSide });
    var redMat = mat({ color: 0xc0262d, roughness: 0.55, metalness: 0.05 });
    var hw = 1.5, hh = 1.6, rT = 1.05, rB = 0.35, tk = 0.07, ys = -0.3, L0 = -3.1, LEN = 6.2, PI = Math.PI;
    var upper = new THREE.Shape();
    upper.moveTo(hw, ys); upper.lineTo(hw, hh - rT); upper.absarc(hw - rT, hh - rT, rT, 0, PI / 2, false);
    upper.lineTo(-hw + rT, hh); upper.absarc(-hw + rT, hh - rT, rT, PI / 2, PI, false);
    upper.lineTo(-hw, ys); upper.lineTo(-hw + tk, ys); upper.lineTo(-hw + tk, hh - rT);
    upper.absarc(-hw + rT, hh - rT, rT - tk, PI, PI / 2, true);
    upper.lineTo(hw - rT, hh - tk); upper.absarc(hw - rT, hh - rT, rT - tk, PI / 2, 0, true);
    upper.lineTo(hw - tk, ys); upper.closePath();
    var lower = new THREE.Shape();
    lower.moveTo(-hw, ys); lower.lineTo(-hw, -hh + rB); lower.absarc(-hw + rB, -hh + rB, rB, PI, PI * 1.5, false);
    lower.lineTo(hw - rB, -hh); lower.absarc(hw - rB, -hh + rB, rB, PI * 1.5, PI * 2, false);
    lower.lineTo(hw, ys); lower.lineTo(hw - tk, ys); lower.lineTo(hw - tk, -hh + rB);
    lower.absarc(hw - rB, -hh + rB, rB - tk, PI * 2, PI * 1.5, true);
    lower.lineTo(-hw + rB, -hh + tk); lower.absarc(-hw + rB, -hh + rB, rB - tk, PI * 1.5, PI, true);
    lower.lineTo(-hw + tk, ys); lower.closePath();
    function body(shape, m) { var g = new THREE.ExtrudeGeometry(shape, { depth: LEN, bevelEnabled: false, curveSegments: 24 }); g.rotateY(PI / 2); g.translate(L0, 0, 0); return add(g, m); }
    body(upper, carbonMat); body(lower, caseMat);
    function rr(w2, h2, rt, rb) {
      var s = new THREE.Shape(); s.moveTo(-w2 + rb, -h2); s.lineTo(w2 - rb, -h2);
      s.absarc(w2 - rb, -h2 + rb, rb, -PI / 2, 0, false); s.lineTo(w2, h2 - rt);
      s.absarc(w2 - rt, h2 - rt, rt, 0, PI / 2, false); s.lineTo(-w2 + rt, h2);
      s.absarc(-w2 + rt, h2 - rt, rt, PI / 2, PI, false); s.lineTo(-w2, -h2 + rb);
      s.absarc(-w2 + rb, -h2 + rb, rb, PI, PI * 1.5, false); return s;
    }
    function cap(holeR, x, bevel) {
      var s = rr(hw, hh, rT, rB), hole = new THREE.Path(); hole.absarc(0, 0, holeR, 0, PI * 2, true); s.holes.push(hole);
      var g = new THREE.ExtrudeGeometry(s, { depth: 0.08, bevelEnabled: true, bevelThickness: bevel, bevelSize: bevel * 0.8, bevelSegments: 5, curveSegments: 28 });
      g.rotateY(PI / 2); g.translate(x, 0, 0); return add(g, capMat);
    }
    cap(1.08, -3.2, 0.15);
    cap(0.95, 3.08, 0.05);
    function torusX(r, t, x, m) { var g = new THREE.TorusGeometry(r, t, 12, 56); g.rotateY(PI / 2); return add(g, m, x); }
    torusX(1.0, 0.055, -3.36, capMat);
    for (var k = 0; k < 4; k++) { var sp = add(new THREE.BoxGeometry(0.04, 1.95, 0.05), capMat, -3.3); sp.rotation.x = k * PI / 4; }
    add(cylX(0.95, 0.95, 0.55, 56, true), capMat, 3.5);
    torusX(0.95, 0.045, 3.78, capMat); torusX(0.95, 0.03, 3.45, capMat); torusX(0.95, 0.03, 3.6, capMat);

    // hot-air fan (orange impeller)
    var fan = new THREE.Group(); fan.position.x = -2.72; heater.add(fan);
    add(cylX(0.34, 0.34, 0.32, 32, false), fanMat, 0, 0, 0, fan);
    for (k = 0; k < 11; k++) {
      var piv = new THREE.Group(); piv.rotation.x = k * PI * 2 / 11; fan.add(piv);
      var bl = add(new THREE.BoxGeometry(0.3, 0.92, 0.04), fanMat, 0, 0.8, 0, piv); bl.rotation.y = 0.55;
    }
    // motor, control board, combustion blower, burner head
    add(cylX(0.5, 0.5, 0.8, 32, false), darkMat, -2.2);
    for (k = 0; k < 4; k++) add(cylX(0.52, 0.52, 0.06, 32, false), copperMat, -2.5 + k * 0.18);
    add(new THREE.BoxGeometry(1.1, 0.06, 0.9), pcbMat, -2.05, 1.18, -0.05);
    for (k = 0; k < 5; k++) add(new THREE.BoxGeometry(0.16, 0.06, 0.16), chipMat, -2.45 + k * 0.2, 1.24, -0.2 + (k % 2) * 0.3);
    add(new THREE.BoxGeometry(0.3, 0.12, 0.2), chipMat, -1.75, 1.26, 0.15);
    var blower = new THREE.Group(); blower.position.x = -1.62; heater.add(blower);
    for (k = 0; k < 7; k++) { piv = new THREE.Group(); piv.rotation.x = k * PI * 2 / 7; blower.add(piv); add(new THREE.BoxGeometry(0.12, 0.42, 0.03), darkMat, 0, 0.26, 0, piv); }
    add(cylX(0.75, 0.75, 0.3, 40, false), steelMat, -1.35);

    // heat exchanger (cut core, end rings, radial fins) and combustion chamber
    add(cylX(0.95, 0.95, 4.0, 56, true, 1.95), aluMat, 0.8);
    add(ringX(0.6, 0.95, true), aluMat, -1.2);
    add(ringX(0.6, 0.95, false), aluMat, 2.8);
    for (k = 0; k < 30; k++) {
      var beta = k * PI * 2 / 30;
      var dd = Math.abs(((beta - 1.05) + PI * 3) % (PI * 2) - PI);
      if (dd < 1.1) continue;
      var fm = add(new THREE.BoxGeometry(3.9, 0.36, 0.035), finMat, 0.8, Math.cos(beta) * 1.13, Math.sin(beta) * 1.13);
      fm.rotation.x = beta;
    }
    add(cylX(0.6, 0.6, 3.7, 48, true, 1.8), chamberMat, 0.7);
    var plate = new THREE.CircleGeometry(0.6, 40); plate.rotateY(PI / 2); add(plate, chamberMat, -1.15);

    // glow plug, evaporator mesh, wire
    add(new THREE.CylinderGeometry(0.055, 0.055, 0.8, 16), ceramicMat, -0.85, 0.62, -0.12);
    add(new THREE.CylinderGeometry(0.07, 0.06, 0.26, 16), tipMat, -0.85, 0.12, -0.12);
    add(new THREE.CylinderGeometry(0.13, 0.13, 0.3, 6), steelMat, -0.85, 1.15, -0.12);
    add(new THREE.CylinderGeometry(0.035, 0.035, 0.5, 8), goldMat, -0.85, 1.5, -0.12);
    add(new THREE.TubeGeometry(new THREE.CatmullRomCurve3([new THREE.Vector3(-0.85, 1.72, -0.12), new THREE.Vector3(-1.1, 1.95, -0.3), new THREE.Vector3(-1.8, 1.9, -0.5)]), 20, 0.025, 8), wireMat);
    add(new THREE.CylinderGeometry(0.2, 0.2, 0.34, 18, 3, true), meshMat, -0.85, 0.14, -0.12);

    // underneath: gasket, base plate, pipes, fuel line, pump
    add(new THREE.BoxGeometry(3.4, 0.07, 1.3), redMat, 0.6, -1.64, 0);
    add(new THREE.BoxGeometry(3.6, 0.05, 1.42), steelMat, 0.6, -1.7, 0);
    function v3(p) { return new THREE.Vector3(p[0], p[1], p[2]); }
    function tube(pts, r, m) { return add(new THREE.TubeGeometry(new THREE.CatmullRomCurve3(pts.map(v3)), 48, r, 12), m); }
    tube([[0.2, -1.7, 0], [0.2, -2.4, 0], [0.25, -2.75, 0.35], [0.3, -2.85, 0.95]], 0.13, pipeMat);
    tube([[1.9, -1.7, 0], [1.9, -2.3, 0], [2.1, -2.7, 0.3], [2.7, -2.95, 0.95]], 0.15, exMat);
    var fuelCurve = new THREE.CatmullRomCurve3([[-3.2, -2.6, 0.9], [-2.2, -2.6, 0.9], [-1.4, -2.5, 0.6], [-1.05, -2.0, 0.3], [-0.95, -1.5, 0.05], [-0.9, -0.3, -0.05]].map(v3));
    add(new THREE.TubeGeometry(fuelCurve, 64, 0.045, 10), fuelMat);
    tube([[-5.6, -2.6, 0.9], [-4.25, -2.6, 0.9]], 0.045, fuelMat);
    var pump = new THREE.Group(); pump.position.set(-3.68, -2.6, 0.9); heater.add(pump);
    add(cylX(0.22, 0.22, 0.9, 28, false), steelMat, 0, 0, 0, pump);
    add(cylX(0.24, 0.24, 0.2, 28, false), chipMat, -0.5, 0, 0, pump);
    for (k = 0; k < 4; k++) add(cylX(0.235, 0.235, 0.05, 28, false), copperMat, -0.3 + k * 0.17, 0, 0, pump);
    var drops = [], dropMat = keep(new THREE.MeshBasicMaterial({ color: 0x7dffa8 }));
    for (k = 0; k < 6; k++) drops.push(add(new THREE.SphereGeometry(0.06, 10, 8), dropMat));

    var sh = add(new THREE.CircleGeometry(4.6, 48), keep(new THREE.MeshBasicMaterial({ color: 0x000000, map: shadowTex, transparent: true, opacity: 0.6, depthWrite: false })), 0, -3.15, 0.3);
    sh.rotation.x = -PI / 2; sh.scale.set(1.25, 0.7, 1);

    // particles: room air, flame, exhaust haze
    function makePoints(n, sz) {
      var g = keep(new THREE.BufferGeometry());
      var pos = new Float32Array(n * 3), col = new Float32Array(n * 3);
      g.setAttribute('position', new THREE.BufferAttribute(pos, 3));
      g.setAttribute('color', new THREE.BufferAttribute(col, 3));
      var m = keep(new THREE.PointsMaterial({ size: sz, map: dotTex, vertexColors: true, transparent: true, depthWrite: false, sizeAttenuation: true,
        // add light only: leave the canvas alpha alone so faded particles never show as dark specks over the page
        blending: THREE.CustomBlending, blendEquation: THREE.AddEquation, blendSrc: THREE.SrcAlphaFactor, blendDst: THREE.OneFactor,
        blendSrcAlpha: THREE.ZeroFactor, blendDstAlpha: THREE.OneFactor }));
      var p = new THREE.Points(g, m); p.frustumCulled = false; heater.add(p);
      return { pos: pos, col: col, g: g };
    }
    var AIR = 260, FL = 340, SM = 46;
    var air = makePoints(AIR, 0.6), flame = makePoints(FL, 0.95), smoke = makePoints(SM, 1.3);
    var airP = [], flP = [], smP = [], i;
    for (i = 0; i < AIR; i++) airP.push({ u: Math.random(), th: Math.random() * PI * 2, sp: 0.85 + Math.random() * 0.3, rj: (Math.random() - 0.5) * 0.12 });
    for (i = 0; i < FL; i++) flP.push({ a: Math.random(), life: 0.32 + Math.random() * 0.28, th: Math.random() * PI * 2, rr: Math.sqrt(Math.random()), j: Math.random(), live: false });
    for (i = 0; i < SM; i++) smP.push({ a: Math.random(), sp: 0.4 + Math.random() * 0.3, j: Math.random() - 0.5, k: Math.random() - 0.5 });

    function smooth(e0, e1, x) { var t = Math.max(0, Math.min(1, (x - e0) / (e1 - e0))); return t * t * (3 - 2 * t); }
    function lerp(a, b, t) { return a + (b - a) * t; }
    function airPath(u) {
      var t;
      if (u < 0.16) { t = u / 0.16; return [lerp(-5.6, -3.1, t), lerp(2.2, 0.9, t)]; }
      if (u < 0.24) { t = (u - 0.16) / 0.08; return [lerp(-3.1, -1.9, t), lerp(0.9, 1.38, smooth(0, 1, t))]; }
      if (u < 0.8) { t = (u - 0.24) / 0.56; return [lerp(-1.9, 2.9, t), 1.38]; }
      if (u < 0.88) { t = (u - 0.8) / 0.08; return [lerp(2.9, 3.6, t), lerp(1.38, 0.7, smooth(0, 1, t))]; }
      t = (u - 0.88) / 0.12; return [lerp(3.6, 6.3, t), lerp(0.7, 1.15, t)];
    }
    function mix3(a, b, t) { return [lerp(a[0], b[0], t), lerp(a[1], b[1], t), lerp(a[2], b[2], t)]; }
    var blue = [0.25, 0.55, 1.0], white = [1.0, 0.95, 0.78], orange = [1.0, 0.5, 0.1], red = [0.8, 0.12, 0.02], fblue = [0.25, 0.45, 1.0];

    // drag sideways to spin (vertical drags scroll the page)
    var yaw = -0.42, pitch = 0.28, userYaw = 0, dragging = false, lastX = 0, idle = 10;
    function onDown(e) { dragging = true; lastX = e.clientX; idle = 0; hint.style.opacity = '0'; }
    function onMove(e) { if (!dragging) return; userYaw += (e.clientX - lastX) * 0.012; lastX = e.clientX; idle = 0; }
    function onUp() { dragging = false; }
    canvas.addEventListener('pointerdown', onDown);
    canvas.addEventListener('pointermove', onMove);
    canvas.addEventListener('pointerup', onUp);
    canvas.addEventListener('pointercancel', onUp);
    canvas.addEventListener('pointerleave', onUp);

    var ro = null;
    if (window.ResizeObserver) { ro = new ResizeObserver(size); ro.observe(card); } else window.addEventListener('resize', size);
    var onScreen = true, io = null;
    if (window.IntersectionObserver) { io = new IntersectionObserver(function (es) { onScreen = es[0].isIntersecting; }); io.observe(card); }

    // live values, eased so changes look mechanical rather than instant
    var S = { omega: 0, glow: 0, flame: 0, heat: 0, hz: 0 }, T = 0, last = performance.now(), raf = 0, running = true;
    var fanAng = 0, blowAng = 0, pumpPh = 0, dropPh = 0;
    var COOLING = { SHUTDOWN: 1, CLEARING: 1, PURGE: 1, COOL: 1 };
    var tipCol = new THREE.Color();

    function targets() {
      var j = H.j, d = H.d;
      if (!j || !d || d.dead) return { fan: 0, glow: 0, flame: 0, pump: 0, hz: 0, heat: null, dead: !!(d && d.dead), smoke: 0 };
      var ph = d.phase, lv = Math.max(1, Math.min(6, +j.level || 3));
      var fanRev = !d.fan ? 0 : (COOLING[ph] || d.cool) ? 7.5 : ph === 'RUN' ? 1 / (0.36 - 0.037 * lv) : ph === 'IGNITION' ? 2 : 1.4;
      var hz = !d.pump ? 0 : ph === 'RUN' ? 1.6 + 0.75 * (lv - 1) : 1.2;
      var fl = d.burn ? (ph === 'RUN' ? 0.35 + 0.108 * lv : 0.22) : 0;
      var heat = (d.c === null || d.c === undefined) ? null : Math.max(0, Math.min(1, (d.c - 20) / 200));
      return { fan: fanRev, glow: d.glow ? 1 : 0, flame: fl, pump: d.pump ? 1 : 0, hz: hz, heat: heat, dead: false,
               smoke: (d.burn || (d.fan && (COOLING[ph] || d.cool))) ? (d.burn ? 1 : 0.45) : 0 };
    }

    function frame() {
      if (!window.__manual) raf = requestAnimationFrame(frame);
      var now = performance.now(), dt = window.__manual ? (window.__dtNext || 0) : Math.min(0.05, (now - last) / 1000); last = now;
      if (!onScreen || doc.hidden) return;
      T += dt; idle += dt;
      var g = targets();
      msg.style.display = g.dead ? 'block' : 'none';
      if (g.dead) msg.textContent = (H.d && H.d.dead) || 'No data';

      S.omega += (g.fan - S.omega) * Math.min(1, dt * (g.fan > S.omega ? 0.9 : 0.5));
      S.glow += (g.glow - S.glow) * Math.min(1, dt * (g.glow > S.glow ? 0.6 : 0.4));
      S.flame += (g.flame - S.flame) * Math.min(1, dt * (g.flame > S.flame ? 0.8 : 1.6));
      var heatT = g.heat === null ? Math.max(S.flame * 0.9, S.glow * 0.1) : g.heat;
      S.heat += (heatT - S.heat) * Math.min(1, dt * 0.5);
      S.hz = g.hz;
      var hotT = Math.max(0, Math.min(1, (S.heat - 0.15) / 0.65));

      var sway = idle > 3 ? 0.22 * Math.sin(T * 0.35) * Math.min(1, (idle - 3) / 2) : 0;
      var yy = (window.__yaw != null ? window.__yaw : yaw + userYaw + sway), R = window.__R || 16.5;
      var pt = window.__pitch != null ? window.__pitch : pitch;
      if (window.__tgt) target.set(window.__tgt[0], window.__tgt[1], window.__tgt[2]);
      if (window.__fov && camera.fov !== window.__fov) { camera.fov = window.__fov; camera.updateProjectionMatrix(); }
      camera.position.set(target.x + R * Math.sin(yy) * Math.cos(pt), target.y + R * Math.sin(pt), target.z + R * Math.cos(yy) * Math.cos(pt));
      camera.lookAt(target);

      fanAng += dt * PI * 2 * S.omega; blowAng += dt * PI * 2 * S.omega * 1.4;
      fan.rotation.x = fanAng; blower.rotation.x = blowAng;

      chamberMat.emissiveIntensity = S.heat * 1.1;
      aluMat.emissiveIntensity = S.heat * 0.12;
      finMat.emissiveIntensity = S.heat * 0.06;
      exMat.emissiveIntensity = S.heat * 0.7;
      tipCol.setRGB(1, lerp(0.35, 0.75, S.glow), lerp(0.1, 0.4, S.glow));
      tipMat.emissive.copy(tipCol); tipMat.emissiveIntensity = Math.max(S.glow * 3.2, S.heat * 0.6);
      plugLight.intensity = S.glow * 3.5;
      flameLight.intensity = S.flame * 16 * (0.85 + 0.15 * Math.sin(T * 31) * Math.sin(T * 17));
      flameLight.position.x = -0.6 + S.flame * 1.3;

      // pump: one click per stroke, a fuel drop leaves with each
      var kick = 0;
      if (g.pump && S.hz > 0) { pumpPh += dt * S.hz; dropPh += dt * S.hz; kick = Math.max(0, 1 - (pumpPh % 1) * 5); }
      pump.scale.set(1 + kick * 0.06, 1 + kick * 0.1, 1 + kick * 0.1);
      for (k = 0; k < drops.length; k++) {
        var u = ((dropPh / drops.length) + k / drops.length) % 1;
        drops[k].visible = !!g.pump && u < 0.96;
        if (drops[k].visible) drops[k].position.copy(fuelCurve.getPointAt(u));
      }

      // room air: blue in, red out as the exchanger heats it
      var ap = air.pos, ac = air.col, hot = mix3(orange, red, hotT), airOn = Math.min(1, S.omega / 1.2), spd = S.omega / 9.5;
      for (i = 0; i < AIR; i++) {
        var p = airP[i];
        p.u += dt * p.sp * spd;
        if (p.u >= 1) { p.u -= 1; p.th = Math.random() * PI * 2; }
        var xr = airPath(p.u), r = xr[1] + p.rj, th = p.th + p.u * 1.4;
        ap[i * 3] = xr[0]; ap[i * 3 + 1] = Math.cos(th) * r; ap[i * 3 + 2] = Math.sin(th) * r;
        var c = mix3(blue, hot, smooth(0.32, 0.78, p.u) * hotT);
        var fade = smooth(0, 0.06, p.u) * (1 - smooth(0.93, 1, p.u)) * airOn * 0.75;
        ac[i * 3] = c[0] * fade; ac[i * 3 + 1] = c[1] * fade; ac[i * 3 + 2] = c[2] * fade;
      }
      air.g.attributes.position.needsUpdate = true; air.g.attributes.color.needsUpdate = true;

      // flame: particles born at the glow plug mesh, length and density follow the level
      var fp = flame.pos, fc = flame.col, Lf = 0.5 + 2.9 * S.flame, on = S.flame > 0.03, x0 = -0.92;
      for (i = 0; i < FL; i++) {
        var q = flP[i];
        q.a += dt / q.life;
        if (q.a >= 1) {
          q.a = Math.random() * 0.05; q.th = Math.random() * PI * 2; q.rr = Math.sqrt(Math.random()); q.j = Math.random();
          q.live = on && Math.random() < 0.35 + 0.65 * S.flame;
        }
        var a = q.a;
        var env = (0.1 + 0.4 * Math.pow(Math.sin(PI * Math.min(1, a * 0.95)), 0.8)) * (0.55 + 0.45 * Math.max(S.flame, 0.3));
        var rq = q.rr * env;
        fp[i * 3] = x0 + a * Lf * (0.85 + 0.3 * q.j);
        fp[i * 3 + 1] = Math.cos(q.th) * rq + Math.sin(T * 17 + i) * 0.05 * a;
        fp[i * 3 + 2] = Math.sin(q.th) * rq + Math.cos(T * 13 + i * 1.7) * 0.05 * a;
        var fcol;
        if (a < 0.1) fcol = mix3(fblue, white, a / 0.1 * 0.6);
        else if (a < 0.32) fcol = mix3(mix3(fblue, white, 0.6), white, (a - 0.1) / 0.22);
        else if (a < 0.62) fcol = mix3(white, orange, (a - 0.32) / 0.3);
        else fcol = mix3(orange, red, (a - 0.62) / 0.38);
        var kk = q.live ? Math.pow(1 - a, 1.3) * 0.3 : 0;
        fc[i * 3] = fcol[0] * kk; fc[i * 3 + 1] = fcol[1] * kk; fc[i * 3 + 2] = fcol[2] * kk;
      }
      flame.g.attributes.position.needsUpdate = true; flame.g.attributes.color.needsUpdate = true;

      // exhaust haze
      var sp_ = smoke.pos, sc = smoke.col;
      for (i = 0; i < SM; i++) {
        var s = smP[i];
        s.a += dt * s.sp; if (s.a >= 1) { s.a -= 1; s.j = Math.random() - 0.5; s.k = Math.random() - 0.5; }
        var b = s.a;
        sp_[i * 3] = 2.75 + b * 1.4 + s.j * b * 0.8;
        sp_[i * 3 + 1] = -2.98 - b * 0.25 + s.k * b * 0.5;
        sp_[i * 3 + 2] = 1.0 + b * 1.6 + s.k * b * 0.6;
        var gg = (1 - b) * smooth(0, 0.15, b) * 0.09 * g.smoke;
        sc[i * 3] = gg; sc[i * 3 + 1] = gg * 1.02; sc[i * 3 + 2] = gg * 1.08;
      }
      smoke.g.attributes.position.needsUpdate = true; smoke.g.attributes.color.needsUpdate = true;

      if (!window.__norender) renderer.render(scene, camera);
    }
    window.__tick = function (dt, norender) { window.__dtNext = dt; window.__norender = !!norender; frame(); };
    canvas.addEventListener('webglcontextlost', function (e) { e.preventDefault(); fail(); });
    frame();

    return {
      active: function (v) {
        if (v && !running) { running = true; last = performance.now(); frame(); }
        else if (!v && running) { running = false; cancelAnimationFrame(raf); }
      },
      dispose: function () {
        cancelAnimationFrame(raf);
        if (ro) ro.disconnect(); if (io) io.disconnect();
        disposables.forEach(function (o) { try { o.dispose(); } catch (e) { /* ignore */ } });
        renderer.dispose();
      }
    };
  }

  show(want3d());
})();
