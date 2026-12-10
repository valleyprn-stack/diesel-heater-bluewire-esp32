# Drive the heater model: python3 r3d.py <job.json>   (job = list of shots; see jobs below)
import asyncio, base64, json, math, sys, pathlib, time
from playwright.async_api import async_playwright
HERE = pathlib.Path(__file__).resolve().parent
async def open_page(p, w, h):
    b = await p.chromium.launch(executable_path='/usr/bin/google-chrome',
        args=['--use-gl=angle', '--use-angle=swiftshader', '--enable-unsafe-swiftshader', '--ignore-gpu-blocklist', '--no-sandbox'])
    ctx = await b.new_context(viewport={'width': w + 20, 'height': h + 20}, device_scale_factor=2)
    pg = await ctx.new_page()
    errs = []
    pg.on('pageerror', lambda e: errs.append(str(e)))
    pg.on('console', lambda m: errs.append(m.text) if m.type == 'error' else None)
    await pg.goto((HERE / 'harness.html').as_uri())
    await pg.wait_for_timeout(1500)
    await pg.evaluate(f'fit({w},{h})')
    await pg.wait_for_timeout(300)
    return b, pg, errs
def save(dataurl, path):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(base64.b64decode(dataurl.split(',', 1)[1]))
