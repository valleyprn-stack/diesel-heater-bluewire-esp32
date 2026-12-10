// THERMAL - the heater through a heat camera: a temperature field run through an "iron" palette, plus a camera HUD
'use strict';
STYLES.thermal = (() => {
  const STOPS = [[0, '#05030f'], [0.12, '#1a0a3d'], [0.28, '#4a0c7a'], [0.42, '#8e1670'], [0.56, '#d4363a'], [0.7, '#f77a12'], [0.83, '#ffc61a'], [0.93, '#fff08a'], [1, '#ffffff']];
  const LUT = [];
  for (let i = 0; i < 256; i++) {
    const v = i / 255; let j = 0; while (j < STOPS.length - 2 && v > STOPS[j + 1][0]) j++;
    const [a, ca] = STOPS[j], [b, cb] = STOPS[j + 1], t = clamp((v - a) / (b - a)), A = hex(ca), B = hex(cb);
    LUT.push(A.map((x, k) => Math.round(lerp(x, B[k], t))));
  }
  const cvs = {};
  const getCv = (n, W, H) => { let c = cvs[n]; if (!c) c = cvs[n] = document.createElement('canvas'); if (c.width !== W || c.height !== H) { c.width = W; c.height = H; } return c; };
  const gy = v => { const x = Math.round(clamp(v) * 255); return `rgb(${x},${x},${x})`; };
  function blob(f, x, y, r, v) {
    const g = f.createRadialGradient(x, y, 0, x, y, r); g.addColorStop(0, gy(v)); g.addColorStop(1, 'rgb(0,0,0)');
    f.fillStyle = g; f.beginPath(); f.arc(x, y, r, 0, TAU); f.fill();
  }
  function heatScene(f, S, saver) {
    const H = S.heat, lit = S.reveal;
    // cold air pulled in on the left
    if (S.air > 0.05) { f.globalCompositeOperation = 'multiply'; for (let i = 0; i < 4; i++) { const p = frac(S.ap + i / 4); f.fillStyle = gy(1 - 0.35 * S.air * Math.sin(Math.PI * p)); f.beginPath(); f.ellipse(-6 + p * 20, 52 + (i % 3) * 9, 9, 5, 0, 0, TAU); f.fill(); } f.globalCompositeOperation = 'source-over'; }
    // structure (source-over: each part's own temperature)
    const part = (v, path) => { f.fillStyle = gy(v * lit + 0.1 * (1 - lit)); path(); f.fill(); };
    part(0.2 + 0.55 * H, () => { polyPath(f, G.exh); f.lineWidth = 6; f.strokeStyle = gy((0.2 + 0.55 * H) * lit + 0.1 * (1 - lit)); f.lineCap = 'round'; f.lineJoin = 'round'; f.stroke(); f.beginPath(); });
    f.lineWidth = 2.4; polyPath(f, G.fuel); f.strokeStyle = gy(0.13); f.stroke();
    part(0.15 + 0.3 * H, () => rr(f, ...G.body));
    part(0.13 + 0.2 * H, () => { f.beginPath(); f.rect(G.body[0], 86, G.body[2] - G.body[0], 14); });
    part(0.17 + 0.42 * H, () => rr(f, ...G.win, 10));
    for (let x = 98; x <= 196; x += 10) { part(0.2 + 0.5 * H, () => { f.beginPath(); f.rect(x, 41, 5, 6); f.rect(x, 75, 5, 6); }); }
    part(0.22 + 0.62 * H, () => rr(f, ...G.ch, 12));
    part(0.15 + 0.55 * S.out, () => rr(f, ...G.duct, 6));
    part(0.14 + 0.06 * S.drip, () => rr(f, ...G.pump, 5));
    part(0.11 + 0.06 * H, () => { f.beginPath(); f.arc(G.cap[0], G.cap[1], G.cap[2], 0, TAU); });
    part(0.08, () => { f.beginPath(); f.arc(G.cap[0], G.cap[1], 23, 0, TAU); });
    for (let b = 0; b < 5; b++) {
      f.save(); f.translate(G.fan[0], G.fan[1]); f.rotate(S.fanA + b * TAU / 5);
      part(0.17 + 0.05 * H, () => { f.beginPath(); f.moveTo(3, -2.5); f.quadraticCurveTo(12, -11, 20.5, -5); f.quadraticCurveTo(16, 3, 3, 3); f.closePath(); });
      f.restore();
    }
    part(0.24, () => { f.beginPath(); f.arc(G.fan[0], G.fan[1], 4.5, 0, TAU); });          // fan motor runs warm
    // edges read a little warmer so the shape stays readable
    f.globalCompositeOperation = 'lighter'; f.lineWidth = 1.1; f.strokeStyle = gy(0.06 * lit);
    rr(f, ...G.body); f.stroke(); rr(f, ...G.ch, 12); f.stroke(); f.beginPath(); f.arc(G.cap[0], G.cap[1], G.cap[2], 0, TAU); f.stroke(); rr(f, ...G.duct, 6); f.stroke(); rr(f, ...G.pump, 5); f.stroke();
    // glow plug
    f.lineWidth = 3; f.strokeStyle = gy(0.08 + 0.25 * S.glow); f.beginPath(); f.moveTo(G.plug[0], G.cy); f.lineTo(G.plug[1], G.cy); f.stroke();
    if (S.glow > 0.02) { blob(f, 99, G.cy, 16, 0.35 * S.glow); blob(f, 99, G.cy, 6, 0.75 * S.glow); }
    // flame: a string of hot blobs along the flame
    if (S.flame > 0.02) {
      const [ox, oy] = G.flame0, [L, Hh] = flameLH(S.flame), t = S.ft;
      flamePath(f, ox, oy, L, Hh, t, 1); f.fillStyle = gy(0.3 * S.flame + 0.12); f.fill();
      for (let j = 0; j <= 9; j++) {
        const q = j / 9, x = ox + L * q, y = oy + Hh * 0.35 * Math.sin(TAU * (t + q * 0.8)) * q;
        blob(f, x, y, Hh * (1.5 - 0.9 * q), (0.52 + 0.1 * Math.sin(TAU * (2 * t + q * 2))) * Math.min(1, 0.4 + S.flame) * (1 - 0.35 * q));
      }
    }
    if (S.spark > 0.02) blob(f, 104, G.cy, 34 * S.spark, 0.9 * S.spark);
    // drops of fuel are cooler than the metal
    if (S.drip > 0.02) { f.globalCompositeOperation = 'source-over'; for (let i = 0; i < 3; i++) { const [x, y] = along(G.fuel, frac(S.dp + i / 3)); f.fillStyle = gy(0.05); f.beginPath(); f.arc(x, y, 1.6, 0, TAU); f.fill(); } f.globalCompositeOperation = 'lighter'; }
    // hot air plume out the right, exhaust plume, smoke
    for (let i = 0; i < 6; i++) {
      const p = frac(S.ap + i / 6);
      blob(f, 246 + p * 44, G.cy + Math.sin(TAU * (p + i * 0.17)) * 7, 8 + p * 14, S.out * S.air * 0.5 * (1 - p * 0.8));
      if (H > 0.15) blob(f, 224 + p * 18, 124 - p * 28, 5 + p * 9, H * 0.22 * (1 - p));
    }
    if (S.smoke > 0.02) for (let i = 0; i < 5; i++) { const a = clamp((S.sp - 0.3 - i * 0.08) / 0.45); if (a > 0 && a < 1) blob(f, 226 + a * 30, 122 - a * 34, 6 + a * 14, 0.3 * S.smoke * (1 - a)); }
    f.globalCompositeOperation = 'source-over';
  }
  function hud(ctx, c, S, mx, my, maxV) {
    const W = c.W, H = c.view === 'panel' ? 136 : c.H, s = c.W / 264;
    const k = Math.max(1, Math.min(1.8, s));
    ctx.save(); ctx.strokeStyle = 'rgba(255,255,255,0.85)'; ctx.lineWidth = 1.4 * k; ctx.lineCap = 'square';
    const m = 6 * k, l = 12 * k;
    for (const [x, y, dx, dy] of [[m, m, 1, 1], [W - m, m, -1, 1], [m, H - m, 1, -1], [W - m, H - m, -1, -1]]) { ctx.beginPath(); ctx.moveTo(x, y + dy * l); ctx.lineTo(x, y); ctx.lineTo(x + dx * l, y); ctx.stroke(); }
    // hottest spot marker
    if (maxV > 0.45 && S.reveal > 0.5) {
      ctx.lineWidth = 1.2 * k; ctx.strokeStyle = 'rgba(255,255,255,0.95)';
      ctx.beginPath(); ctx.arc(mx, my, 6 * k, 0, TAU); ctx.stroke();
      ctx.beginPath(); for (const [dx, dy] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) { ctx.moveTo(mx + dx * 8 * k, my + dy * 8 * k); ctx.lineTo(mx + dx * 12 * k, my + dy * 12 * k); } ctx.stroke();
      ctx.font = `700 ${8 * k}px Chakra`; ctx.textBaseline = 'middle'; ctx.lineWidth = 2.5 * k; ctx.strokeStyle = 'rgba(0,0,0,0.85)'; ctx.strokeText('MAX', mx + 10 * k, my - 13 * k); ctx.fillStyle = '#ffffff'; ctx.fillText('MAX', mx + 10 * k, my - 13 * k);
    }
    // palette strip
    const bx = W - m - 5 * k, by0 = m + l + 6 * k, by1 = H - m - l - 6 * k;
    const g = ctx.createLinearGradient(0, by1, 0, by0); for (const [p, col] of STOPS) g.addColorStop(p, col);
    ctx.fillStyle = g; ctx.fillRect(bx, by0, 4 * k, by1 - by0); ctx.strokeStyle = 'rgba(255,255,255,0.5)'; ctx.lineWidth = 0.8; ctx.strokeRect(bx, by0, 4 * k, by1 - by0);
    ctx.font = `600 ${7 * k}px Chakra`; ctx.fillStyle = 'rgba(255,255,255,0.75)'; ctx.textAlign = 'right'; ctx.textBaseline = 'middle';
    ctx.fillText('HOT', bx - 3 * k, by0 + 3 * k); ctx.fillText('COLD', bx - 3 * k, by1 - 3 * k);
    // REC dot + label
    ctx.textAlign = 'left'; ctx.fillStyle = 'rgba(255,255,255,0.85)'; ctx.font = `700 ${8 * k}px Chakra`; ctx.fillText('IR', m + 4 * k, m + 8 * k);
    if (frac(S.t * 2) < 0.5 || !c.loop) { ctx.fillStyle = '#ff3b3b'; ctx.beginPath(); ctx.arc(m + 22 * k, m + 8 * k, 2.6 * k, 0, TAU); ctx.fill(); }
    ctx.restore();
  }
  return {
    frame(ctx, c, clip, S) {
      const W = c.W, H = c.H, F = getCv('F', W, H), f = F.getContext('2d');
      f.setTransform(1, 0, 0, 1, 0, 0); f.globalCompositeOperation = 'source-over'; f.filter = 'none';
      f.fillStyle = gy(0.1); f.fillRect(0, 0, W, H);
      const [s, tx, ty] = viewXf(c.view); f.setTransform(s, 0, 0, s, tx, ty);
      heatScene(f, S);
      const B = getCv('B', W, H), b = B.getContext('2d');
      b.setTransform(1, 0, 0, 1, 0, 0); b.filter = `blur(${(1.1 * s).toFixed(2)}px)`; b.fillStyle = '#000'; b.fillRect(0, 0, W, H); b.drawImage(F, 0, 0); b.filter = 'none';
      const id = b.getImageData(0, 0, W, H), d = id.data; let max = -1, mi = 0;
      const hudH = c.view === 'panel' ? 136 : H;
      for (let i = 0, n = W * H; i < n; i++) {
        let v = d[i * 4] / 255;
        v = v * (0.15 + 0.85 * S.reveal) + (hash(i * 0.37 + S.k * 17.3) - 0.5) * 0.03;
        const vi = Math.round(clamp(v) * 255);
        if (vi > max && ((i / W) | 0) < hudH - 14) { max = vi; mi = i; }
        const L = LUT[vi]; d[i * 4] = L[0]; d[i * 4 + 1] = L[1]; d[i * 4 + 2] = L[2]; d[i * 4 + 3] = 255;
      }
      ctx.putImageData(id, 0, 0);
      // power-on sweep for the boot clip
      if (c.view === 'boot' && S.reveal < 1) { const y = H * S.reveal; ctx.fillStyle = 'rgba(255,255,255,0.18)'; ctx.fillRect(0, y - 2, W, 3); }
      let fx = -1, fy = -1;
      if (S.flame > 0.1) { const [L] = flameLH(S.flame); fx = G.flame0[0] + L * 0.3; fy = G.cy; }
      else if (S.glow > 0.25 || S.spark > 0.2) { fx = 99; fy = G.cy; }
      hud(ctx, c, S, fx * s + tx, fy * s + ty, fx >= 0 ? 1 : 0);
      if (c.view === 'boot' && S.title > 0) {
        ctx.save(); ctx.globalAlpha = S.title; ctx.textAlign = 'center'; ctx.fillStyle = '#ffffff'; ctx.font = '700 34px Chakra';
        ctx.letterSpacing = '6px'; ctx.shadowColor = 'rgba(0,0,0,0.8)'; ctx.shadowBlur = 8; ctx.fillText('ShedlYnk', 243, 272);
        ctx.font = '600 12px Chakra'; ctx.letterSpacing = '4px'; ctx.fillStyle = 'rgba(255,230,200,0.9)'; ctx.fillText('TWO HEATERS  ·  ONE SCREEN', 242, 298); ctx.restore();
      }
    }
  };
})();
