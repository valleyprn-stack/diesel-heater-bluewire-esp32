// PIXEL ART - drawn at 1/3 size in a 16-colour retro palette, dithered pixel flame, blown up 3x with hard pixels
'use strict';
STYLES.pixel = (() => {
  const P = ['#000000', '#1D2B53', '#7E2553', '#008751', '#AB5236', '#5F574F', '#C2C3C7', '#FFF1E8',
             '#FF004D', '#FFA300', '#FFEC27', '#00E436', '#29ADFF', '#83769C', '#FF77A8', '#FFCCAA'];
  const PR = P.map(hex), SCL = 3;
  const BAYER = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]].map(r => r.map(v => (v + 0.5) / 16));
  const cvs = {};
  const getCv = (n, W, H) => { let c = cvs[n]; if (!c) c = cvs[n] = document.createElement('canvas'); if (c.width !== W || c.height !== H) { c.width = W; c.height = H; } return c; };
  const step = (v, cols) => cols[Math.min(cols.length - 1, Math.floor(clamp(v) * cols.length))];
  return {
    frame(ctx, c, clip, S) {
      const w = Math.ceil(c.W / SCL), h = Math.ceil(c.H / SCL), buf = new Uint8Array(w * h);
      const [s0, tx0, ty0] = viewXf(c.view), s = s0 / SCL, tx = tx0 / SCL, ty = ty0 / SCL;
      const T = getCv('t', w, h), tc = T.getContext('2d', { willReadFrequently: true });
      const layer = (ci, draw, raw) => {
        tc.setTransform(1, 0, 0, 1, 0, 0); tc.globalCompositeOperation = 'source-over'; tc.globalAlpha = 1; tc.clearRect(0, 0, w, h);
        if (!raw) tc.setTransform(s, 0, 0, s, tx, ty);
        tc.fillStyle = '#fff'; tc.strokeStyle = '#fff'; tc.lineCap = 'round'; tc.lineJoin = 'round';
        draw(tc);
        const d = tc.getImageData(0, 0, w, h).data;
        for (let i = 0; i < w * h; i++) if (d[i * 4 + 3] >= 120) buf[i] = ci;
      };
      const px = (x, y, ci) => { x = Math.round(x); y = Math.round(y); if (x >= 0 && y >= 0 && x < w && y < h) buf[y * w + x] = ci; };
      const D = (x, y) => [(x - tx) / s, (y - ty) / s];          // low-res pixel -> design units
      const L2 = (x, y) => [x * s + tx, y * s + ty];             // design units -> low-res pixel
      // night sky with twinkling stars, a strip of floor
      for (let i = 0; i < 40; i++) {
        const x = Math.floor(hash(i * 3.1) * w), y = Math.floor(hash(i * 7.7) * h * 0.9), tw = frac(hash(i * 1.3) + S.t * (1 + (i % 3)));
        px(x, y, tw < 0.15 ? 7 : tw < 0.6 ? 5 : 1);
      }
      layer(1, x => { x.fillRect(-40, 103, 400, 300); });
      layer(5, x => { x.fillRect(-40, 103, 400, 1.2 / s); });
      const lit = S.reveal;
      // air in (pixel arrows)
      if (S.air > 0.2) for (let i = 0; i < 3; i++) { const p = frac(S.ap + i / 3); const [ax, ay] = L2(-6 + p * 16, 50 + i * 11); for (let k = 0; k < 3; k++) px(ax + k, ay, 12); px(ax + 2, ay - 1, 12); px(ax + 2, ay + 1, 12); }
      // pipes
      if (lit > 0.98) {
        layer(S.heat > 0.6 ? 4 : 5, x => { polyPath(x, G.exh); x.lineWidth = 5.5; x.stroke(); });
        layer(5, x => { polyPath(x, G.fuel); x.lineWidth = 3; x.stroke(); });
      }
      // body: lavender with a light top edge and dark lower band
      if (lit > 0.01) {
        const by = G.body[1] + (1 - lit) * -140;
        const bodyAt = x => rr(x, G.body[0], by, G.body[2], by + 78, G.body[4]);
        layer(13, x => { bodyAt(x); x.fill(); });
        layer(5, x => { x.save(); bodyAt(x); x.clip(); x.fillRect(G.body[0], by + 64, 200, 20); x.restore(); });
        layer(6, x => { x.fillRect(G.body[0] + 14, by + 3, G.body[2] - G.body[0] - 40, 3.2); });
      }
      if (lit > 0.98) {
        layer(0, x => { rr(x, ...G.win, 10); x.fill(); });
        const finC = S.heat < 0.3 ? 5 : S.heat < 0.6 ? 4 : S.heat < 0.85 ? 8 : 9;
        layer(finC, x => { for (let xx = 98; xx <= 196; xx += 10) { x.fillRect(xx, 41, 5, 6); x.fillRect(xx, 75, 5, 6); } });
        const tubeC = S.heat < 0.2 ? 1 : S.heat < 0.45 ? 2 : S.heat < 0.75 ? 4 : 8;
        layer(tubeC, x => { rr(x, ...G.ch, 12); x.fill(); });
        layer(0, x => { rr(x, G.ch[0] + 4, G.ch[1] + 4, G.ch[2] - 4, G.ch[3] - 4, 9); x.fill(); });
        // pixel flame: intensity field, ordered dither into 5 fire colours
        if (S.flame > 0.02) {
          const [ox, oy] = G.flame0, [FL, FH] = flameLH(S.flame), t = S.ft;
          const [x0, y0] = L2(ox, oy - FH * 1.4), [x1, y1] = L2(ox + FL * 1.15, oy + FH * 1.4);
          const fire = [2, 8, 9, 10, 7];
          for (let yy = Math.floor(y0); yy <= Math.ceil(y1); yy++) for (let xx = Math.floor(x0); xx <= Math.ceil(x1); xx++) {
            const [dx, dy] = D(xx + 0.5, yy + 0.5), q = (dx - ox) / FL;
            if (q < 0 || q > 1.1) continue;
            const hq = FH * Math.pow(Math.sin(Math.PI * Math.min(1, q * 0.95 + 0.05)), 0.6) * (1 - 0.3 * q) + 0.01;
            const yc = oy + FH * 0.3 * Math.sin(TAU * (t + q * 1.3)) * q;
            const r = Math.abs(dy - yc) / hq;
            let v = (1 - r) * (1.05 - 0.55 * q) + 0.18 * Math.sin(TAU * (2 * t + q * 3) + dy * 0.6) * (0.3 + q);
            v += BAYER[yy & 3][xx & 3] * 0.22 - 0.11;
            if (v > 0.06) { const ci = fire[Math.min(4, Math.floor(v * 5))]; if (xx >= 0 && yy >= 0 && xx < w && yy < h) buf[yy * w + xx] = ci; }
          }
        }
        layer(6, x => { x.fillRect(G.mesh[0], G.mesh[1], G.mesh[2] - G.mesh[0], G.mesh[3] - G.mesh[1]); });
        layer(6, x => { x.fillRect(G.plug[0], G.cy - 1.6, G.plug[1] - G.plug[0] - 2, 3.2); });
        if (S.glow > 0.55) { const [gx, gy] = L2(98.5, G.cy); for (let a = 0; a < 12; a++) { const rr2 = 2.4 + (a % 2) * 0.8; if ((a + S.k) % 3) px(gx + Math.cos(a * TAU / 12) * rr2, gy + Math.sin(a * TAU / 12) * rr2, 8); } }
        layer(step(S.glow, [5, 4, 8, 9, 10]), x => { x.beginPath(); x.arc(98.5, G.cy, 3.4, 0, TAU); x.fill(); });
        if (S.spark > 0.05) { const [gx, gy] = L2(104, G.cy); const R = 2 + 7 * S.spark; for (let a = 0; a < 8; a++) { const an = a * TAU / 8 + S.k * 0.3; for (let r = 1; r < R; r += 1) if ((r + a) % 2) px(gx + Math.cos(an) * r, gy + Math.sin(an) * r, r < R * 0.5 ? 10 : 9); } }
        // fuel drops
        if (S.drip > 0.3) for (let i = 0; i < 3; i++) { const [dx, dy] = along(G.fuel, frac(S.dp + i / 3)); const [lx, ly] = L2(dx, dy); px(lx, ly, 10); px(lx, ly - 1, 10); }
      }
      // intake cap + spinning fan
      if (lit > 0.01) {
        const yo = (1 - lit) * -140;
        layer(6, x => { x.beginPath(); x.arc(G.cap[0], G.cap[1] + yo, G.cap[2], 0, TAU); x.fill(); });
        layer(0, x => { x.beginPath(); x.arc(G.cap[0], G.cap[1] + yo, 24, 0, TAU); x.fill(); });
        layer(9, x => { for (let b = 0; b < 5; b++) { x.save(); x.translate(G.fan[0], G.fan[1] + yo); x.rotate(S.fanA + b * TAU / 5); x.beginPath(); x.moveTo(3, -2.5); x.quadraticCurveTo(12, -11, 20.5, -5); x.quadraticCurveTo(16, 3, 3, 3); x.closePath(); x.fill(); x.restore(); } });
        layer(5, x => { x.beginPath(); x.arc(G.fan[0], G.fan[1] + yo, 5, 0, TAU); x.fill(); });
        layer(13, x => { rr(x, G.duct[0], G.duct[1] + yo, G.duct[2], G.duct[3] + yo, 6); x.fill(); });
        layer(0, x => { x.fillRect(G.duct[2] - 7, G.duct[1] + 4 + yo, 5, G.duct[3] - G.duct[1] - 8); });
      }
      // hot air out
      if (S.air > 0.2) { const ci = S.out < 0.3 ? 12 : S.out < 0.7 ? 9 : 8; for (let i = 0; i < 3; i++) { const p = frac(S.ap + i / 3); const [ax, ay] = L2(250 + p * 13, 52 + i * 9); for (let k = 0; k < 4; k++) px(ax + k, ay + ((k + Math.floor(p * 6)) % 2), ci); } }
      // pump with a blinking light
      if (lit > 0.98) {
        layer(8, x => { rr(x, ...G.pump, 4); x.fill(); });
        layer(2, x => { x.fillRect(G.pump[0], G.pump[3] - 5, G.pump[2] - G.pump[0], 5); });
        const on = S.drip > 0.3 && frac(S.dp * 3) < 0.5; const [lx, ly] = L2(G.pump[2] - 7, G.pump[1] + 5); px(lx, ly, on ? 11 : 3); px(lx + 1, ly, on ? 11 : 3);
      }
      // smoke
      if (S.smoke > 0.05) for (let i = 0; i < 5; i++) {
        const a = clamp((S.sp - 0.3 - i * 0.08) / 0.42); if (a <= 0 || a >= 1) continue;
        const [cx, cy] = L2(226 + a * 26, 122 - a * 30), R = (3 + a * 8) * s;
        for (let yy = -R; yy <= R; yy++) for (let xx = -R; xx <= R; xx++) if (xx * xx + yy * yy <= R * R && BAYER[(Math.round(cy + yy)) & 3][(Math.round(cx + xx)) & 3] < S.smoke * (1 - a) * 1.2) px(cx + xx, cy + yy, a < 0.5 ? 6 : 13);
      }
      // sleeping: pixel Z's
      if (S.off) for (let i = 0; i < 2; i++) {
        const p = frac(S.t + i / 2); const [zx, zy] = L2(214 + p * 14, 18 - p * 14); const z = p < 0.85 ? 7 : 5;
        for (let k = 0; k < 3; k++) { px(zx + k, zy, z); px(zx + k, zy + 2, z); } px(zx + 1, zy + 1, z);
      }
      // boot title in the pixel font
      if (c.view === 'boot' && S.title > 0) {
        const bl = S.title > 0.95 || S.k % 2;
        layer(2, x => { x.font = '8px PressStart'; x.textAlign = 'center'; x.textBaseline = 'top'; x.fillText('ShedlYnk', w / 2 + 1, 87); }, true);
        layer(9, x => { x.font = '8px PressStart'; x.textAlign = 'center'; x.textBaseline = 'top'; x.fillText('ShedlYnk', w / 2, 86); }, true);
        layer(10, x => { x.fillRect(0, 86, w, 4); x.globalCompositeOperation = 'destination-in'; x.font = '8px PressStart'; x.textAlign = 'center'; x.textBaseline = 'top'; x.fillText('ShedlYnk', w / 2, 86); }, true);
        if (bl) layer(12, x => { x.font = '8px PressStart'; x.textAlign = 'center'; x.textBaseline = 'top'; x.fillText('2 HEATERS 1 SCREEN', w / 2, 97); }, true);
      }
      // to screen: palette -> pixels, blown up with hard edges
      const im = new ImageData(w, h);
      for (let i = 0; i < w * h; i++) { const c3 = PR[buf[i]]; im.data[i * 4] = c3[0]; im.data[i * 4 + 1] = c3[1]; im.data[i * 4 + 2] = c3[2]; im.data[i * 4 + 3] = 255; }
      const sm = getCv('s', w, h); sm.getContext('2d').putImageData(im, 0, 0);
      ctx.imageSmoothingEnabled = false; ctx.drawImage(sm, 0, 0, w * SCL, h * SCL);
    }
  };
})();
