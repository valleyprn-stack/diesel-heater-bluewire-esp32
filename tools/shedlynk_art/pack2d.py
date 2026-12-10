# Pack the 2D styles: card/shedmaster/anim/<style>/<clip>.sma (+ preview/<style>/<clip>.gif for the PC)
import io, pathlib, struct, sys
import numpy as np
from PIL import Image, ImageFilter
sys.path.insert(0, '/home/claude/art/ui')
from ui_art import L, PAL, hx
FR = pathlib.Path('/home/claude/art/frames2d')
CARD = pathlib.Path('/home/claude/art/card/shedmaster')
BG_SAVER = Image.open('/home/claude/art/ui/out/bg_saver.png').convert('RGB')
SETS = {  # clip: (fps, loop)
    'c_off': (12, True), 'c_glow': (12, True), 'c_light': (12, False), 'c_burn_lo': (12, True), 'c_burn_md': (12, True),
    'c_burn_hi': (12, True), 'c_stop': (12, False), 'c_cool': (12, True),
    'spin_off': (12, True), 'spin_glow': (12, True), 'spin_burn': (12, True), 'spin_cool': (12, True),
    'w_ignite': (12, False), 'w_shutdown': (12, False), 'boot': (12, False)}
JPEG = {'cartoon': (82, 2), 'neon': (80, 2), 'pixel': (84, 0), 'thermal': (85, 2)}   # quality, subsampling (0 = 4:4:4)
def feather(w, h, r):
    m = Image.new('L', (w, h), 0); m.paste(255, (r, r, w - r, h - r)); return m.filter(ImageFilter.GaussianBlur(r / 2))
def vfade(w, h, r):
    a = np.ones((h, w), np.float32)
    for y in range(r): a[y, :] = a[h - 1 - y, :] = (y + 0.5) / r
    return Image.fromarray((a * 255).astype(np.uint8), 'L')
def compose(clip, im):
    w, h = im.size
    if clip.startswith('spin_'):
        base = BG_SAVER.crop((L['SV_X'], L['SV_Y'], L['SV_X'] + w, L['SV_Y'] + h)).copy(); base.paste(im, (0, 0), feather(w, h, 14)); return base
    if clip.startswith('w_'):
        base = Image.new('RGB', (w, h), hx(PAL['bg'])); base.paste(im, (0, 0), vfade(w, h, 18)); return base
    return im
def pack(style, clip, ims, fps, loop, q, sub):
    blobs = []
    for im in ims:
        b = io.BytesIO(); im.save(b, 'JPEG', quality=q, subsampling=sub, optimize=True, progressive=False); blobs.append(b.getvalue())
    w, h = ims[0].size; n = len(ims)
    hdr = b'SMA1' + struct.pack('<HHHHB3x', w, h, n, fps, 1 if loop else 0)
    offs = []; pos = 16 + 4 * (n + 1)
    for b in blobs: offs.append(pos); pos += len(b)
    offs.append(pos)
    data = hdr + struct.pack(f'<{n + 1}I', *offs) + b''.join(blobs)
    d = CARD / 'anim' / style; d.mkdir(parents=True, exist_ok=True); (d / f'{clip}.sma').write_bytes(data)
    p = CARD / 'preview' / style; p.mkdir(parents=True, exist_ok=True)
    small = [im.convert('P', palette=Image.ADAPTIVE, colors=220) for im in ims]
    small[0].save(p / f'{clip}.gif', save_all=True, append_images=small[1:], duration=int(1000 / fps), loop=0)
    return len(data), n
if __name__ == '__main__':
    styles = sys.argv[1:] or ['cartoon', 'thermal', 'neon', 'pixel']
    for st in styles:
        q, sub = JPEG[st]; tot = 0
        for clip, (fps, loop) in SETS.items():
            files = sorted((FR / st / clip).glob('*.png'))
            ims = [compose(clip, Image.open(f).convert('RGB')) for f in files]
            size, n = pack(st, clip, ims, fps, loop, q, sub); tot += size
        print(f'{st}: {tot // 1024} KB', flush=True)
