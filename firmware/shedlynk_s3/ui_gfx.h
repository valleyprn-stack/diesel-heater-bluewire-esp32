// ============================================================================
//  SHEDLYNK - drawing layer: fonts, colours, backgrounds, icons, the lit dial,
//  and the push that only sends what changed on the glass.
//  (device build only)
// ============================================================================
#pragma once
#include "board_es3c40p.h"
#include "ui_layout.h"
#include "ui_fonts.h"
#include "ui_icons.h"
#include "ui_bgs.h"
#include <SD_MMC.h>

#define SCR_W 480
#define SCR_H 320

// ---- colours (uint16_t so the library reads them as RGB565) ----
static constexpr uint16_t C_BG = PAL_BG, C_DEEP = PAL_DEEP, C_BORDER = PAL_BORDER, C_TRACK = PAL_TRACK, C_BTN = PAL_BTN,
    C_FAINT = PAL_FAINT, C_DIM = PAL_DIM, C_MUTED = PAL_MUTED, C_SOFT = PAL_SOFT, C_INK = PAL_INK, C_AMBER = PAL_AMBER,
    C_PEACH = PAL_PEACH, C_ORANGE = PAL_ORANGE, C_RED = PAL_RED, C_CYAN = PAL_CYAN, C_GREEN = PAL_GREEN, C_STEEL = PAL_STEEL;

// ---- hardware + the picture in memory ----
LGFX *tft = nullptr;
LGFX_Sprite *canvas = nullptr;           // what the next frame looks like
uint16_t *glass = nullptr;               // what is on the panel right now (to send only the changes)
lgfx::LovyanGFX *g = nullptr;            // what we draw on (canvas, or the panel if PSRAM is missing)
bool smForcePush = true;

// ---- fonts: Chakra Petch, anti-aliased ----
static lgfx::PointerWrapper fwLbl(VLW_f_lbl, sizeof(VLW_f_lbl)), fwS(VLW_f_s, sizeof(VLW_f_s)), fwSb(VLW_f_sb, sizeof(VLW_f_sb)),
    fwM(VLW_f_m, sizeof(VLW_f_m)), fwL(VLW_f_l, sizeof(VLW_f_l)), fwXl(VLW_f_xl, sizeof(VLW_f_xl)), fwBig(VLW_f_big, sizeof(VLW_f_big)), fwHuge(VLW_f_huge, sizeof(VLW_f_huge));
static lgfx::VLWfont FN_LBL, FN_S, FN_SB, FN_M, FN_L, FN_XL, FN_BIG, FN_HUGE;
#define F_LBL (&FN_LBL)
#define F_S   (&FN_S)
#define F_SB  (&FN_SB)
#define F_M   (&FN_M)
#define F_L   (&FN_L)
#define F_XL  (&FN_XL)
#define F_BIG (&FN_BIG)
#define F_HUGE (&FN_HUGE)                 // digits only, ~150 px (BIG TEMP saver)
bool fontsOk = false;
void fontsBegin() {
    fontsOk = FN_LBL.loadFont(&fwLbl) & FN_S.loadFont(&fwS) & FN_SB.loadFont(&fwSb) & FN_M.loadFont(&fwM) &
              FN_L.loadFont(&fwL) & FN_XL.loadFont(&fwXl) & FN_BIG.loadFont(&fwBig) & FN_HUGE.loadFont(&fwHuge);
}

typedef lgfx::textdatum_t TD;
#define TL TD::top_left
#define TR TD::top_right
#define TC TD::top_center
#define MC TD::middle_center
#define ML TD::middle_left
#define MR TD::middle_right
#define BC TD::baseline_center

void upperAscii(String &s) { for (unsigned i = 0; i < s.length(); i++) { char c = s[i]; if (c >= 'a' && c <= 'z') s.setCharAt(i, c - 32); } }
int tw(const lgfx::IFont *f, const String &s) { g->setFont(f); return g->textWidth(s.c_str()); }
// text that is cut to fit maxW (0 = don't cut); blends with what's under it
void txt(const lgfx::IFont *f, const String &s, int x, int y, TD datum, uint16_t fg, int maxW = 0) {
    g->setFont(f); g->setTextDatum(datum); g->setTextColor(fg);
    if (maxW > 0 && g->textWidth(s.c_str()) > maxW) {
        String t = s;
        while (t.length() > 1 && g->textWidth((t + "..").c_str()) > maxW) t.remove(t.length() - 1);
        g->drawString((t + "..").c_str(), x, y);
    } else g->drawString(s.c_str(), x, y);
}
// up to 'lines' lines inside maxW, word-wrapped; returns lines used
int txtWrap(const lgfx::IFont *f, const String &s, int x, int y, int lineH, uint16_t fg, int maxW, int lines) {
    g->setFont(f); String rest = s; rest.trim(); int used = 0;
    while (rest.length() && used < lines) {
        int cut = rest.length();
        while (cut > 0 && g->textWidth(rest.substring(0, cut).c_str()) > maxW) {
            int sp = rest.lastIndexOf(' ', cut - 1); cut = sp > 0 ? sp : cut - 1;
        }
        if (cut <= 0) cut = 1;
        String line = rest.substring(0, cut); rest = rest.substring(cut); rest.trim();
        if (used == lines - 1 && rest.length()) { txt(f, line + " " + rest, x, y + used * lineH, ML, fg, maxW); return lines; }
        txt(f, line, x, y + used * lineH, ML, fg);
        used++;
    }
    return used;
}

// ---- direct pixel work on the canvas (the library keeps RGB565 byte-swapped in a sprite) ----
static inline uint16_t sw16(uint16_t v) { return (v >> 8) | (v << 8); }
static inline uint16_t mix565(uint16_t a, uint16_t b, uint8_t t) {     // t = 0 -> a, 255 -> b
    uint32_t ra = a >> 11, ga = (a >> 5) & 63, ba = a & 31, rb = b >> 11, gb = (b >> 5) & 63, bb = b & 31;
    uint32_t r = (ra * (255 - t) + rb * t + 127) / 255, gg = (ga * (255 - t) + gb * t + 127) / 255, bl = (ba * (255 - t) + bb * t + 127) / 255;
    return (r << 11) | (gg << 5) | bl;
}
uint16_t *cbuf() { return canvas ? (uint16_t *)canvas->getBuffer() : nullptr; }
// an icon mask painted in one colour
void icon(const IconMask &m, int x, int y, uint16_t col) {
    uint16_t *b = cbuf();
    if (!b) return;
    for (int j = 0; j < m.h; j++) {
        int yy = y + j; if (yy < 0 || yy >= SCR_H) continue;
        for (int i = 0; i < m.w; i++) {
            int xx = x + i; if (xx < 0 || xx >= SCR_W) continue;
            uint8_t a = pgm_read_byte(m.a + j * m.w + i); if (!a) continue;
            uint16_t &p = b[yy * SCR_W + xx];
            p = sw16(a == 255 ? col : mix565(sw16(p), col, a));
        }
    }
}
// chamfered shape (top-left and bottom-right corners cut, like the design's panels)
static inline bool inChamf(int x, int y, int w, int h, int c, int px, int py) {
    int dx = px - x, dy = py - y;
    if (dx < 0 || dy < 0 || dx >= w || dy >= h) return false;
    if (dx + dy < c) return false;                         // top-left cut
    if ((w - 1 - dx) + (h - 1 - dy) < c) return false;     // bottom-right cut
    return true;
}
void chamfTint(int x, int y, int w, int h, int c, uint16_t col, uint8_t alpha) {
    uint16_t *b = cbuf();
    if (!b) { g->fillRect(x, y, w, h, col); return; }
    for (int py = max(0, y); py < min(SCR_H, y + h); py++)
        for (int px = max(0, x); px < min(SCR_W, x + w); px++)
            if (inChamf(x, y, w, h, c, px, py)) { uint16_t &p = b[py * SCR_W + px]; p = sw16(mix565(sw16(p), col, alpha)); }
}
void chamfLine(int x, int y, int w, int h, int c, uint16_t col) {
    g->drawFastHLine(x + c, y, w - c, col); g->drawFastVLine(x + w - 1, y, h - c, col);
    g->drawLine(x + w - 1, y + h - c, x + w - c, y + h - 1, col);
    g->drawFastHLine(x, y + h - 1, w - c, col); g->drawFastVLine(x, y + c, h - c, col);
    g->drawLine(x, y + c, x + c, y, col);
}
// a lit control: soft tint + coloured edge
void lit(int x, int y, int w, int h, int c, uint16_t col, uint8_t alpha = 46) { chamfTint(x, y, w, h, c, col, alpha); chamfLine(x, y, w, h, c, col); }
void darken(int x, int y, int w, int h, uint8_t alpha) { chamfTint(x, y, w, h, 0, C_BG, alpha); }

// ---- the card's folder: /shedlynk (a card from before the rename has /shedmaster: it gets renamed) ----
char cardRoot[16] = "/shedlynk";
void cardMigrate() {
    if (SD_MMC.exists("/shedlynk")) { strcpy(cardRoot, "/shedlynk"); return; }
    if (SD_MMC.exists("/shedmaster")) strcpy(cardRoot, SD_MMC.rename("/shedmaster", "/shedlynk") ? "/shedlynk" : "/shedmaster");
}
// ---- backgrounds: decoded once into memory; /shedlynk/theme/<name>.jpg on the card replaces one ----
enum { BG_HOME, BG_LIT, BG_HEATER, BG_MODE, BG_SETUP, BG_SAVER, BG_N };
LGFX_Sprite *bgs[BG_N] = {};
const char *const BG_NAME[BG_N] = { "bg_home", "bg_home_lit", "bg_heater", "bg_mode", "bg_setup", "bg_saver" };
bool smSdOk = false; uint8_t smSdType = 0; uint64_t smSdMB = 0;
uint8_t themeFromCard = 0;
bool loadBg(int i) {
    static const uint8_t *const data[BG_N] = { JPG_bg_home, JPG_bg_home_lit, JPG_bg_heater, JPG_bg_mode, JPG_bg_setup, JPG_bg_saver };
    static const size_t len[BG_N] = { sizeof(JPG_bg_home), sizeof(JPG_bg_home_lit), sizeof(JPG_bg_heater), sizeof(JPG_bg_mode), sizeof(JPG_bg_setup), sizeof(JPG_bg_saver) };
    if (!bgs[i]) {
        bgs[i] = new LGFX_Sprite(tft); bgs[i]->setPsram(true); bgs[i]->setColorDepth(16);
        if (!bgs[i]->createSprite(SCR_W, SCR_H)) { delete bgs[i]; bgs[i] = nullptr; return false; }
    }
    bgs[i]->fillScreen(C_BG);
    if (smSdOk) {
        String p = String(cardRoot) + "/theme/" + BG_NAME[i] + ".jpg";
        File f = SD_MMC.open(p, FILE_READ);
        if (f && f.size() > 0 && f.size() < 600000) {
            size_t n = f.size(); uint8_t *buf = (uint8_t *)ps_malloc(n);
            if (buf && f.read(buf, n) == n && bgs[i]->drawJpg(buf, n, 0, 0)) { free(buf); f.close(); themeFromCard |= 1 << i; return true; }
            if (buf) free(buf);
        }
        if (f) f.close();
    }
    return bgs[i]->drawJpg(data[i], len[i], 0, 0);
}
void bgCopy(int i) {
    if (canvas && bgs[i]) memcpy(canvas->getBuffer(), bgs[i]->getBuffer(), SCR_W * SCR_H * 2);
    else g->fillScreen(C_BG);
}

// ---- the dial: every pixel of the ring keeps its angle; a frame copies the lit layer up to the room temperature ----
uint32_t *dialIdx = nullptr; int16_t *dialAng = nullptr; int dialN = 0;      // angle in 0.1 deg from the dial's start
void dialBegin() {
    const int r0 = DIAL_R - 22, r1 = DIAL_R + 22;
    int cap = (int)(3.1416f * (r1 * r1 - r0 * r0)) + 64;
    dialIdx = (uint32_t *)ps_malloc(cap * 4); dialAng = (int16_t *)ps_malloc(cap * 2);
    if (!dialIdx || !dialAng) return;
    for (int y = DIAL_CY - r1; y <= DIAL_CY + r1; y++) for (int x = DIAL_CX - r1; x <= DIAL_CX + r1; x++) {
        if (x < 0 || y < 0 || x >= SCR_W || y >= SCR_H) continue;
        float dx = x + 0.5f - DIAL_CX, dy = y + 0.5f - DIAL_CY, rr = sqrtf(dx * dx + dy * dy);
        if (rr < r0 || rr > r1 || dialN >= cap) continue;
        float a = atan2f(dy, dx) * 57.29578f - DIAL_A0;
        while (a < 0) a += 360; while (a >= 360) a -= 360;
        if (a > DIAL_SPAN + (360 - DIAL_SPAN) / 2) a -= 360;               // the glow just before the start
        dialIdx[dialN] = y * SCR_W + x; dialAng[dialN] = (int16_t)(a * 10); dialN++;
    }
}
float dialAngleOfF(float f) { float t = (f - DIAL_LO_F) / (DIAL_HI_F - DIAL_LO_F); return DIAL_SPAN * (t < 0 ? 0 : t > 1 ? 1 : t); }
void dialReveal(float uptoF) {
    uint16_t *b = cbuf(); if (!b || !bgs[BG_LIT] || !dialIdx) return;
    const uint16_t *l = (const uint16_t *)bgs[BG_LIT]->getBuffer();
    int lim = (int)(dialAngleOfF(uptoF) * 10);
    for (int i = 0; i < dialN; i++) if (dialAng[i] <= lim) b[dialIdx[i]] = l[dialIdx[i]];
}
void dialPolar(float relDeg, float r, float &x, float &y) { float a = (DIAL_A0 + relDeg) * 0.0174533f; x = DIAL_CX + r * cosf(a); y = DIAL_CY + r * sinf(a); }

// ---- send only what changed: compare with what's on the glass in bands of 16 rows ----
uint32_t smPushes = 0, smPushedPx = 0;
void smPush() {
    if (!canvas) return;
    uint32_t *cur = (uint32_t *)canvas->getBuffer();
    if (smForcePush || !glass) {
        canvas->pushSprite(0, 0);
        if (glass) memcpy(glass, cur, SCR_W * SCR_H * 2);
        smForcePush = false; smPushes++; smPushedPx += SCR_W * SCR_H; return;
    }
    uint32_t *prv = (uint32_t *)glass; const int WW = SCR_W / 2;
    for (int b = 0; b < SCR_H; b += 16) {
        int x0 = WW, x1 = -1, hh = min(16, SCR_H - b);
        for (int y = b; y < b + hh; y++) {
            const uint32_t *c = cur + y * WW, *p = prv + y * WW;
            int i = 0; while (i < x0 && c[i] == p[i]) i++;
            if (i < x0) x0 = i;
            int j = WW - 1; while (j > x1 && c[j] == p[j]) j--;
            if (j > x1) x1 = j;
        }
        if (x1 < x0) continue;
        tft->setClipRect(x0 * 2, b, (x1 - x0 + 1) * 2, hh); canvas->pushSprite(0, 0); tft->clearClipRect();
        for (int y = b; y < b + hh; y++) memcpy(prv + y * WW + x0, cur + y * WW + x0, (x1 - x0 + 1) * 4);
        smPushes++; smPushedPx += (x1 - x0 + 1) * 2 * hh;
    }
}

bool gfxBegin(bool invert, bool swapRB, uint8_t toff, uint8_t rot, uint8_t bl) {
    tft = new LGFX(invert, swapRB, toff);
    tft->init(); tft->setRotation(rot); tft->setBrightness(bl);
    tft->fillScreen(C_BG);
    canvas = new LGFX_Sprite(tft);
    canvas->setPsram(true); canvas->setColorDepth(16);
    if (!canvas->createSprite(SCR_W, SCR_H)) { delete canvas; canvas = nullptr; g = tft; }
    else { g = canvas; glass = (uint16_t *)ps_malloc(SCR_W * SCR_H * 2); }
    fontsBegin();
    return canvas != nullptr;
}
