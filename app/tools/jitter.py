"""Layout-jitter check at a narrow phone width.
  python3 jitter.py <port> <width> [outpng]
Feeds the app a stream of statuses where only the live numbers change (run timer,
chamber temp, messages) and reports anything that moves or overflows."""
import sys, asyncio, json, copy
from playwright.async_api import async_playwright
PORT, W = int(sys.argv[1]), int(sys.argv[2])
OUT = sys.argv[3] if len(sys.argv) > 3 and sys.argv[3] != '-' else None
ZOOM = float(sys.argv[4]) if len(sys.argv) > 4 else 1.0   # Android system font size (WebView text zoom), emulated
BASE = 'http://127.0.0.1:%d' % PORT
base = json.load(open('/home/claude/w/mock/fx/thermo_both.json'))

RUNS = [0, 7, 59, 111, 600, 1111, 2048, 3599, 3600, 4111, 4444, 7777, 11111, 36000, 40404]
CHAMS = [21, 88, 111, 150, 199, 200, 222, 248]
MSGS = ['', "Glow plug came back on mid-run - it's re-lighting. The flame may have gone out (fuel?).", 'Still trying to light after 12 min (glow plug + fuel on). Check the fuel supply.',
        'Low battery - 11.2 V resting. It may not start.']
frames = []
for k, r in enumerate(RUNS):
    j = copy.deepcopy(base)
    for i, h in enumerate(j['heaters']):
        h['stats']['runFor'] = r + i * 13
        h['chamberC'] = CHAMS[(k + i) % len(CHAMS)]
    frames.append(j)
for m in MSGS:
    j = copy.deepcopy(base); j['heaters'][1]['alert'] = m; j['heaters'][1]['alertLvl'] = 'bad' if m else ''
    frames.append(j)
for st in ['PREHEAT', 'IGNITION', 'PURGE', 'IDLE', 'RUN']:
    j = copy.deepcopy(base); h = j['heaters'][0]; h['phase'] = st
    if st != 'RUN': h['state'] = 'COOL' if st == 'PURGE' else ('OFF' if st == 'IDLE' else 'RUN')
    frames.append(j)
cur = {'j': frames[0]}

PROBE = """() => {
  const q = s => document.querySelector(s), r = e => e ? e.getBoundingClientRect() : null;
  const out = {sw: document.documentElement.scrollWidth, iw: innerWidth, sh: document.documentElement.scrollHeight};
  for (const n of [1, 2]) {
    const c = q('#hc' + n); if (!c) continue;
    out['card' + n] = [Math.round(r(c).top), Math.round(r(c).height)];
    out['hbody' + n] = Math.round(r(c.querySelector('.hbody')).height);
    out['msg' + n] = Math.round(r(q('#hm' + n)).height);
    out['ctrl' + n] = Math.round(r(c.querySelector('.ctrl')).top);
    const ks = [...c.querySelectorAll('.stats .k, .stats .v, .stats .big')];
    out['wrap' + n] = ks.filter(e => r(e).height > parseFloat(getComputedStyle(e).fontSize) * 1.9).map(e => e.id || e.textContent);
    const ts = q('#hs' + n); out['trunc' + n] = ts.scrollWidth > ts.clientWidth + 1 ? ts.textContent : '';
    out['tv' + n] = Math.round(r(q('#ht' + n)).left);
  }
  return out; }"""

async def main():
    async with async_playwright() as p:
        b = await p.chromium.launch(executable_path='/usr/bin/google-chrome')
        ctx = await b.new_context(viewport={'width': W, 'height': 800}, device_scale_factor=3)
        pg = await ctx.new_page()
        async def route(rt):
            await rt.fulfill(status=200, content_type='application/json', body=json.dumps(cur['j']))
        await pg.route('**/api/status*', route)
        if ZOOM != 1.0:
            await pg.add_init_script('''window.addEventListener('load', () => {
              const z = %f, walk = rules => { for (const r of rules) { if (r.cssRules) walk(r.cssRules);
                if (r.style && r.style.fontSize && r.style.fontSize.endsWith('px')) r.style.fontSize = (parseFloat(r.style.fontSize) * z) + 'px'; } };
              for (const sh of document.styleSheets) { try { walk(sh.cssRules); } catch (e) {} }
              document.documentElement.style.fontSize = (16 * z) + 'px'; });''' % ZOOM)
        await pg.goto(BASE + '/__shedapp/index.html')
        await pg.evaluate("localStorage.setItem('shedView','dash')"); await pg.reload()
        await pg.wait_for_timeout(1500)
        seen = {}
        for k, f in enumerate(frames):
            cur['j'] = f
            await pg.wait_for_timeout(2300)
            o = await pg.evaluate(PROBE)
            tag = 'frame%02d' % k
            if o['sw'] > o['iw']: print(tag, 'HORIZONTAL OVERFLOW', o['sw'], '>', o['iw'])
            for n in (1, 2):
                if o.get('wrap%d' % n): print(tag, 'H%d wraps:' % n, o['wrap%d' % n])
                if o.get('trunc%d' % n): print(tag, 'H%d title cut off:' % n, o['trunc%d' % n])
            for key in ('card1', 'card2', 'hbody1', 'hbody2', 'msg1', 'msg2', 'ctrl1', 'ctrl2', 'tv1', 'tv2'):
                seen.setdefault(key, set()).add(json.dumps(o.get(key)))
            if OUT and k == len(RUNS) + 1:
                await pg.screenshot(path=OUT, full_page=False)
        for key, v in seen.items():
            print('%-7s %s' % (key, 'steady' if len(v) == 1 else 'MOVES: ' + ' '.join(sorted(v))))
        await b.close()
asyncio.run(main())
