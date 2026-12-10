// CARTOON - thick outlines, flat bright colours, wobbly flame, puffy smoke
'use strict';
STYLES.cartoon = (() => {
  const OL = '#14161f';
  const C = { bg0: '#24406b', bg1: '#0e172a', body: '#4d8ee0', bodyLo: '#3a70bd', hi: '#93c4f7', win: '#1f2536', tube: '#3d475e',
              fin: '#7f8ea8', cap: '#f3c03a', capIn: '#1c2131', blade: '#ff7a2e', plug: '#c6ccd6', mesh: '#9aa3b5', fuel: '#ffd23f',
              line: '#5c6478', pump: '#e84a3c', pumpLo: '#b8352b', pipe: '#7d8597', smoke: '#dde1e8', cold: '#9ad8ff', hot: '#ff7a4d' };
  const ol = (ctx, lw) => { ctx.lineWidth = lw || 2.4; ctx.strokeStyle = OL; ctx.lineJoin = 'round'; ctx.lineCap = 'round'; ctx.stroke(); };
  const fo = (ctx, col, lw) => { ctx.fillStyle = col; ctx.fill(); ol(ctx, lw); };
  function bg(ctx, W, H) {
    const g = ctx.createLinearGradient(0, 0, 0, H); g.addColorStop(0, C.bg0); g.addColorStop(1, C.bg1);
    ctx.fillStyle = g; ctx.fillRect(0, 0, W, H);
    ctx.fillStyle = 'rgba(255,255,255,0.04)';
    for (let y = 6, r = 0; y < H; y += 14, r++) for (let x = (r % 2) * 7 + 4; x < W; x += 14) { ctx.beginPath(); ctx.arc(x, y, 1.5, 0, TAU); ctx.fill(); }
  }
  function arrow(ctx, x, y, len, col) {
    ctx.beginPath(); ctx.moveTo(x, y); ctx.lineTo(x + len, y); ctx.moveTo(x + len - 4, y - 4); ctx.lineTo(x + len, y); ctx.lineTo(x + len - 4, y + 4);
    ctx.lineWidth = 4.6; ctx.strokeStyle = OL; ctx.lineCap = 'round'; ctx.lineJoin = 'round'; ctx.stroke();
    ctx.lineWidth = 2.2; ctx.strokeStyle = col; ctx.stroke();
  }
  function wave(ctx, x, y, len, col, ph) {
    ctx.beginPath();
    for (let i = 0; i <= 10; i++) { const q = i / 10; const px = x + q * len, py = y + Math.sin(TAU * (q * 1.2 + ph)) * 2.2; i ? ctx.lineTo(px, py) : ctx.moveTo(px, py); }
    ctx.lineWidth = 4.4; ctx.strokeStyle = OL; ctx.lineCap = 'round'; ctx.stroke(); ctx.lineWidth = 2.2; ctx.strokeStyle = col; ctx.stroke();
  }
  function drop(ctx, x, y, r, col) {
    ctx.beginPath(); ctx.moveTo(x, y - r * 1.8); ctx.quadraticCurveTo(x + r * 1.2, y - r * 0.2, x, y + r); ctx.quadraticCurveTo(x - r * 1.2, y - r * 0.2, x, y - r * 1.8);
    fo(ctx, col, 1.3);
  }
  function puff(ctx, x, y, r, a) {
    ctx.globalAlpha = a;
    ctx.beginPath(); ctx.arc(x - r * 0.55, y + r * 0.15, r * 0.7, 0, TAU); ctx.arc(x + r * 0.5, y + r * 0.2, r * 0.65, 0, TAU); ctx.arc(x, y - r * 0.3, r * 0.8, 0, TAU);
    ctx.fillStyle = C.smoke; ctx.fill(); ol(ctx, 1.6);
    ctx.beginPath(); ctx.arc(x - r * 0.55, y + r * 0.15, r * 0.7 - 0.8, 0, TAU); ctx.arc(x + r * 0.5, y + r * 0.2, r * 0.65 - 0.8, 0, TAU); ctx.arc(x, y - r * 0.3, r * 0.8 - 0.8, 0, TAU);
    ctx.fillStyle = C.smoke; ctx.fill();
    ctx.globalAlpha = 1;
  }
  function star(ctx, x, y, r0, r1, pts, rot) {
    ctx.beginPath();
    for (let i = 0; i < pts * 2; i++) { const a = rot + i * Math.PI / pts, r = i % 2 ? r0 : r1; ctx.lineTo(x + Math.cos(a) * r, y + Math.sin(a) * r); }
    ctx.closePath();
  }
  function flame(ctx, S) {
    if (S.flame < 0.02) return;
    const [ox, oy] = G.flame0, [L, H] = flameLH(S.flame), t = S.ft;
    const layers = [[1, 1, '#ff5b2e', 2], [0.78, 0.72, '#ff9d23', 0], [0.55, 0.48, '#ffe45a', 0], [0.3, 0.26, '#fff8d8', 0]];
    for (const [lf, hf, col, o] of layers) { flamePath(ctx, ox, oy, L * lf, H * hf, t, lf * 3); ctx.fillStyle = col; ctx.fill(); if (o) ol(ctx, o); }
    for (let i = 0; i < 3; i++) {
      const p = frac(t * 2 + i / 3), r = H * 0.38 * (1 - p);
      if (r < 0.7) continue;
      const x = ox + L * (0.82 + 0.3 * p), y = oy + Math.sin(TAU * (p + i * 0.3)) * H * 0.5;
      ctx.globalAlpha = 1 - p * 0.8; ctx.beginPath(); ctx.ellipse(x, y, r * 1.5, r, 0, 0, TAU); ctx.fillStyle = i % 2 ? '#ff9d23' : '#ff5b2e'; ctx.fill(); ol(ctx, 1.2); ctx.globalAlpha = 1;
    }
  }
  function fan(ctx, S) {
    const [cx, cy, R] = G.cap;
    ctx.beginPath(); ctx.arc(cx, cy, R, 0, TAU); fo(ctx, C.cap, 2.6);
    ctx.beginPath(); ctx.arc(cx, cy, 24, 0, TAU); fo(ctx, C.capIn, 2);
    if (S.fanSp > 0.45) { ctx.beginPath(); ctx.arc(cx, cy, 21, 0, TAU); ctx.fillStyle = rgba('#ff9a50', 0.3 * (S.fanSp - 0.4)); ctx.fill(); }
    for (let b = 0; b < 5; b++) {
      ctx.save(); ctx.translate(cx, cy); ctx.rotate(S.fanA + b * TAU / 5);
      ctx.beginPath(); ctx.moveTo(3, -2.5); ctx.quadraticCurveTo(12, -11, 20.5, -5); ctx.quadraticCurveTo(16, 3, 3, 3); ctx.closePath();
      fo(ctx, C.blade, 1.7); ctx.restore();
    }
    ctx.beginPath(); ctx.arc(cx, cy, 5, 0, TAU); fo(ctx, C.cap, 1.8);
    if (S.fanSp > 0.5) for (let i = 0; i < 3; i++) {
      const a = -TAU * 2 * S.t + i * TAU / 3;
      ctx.beginPath(); ctx.arc(cx, cy, R + 5, a, a + 0.7); ctx.strokeStyle = rgba('#ffffff', 0.7 * (S.fanSp - 0.45)); ctx.lineWidth = 2.2; ctx.lineCap = 'round'; ctx.stroke();
    }
  }
  function scene(ctx, S) {
    // shadow on the floor
    ctx.fillStyle = 'rgba(0,0,0,0.3)'; ctx.beginPath(); ctx.ellipse(134, 104, 104, 5, 0, 0, TAU); ctx.fill();
    // air coming in
    if (S.air > 0.05) for (let i = 0; i < 3; i++) {
      const p = frac(S.ap + i / 3); ctx.globalAlpha = S.air * clamp(1.4 - Math.abs(p - 0.5) * 2.6);
      arrow(ctx, -8 + p * 14, 50 + i * 11, 11, C.cold); ctx.globalAlpha = 1;
    }
    // exhaust pipe + fuel line (behind the body)
    polyPath(ctx, G.exh); ctx.lineWidth = 9; ctx.strokeStyle = OL; ctx.lineCap = 'round'; ctx.lineJoin = 'round'; ctx.stroke();
    ctx.lineWidth = 5.4; ctx.strokeStyle = mixc(C.pipe, '#d0603f', S.heat * 0.6); ctx.stroke();
    polyPath(ctx, G.fuel); ctx.lineWidth = 5.4; ctx.strokeStyle = OL; ctx.stroke(); ctx.lineWidth = 2.6; ctx.strokeStyle = C.line; ctx.stroke();
    // body
    const [bx0, by0, bx1, by1, br] = G.body;
    rr(ctx, bx0, by0, bx1, by1, br); ctx.fillStyle = C.body; ctx.fill();
    ctx.save(); rr(ctx, bx0, by0, bx1, by1, br); ctx.clip(); ctx.fillStyle = C.bodyLo; ctx.fillRect(bx0, 86, bx1 - bx0, 20); ctx.restore();
    rr(ctx, bx0, by0, bx1, by1, br); ol(ctx, 2.6);
    ctx.fillStyle = C.hi; rr(ctx, bx0 + 16, by0 + 4, bx1 - 34, by0 + 7.5, 2); ctx.fill();
    // heat wiggles off the top
    if (S.heat > 0.3) for (let i = 0; i < 3; i++) {
      const x = 122 + i * 30, a = clamp((S.heat - 0.3) * 1.6) * 0.8;
      ctx.beginPath();
      for (let j = 0; j <= 8; j++) { const q = j / 8; const y = 18 - q * 13, xx = x + Math.sin(TAU * (q * 1.4 - S.t * 2) + i) * 2.4; j ? ctx.lineTo(xx, y) : ctx.moveTo(xx, y); }
      ctx.strokeStyle = rgba('#ff8a5c', a); ctx.lineWidth = 2.2; ctx.lineCap = 'round'; ctx.stroke();
    }
    // cut-away window, fins, tube
    const [wx0, wy0, wx1, wy1] = G.win; rr(ctx, wx0, wy0, wx1, wy1, 10); fo(ctx, C.win, 2.2);
    const finC = mixc(C.fin, '#ff8a5c', S.heat * 0.85);
    for (let x = 98; x <= 196; x += 10) { rr(ctx, x, 41, x + 5, 47, 1.5); fo(ctx, finC, 1.3); rr(ctx, x, 75, x + 5, 81, 1.5); fo(ctx, finC, 1.3); }
    const [cx0, cy0, cx1, cy1] = G.ch;
    rr(ctx, cx0, cy0, cx1, cy1, 12); fo(ctx, mixc(C.tube, '#a8433a', S.heat * 0.75), 2);
    ctx.save(); rr(ctx, cx0 + 1, cy0 + 1, cx1 - 1, cy1 - 1, 11); ctx.clip();
    if (S.heat > 0.15) { const g = ctx.createLinearGradient(cx0, 0, cx1, 0); g.addColorStop(0, rgba('#ff6a3d', 0)); g.addColorStop(1, rgba('#ff6a3d', 0.4 * S.heat)); ctx.fillStyle = g; ctx.fillRect(cx0, cy0, cx1 - cx0, cy1 - cy0); }
    flame(ctx, S);
    ctx.restore();
    rr(ctx, cx0, cy0, cx1, cy1, 12); ol(ctx, 2);
    // mesh
    const [mx0, my0, mx1, my1] = G.mesh; rr(ctx, mx0, my0, mx1, my1, 1.5); fo(ctx, C.mesh, 1.3);
    ctx.beginPath(); for (let y = my0 + 3; y < my1; y += 3) { ctx.moveTo(mx0, y); ctx.lineTo(mx1, y); } ctx.strokeStyle = 'rgba(20,22,31,0.6)'; ctx.lineWidth = 0.7; ctx.stroke();
    // glow plug
    ctx.beginPath(); ctx.moveTo(G.plug[0], G.cy); ctx.lineTo(G.plug[1] - 2, G.cy); ctx.lineWidth = 6.4; ctx.strokeStyle = OL; ctx.lineCap = 'round'; ctx.stroke(); ctx.lineWidth = 3.2; ctx.strokeStyle = C.plug; ctx.stroke();
    if (S.glow > 0.02) { const g = ctx.createRadialGradient(99, G.cy, 0, 99, G.cy, 16); g.addColorStop(0, rgba('#ffb040', 0.85 * S.glow)); g.addColorStop(1, rgba('#ff5020', 0)); ctx.fillStyle = g; ctx.beginPath(); ctx.arc(99, G.cy, 16, 0, TAU); ctx.fill(); }
    ctx.beginPath(); ctx.arc(98.5, G.cy, 3.6, 0, TAU); fo(ctx, mixc('#8a8f99', '#ffdd55', S.glow), 1.6);
    // fuel drops
    if (S.drip > 0.02) { ctx.globalAlpha = S.drip; for (let i = 0; i < 3; i++) { const [x, y] = along(G.fuel, frac(S.dp + i / 3)); drop(ctx, x, y, 2.3, C.fuel); } ctx.globalAlpha = 1; }
    // spark
    if (S.spark > 0.02) { star(ctx, 104, G.cy, 4 * S.spark, 13 * S.spark, 7, S.k * 0.4); fo(ctx, '#fff3a0', 1.6); }
    fan(ctx, S);
    // outlet duct + hot air
    const [dx0, dy0, dx1, dy1] = G.duct; rr(ctx, dx0, dy0, dx1, dy1, 6); fo(ctx, C.bodyLo, 2.4);
    rr(ctx, dx1 - 7, dy0 + 4, dx1 - 2, dy1 - 4, 2); fo(ctx, '#151a28', 1.4);
    if (S.air > 0.05) for (let i = 0; i < 3; i++) {
      const p = frac(S.ap + i / 3); ctx.globalAlpha = S.air * clamp(1.3 - p * 1.2);
      wave(ctx, 247 + p * 12, 52 + i * 9, 11, mixc(C.cold, C.hot, S.out), p * 2 + i * 0.3); ctx.globalAlpha = 1;
    }
    // pump: squashes a little each time it sends a drop
    const [px0, py0, px1, py1] = G.pump, pulse = S.drip * Math.pow(1 - frac(S.dp * 3), 5);
    ctx.save(); ctx.translate((px0 + px1) / 2, py1); ctx.scale(1 + 0.06 * pulse, 1 - 0.1 * pulse); ctx.translate(-(px0 + px1) / 2, -py1);
    rr(ctx, px0, py0, px1, py1, 5); ctx.fillStyle = C.pump; ctx.fill();
    ctx.save(); rr(ctx, px0, py0, px1, py1, 5); ctx.clip(); ctx.fillStyle = C.pumpLo; ctx.fillRect(px0, py1 - 6, px1 - px0, 6); ctx.restore();
    rr(ctx, px0, py0, px1, py1, 5); ol(ctx, 2.2);
    ctx.font = '700 8px Fredoka'; ctx.fillStyle = '#fff'; ctx.textAlign = 'center'; ctx.textBaseline = 'middle'; ctx.fillText('FUEL', (px0 + px1) / 2, (py0 + py1) / 2 - 1);
    ctx.restore();
    // smoke
    if (S.smoke > 0.02) for (let i = 0; i < 5; i++) {
      const age = clamp((S.sp - 0.3 - i * 0.08) / 0.42); if (age <= 0 || age >= 1) continue;
      puff(ctx, 226 + age * 26, 122 - age * 30 - i * 1.5, 3.5 + age * 7, S.smoke * (1 - age * 0.85));
    }
    // asleep
    if (S.off) for (let i = 0; i < 3; i++) {
      const p = frac(S.t + i / 3), a = Math.sin(Math.PI * p);
      ctx.save(); ctx.globalAlpha = a; ctx.translate(212 + p * 16 + Math.sin(TAU * p) * 3, 18 - p * 16); ctx.rotate(-0.2);
      ctx.font = `700 ${7 + p * 6}px Fredoka`; ctx.textAlign = 'center'; ctx.textBaseline = 'middle';
      ctx.lineWidth = 3; ctx.strokeStyle = OL; ctx.lineJoin = 'round'; ctx.strokeText('z', 0, 0); ctx.fillStyle = '#ffffff'; ctx.fillText('z', 0, 0); ctx.restore();
    }
  }
  function comic(ctx, text, x, y, size, rot, sc, fill) {
    if (sc <= 0.01) return;
    ctx.save(); ctx.translate(x, y); ctx.rotate(rot); ctx.scale(sc, sc);
    ctx.font = `700 ${size}px Fredoka`; ctx.textAlign = 'center'; ctx.textBaseline = 'middle'; ctx.lineJoin = 'round';
    ctx.lineWidth = size * 0.22; ctx.strokeStyle = OL; ctx.strokeText(text, 0, 0);
    const g = ctx.createLinearGradient(0, -size / 2, 0, size / 2); g.addColorStop(0, fill[0]); g.addColorStop(1, fill[1]);
    ctx.fillStyle = g; ctx.fillText(text, 0, 0); ctx.restore();
  }
  const backOut = x => { const c1 = 1.70158, c3 = c1 + 1; return 1 + c3 * Math.pow(x - 1, 3) + c1 * Math.pow(x - 1, 2); };
  const bounce = x => { const n = 7.5625, d = 2.75; if (x < 1 / d) return n * x * x; if (x < 2 / d) return n * (x -= 1.5 / d) * x + 0.75; if (x < 2.5 / d) return n * (x -= 2.25 / d) * x + 0.9375; return n * (x -= 2.625 / d) * x + 0.984375; };
  return {
    frame(ctx, c, clip, S) {
      bg(ctx, c.W, c.H);
      if (c.view === 'close' || c.view === 'boot') for (let i = 0; i < 26; i++) {      // snow falling outside the shed
        const x = hash(i * 5.3) * c.W + Math.sin(TAU * (S.t + hash(i))) * 6, y = frac(hash(i * 9.1) + S.t * (1 + (i % 2))) * (c.H + 10) - 5, r = 1.2 + hash(i * 2.2) * 1.8;
        ctx.fillStyle = rgba('#ffffff', 0.35 + 0.4 * hash(i * 4.4)); ctx.beginPath(); ctx.arc(x, y, r, 0, TAU); ctx.fill();
      }
      const [s, tx, ty] = viewXf(c.view);
      if (clip === 'w_ignite' && S.spark > 0.02) {              // starburst behind the heater
        ctx.save(); ctx.translate(tx + 150 * s, ty + 61 * s); star(ctx, 0, 0, 55 * S.spark, 120 * S.spark, 12, S.k * 0.05);
        ctx.fillStyle = rgba('#ffd84a', 0.9); ctx.fill(); ctx.lineWidth = 3; ctx.strokeStyle = OL; ctx.stroke(); ctx.restore();
      }
      ctx.save(); ctx.setTransform(s, 0, 0, s, tx, ty);
      if (c.view === 'boot') { ctx.translate(0, -150 * (1 - bounce(S.reveal))); }
      scene(ctx, S);
      ctx.restore();
      if (clip === 'w_ignite') comic(ctx, 'WHOOSH!', 372, 52, 40, -0.12, backOut(clamp((S.u - 0.4) / 0.2)) * (1 - ss(0.85, 1, S.u) * 0.15), ['#fff27a', '#ff9d23']);
      if (clip === 'w_shutdown') comic(ctx, 'pfft...', 392, 200, 28, 0.08, backOut(clamp((S.u - 0.45) / 0.25)), ['#ffffff', '#c3cad6']);
      if (c.view === 'boot' && S.title > 0) {
        comic(ctx, 'ShedlYnk', 240, 266, 40, -0.03, backOut(S.title), ['#fff27a', '#ff8a2a']);
        ctx.globalAlpha = S.title; ctx.font = '600 13px Fredoka'; ctx.textAlign = 'center'; ctx.fillStyle = '#cfe3ff';
        ctx.fillText('TWO HEATERS  ·  ONE SCREEN', 240, 302); ctx.globalAlpha = 1;
      }
    }
  };
})();
