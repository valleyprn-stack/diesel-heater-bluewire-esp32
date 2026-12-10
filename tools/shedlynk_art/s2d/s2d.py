# Render the 2D styles: python3 s2d.py <style> [clip ...]  -> frames2d/<style>/<clip>/NNN.png
#                       python3 s2d.py --sheet <style> <out.png> [clip:k ...]  -> one contact sheet
import asyncio, base64, json, pathlib, sys
from playwright.async_api import async_playwright
HERE = pathlib.Path(__file__).resolve().parent
OUT = pathlib.Path('/home/claude/art/frames2d')
FONTS = [('Fredoka', 'Fredoka.ttf', '300 700'), ('Chakra', 'ChakraPetch-600.ttf', '600'), ('Chakra', 'ChakraPetch-700.ttf', '700'),
         ('Chakra', 'ChakraPetch-500.ttf', '500'), ('PressStart', 'PressStart2P.ttf', '400')]
CLIPS = ['c_off', 'c_glow', 'c_light', 'c_burn_lo', 'c_burn_md', 'c_burn_hi', 'c_stop', 'c_cool',
         'spin_off', 'spin_glow', 'spin_burn', 'spin_cool', 'w_ignite', 'w_shutdown', 'boot']
async def page():
    p = await async_playwright().start()
    b = await p.chromium.launch(executable_path='/usr/bin/google-chrome', args=['--no-sandbox', '--allow-file-access-from-files'])
    pg = await (await b.new_context(viewport={'width': 600, 'height': 400})).new_page()
    errs = []
    pg.on('pageerror', lambda e: errs.append(str(e)))
    pg.on('console', lambda m: errs.append(m.text) if m.type == 'error' else None)
    await pg.goto((HERE / 'harness.html').as_uri())
    fl = [[fam, 'data:font/ttf;base64,' + base64.b64encode((HERE / 'fonts' / f).read_bytes()).decode(), w] for fam, f, w in FONTS]
    await pg.evaluate('fl => loadFonts(fl)', fl)
    return p, b, pg, errs
def save(url, path):
    path.parent.mkdir(parents=True, exist_ok=True); path.write_bytes(base64.b64decode(url.split(',', 1)[1]))
async def main():
    p, b, pg, errs = await page()
    if sys.argv[1] == '--eval':
        print(await pg.evaluate(sys.argv[2]))
    elif sys.argv[1] == '--sheet':
        style, out = sys.argv[2], pathlib.Path(sys.argv[3])
        from PIL import Image; import io
        ims = []
        for spec in sys.argv[4:]:
            clip, k = spec.split(':')
            url = await pg.evaluate('([s,c,k]) => { const C=CLIPS[c]; const cv=document.createElement("canvas"); cv.width=C.W; cv.height=C.H; const x=cv.getContext("2d"); STYLES[s].frame(x,C,c,stateFor(c,+k,C.n)); return cv.toDataURL(); }', [style, clip, k])
            ims.append(Image.open(io.BytesIO(base64.b64decode(url.split(',', 1)[1]))).convert('RGB'))
        W = 980; x = y = rowh = 0; pos = []
        for im in ims:
            if x + im.width > W: x = 0; y += rowh + 6; rowh = 0
            pos.append((x, y)); x += im.width + 6; rowh = max(rowh, im.height)
        sheet = Image.new('RGB', (W, y + rowh), (40, 40, 40))
        for im, xy in zip(ims, pos): sheet.paste(im, xy)
        sheet.save(out)
    else:
        style = sys.argv[1]; clips = sys.argv[2:] or CLIPS
        for c in clips:
            urls = await pg.evaluate('([s,c]) => renderClip(s,c)', [style, c])
            d = OUT / style / c
            for f in d.glob('*.png'): f.unlink()
            for k, u in enumerate(urls): save(u, d / f'{k:03d}.png')
            print(style, c, len(urls), flush=True)
    if errs: print('ERRORS:', errs[:5])
    await b.close(); await p.stop()
asyncio.run(main())
