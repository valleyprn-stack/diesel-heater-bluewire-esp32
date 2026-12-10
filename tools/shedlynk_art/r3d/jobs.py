# All the 3D frame sets. PNG with alpha -> /home/claude/art/frames/<set>/NNN.png
import asyncio, json, math, pathlib, sys, time
from r3d import open_page, save
from playwright.async_api import async_playwright
OUT = pathlib.Path('/home/claude/art/frames')
OFF  = {'phase':'OFF','fan':0,'glow':0,'pump':0,'burn':0,'cool':0,'c':20}
GLOW = {'phase':'PREHEAT','fan':1,'glow':1,'pump':0,'burn':0,'cool':0,'c':40}
IGN  = {'phase':'IGNITION','fan':1,'glow':1,'pump':1,'burn':1,'cool':0,'c':80}
RUN  = {'phase':'RUN','fan':1,'glow':0,'pump':1,'burn':1,'cool':0,'c':200}
SHUT = {'phase':'SHUTDOWN','fan':1,'glow':1,'pump':0,'burn':0,'cool':1,'c':180}
COOL = {'phase':'COOL','fan':1,'glow':0,'pump':0,'burn':0,'cool':1,'c':120}
CAM_DEFAULT = dict(pitch=None, R=None, tgt=None, fov=30)
CAM_CLOSE = dict(pitch=0.35, R=6.6, tgt=[0.25, -0.12, 0.0], fov=30)
CAM_WIDE  = dict(pitch=0.33, R=7.6, tgt=[0.35, -0.15, 0.05], fov=30)
FPS = 12
def cam_js(c):
    js = []
    js.append('window.__pitch=%s;' % ('null' if c['pitch'] is None else c['pitch']))
    js.append('window.__R=%s;' % ('null' if c['R'] is None else c['R']))
    js.append('window.__tgt=%s;' % ('null' if c['tgt'] is None else json.dumps(c['tgt'])))
    js.append('window.__fov=%s;' % c['fov'])
    return ''.join(js)
# a job: name, w, h, cam, settle state + level, frames, timeline [(t, state)], yaw(t) function, sim speed
def spin(name, st, lv=4):
    n = 180
    return dict(name=name, w=300, h=240, cam=CAM_DEFAULT, settle=st, lv=lv, frames=n, tl=[],
                yaw=lambda k: -0.42 + 2 * math.pi * k / n, step=2 * math.pi / n)
def close(name, settle, frames, tl=(), lv=4, w=264, h=160, cam=CAM_CLOSE, yaw0=-0.55, drift=0.0):
    return dict(name=name, w=w, h=h, cam=cam, settle=settle, lv=lv, frames=frames, tl=list(tl),
                yaw=lambda k: yaw0 + drift * k / max(1, frames - 1), step=drift / max(1, frames - 1))
JOBS = [
  close('c_off',  OFF, 1),
  close('c_glow', GLOW, 24),
  close('c_light', GLOW, 54, tl=[(0.25, IGN), (2.6, RUN)]),
  close('c_burn_lo', RUN, 36, lv=2), close('c_burn_md', RUN, 36, lv=4), close('c_burn_hi', RUN, 36, lv=6),
  close('c_stop', RUN, 48, tl=[(0.25, SHUT), (3.2, COOL)]),
  close('c_cool', COOL, 36),
  close('w_ignite', GLOW, 42, tl=[(0.2, IGN), (2.0, RUN)], w=480, h=240, cam=CAM_WIDE, yaw0=-0.70, drift=0.22),
  close('w_shutdown', RUN, 42, tl=[(0.2, SHUT), (2.6, COOL)], w=480, h=240, cam=CAM_WIDE, yaw0=-0.48, drift=-0.22),
  dict(name='boot', w=480, h=320, cam=dict(pitch=None, R=None, tgt=[0.05, -1.75, 0.2], fov=30), settle=OFF, lv=4, frames=48,
       tl=[(0.4, GLOW), (1.5, IGN), (2.6, RUN)],
       yaw=lambda k: -0.42 - 1.9 * (1 - (k / 47)) ** 2.2, step=0.0, rcurve=lambda k: 18.0 + 9 * (1 - (k / 47)) ** 2),
  spin('spin_off', OFF), spin('spin_glow', GLOW), spin('spin_burn', RUN), spin('spin_cool', COOL),
]
async def run_job(p, j):
    b, pg, errs = await open_page(p, j['w'], j['h'])
    await pg.evaluate(cam_js(j['cam']))
    await pg.evaluate(f"H.d = {json.dumps(j['settle'])}; H.j.level = {j['lv']}; run(14, 1/48)")
    d = OUT / j['name']; d.mkdir(parents=True, exist_ok=True)
    tl = sorted(j['tl']); ti = 0; t = 0.0
    for k in range(j['frames']):
        while ti < len(tl) and tl[ti][0] <= t:
            await pg.evaluate(f"H.d = {json.dumps(tl[ti][1])}"); ti += 1
        if 'rcurve' in j: await pg.evaluate(f"window.__R = {j['rcurve'](k)}")
        y0 = j['yaw'](k); y1 = y0 + j['step']
        u = await pg.evaluate(f"shot({1/FPS}, 4, {y0}, {y1})")
        save(u, d / f'{k:03d}.png'); t += 1 / FPS
    await b.close()
    return errs
async def main():
    only = set(sys.argv[1:])
    async with async_playwright() as p:
        for j in JOBS:
            if only and j['name'] not in only: continue
            t = time.time(); errs = await run_job(p, j)
            print(f"{j['name']}: {j['frames']} frames {time.time()-t:.0f}s {errs[:2]}", flush=True)
asyncio.run(main())
