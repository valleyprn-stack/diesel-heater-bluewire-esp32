// Shed Master 2D animation styles - shared heater model, clip timelines, helpers.
// Design space: a side cut-away heater laid out in 264 x 136 (the heater panel minus its caption strip).
'use strict';
const TAU = Math.PI * 2, DEG = Math.PI / 180;
const clamp = (x, a = 0, b = 1) => Math.max(a, Math.min(b, x));
const lerp = (a, b, t) => a + (b - a) * t;
const ss = (a, b, x) => { x = clamp((x - a) / (b - a)); return x * x * (3 - 2 * x); };
const bump = (a, b, c, d, x) => ss(a, b, x) * (1 - ss(c, d, x));
const frac = x => x - Math.floor(x);
function hex(c) { const n = parseInt(c.slice(1), 16); return [(n >> 16) & 255, (n >> 8) & 255, n & 255]; }
function mixc(a, b, t) { const A = hex(a), B = hex(b); t = clamp(t); return 'rgb(' + A.map((v, i) => Math.round(lerp(v, B[i], t))).join(',') + ')'; }
function rgba(c, a) { const A = hex(c); return `rgba(${A[0]},${A[1]},${A[2]},${clamp(a)})`; }
function rr(ctx, x0, y0, x1, y1, r) { ctx.beginPath(); ctx.roundRect(x0, y0, x1 - x0, y1 - y0, r); }
// deterministic hash noise
function hash(n) { n = Math.sin(n * 127.1 + 311.7) * 43758.5453; return n - Math.floor(n); }

// ---- the heater, in design units ----
const G = {
  body: [34, 22, 226, 100, 14],
  cap: [40, 61, 30], fan: [40, 61, 22],
  win: [86, 38, 208, 84],            // cut-away window
  ch: [92, 48, 204, 74],             // combustion tube, centre y 61
  cy: 61,
  plug: [76, 100],                   // glow plug rod x0..x1 at cy
  mesh: [100, 49, 105, 73],
  flame0: [105, 61],
  duct: [224, 46, 250, 76],
  pump: [46, 104, 80, 124],
  fuel: [[80, 114], [95, 114], [95, 78], [101, 72]],
  exh: [[196, 100], [196, 124], [222, 124]],
};
function pathLen(p) { let L = 0; for (let i = 1; i < p.length; i++) L += Math.hypot(p[i][0] - p[i - 1][0], p[i][1] - p[i - 1][1]); return L; }
function along(p, f) {
  let L = pathLen(p) * clamp(f);
  for (let i = 1; i < p.length; i++) {
    const d = Math.hypot(p[i][0] - p[i - 1][0], p[i][1] - p[i - 1][1]);
    if (L <= d) { const t = d ? L / d : 0; return [lerp(p[i - 1][0], p[i][0], t), lerp(p[i - 1][1], p[i][1], t)]; }
    L -= d;
  }
  return p[p.length - 1].slice();
}
function polyPath(ctx, p) { ctx.beginPath(); ctx.moveTo(p[0][0], p[0][1]); for (let i = 1; i < p.length; i++) ctx.lineTo(p[i][0], p[i][1]); }
// flame length / half-height in design units for a flame amount f (0..1)
const flameLH = f => [16 + 92 * f, 4 + 10.5 * f];
// horizontal teardrop pointing right, wobbling; t is the loop phase (integer harmonics keep loops seamless)
function flamePath(ctx, ox, oy, L, H, t, seed = 0) {
  const w1 = Math.sin(TAU * 2 * t + seed) * 0.22, w2 = Math.sin(TAU * 3 * t + seed * 1.7) * 0.18;
  const tipY = oy + H * 0.45 * Math.sin(TAU * t + seed * 0.6) + H * 0.2 * Math.sin(TAU * 4 * t + seed);
  const tx = ox + L * (1 + 0.06 * Math.sin(TAU * 5 * t + seed * 2.1));
  ctx.beginPath();
  ctx.moveTo(ox, oy);
  ctx.bezierCurveTo(ox + L * 0.04, oy - H * (1.05 + w1), ox + L * 0.55, oy - H * (0.95 + w2), tx, tipY);
  ctx.bezierCurveTo(ox + L * 0.55, oy + H * (0.95 - w2), ox + L * 0.04, oy + H * (1.05 - w1), ox, oy);
  ctx.closePath();
}

// ---- the clips (same names as the 3D set, so the firmware plays them the same way) ----
const CLIPS = {
  c_off:      { W: 264, H: 160, n: 24, loop: true,  view: 'panel' },
  c_glow:     { W: 264, H: 160, n: 24, loop: true,  view: 'panel' },
  c_light:    { W: 264, H: 160, n: 54, loop: false, view: 'panel' },
  c_burn_lo:  { W: 264, H: 160, n: 36, loop: true,  view: 'panel' },
  c_burn_md:  { W: 264, H: 160, n: 36, loop: true,  view: 'panel' },
  c_burn_hi:  { W: 264, H: 160, n: 36, loop: true,  view: 'panel' },
  c_stop:     { W: 264, H: 160, n: 48, loop: false, view: 'panel' },
  c_cool:     { W: 264, H: 160, n: 36, loop: true,  view: 'panel' },
  spin_off:   { W: 300, H: 240, n: 24, loop: true,  view: 'close' },
  spin_glow:  { W: 300, H: 240, n: 24, loop: true,  view: 'close' },
  spin_burn:  { W: 300, H: 240, n: 36, loop: true,  view: 'close' },
  spin_cool:  { W: 300, H: 240, n: 36, loop: true,  view: 'close' },
  w_ignite:   { W: 480, H: 240, n: 42, loop: false, view: 'wide' },
  w_shutdown: { W: 480, H: 240, n: 42, loop: false, view: 'wide' },
  boot:       { W: 480, H: 320, n: 48, loop: false, view: 'boot' },
};
// design -> device: [scale, tx, ty]
function viewXf(view) {
  switch (view) {
    case 'close': { const s = 1.08; return [s, 150 - 132 * s, 146 - 62 * s]; }
    case 'wide':  { const s = 1.62; return [s, 240 - 132 * s, 124 - 66 * s]; }
    case 'boot':  { const s = 1.5; return [s, 240 - 132 * s, 128 - 64 * s]; }
    default: return [1, 0, 0];
  }
}

// ---- heater state for frame k of a clip ----
function stateFor(clip, k, n) {
  const S = { fanA: 0, fanSp: 0, glow: 0, flame: 0, ft: 0, drip: 0, dp: 0, heat: 0, air: 0, ap: 0, out: 0,
              smoke: 0, sp: 0, spark: 0, reveal: 1, title: 0, off: false, t: k / n, u: n > 1 ? k / (n - 1) : 0, k, n, clip };
  const t = S.t, u = S.u;
  const loopFan = d => { S.fanA = k * d * DEG; S.fanSp = d / 30; };        // d deg/frame; d*n is a multiple of 72 (5 blades)
  const rampFan = (d0, d1) => { let a = 0; for (let j = 0; j < k; j++) a += lerp(d0, d1, j / (n - 1)); S.fanA = a * DEG; S.fanSp = lerp(d0, d1, u) / 30; };
  const burn = (f, heat, out, drips, d) => {
    loopFan(d); S.flame = f; S.ft = t; S.drip = 1; S.dp = t * drips; S.heat = heat; S.air = 0.5 + 0.5 * f; S.ap = t * 2; S.out = out;
  };
  const b = clip.replace(/^(c_|spin_|w_)/, '');
  switch (b) {
    case 'off': S.off = true; S.ft = t; break;
    case 'glow': loopFan(15); S.glow = 0.82 + 0.18 * Math.sin(TAU * t); S.heat = 0.1; S.air = 0.3; S.ap = t; S.ft = t; break;
    case 'burn_lo': burn(0.45, 0.6, 0.55, 3, 20); break;
    case 'burn_md': burn(0.72, 0.8, 0.75, 4, 24); break;
    case 'burn_hi': burn(1.0, 1.0, 1.0, 5, 28); break;
    case 'burn': burn(0.85, 0.9, 0.85, 4, 24); break;
    case 'cool': loopFan(26); S.heat = 0.42; S.out = 0.32; S.air = 0.95; S.ap = t * 2; S.ft = t; break;
    case 'light':
      rampFan(12, 22); S.glow = 1 - 0.55 * ss(0.62, 1, u); S.drip = ss(0.12, 0.2, u); S.dp = k / 14;
      S.spark = bump(0.32, 0.37, 0.42, 0.58, u); S.flame = 0.5 * ss(0.36, 0.95, u) + 0.15 * S.spark;
      S.ft = k / 14; S.heat = lerp(0.12, 0.4, u); S.air = lerp(0.3, 0.6, u); S.ap = k / 24; S.out = 0.3 * ss(0.4, 1, u); break;
    case 'stop':
      rampFan(22, 30); S.drip = 1 - ss(0, 0.1, u); S.dp = k / 14;
      S.flame = 0.7 * (1 - ss(0.04, 0.55, u)) * (0.72 + 0.28 * Math.sin(k * 2.3));
      S.smoke = bump(0.3, 0.45, 0.8, 1.01, u); S.sp = u;
      S.ft = k / 14; S.heat = lerp(0.8, 0.6, u); S.out = lerp(0.75, 0.45, u); S.air = 1; S.ap = k / 24; break;
    case 'ignite':
      rampFan(8, 22); S.glow = ss(0, 0.25, u) * (1 - 0.45 * ss(0.6, 1, u)); S.drip = ss(0.18, 0.26, u); S.dp = k / 14;
      S.spark = bump(0.38, 0.44, 0.5, 0.72, u); S.flame = 0.8 * ss(0.42, 0.9, u) + 0.25 * S.spark;
      S.ft = k / 14; S.heat = lerp(0.05, 0.45, u); S.air = lerp(0.2, 0.7, u); S.ap = k / 24; S.out = 0.35 * ss(0.5, 1, u); break;
    case 'shutdown':
      rampFan(22, 30); S.drip = 1 - ss(0.05, 0.12, u); S.dp = k / 14;
      S.flame = 0.8 * (1 - ss(0.1, 0.55, u)) * (0.72 + 0.28 * Math.sin(k * 2.3));
      S.smoke = bump(0.38, 0.52, 0.9, 1.01, u); S.sp = u;
      S.ft = k / 14; S.heat = lerp(0.8, 0.5, u); S.out = lerp(0.8, 0.4, u); S.air = 1; S.ap = k / 24; break;
    case 'boot':
      rampFan(0, 20); S.reveal = ss(0, 0.32, u); S.glow = bump(0.22, 0.32, 0.5, 0.66, u); S.drip = ss(0.3, 0.36, u); S.dp = k / 14;
      S.spark = bump(0.4, 0.45, 0.5, 0.62, u); S.flame = 0.7 * ss(0.44, 0.75, u) + 0.2 * S.spark; S.ft = k / 14;
      S.heat = lerp(0, 0.5, ss(0.4, 1, u)); S.air = ss(0.3, 0.6, u) * 0.8; S.ap = k / 24; S.out = 0.4 * ss(0.5, 1, u);
      S.title = ss(0.55, 0.85, u); break;
  }
  return S;
}

// ---- fonts are handed in by the driver as data URLs ----
async function loadFonts(list) {
  for (const [fam, url, w] of list) { const f = new FontFace(fam, `url(${url})`, { weight: w || 'normal' }); await f.load(); document.fonts.add(f); }
}
const STYLES = {};
function renderClip(style, clip, fmt) {
  const c = CLIPS[clip], st = STYLES[style], out = [];
  const cv = document.createElement('canvas'); cv.width = c.W; cv.height = c.H;
  const ctx = cv.getContext('2d');
  for (let k = 0; k < c.n; k++) {
    ctx.setTransform(1, 0, 0, 1, 0, 0); ctx.globalAlpha = 1; ctx.globalCompositeOperation = 'source-over'; ctx.filter = 'none';
    ctx.clearRect(0, 0, c.W, c.H);
    st.frame(ctx, c, clip, stateFor(clip, k, c.n));
    out.push(cv.toDataURL(fmt || 'image/png'));
  }
  return out;
}
