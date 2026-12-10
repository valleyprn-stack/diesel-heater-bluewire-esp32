# Render the UI icons (my own simple vector shapes) to 8-bit alpha masks via headless Chrome.
import asyncio, base64, io, math, pathlib
import numpy as np
from PIL import Image
from playwright.async_api import async_playwright

S = 'fill="none" stroke="#fff" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"'
BLADE = 'M12 10C11 6 12 3 15 3c3 0 3 4-1 7'


def gear_path():
    pts = []
    for k in range(16):
        a0 = (k / 16) * 2 * math.pi
        r = 9.6 if k % 2 == 0 else 7.2
        for da in (-0.13, 0.13):
            a = a0 + da
            pts.append(f'{12 + r * math.cos(a):.2f},{12 + r * math.sin(a):.2f}')
    return 'M' + ' L'.join(pts) + 'Z'


def flame(k):
    # 4 slightly different flames for a flicker
    sk = [0, 3, -2, 1.5][k]
    sy = [1.0, 0.95, 1.03, 0.97][k]
    return (f'<g transform="translate(12 21) skewX({sk}) scale(1 {sy}) translate(-12 -21)">'
            '<path fill="#fff" d="M12 2.5c1.2 3.2 5.5 5.6 5.5 10.6a5.5 5.5 0 0 1-11 0c0-2.6 1.3-4.3 2.6-5.6.1 2.2 1 3.4 2.2 3.9-.6-3.2.2-6.2.7-8.9z"/>'
            '<path fill="#000" d="M12 12.5c.8 1.6 2.4 2.6 2.4 4.6a2.4 2.4 0 0 1-4.8 0c0-1.4.9-2.4 2.4-4.6z"/></g>')


ICONS = {}
for k in range(8):
    rot = k * 15
    ICONS[f'fan{k}'] = (24, f'<g transform="rotate({rot} 12 12)" {S}><circle cx="12" cy="12" r="2"/>'
                        f'<path d="{BLADE}"/><path d="{BLADE}" transform="rotate(120 12 12)"/>'
                        f'<path d="{BLADE}" transform="rotate(240 12 12)"/></g>')
for k in range(4):
    ICONS[f'flame{k}'] = (24, flame(k))
ICONS['bolt'] = (24, '<path fill="#fff" d="M13.5 2 5 13.5h6l-1.5 8.5L18 10.5h-6z"/>')
ICONS['alert'] = (24, f'<g {S}><path d="M12 3.5 2.5 20h19z"/><path d="M12 10v4.5"/><circle cx="12" cy="17.3" r=".4" fill="#fff"/></g>')
ICONS['power'] = (24, f'<g {S} stroke-width="2.4"><path d="M12 3v8"/><path d="M6.3 6.3a8 8 0 1 0 11.4 0"/></g>')
ICONS['gear'] = (24, f'<path d="{gear_path()}" fill="#fff"/><circle cx="12" cy="12" r="3.2" fill="#000"/>')
ICONS['sliders'] = (24, f'<g {S}><path d="M4 7h9M17 7h3M4 17h4M12 17h8"/><circle cx="15" cy="7" r="2"/><circle cx="10" cy="17" r="2"/></g>')
ICONS['back'] = (24, f'<g {S} stroke-width="2.4"><path d="M15 4.5 7.5 12l7.5 7.5"/></g>')
ICONS['check'] = (24, f'<g {S} stroke-width="2.6"><path d="M5 12.5l4.5 4.5L19 7"/></g>')
ICONS['wifi'] = (16, f'<g {S} stroke-width="2.2"><path d="M2 8.5a15 15 0 0 1 20 0"/><path d="M5 12a10 10 0 0 1 14 0"/><path d="M8.5 15.5a5 5 0 0 1 7 0"/><circle cx="12" cy="19" r="1.2" fill="#fff"/></g>')
ICONS['thermo'] = (24, f'<g {S}><path d="M14 14.8V4.5a2 2 0 0 0-4 0v10.3a4 4 0 1 0 4 0z"/></g>')
ICONS['snow'] = (24, f'<g {S}><path d="M12 2v20M4 7l16 10M20 7 4 17"/></g>')


async def render(scale=4):
    out = {}
    async with async_playwright() as p:
        b = await p.chromium.launch(executable_path='/usr/bin/google-chrome', args=['--no-sandbox'])
        pg = await b.new_page(viewport={'width': 200, 'height': 200})
        for name, (px, body) in ICONS.items():
            big = px * scale
            html = (f'<html><body style="margin:0;background:transparent">'
                    f'<svg id="s" width="{big}" height="{big}" viewBox="0 0 24 24" xmlns="http://www.w3.org/2000/svg">'
                    f'{body}</svg></body></html>')
            await pg.set_content(html)
            png = await pg.locator('#s').screenshot(omit_background=True)
            im = Image.open(io.BytesIO(png)).convert('RGBA')
            a = np.asarray(im).astype(np.float32)
            # white strokes count as ink, black "holes" as none: ink = alpha * luminance
            lum = a[..., :3].mean(axis=2) / 255.0
            ink = (a[..., 3] / 255.0) * lum
            m = Image.fromarray((ink * 255).clip(0, 255).astype(np.uint8), 'L').resize((px, px), Image.LANCZOS)
            out[name] = m
        await b.close()
    return out


if __name__ == '__main__':
    ic = asyncio.run(render())
    sheet = Image.new('L', (len(ic) * 28, 28), 0)
    for i, (n, m) in enumerate(ic.items()):
        sheet.paste(m, (i * 28 + 2, 2))
    sheet.save('/home/claude/art/test/icons.png')
    print(len(ic), 'icons')
