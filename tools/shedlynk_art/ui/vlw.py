# Make LovyanGFX / TFT_eSPI "VLW" anti-aliased fonts from a TTF, with optional extra letter spacing.
# VLW: 24-byte header (count, version 11, size, 0, ascent, descent), 28 bytes per glyph
# (unicode, height, width, xAdvance, dY = baseline to top, dX = left offset, 0), then 8-bit alpha bitmaps.
import struct
from PIL import Image, ImageDraw, ImageFont

ASCII = ''.join(chr(c) for c in range(0x20, 0x7F)) + '°·'


def make_vlw(ttf, px, chars=ASCII, track=0, gamma=0.85):
    f = ImageFont.truetype(ttf, px)
    asc, desc = f.getmetrics()
    glyphs = []
    for ch in sorted(set(chars), key=ord):
        adv = int(round(f.getlength(ch))) + track
        if ch == ' ':
            glyphs.append((0x20, 0, 0, adv, 0, 0, b''))
            continue
        pad = px
        W, H = px * 3, px * 3
        im = Image.new('L', (W, H), 0)
        d = ImageDraw.Draw(im)
        ox, base = pad, pad + asc
        d.text((ox, base), ch, font=f, fill=255, anchor='ls')
        bb = im.getbbox()
        if not bb:
            glyphs.append((ord(ch), 0, 0, adv, 0, 0, b''))
            continue
        l, t, r, b = bb
        g = im.crop(bb)
        if gamma != 1.0:
            g = g.point(lambda v: int(round(255 * (v / 255) ** gamma)))
        glyphs.append((ord(ch), b - t, r - l, adv, base - t, l - ox, g.tobytes()))
    out = bytearray(struct.pack('>6i', len(glyphs), 11, px, 0, asc, desc))
    for u, h, w, adv, dy, dx, _ in glyphs:
        out += struct.pack('>7i', u, h, w, adv, dy, dx, 0)
    for g in glyphs:
        out += g[6]
    return bytes(out), dict(ascent=asc, descent=desc)


def c_array(name, data, per=24):
    lines = [f'const uint8_t {name}[{len(data)}] PROGMEM = {{']
    for i in range(0, len(data), per):
        lines.append('  ' + ','.join(str(b) for b in data[i:i + per]) + ',')
    lines.append('};')
    return '\n'.join(lines)
