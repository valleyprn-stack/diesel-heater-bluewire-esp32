const { chromium } = require('playwright'); const fs = require('fs');
const jobs = [['fg.svg', 'fg', [432, 324]], ['mono.svg', 'mono', [432, 324]], ['icon.svg', 'legacy', [192, 144, 96, 72, 48]]];
(async () => { const br = await chromium.launch({ executablePath: '/opt/pw-browsers/chromium' });
 for (const [f, name, sizes] of jobs) { const svg = fs.readFileSync(__dirname + '/' + f, 'utf8');
  for (const s of sizes) { const p = await br.newPage({ viewport: { width: s, height: s } });
   await p.setContent(`<html><body style="margin:0;background:transparent">${svg.replace('width="512" height="512"', `width="${s}" height="${s}"`)}</body></html>`);
   await p.screenshot({ path: `${__dirname}/${name}-${s}.png`, omitBackground: true, clip: { x: 0, y: 0, width: s, height: s } }); await p.close(); } }
 await br.close(); })();
