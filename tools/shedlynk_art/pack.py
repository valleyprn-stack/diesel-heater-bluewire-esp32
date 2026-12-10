# Build the SD card folder: /shedmaster/anim/*.sma (+ previews, README)
# .sma = "shed master animation": 16-byte header, (n+1) uint32 offsets, then baseline JPEG frames.
import pathlib, struct, sys, io
import numpy as np
from PIL import Image, ImageDraw, ImageFont
sys.path.insert(0, '/home/claude/art/ui')
from ui_art import L, PAL, hx, TTF

FR = pathlib.Path('/home/claude/art/frames')
CARD = pathlib.Path('/home/claude/art/card/shedmaster')
ANIM = CARD / 'anim'; PREV = CARD / 'preview'
for d in (ANIM, PREV, CARD / 'theme', CARD / 'logs'): d.mkdir(parents=True, exist_ok=True)
BG_SAVER = Image.open('/home/claude/art/ui/out/bg_saver.png').convert('RGB')

def backdrop(kind, w, h):
    if kind == 'saver':
        return BG_SAVER.crop((L['SV_X'], L['SV_Y'], L['SV_X'] + w, L['SV_Y'] + h))
    if kind == 'saverfull':
        return BG_SAVER.copy()
    if kind == 'panel':
        return Image.new('RGB', (w, h), hx(PAL['deep']))
    return Image.new('RGB', (w, h), hx(PAL['bg']))

def title_overlay(im, k, n):
    # boot: name fades in over the last part
    t = max(0.0, min(1.0, (k - n * 0.45) / (n * 0.35)))
    if t <= 0: return im
    d = ImageDraw.Draw(im, 'RGBA')
    f1 = ImageFont.truetype(TTF[700], 34); f2 = ImageFont.truetype(TTF[600], 12)
    a = int(255 * t)
    title = 'ShedlYnk'
    d.text((240, 278), title, font=f1, fill=hx(PAL['ink']) + (a,), anchor='mm')
    w = int(170 * t)
    d.rectangle([240 - w, 299, 240 + w, 300], fill=hx(PAL['amber']) + (a,))
    d.text((240, 312), 'T W O   H E A T E R S   ·   O N E   S C R E E N', font=f2, fill=hx(PAL['dim']) + (a,), anchor='mm')
    return im

def frames(name, w, h, kind, q=85, overlay=None):
    files = sorted((FR / name).glob('*.png'))
    out = []
    for k, f in enumerate(files):
        src = Image.open(f).convert('RGBA').resize((w, h), Image.LANCZOS)
        im = backdrop(kind, w, h).copy(); im.paste(src, (0, 0), src)
        if overlay: im = overlay(im, k, len(files))
        out.append(im)
    return out

def pack(name, ims, fps, loop, q=85):
    blobs = []
    for im in ims:
        b = io.BytesIO(); im.save(b, 'JPEG', quality=q, subsampling=2, optimize=True, progressive=False); blobs.append(b.getvalue())
    w, h = ims[0].size; n = len(ims)
    hdr = b'SMA1' + struct.pack('<HHHHB3x', w, h, n, fps, 1 if loop else 0)
    offs = []; pos = 16 + 4 * (n + 1)
    for b in blobs: offs.append(pos); pos += len(b)
    offs.append(pos)
    data = hdr + struct.pack(f'<{n + 1}I', *offs) + b''.join(blobs)
    (ANIM / f'{name}.sma').write_bytes(data)
    # a preview the PC can play
    small = [im.convert('P', palette=Image.ADAPTIVE, colors=200) for im in ims[::max(1, n // 60)]]
    small[0].save(PREV / f'{name}.gif', save_all=True, append_images=small[1:], duration=int(1000 / fps * max(1, n // 60)), loop=0)
    return len(data), n

SETS = [  # name, w, h, backdrop, fps, loop
    ('spin_off', L['SV_W'], L['SV_H'], 'saver', 12, True),
    ('spin_glow', L['SV_W'], L['SV_H'], 'saver', 12, True),
    ('spin_burn', L['SV_W'], L['SV_H'], 'saver', 12, True),
    ('spin_cool', L['SV_W'], L['SV_H'], 'saver', 12, True),
    ('c_off', 264, 160, 'panel', 12, True),
    ('c_glow', 264, 160, 'panel', 12, True),
    ('c_light', 264, 160, 'panel', 12, False),
    ('c_burn_lo', 264, 160, 'panel', 12, True),
    ('c_burn_md', 264, 160, 'panel', 12, True),
    ('c_burn_hi', 264, 160, 'panel', 12, True),
    ('c_stop', 264, 160, 'panel', 12, False),
    ('c_cool', 264, 160, 'panel', 12, True),
    ('w_ignite', 480, 240, 'plain', 12, False),
    ('w_shutdown', 480, 240, 'plain', 12, False),
    ('boot', 480, 320, 'saverfull', 12, False),
]
if __name__ == '__main__':
    only = set(sys.argv[1:]); total = 0
    for name, w, h, kind, fps, loop in SETS:
        if only and name not in only: continue
        if not (FR / name).exists(): print('missing', name); continue
        ims = frames(name, w, h, kind, overlay=title_overlay if name == 'boot' else None)
        size, n = pack(name, ims, fps, loop, q=82 if name.startswith('spin') or name == 'boot' else 85)
        total += size
        print(f'{name}: {n} frames {w}x{h} {size // 1024} KB ({size // n // 1024} KB/frame)')
    print('total', total // 1024, 'KB')
