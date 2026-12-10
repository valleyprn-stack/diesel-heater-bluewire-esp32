// NEON BLUEPRINT - glowing cyan line drawing on a grid, flame as flowing amber light strands, dashed airflow
'use strict';
STYLES.neon = (() => {
  const CY = '#3fd0e0', CYD = '#1d6c78', AM = '#f2a93b', OR = '#ff6a2a', YE = '#ffe07a', FU = '#e8c547', CO = '#6cc4ff', HOT = '#ff8a4a', SM = '#8d9aa7';
  let SC = 1, DASH = null;
  function glow(ctx, col, w, blur, a = 1) {
    ctx.save(); ctx.globalAlpha *= a; ctx.lineCap = 'round'; ctx.lineJoin = 'round';
    if (DASH) ctx.setLineDash(DASH);
    ctx.shadowColor = col; ctx.shadowBlur = blur * SC; ctx.strokeStyle = col; ctx.lineWidth = w; ctx.stroke();
    ctx.shadowBlur = 0; ctx.strokeStyle = mixc(col.startsWith('#') ? col : '#ffffff', '#ffffff', 0.45); ctx.lineWidth = w * 0.45; ctx.stroke();
    ctx.restore();
  }
  function bg(ctx, W, H) {
    ctx.fillStyle = '#04070c'; ctx.fillRect(0, 0, W, H);
    ctx.lineWidth = 1;
    for (let x = 0.5; x < W; x += 20) { ctx.strokeStyle = (Math.round(x - 0.5) % 40) ? 'rgba(63,208,224,0.04)' : 'rgba(63,208,224,0.09)'; ctx.beginPath(); ctx.moveTo(x, 0); ctx.lineTo(x, H); ctx.stroke(); }
    for (let y = 0.5; y < H; y += 20) { ctx.strokeStyle = (Math.round(y - 0.5) % 40) ? 'rgba(63,208,224,0.04)' : 'rgba(63,208,224,0.09)'; ctx.beginPath(); ctx.moveTo(0, y); ctx.lineTo(W, y); ctx.stroke(); }
    const g = ctx.createRadialGradient(W / 2, H / 2, Math.min(W, H) * 0.3, W / 2, H / 2, Math.max(W, H) * 0.75);
    g.addColorStop(0, 'rgba(0,0,0,0)'); g.addColorStop(1, 'rgba(0,0,0,0.55)'); ctx.fillStyle = g; ctx.fillRect(0, 0, W, H);
  }
  function label(ctx, txt, x, y, align, col = CYD, size = 7.5) {
    ctx.save(); ctx.font = `600 ${size}px Chakra`; ctx.textAlign = align || 'left'; ctx.textBaseline = 'middle'; ctx.letterSpacing = '1px';
    ctx.fillStyle = col; ctx.shadowColor = col; ctx.shadowBlur = 4 * SC; ctx.fillText(txt, x, y); ctx.restore();
  }
  function flame(ctx, S) {
    if (S.flame < 0.02) return;
    const [ox, oy] = G.flame0, [L, H] = flameLH(S.flame), t = S.ft;
    const strands = [[1, 1, OR, 1.5], [-1, 1, OR, 1.5], [1, 0.58, AM, 1.3], [-1, 0.58, AM, 1.3], [0, 0, YE, 1.2]];
    for (const [sg, amp, col, w] of strands) {
      const Lj = L * (amp ? 0.8 + 0.2 * amp : 1.02);
      ctx.beginPath();
      for (let i = 0; i <= 28; i++) {
        const q = i / 28, env = Math.pow(Math.sin(Math.PI * Math.min(1, q * 1.08)), 0.7) * (1 - 0.3 * q);
        const x = ox + Lj * q, y = oy + sg * H * amp * env + H * 0.28 * Math.sin(TAU * (2 * t + q * 1.6 + amp)) * q;
        i ? ctx.lineTo(x, y) : ctx.moveTo(x, y);
      }
      glow(ctx, col, w, 9);
    }
  }
  function blade(ctx, a, r0, r1) {
    ctx.beginPath(); const steps = 8;
    for (let i = 0; i <= steps; i++) { const q = i / steps, r = lerp(r0, r1, q), aa = a + 0.55 * q * q; const x = G.fan[0] + Math.cos(aa) * r, y = G.fan[1] + Math.sin(aa) * r; i ? ctx.lineTo(x, y) : ctx.moveTo(x, y); }
  }
  function scene(ctx, S, view) {
    const lit = S.reveal;
    DASH = lit < 1 ? [lit * 620, 2000] : null;
    // ground line + dimension line
    ctx.beginPath(); ctx.moveTo(4, 105); ctx.lineTo(260, 105); ctx.setLineDash([2, 3]); ctx.strokeStyle = rgba(CYD, 0.8); ctx.lineWidth = 0.8; ctx.stroke(); ctx.setLineDash([]);
    ctx.beginPath(); ctx.moveTo(34, 13); ctx.lineTo(92, 13); ctx.moveTo(168, 13); ctx.lineTo(226, 13); ctx.moveTo(34, 9); ctx.lineTo(34, 17); ctx.moveTo(226, 9); ctx.lineTo(226, 17);
    glow(ctx, CYD, 0.8, 3);
    if (lit > 0.6) label(ctx, 'DIESEL AIR HEATER', 130, 13.5, 'center', CY, 7);
    // air in
    if (S.air > 0.05) for (let i = 0; i < 3; i++) {
      const y = 50 + i * 11; ctx.beginPath(); ctx.moveTo(0, y); ctx.lineTo(14, y); ctx.moveTo(11, y - 3); ctx.lineTo(14, y); ctx.lineTo(11, y + 3);
      ctx.save(); ctx.setLineDash([3, 3]); ctx.lineDashOffset = -S.ap * 6; ctx.shadowColor = CO; ctx.shadowBlur = 5 * SC; ctx.strokeStyle = rgba(CO, S.air); ctx.lineWidth = 1.2; ctx.stroke(); ctx.restore();
    }
    // pipes
    polyPath(ctx, G.exh); glow(ctx, mixc(CYD, OR, S.heat * 0.8), 1.6, 4);
    polyPath(ctx, G.fuel); glow(ctx, mixc(CYD, FU, 0.4), 1, 3);
    // body
    rr(ctx, ...G.body); glow(ctx, CY, 1.4, 8);
    rr(ctx, G.body[0] + 3.5, G.body[1] + 3.5, G.body[2] - 3.5, G.body[3] - 3.5, 11); glow(ctx, CYD, 0.6, 2);
    ctx.beginPath(); ctx.moveTo(G.body[0] + 6, 86); ctx.lineTo(G.body[2] - 6, 86); glow(ctx, CYD, 0.6, 2);
    // cut-away window (dashed), fins, tube
    ctx.save(); ctx.setLineDash([2.5, 2]); rr(ctx, ...G.win, 10); ctx.strokeStyle = CYD; ctx.lineWidth = 0.8; ctx.stroke(); ctx.restore();
    const fc = mixc(CYD, OR, S.heat * 0.85);
    ctx.beginPath(); for (let x = 100; x <= 198; x += 10) { ctx.moveTo(x, 41); ctx.lineTo(x, 47); ctx.moveTo(x, 75); ctx.lineTo(x, 81); } glow(ctx, fc, 1.1, 4);
    rr(ctx, ...G.ch, 12); glow(ctx, mixc(CY, AM, S.heat), 1.4, 6 + 6 * S.heat);
    if (S.heat > 0.2) { ctx.save(); rr(ctx, ...G.ch, 12); ctx.clip(); const g = ctx.createLinearGradient(G.ch[0], 0, G.ch[2], 0); g.addColorStop(0, rgba(OR, 0)); g.addColorStop(1, rgba(OR, 0.18 * S.heat)); ctx.fillStyle = g; ctx.fillRect(G.ch[0], G.ch[1], G.ch[2] - G.ch[0], G.ch[3] - G.ch[1]); ctx.restore(); }
    // mesh, glow plug
    ctx.beginPath(); for (let x = 100.5; x <= 104.5; x += 2) { ctx.moveTo(x, 50); ctx.lineTo(x, 72); } glow(ctx, CY, 0.7, 3);
    ctx.beginPath(); ctx.moveTo(G.plug[0], G.cy); ctx.lineTo(G.plug[1] - 3, G.cy); glow(ctx, CY, 1.6, 4);
    ctx.save(); ctx.beginPath(); ctx.arc(98.5, G.cy, 2.6, 0, TAU); ctx.fillStyle = mixc('#1c3a44', AM, S.glow); ctx.shadowColor = AM; ctx.shadowBlur = (2 + 16 * S.glow) * SC; ctx.fill(); ctx.restore();
    if (S.glow > 0.05) { ctx.beginPath(); ctx.arc(98.5, G.cy, 5 + 3 * S.glow, 0, TAU); glow(ctx, AM, 0.7, 8, S.glow * 0.8); }
    flame(ctx, S);
    if (S.spark > 0.02) { ctx.beginPath(); for (let i = 0; i < 10; i++) { const a = i * TAU / 10 + S.k * 0.2; ctx.moveTo(104 + Math.cos(a) * 5, G.cy + Math.sin(a) * 5); ctx.lineTo(104 + Math.cos(a) * (6 + 18 * S.spark), G.cy + Math.sin(a) * (6 + 18 * S.spark)); } glow(ctx, YE, 1, 8, S.spark); }
    // fuel drops
    if (S.drip > 0.02) for (let i = 0; i < 3; i++) { const [x, y] = along(G.fuel, frac(S.dp + i / 3)); ctx.save(); ctx.globalAlpha = S.drip; ctx.fillStyle = FU; ctx.shadowColor = FU; ctx.shadowBlur = 6 * SC; ctx.beginPath(); ctx.arc(x, y, 1.5, 0, TAU); ctx.fill(); ctx.restore(); }
    // fan
    ctx.beginPath(); ctx.arc(G.cap[0], G.cap[1], G.cap[2], 0, TAU); glow(ctx, CY, 1.4, 8);
    ctx.beginPath(); ctx.arc(G.cap[0], G.cap[1], 24, 0, TAU); glow(ctx, CYD, 0.7, 2);
    for (let b = 0; b < 5; b++) {
      const a = S.fanA + b * TAU / 5;
      if (S.fanSp > 0.35) for (const [d, al] of [[-0.18, 0.35], [-0.36, 0.15]]) { blade(ctx, a + d, 4, 20); glow(ctx, CY, 1, 4, al * (S.fanSp - 0.2)); }
      blade(ctx, a, 4, 20); glow(ctx, CY, 1.2, 5);
    }
    ctx.beginPath(); ctx.arc(G.fan[0], G.fan[1], 3.5, 0, TAU); glow(ctx, CY, 1, 4);
    // duct + hot air
    rr(ctx, ...G.duct, 6); glow(ctx, CY, 1.3, 6);
    ctx.beginPath(); for (let y = 51; y <= 71; y += 5) { ctx.moveTo(G.duct[2] - 6, y); ctx.lineTo(G.duct[2] - 2, y); } glow(ctx, CYD, 0.7, 2);
    if (S.air > 0.05) for (let i = 0; i < 3; i++) {
      const y = 52 + i * 9; ctx.beginPath();
      for (let j = 0; j <= 10; j++) { const q = j / 10; const x = 251 + q * 15, yy = y + Math.sin(TAU * (q * 1.2 - S.ap)) * 2; j ? ctx.lineTo(x, yy) : ctx.moveTo(x, yy); }
      ctx.save(); ctx.setLineDash([3, 2.5]); ctx.lineDashOffset = -S.ap * 5.5; ctx.shadowColor = HOT; ctx.shadowBlur = 5 * SC; ctx.strokeStyle = rgba(mixc(CO, HOT, S.out).replace(/rgb\((\d+),(\d+),(\d+)\)/, (m, r, g, b) => '#' + [r, g, b].map(v => (+v).toString(16).padStart(2, '0')).join('')), S.air); ctx.lineWidth = 1.2; ctx.stroke(); ctx.restore();
    }
    // pump
    rr(ctx, ...G.pump, 4); glow(ctx, mixc(CY, FU, 0.5 * S.drip), 1.2, 5);
    if (lit > 0.6) label(ctx, 'FUEL', (G.pump[0] + G.pump[2]) / 2, (G.pump[1] + G.pump[3]) / 2, 'center', S.drip > 0.1 ? FU : CYD, 7.5);
    // exhaust: warm wisps while burning, rings of smoke when stopping
    if (S.heat > 0.3 && S.smoke < 0.05) { ctx.beginPath(); for (let j = 0; j <= 10; j++) { const q = j / 10; const x = 224 + q * 14 + Math.sin(TAU * (q - S.t * 2)) * 2, y = 124 - q * 18; j ? ctx.lineTo(x, y) : ctx.moveTo(x, y); } ctx.save(); ctx.setLineDash([2, 3]); ctx.strokeStyle = rgba(SM, 0.5 * S.heat); ctx.lineWidth = 0.8; ctx.stroke(); ctx.restore(); }
    if (S.smoke > 0.02) for (let i = 0; i < 5; i++) { const a = clamp((S.sp - 0.3 - i * 0.08) / 0.42); if (a <= 0 || a >= 1) continue; ctx.beginPath(); ctx.arc(226 + a * 26, 122 - a * 30, 3 + a * 8, 0, TAU); ctx.save(); ctx.setLineDash([1.5, 2]); ctx.strokeStyle = rgba(SM, S.smoke * (1 - a)); ctx.lineWidth = 1; ctx.stroke(); ctx.restore(); }
    // part labels
    if (lit > 0.6) {
      label(ctx, 'AIR IN', 2, 25, 'left'); label(ctx, 'HOT AIR', 262, 36, 'right'); label(ctx, 'EXHAUST', 226, 132, 'left');
    }
    DASH = null;
  }
  function titleBlock(ctx, x, y, w, h) {
    ctx.save(); ctx.strokeStyle = rgba(CY, 0.6); ctx.lineWidth = 1; ctx.strokeRect(x + 0.5, y + 0.5, w, h);
    ctx.beginPath(); ctx.moveTo(x, y + h * 0.55); ctx.lineTo(x + w, y + h * 0.55); ctx.moveTo(x + w * 0.5, y + h * 0.55); ctx.lineTo(x + w * 0.5, y + h); ctx.stroke();
    ctx.restore();
    label(ctx, 'ShedlYnk', x + w / 2, y + h * 0.28, 'center', CY, 10);
    label(ctx, 'DWG 01', x + w * 0.25, y + h * 0.78, 'center', CYD, 8); label(ctx, 'REV 1.2', x + w * 0.75, y + h * 0.78, 'center', CYD, 8);
  }
  return {
    frame(ctx, c, clip, S) {
      bg(ctx, c.W, c.H);
      if (S.off) { const x = frac(S.t) * (c.W + 60) - 30; const g = ctx.createLinearGradient(x - 30, 0, x + 30, 0); g.addColorStop(0, 'rgba(63,208,224,0)'); g.addColorStop(0.5, 'rgba(63,208,224,0.07)'); g.addColorStop(1, 'rgba(63,208,224,0)'); ctx.fillStyle = g; ctx.fillRect(x - 30, 0, 60, c.H); }
      const [s, tx, ty] = viewXf(c.view); SC = s;
      if (clip === 'w_ignite' && S.spark > 0.02) {
        const cx = tx + 104 * s, cy = ty + 61 * s;
        ctx.save(); ctx.beginPath(); ctx.arc(cx, cy, 30 + 160 * (1 - S.spark), 0, TAU); ctx.strokeStyle = rgba(YE, S.spark * 0.8); ctx.lineWidth = 2; ctx.shadowColor = AM; ctx.shadowBlur = 14; ctx.stroke(); ctx.restore();
      }
      ctx.save(); ctx.setTransform(s, 0, 0, s, tx, ty); scene(ctx, S, c.view); ctx.restore();
      if (c.view === 'close') { SC = 1; titleBlock(ctx, 196, 6, 98, 36); }
      if (c.view === 'boot' && S.title > 0) {
        const on = S.title > 0.95 || [1, 0, 1, 1, 0, 0, 1, 1, 1, 0][S.k % 10];
        SC = 1; ctx.save(); ctx.globalAlpha = on ? S.title : S.title * 0.25;
        ctx.font = '700 32px Chakra'; ctx.letterSpacing = '7px'; ctx.textAlign = 'center'; ctx.textBaseline = 'middle';
        ctx.shadowColor = CY; ctx.shadowBlur = 18; ctx.fillStyle = '#bff6ff'; ctx.fillText('ShedlYnk', 244, 268); ctx.shadowBlur = 6; ctx.fillText('ShedlYnk', 244, 268);
        ctx.font = '600 12px Chakra'; ctx.letterSpacing = '4px'; ctx.shadowColor = AM; ctx.shadowBlur = 8; ctx.fillStyle = AM; ctx.fillText('TWO HEATERS  ·  ONE SCREEN', 242, 298);
        ctx.restore();
      }
    }
  };
})();
