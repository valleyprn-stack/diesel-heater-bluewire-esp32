# Shed Master UI art: backgrounds, lit dial layer, fonts, icons -> firmware headers + preview PNGs.
#   python3 ui_art.py  ->  out/ (ui_assets.h, layout.h, previews)
import asyncio, io, math, pathlib
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont
from vlw import make_vlw, c_array, ASCII
import icons as iconmod

OUT = pathlib.Path(__file__).resolve().parent / 'out'
OUT.mkdir(exist_ok=True)
W, H = 480, 320
SS = 4   # supersampling for shapes

def hx(s):
    s = s.lstrip('#'); return tuple(int(s[i:i + 2], 16) for i in (0, 2, 4))

PAL = dict(bg='#06080b', deep='#0b0f14', border='#2c3742', track='#1a222b', btn='#10161c', faint='#3a4652',
           dim='#8d9aa7', muted='#a7b3bf', soft='#c9d4de', ink='#e6edf3', amber='#f2a93b', peach='#ffd2a8',
           orange='#ff9a4d', red='#ff6b6b', cyan='#3fd0e0', green='#46d17f', steel='#8fa9c2')

# ------------------------------------------------------------------ layout (exported to layout.h)
L = dict(
    BAR_H=30,
    # home
    DIAL_PX=10, DIAL_PY=36, DIAL_PW=284, DIAL_PH=274,
    DIAL_CX=152, DIAL_CY=158, DIAL_R=98, DIAL_SW=12, DIAL_A0=151, DIAL_SPAN=238, DIAL_LO_F=40, DIAL_HI_F=90,
    SPM_X=22, SPP_X=226, SP_Y=252, SP_W=56, SP_H=48,
    H1_X=302, H1_Y=36, H2_Y=104, HC_W=168, HC_H=62,
    ON_X=302, OFF_X=390, ONOFF_Y=172, ONOFF_W=80, ONOFF_H=62,
    MODE_X=302, SET_X=390, MS_Y=242, MS_W=80, MS_H=68,
    # heater detail
    HA_X=10, HA_Y=36, HA_W=268, HA_H=164,          # panel; the picture sits 2 px inside: 264 x 160
    HR_X=288, HB_X=412, HB_Y=36, HB_W=58, HB_H=32,  # right column, back button
    LV_Y=210, LV_H=60, LV_X0=10, LV_DX=60, LV_W=54, SS_X=372, SS_W=98,
    # mode
    MB_X=392, MB_Y=36, MB_W=78, MB_H=32, MC_Y0=78, MC_DY=60, MC_H=54, LEAD_Y=262, LEAD_H=48, LEAD_X0=170, LEAD_W=96, LEAD_DX=100,
    # setup
    TAB_H=40, TAB_W=96, SC_X=10, SC_Y=46, SC_W=460, SC_H=264,
    # saver
    SV_X=0, SV_Y=40, SV_W=300, SV_H=240, SVR_X=306,
    # overlays
    OV_Y=40, OV_W=480, OV_H=240,
)

def ang(v_f):
    return L['DIAL_A0'] + (v_f - L['DIAL_LO_F']) / (L['DIAL_HI_F'] - L['DIAL_LO_F']) * L['DIAL_SPAN']

# ------------------------------------------------------------------ drawing helpers
def carbon(w, h):
    y, x = np.mgrid[0:h, 0:w]
    img = np.ones((h, w, 3)) * np.array(hx(PAL['deep']), float)
    d = ((x - y) % 6) < 3
    img[d] *= (1 - 0.35)
    l = ((x + y) % 6) < 3
    img[l] = img[l] * (1 - 0.022) + 255 * 0.022
    t = (y / max(1, h - 1))[..., None]
    aw = 0.035 * (1 - t); ab = 0.25 * t
    img = img * (1 - aw) + 255 * aw
    img = img * (1 - ab)
    return img

def chamf_poly(x, y, w, h, c, s=1):
    # cut top-left and bottom-right corners (the design's .chamf / .notch)
    return [((x + c) * s, y * s), ((x + w) * s, y * s), ((x + w) * s, (y + h - c) * s),
            ((x + w - c) * s, (y + h) * s), (x * s, (y + h) * s), (x * s, (y + c) * s)]

def mask(poly_fn, w=W, h=H):
    m = Image.new('L', (w * SS, h * SS), 0)
    poly_fn(ImageDraw.Draw(m))
    return np.asarray(m.resize((w, h), Image.LANCZOS)).astype(np.float32) / 255.0

def blend(img, m, col):
    c = np.array(col, float) if isinstance(col, tuple) else col
    img[:] = img * (1 - m[..., None]) + c * m[..., None]

def panel(img, x, y, w, h, cut=12, border=PAL['border'], fill='carbon'):
    mo = mask(lambda d: d.polygon(chamf_poly(x, y, w, h, cut, SS), fill=255))
    blend(img, mo, hx(border))
    mi = mask(lambda d: d.polygon(chamf_poly(x + 1, y + 1, w - 2, h - 2, max(1, cut - 1), SS), fill=255))
    if fill == 'carbon':
        layer = np.zeros_like(img); layer[y:y + h, x:x + w] = carbon(w, h)
        img[:] = img * (1 - mi[..., None]) + layer * mi[..., None]
    else:
        blend(img, mi, hx(fill))

def button(img, x, y, w, h, cut=8):
    panel(img, x, y, w, h, cut=cut, border=PAL['border'], fill=PAL['btn'])

def base():
    img = np.ones((H, W, 3)) * np.array(hx(PAL['bg']), float)
    return img

def topbar(img):
    # a hairline under the status bar
    img[L['BAR_H'] + 1, 10:W - 10] = img[L['BAR_H'] + 1, 10:W - 10] * 0.4 + np.array(hx(PAL['border'])) * 0.6

def ring(img, cx, cy, r, sw, a0, a1, col_fn, glow=0.0):
    # an anti-aliased arc band; col_fn(angle_deg) -> rgb
    ys, xs = np.mgrid[0:H, 0:W]
    out = img
    sub = 4
    acc = np.zeros((H, W)); colacc = np.zeros((H, W, 3))
    for i in range(sub):
        for j in range(sub):
            px = xs + (i + 0.5) / sub; py = ys + (j + 0.5) / sub
            dx = px - cx; dy = py - cy
            rr = np.hypot(dx, dy)
            a = (np.degrees(np.arctan2(dy, dx)) - a0) % 360 + a0
            inside = (rr >= r - sw / 2) & (rr <= r + sw / 2) & (a >= a0) & (a <= a1)
            acc += inside
    acc /= sub * sub
    dx = xs + 0.5 - cx; dy = ys + 0.5 - cy
    a = (np.degrees(np.arctan2(dy, dx)) - a0) % 360 + a0
    col = col_fn(a)
    if glow > 0:
        g = Image.fromarray((acc * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(7))
        ga = np.asarray(g).astype(np.float32) / 255.0 * glow
        out[:] = out * (1 - ga[..., None]) + col * ga[..., None]
    out[:] = out * (1 - acc[..., None]) + col * acc[..., None]

def heat_col(a):
    # dial colour by temperature (angle): cold cyan -> steel -> amber at ~68 F -> orange-red when hot
    stops = [(40, hx(PAL['cyan'])), (56, hx(PAL['steel'])), (66, hx(PAL['amber'])), (78, hx(PAL['orange'])), (90, (255, 92, 72))]
    v = L['DIAL_LO_F'] + (a - L['DIAL_A0']) / L['DIAL_SPAN'] * (L['DIAL_HI_F'] - L['DIAL_LO_F'])
    v = np.clip(v, 40, 90)
    out = np.zeros(v.shape + (3,))
    for (v0, c0), (v1, c1) in zip(stops, stops[1:]):
        m = (v >= v0) & (v <= v1)
        t = ((v - v0) / (v1 - v0))[m][..., None]
        out[m] = np.array(c0) * (1 - t) + np.array(c1) * t
    return out

def save_jpg(img, name, q=92):
    im = Image.fromarray(np.clip(img, 0, 255).astype(np.uint8), 'RGB')
    im.save(OUT / f'{name}.jpg', quality=q, subsampling=0, optimize=True, progressive=False)
    im.save(OUT / f'{name}.png')
    return im

# ------------------------------------------------------------------ backgrounds
def bg_home():
    img = base(); topbar(img)
    panel(img, L['DIAL_PX'], L['DIAL_PY'], L['DIAL_PW'], L['DIAL_PH'])
    cx, cy, r, sw = L['DIAL_CX'], L['DIAL_CY'], L['DIAL_R'], L['DIAL_SW']
    a0, a1 = L['DIAL_A0'], L['DIAL_A0'] + L['DIAL_SPAN']
    lit = img.copy()
    ring(img, cx, cy, r, sw, a0, a1, lambda a: np.ones(a.shape + (3,)) * np.array(hx(PAL['track']), float))
    ring(lit, cx, cy, r, sw, a0, a1, heat_col, glow=0.55)
    button(img, L['SPM_X'], L['SP_Y'], L['SP_W'], L['SP_H']); button(lit, L['SPM_X'], L['SP_Y'], L['SP_W'], L['SP_H'])
    button(img, L['SPP_X'], L['SP_Y'], L['SP_W'], L['SP_H']); button(lit, L['SPP_X'], L['SP_Y'], L['SP_W'], L['SP_H'])
    for im_ in (img, lit):
        panel(im_, L['H1_X'], L['H1_Y'], L['HC_W'], L['HC_H'])
        panel(im_, L['H1_X'], L['H2_Y'], L['HC_W'], L['HC_H'])
        for x in (L['ON_X'], L['OFF_X']): button(im_, x, L['ONOFF_Y'], L['ONOFF_W'], L['ONOFF_H'], cut=10)
        for x in (L['MODE_X'], L['SET_X']): button(im_, x, L['MS_Y'], L['MS_W'], L['MS_H'], cut=10)
    # the lit layer must equal the plain one outside the dial ring area
    ys, xs = np.mgrid[0:H, 0:W]
    rr = np.hypot(xs + 0.5 - cx, ys + 0.5 - cy)
    keep = (rr < r - sw / 2 - 16) | (rr > r + sw / 2 + 16)
    lit[keep] = img[keep]
    return save_jpg(img, 'bg_home'), save_jpg(lit, 'bg_home_lit')

def bg_heater():
    img = base(); topbar(img)
    panel(img, L['HA_X'], L['HA_Y'], L['HA_W'], L['HA_H'], fill=PAL['deep'])
    button(img, L['HB_X'], L['HB_Y'], L['HB_W'], L['HB_H'])
    panel(img, L['HR_X'], 74, 470 - L['HR_X'], 126, cut=10)
    for k in range(6): button(img, L['LV_X0'] + k * L['LV_DX'], L['LV_Y'], L['LV_W'], L['LV_H'])
    button(img, L['SS_X'], L['LV_Y'], L['SS_W'], L['LV_H'], cut=10)
    return save_jpg(img, 'bg_heater')

def bg_mode():
    img = base(); topbar(img)
    button(img, L['MB_X'], L['MB_Y'], L['MB_W'], L['MB_H'])
    for k in range(3): panel(img, 10, L['MC_Y0'] + k * L['MC_DY'], 460, L['MC_H'], cut=10)
    for k in range(3): button(img, L['LEAD_X0'] + k * L['LEAD_DX'], L['LEAD_Y'], L['LEAD_W'], L['LEAD_H'])
    return save_jpg(img, 'bg_mode')

def bg_setup():
    img = base()
    for t in range(5): button(img, t * L['TAB_W'] + (2 if t == 0 else 1), 2, L['TAB_W'] - 3, L['TAB_H'] - 4, cut=8)
    panel(img, L['SC_X'], L['SC_Y'], L['SC_W'], L['SC_H'], cut=12, fill=PAL['deep'])
    return save_jpg(img, 'bg_setup')

def bg_saver():
    img = base()
    ys, xs = np.mgrid[0:H, 0:W]
    cx, cy = L['SV_X'] + L['SV_W'] / 2, L['SV_Y'] + L['SV_H'] * 0.42
    d = np.hypot((xs - cx) / 230.0, (ys - cy) / 190.0)
    c0, c1, c2 = np.array(hx('#1d2735'), float), np.array(hx('#121821'), float), np.array(hx('#0a0d12'), float)
    t1 = np.clip(d / 0.55, 0, 1)[..., None]; t2 = np.clip((d - 0.55) / 0.6, 0, 1)[..., None]
    img[:] = np.where(d[..., None] < 0.55, c0 * (1 - t1) + c1 * t1, c1 * (1 - t2) + c2 * t2)
    return save_jpg(img, 'bg_saver')

# ------------------------------------------------------------------ fonts
TTF = {w: str(pathlib.Path(__file__).resolve().parent / f'ChakraPetch-{w}.ttf') for w in (500, 600, 700)}
FONTS = [  # name, weight, px, tracking, chars
    ('f_lbl', 600, 11, 2, ASCII),
    ('f_s', 500, 13, 0, ASCII),
    ('f_sb', 600, 13, 1, ASCII),
    ('f_m', 600, 16, 0, ASCII),
    ('f_l', 600, 21, 1, ASCII),
    ('f_xl', 600, 28, 0, ASCII),
    ('f_big', 600, 66, 0, ' 0123456789-.°FC:'),
]

# ------------------------------------------------------------------ preview (same fonts / coordinates the firmware uses)
def preview_home(bg, lit, room_f=63, sp_f=68):
    im = bg.copy()
    a_room = ang(room_f)
    # reveal the lit ring up to the room temperature
    ys, xs = np.mgrid[0:H, 0:W]
    a = (np.degrees(np.arctan2(ys + 0.5 - L['DIAL_CY'], xs + 0.5 - L['DIAL_CX'])) - L['DIAL_A0']) % 360 + L['DIAL_A0']
    rr = np.hypot(xs + 0.5 - L['DIAL_CX'], ys + 0.5 - L['DIAL_CY'])
    m = (a <= a_room) & (rr >= L['DIAL_R'] - 22) & (rr <= L['DIAL_R'] + 22)
    arr = np.asarray(im).copy(); arr[m] = np.asarray(lit)[m]; im = Image.fromarray(arr)
    d = ImageDraw.Draw(im)
    F = lambda w, px: ImageFont.truetype(TTF[w], px)
    cx, cy, r = L['DIAL_CX'], L['DIAL_CY'], L['DIAL_R']
    for v in range(40, 91, 2):
        aa = math.radians(ang(v)); major = v % 10 == 0
        r0, r1 = (r - 21, r - 9) if major else (r - 15, r - 9)
        d.line([(cx + r0 * math.cos(aa), cy + r0 * math.sin(aa)), (cx + r1 * math.cos(aa), cy + r1 * math.sin(aa))],
               fill=hx(PAL['dim'] if major else PAL['faint']), width=2 if major else 1)
        if major:
            rl = r - 33
            d.text((cx + rl * math.cos(aa), cy + rl * math.sin(aa)), str(v), font=F(600, 11), fill=hx(PAL['dim']), anchor='mm')
    sa = math.radians(ang(sp_f))
    tip = (cx + (r + 8) * math.cos(sa), cy + (r + 8) * math.sin(sa))
    b1 = (cx + (r + 20) * math.cos(sa - 0.07), cy + (r + 20) * math.sin(sa - 0.07))
    b2 = (cx + (r + 20) * math.cos(sa + 0.07), cy + (r + 20) * math.sin(sa + 0.07))
    d.polygon([tip, b1, b2], fill=hx(PAL['amber']))
    d.text((cx, cy - 6), str(room_f), font=F(600, 66), fill=hx(PAL['ink']), anchor='mm')
    d.text((cx + 40, cy - 30), '°F', font=F(600, 16), fill=hx(PAL['muted']), anchor='lm')
    d.text((cx, cy + 36), 'R O O M', font=F(600, 11), fill=hx(PAL['dim']), anchor='mm')
    d.text((cx, L['SP_Y'] + 10), 'S E T P O I N T', font=F(600, 11), fill=hx(PAL['dim']), anchor='mm')
    d.text((cx, L['SP_Y'] + 32), f'{sp_f}°F', font=F(600, 21), fill=hx(PAL['peach']), anchor='mm')
    for x, s in ((L['SPM_X'], '−'), (L['SPP_X'], '+')):
        d.text((x + L['SP_W'] / 2, L['SP_Y'] + L['SP_H'] / 2), s, font=F(600, 28), fill=hx(PAL['soft']), anchor='mm')
    d.text((12, 15), 'SHED MASTER', font=F(600, 13), fill=hx(PAL['ink']), anchor='lm')
    d.text((470, 15), '6:05', font=F(600, 16), fill=hx(PAL['ink']), anchor='rm')
    d.text((420, 15), '12.7 V', font=F(500, 13), fill=hx(PAL['muted']), anchor='rm')
    pill = 'THERMOSTAT  ·  HOLDING 68°F'
    f = F(600, 11); tw = d.textlength(pill, font=f)
    px0 = 236 - tw / 2 - 12
    d.polygon(chamf_poly(px0, 6, tw + 24, 19, 6), outline=hx(PAL['cyan']))
    d.text((236, 15), pill, font=f, fill=hx(PAL['cyan']), anchor='mm')
    for i, (y, st, col, sub) in enumerate(((L['H1_Y'], 'RUNNING', PAL['green'], 'chamber 412°F'), (L['H2_Y'], 'OFF', PAL['dim'], 'rested 2 h'))):
        d.text((344, y + 14), f'HEATER {i + 1}', font=F(600, 13), fill=hx(PAL['ink']), anchor='lm')
        d.text((344, y + 32), st, font=F(600, 13), fill=hx(col), anchor='lm')
        d.text((344, y + 49), sub, font=F(500, 13), fill=hx(PAL['dim']), anchor='lm')
        if i == 0:
            d.text((462, y + 14), 'LEADS', font=F(600, 11), fill=hx(PAL['cyan']), anchor='rm')
            for k in range(6):
                d.rectangle([416 + k * 8, y + 28, 421 + k * 8, y + 36], fill=hx(PAL['amber'] if k < 4 else PAL['faint']))
    for x, s in ((L['ON_X'], 'ON'), (L['OFF_X'], 'OFF')):
        d.text((x + L['ONOFF_W'] / 2, L['ONOFF_Y'] + 42), s, font=F(600, 16), fill=hx(PAL['ink']), anchor='mm')
    for x, s in ((L['MODE_X'], 'MODE'), (L['SET_X'], 'SETUP')):
        d.text((x + L['MS_W'] / 2, L['MS_Y'] + 50), s, font=F(600, 13), fill=hx(PAL['ink']), anchor='mm')
    return im

if __name__ == '__main__':
    bh, bhl = bg_home(); bg_heater(); bg_mode(); bg_setup(); bg_saver()
    # icons
    ic = asyncio.run(iconmod.render())
    # paint icons on the preview for a look
    pv = preview_home(bh, bhl)
    def put(im, name, x, y, col):
        m = ic[name]; layer = Image.new('RGB', m.size, hx(col)); im.paste(layer, (x, y), m)
    put(pv, 'flame1', 312, L['H1_Y'] + 19, PAL['amber']); put(pv, 'fan0', 312, L['H2_Y'] + 19, PAL['dim'])
    put(pv, 'power', L['ON_X'] + 28, L['ONOFF_Y'] + 9, PAL['green']); put(pv, 'power', L['OFF_X'] + 28, L['ONOFF_Y'] + 9, PAL['dim'])
    put(pv, 'sliders', L['MODE_X'] + 28, L['MS_Y'] + 12, PAL['soft']); put(pv, 'gear', L['SET_X'] + 28, L['MS_Y'] + 12, PAL['soft'])
    pv.save(OUT / 'preview_home.png')
    pv.resize((960, 640), Image.LANCZOS).save(OUT / 'preview_home_2x.png')
    print('ok')
