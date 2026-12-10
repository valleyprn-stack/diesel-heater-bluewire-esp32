// ============================================================================
//  SHEDLYNK - the JR's logo savers: PIXEL FIRE, SHARP FIRE, THERMAL CAM, NEON SIGN, FLAME JOB
//  (v1.3.7, Nov 24 2026 - ported from the browser preview JR picked them from)
//
//  Pure pixel work on a 480 x 320 RGB565 frame, byte-swapped the way the canvas keeps it, so the
//  PC test builds it too. ui.h says what the heaters are doing (lf::In), calls lf::step() and
//  lf::render(), then puts its few words on top.
//  How it behaves: snow and snow caps when everything is off; the glow plug lights a small yellow
//  fire at the shield's point; the fire climbs the logo with the chamber temperature until the whole
//  logo is burning; on shut-down it dies back down to the point, then the snow comes back.
// ============================================================================
#pragma once
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "logo_jrs.h"
#ifndef LF_ALLOC
#define LF_ALLOC(n) malloc(n)
#endif

namespace lf {
const int W = 480, H = 320, LW = LOGO_W, LH = LOGO_H, LX = 114, LY = 84;
enum { PIXEL, SHARP, IR, NEON, JOB, NSTYLE };
struct In { float target = 0; bool glow = false, cooling = false, off = true; float chamberC = NAN; };

float Id = 0, cov = 0, sA = 1, capA = 1, glowA = 0, room = 0, T = 0, simAcc = 0; bool cooling = false, ready = false, offNow = true;
uint32_t rng = 0x9E3779B9u;
static inline uint32_t rnd() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }
static inline float frand() { return (rnd() >> 8) * (1.0f / 16777216.0f); }
static inline float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static inline int clampi(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }
static inline float smooth(float a, float b, float x) { x = clampf((x - a) / (b - a), 0, 1); return x * x * (3 - 2 * x); }
static inline uint16_t px(int r, int g, int b) {
    r = clampi(r); g = clampi(g); b = clampi(b);
    uint16_t v = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3); return (uint16_t)((v >> 8) | (v << 8));
}
static inline void unpx(uint16_t p, int &r, int &g, int &b) { uint16_t v = (uint16_t)((p >> 8) | (p << 8)); r = (v >> 8) & 0xF8; g = (v >> 3) & 0xFC; b = (v << 3) & 0xF8; }
static inline void blend(uint16_t &p, int r, int g, int b, int a) {    // a 0..256
    if (a <= 0) return; int pr, pg, pb; unpx(p, pr, pg, pb);
    p = px(pr + (((r - pr) * a) >> 8), pg + (((g - pg) * a) >> 8), pb + (((b - pb) * a) >> 8));
}
static inline void addc(uint16_t &p, int r, int g, int b) { int pr, pg, pb; unpx(p, pr, pg, pb); p = px(pr + r, pg + g, pb + b); }

// ---- palettes: 256 steps each, r g b ----
struct Stop { float t; uint8_t r, g, b; };
static void ramp(const Stop *s, int n, float t, int &r, int &g, int &b) {
    int j = 0; while (j < n - 2 && t > s[j + 1].t) j++;
    float k = clampf((t - s[j].t) / (s[j + 1].t - s[j].t), 0, 1);
    r = (int)(s[j].r + (s[j + 1].r - s[j].r) * k + .5f); g = (int)(s[j].g + (s[j + 1].g - s[j].g) * k + .5f); b = (int)(s[j].b + (s[j + 1].b - s[j].b) * k + .5f);
}
static const Stop P_FIRE[] = { {0, 0, 0, 0}, {.18f, 70, 8, 4}, {.35f, 170, 35, 8}, {.5f, 225, 85, 12}, {.65f, 245, 140, 25}, {.8f, 252, 200, 60}, {.92f, 255, 240, 150}, {1, 255, 255, 235} };
static const Stop P_IRON[] = { {0, 0, 0, 8}, {.12f, 25, 0, 70}, {.28f, 95, 0, 140}, {.42f, 170, 15, 130}, {.56f, 225, 55, 60}, {.7f, 250, 125, 10}, {.84f, 255, 195, 40}, {.95f, 255, 240, 140}, {1, 255, 255, 235} };
static const Stop P_NEON[] = { {0, 70, 150, 255}, {.3f, 160, 80, 255}, {.55f, 255, 60, 170}, {.8f, 255, 70, 35}, {1, 255, 150, 40} };
uint8_t PL[768], SL[768], IL[768];      // pixel fire (37 bands), smooth fire, infrared

// ---- the logo ----
uint8_t *cls = nullptr;                 // 0 outside, 1 the shield, 2 the cut-outs (letters, inner ring, chevron)
static inline int C(int x, int y) { return (x < 0 || y < 0 || x >= LW || y >= LH) ? 0 : cls[y * LW + x]; }

// ---- the fire grids (falling-heat fire, seeded from the logo) ----
struct Grid {
    int cell = 0, gw = 0, gh = 0, n = 0, nseed = 0, nring = 0;
    uint8_t *heat = nullptr, *ink = nullptr, *cap = nullptr, *edge = nullptr, *tmp = nullptr, *tmp2 = nullptr;
    float *rowB = nullptr, *nz = nullptr, *lt = nullptr; uint8_t *ta = nullptr; int32_t *inkI = nullptr; int nink = 0;
    int32_t *seed = nullptr, *ring = nullptr;
};
Grid GP, GS, GI;                        // pixel (3 px cells), sharp and infrared (2 px cells)
static bool mkGrid(Grid &g, int cell) {
    g.cell = cell; g.gw = (W + cell - 1) / cell; g.gh = (H + cell - 1) / cell; g.n = g.gw * g.gh;
    g.heat = (uint8_t *)LF_ALLOC(g.n); g.ink = (uint8_t *)LF_ALLOC(g.n); g.cap = (uint8_t *)LF_ALLOC(g.n); g.edge = (uint8_t *)LF_ALLOC(g.n);
    g.rowB = (float *)LF_ALLOC(g.gh * sizeof(float)); g.nz = (float *)LF_ALLOC(g.gw * sizeof(float));
    if (!g.heat || !g.ink || !g.cap || !g.edge || !g.rowB || !g.nz) return false;
    memset(g.heat, 0, g.n); memset(g.cap, 0, g.n); memset(g.edge, 0, g.n);
    for (int y = 0; y < g.gh; y++) g.rowB[y] = (LY + LH - (y * cell + cell * .5f)) / (float)LH;
    for (int y = 0; y < g.gh; y++) for (int x = 0; x < g.gw; x++)
        g.ink[y * g.gw + x] = C((int)floorf(x * cell + cell * .5f - LX), (int)floorf(y * cell + cell * .5f - LY)) == 1;
    for (int pass = 0; pass < 2; pass++) {
        g.nseed = 0;
        for (int y = 1; y < g.gh - 1; y++) for (int x = 1; x < g.gw - 1; x++) {
            int i = y * g.gw + x; if (!g.ink[i]) continue;
            bool up = !g.ink[i - g.gw];
            if (up || !g.ink[i + g.gw] || !g.ink[i - 1] || !g.ink[i + 1]) {
                if (pass) { g.seed[g.nseed] = i | (up ? (1 << 30) : 0); g.edge[i] = 1; if (up) g.cap[i - g.gw] = 1; }
                g.nseed++;
            }
        }
        if (!pass) { g.seed = (int32_t *)LF_ALLOC((g.nseed + 1) * 4); if (!g.seed) return false; }
    }
    return true;
}
// SHARP: a ring of seeds 2-6 cells outside the shield, so the flames build a bigger shield round the logo
static bool mkRing(Grid &g) {
    uint8_t *d = (uint8_t *)LF_ALLOC(g.n); int32_t *q = (int32_t *)LF_ALLOC(g.n * 4), *nq = (int32_t *)LF_ALLOC(g.n * 4);
    if (!d || !q || !nq) { free(d); free(q); free(nq); return false; }
    int nqn = 0, qn = 0; memset(d, 99, g.n);
    for (int i = 0; i < g.n; i++) if (C((i % g.gw) * g.cell + 1 - LX, (i / g.gw) * g.cell + 1 - LY) != 0) { d[i] = 0; q[qn++] = i; }
    for (int k = 1; k <= 6; k++) {
        nqn = 0;
        for (int j = 0; j < qn; j++) {
            int i = q[j], x = i % g.gw, nb[4] = { x > 0 ? i - 1 : -1, x < g.gw - 1 ? i + 1 : -1, i - g.gw, i + g.gw };
            for (int m = 0; m < 4; m++) { int t = nb[m]; if (t >= 0 && t < g.n && d[t] > k) { d[t] = k; nq[nqn++] = t; } }
        }
        memcpy(q, nq, nqn * 4); qn = nqn;
    }
    g.nring = 0; for (int i = 0; i < g.n; i++) if (d[i] >= 2 && d[i] <= 6) g.nring++;
    g.ring = (int32_t *)LF_ALLOC(g.nring * 4 + 4);
    if (g.ring) { int k = 0; for (int i = 0; i < g.n; i++) if (d[i] >= 2 && d[i] <= 6) g.ring[k++] = i | (d[i] << 24); }
    free(d); free(q); free(nq); return g.ring != nullptr;
}
static void stepGrid(Grid &g) {
    const int gw = g.gw, gh = g.gh; uint8_t *h = g.heat;
    int k = (int)((0.05f - 0.036f * Id) * g.cell * 255); if (k < 1) k = 1;
    float w = sinf(T * 0.4f) * 0.5f; uint32_t aw = (uint32_t)(fabsf(w) * 0.5f * 65536); int wd = w > 0 ? 1 : -1;
    for (int y = 1; y < gh; y++) {                                            // heat rises, drifts, cools
        uint8_t *r = h + y * gw, *u = r - gw;
        for (int x = 0; x < gw; x++) {
            uint32_t q = rnd(); int d = x + (int)(q % 3) - 1; if (((q >> 8) & 0xFFFF) < aw) d += wd;
            d = d < 0 ? 0 : d >= gw ? gw - 1 : d;
            int v = r[x] - (int)((q >> 24) % k); u[d] = v > 0 ? v : 0;
        }
    }
    memset(h + (gh - 1) * gw, 0, gw);
    if (Id <= 0.004f) return;
    for (int x = 0; x < gw; x++) g.nz[x] = sinf(x * g.cell * .12f + T * 1.3f) * .03f + sinf(x * g.cell * .04f - T * .7f) * .03f;
    float sh = (0.68f + 0.32f * Id) * 255;
    for (int j = 0; j < g.nseed; j++) {                                       // the logo's edges feed it, up to the burn line
        int32_t e = g.seed[j]; int i = e & 0xFFFFFF, x = i % gw, y = i / gw;
        if (g.rowB[y] > cov + g.nz[x]) continue;
        int v = (int)(sh * ((e >> 30) ? 1.f : .72f) * (.55f + .45f * frand())); if (v > h[i]) h[i] = v;
    }
    if (g.ring) {
        float rs = (0.6f + 0.35f * Id) * 255, lim = 2 + 4 * Id;
        for (int x = 0; x < gw; x++) g.nz[x] = sinf(x * .25f + T * 1.7f) * .04f + sinf(x * .09f - T) * .04f;
        for (int j = 0; j < g.nring; j++) {
            int32_t e = g.ring[j]; int i = e & 0xFFFFFF, d = e >> 24, x = i % gw;
            if (d > lim || g.rowB[i / gw] > cov + g.nz[x] || (rnd() & 1)) continue;
            int v = (int)(rs * (.45f + .55f * frand()) * (1 - .08f * d)); if (v > h[i]) h[i] = v;
        }
    }
}
// THERMAL: the shield is metal - the flames heat it, the heat spreads through it (more upward),
// it cools slowly to the room; hot air rises off it and off the flames
static void thermStep(Grid &g) {
    const int gw = g.gw, gh = g.gh, n = g.n; const uint8_t *ink = g.ink; float *lt = g.lt; uint8_t *ta = g.ta;
    float amb = .13f + .08f * room, cold = (amb - .06f) * (1 - sA) + .05f * sA;
    for (int j = 0; j < g.nink; j++) {
        int i = g.inkI[j];
        float t = lt[i], hh = g.heat[i] * (.95f / 255);
        if (hh > t) t += (hh - t) * .06f;
        if (glowA > .05f && g.rowB[i / gw] < .07f) t += (.95f * glowA - t) * .1f;
        lt[i] = t + (cold - t) * .003f;
    }
    for (int it = 0; it < 4; it++) for (int j = 0; j < g.nink; j++) {
        int i = g.inkI[j];
        float s = 0, c = 0;
        if (ink[i - 1]) { s += lt[i - 1]; c += 1; } if (ink[i + 1]) { s += lt[i + 1]; c += 1; }
        if (ink[i - gw]) { s += lt[i - gw] * .8f; c += .8f; } if (ink[i + gw]) { s += lt[i + gw] * 1.2f; c += 1.2f; }
        if (c > 0) lt[i] += (s / c - lt[i]) * .5f;
    }
    for (int y = 1; y < gh - 1; y++) for (int x = 1; x < gw - 1; x++) {
        int i = y * gw + x;
        if (ink[i]) { ta[i] = (uint8_t)clampi((int)(lt[i] * 255)); continue; }
        int b = i + gw;
        float v = (ta[b] * .5f + ta[b - 1] * .25f + ta[b + 1] * .25f) * .965f;
        float m = 0; if (ink[i - 1] && lt[i - 1] > m) m = lt[i - 1]; if (ink[i + 1] && lt[i + 1] > m) m = lt[i + 1];
        if (ink[b] && lt[b] > m) m = lt[b]; if (ink[i - gw] && lt[i - gw] > m) m = lt[i - gw];
        m *= 204; if (m > v) v = m;
        float f = g.heat[i] * .9f; if (f > v) v = f;
        ta[i] = (uint8_t)clampi((int)v);
    }
    for (int it = 0; it < 2; it++) for (int i = gw + 1; i < n - gw - 1; i++) {
        if (ink[i]) continue;
        int a = (int)((ta[i - 1] + ta[i + 1] + ta[i - gw] + ta[i + gw]) * .2425f); if (a > ta[i]) ta[i] = (uint8_t)a;
    }
}

// ---- snow, and the snow caps that pile on the shield's top edges ----
struct Flake { float x, y, v, s, r; bool on; };
const int NFLAKE = 80; Flake F[NFLAKE];
int32_t *caps = nullptr; int ncaps = 0;
static void snowStep(float k60) {
    for (int i = 0; i < NFLAKE; i++) {
        Flake &f = F[i];
        f.y += f.v * k60; f.x += sinf(T * .9f + f.s) * .25f * k60;
        if (f.y > H + 3 || C((int)f.x - LX, (int)f.y - LY) == 1 || (Id > .05f && frand() < .02f * k60)) {
            f.y = -3 - frand() * 30; f.x = frand() * W; f.on = frand() < sA;     // landed, melted or fell off: a new one up top
        }
    }
}

// ---- the logo as a raised metal badge: bevelled face + a soft drop shadow ----
const int PAD = 16, BW = LW + 2 * PAD, BH = LH + 2 * PAD;
uint16_t *bev = nullptr; uint8_t *shad = nullptr;
static void boxBlur(float *a, float *t, int w, int h, int r) {          // one pass each way
    for (int y = 0; y < h; y++) { float s = 0; for (int x = -r; x <= r; x++) s += a[y * w + (x < 0 ? 0 : x >= w ? w - 1 : x)];
        for (int x = 0; x < w; x++) { t[y * w + x] = s / (2 * r + 1); int xo = x - r, xi = x + r + 1; s += a[y * w + (xi >= w ? w - 1 : xi)] - a[y * w + (xo < 0 ? 0 : xo)]; } }
    for (int x = 0; x < w; x++) { float s = 0; for (int y = -r; y <= r; y++) s += t[(y < 0 ? 0 : y >= h ? h - 1 : y) * w + x];
        for (int y = 0; y < h; y++) { a[y * w + x] = s / (2 * r + 1); int yo = y - r, yi = y + r + 1; s += t[(yi >= h ? h - 1 : yi) * w + x] - t[(yo < 0 ? 0 : yo) * w + x]; } }
}
static bool mkBadge() {
    bev = (uint16_t *)LF_ALLOC(LW * LH * 2); shad = (uint8_t *)LF_ALLOC(BW * BH);
    float *a = (float *)LF_ALLOC(BW * BH * 4), *t = (float *)LF_ALLOC(BW * BH * 4);
    if (!bev || !shad || !a || !t) { free(a); free(t); return false; }
    for (int y = 0; y < LH; y++) for (int x = 0; x < LW; x++) {
        float s = 0;
        for (int k = 1; k <= 3; k++) { if (C(x - k, y - k) != 1) s += 1.f / k; if (C(x + k, y + k) != 1) s -= 1.f / k; }
        float v = 246 - 40.f * y / LH + s * 30;
        bev[y * LW + x] = px((int)(v - 8), (int)(v - 3), (int)(v + 3));
    }
    for (int y = 0; y < BH; y++) for (int x = 0; x < BW; x++) a[y * BW + x] = C(x - PAD - 3, y - PAD - 6) == 1 ? 1.f : 0.f;
    for (int p = 0; p < 3; p++) boxBlur(a, t, BW, BH, 3);
    for (int i = 0; i < BW * BH; i++) shad[i] = (uint8_t)clampi((int)(a[i] * .9f * 256));
    free(a); free(t); return true;
}

// ---- NEON SIGN: the shield outline and each letter is its own tube, with its own glow ----
const int NP = 24, NW = LW + 2 * NP, NH2 = LH + 2 * NP, NSEG_MAX = 8;
struct Seg { float thr, lv, strike, ph; bool tg; uint8_t *glow; };
Seg SEG[NSEG_MAX]; int nseg = 0; uint8_t *tube = nullptr;               // tube: which segment (1..n) each pixel of the box is, 0 = none
static bool mkNeon() {
    const int N = LW * LH;
    int16_t *lab = (int16_t *)LF_ALLOC(N * 2); int32_t *st = (int32_t *)LF_ALLOC(N * 4);
    tube = (uint8_t *)LF_ALLOC(NW * NH2);
    if (!lab || !st || !tube) { free(lab); free(st); return false; }
    memset(tube, 0, NW * NH2); for (int i = 0; i < N; i++) lab[i] = -1;
    struct Comp { int c; float cx, cy; } cm[16]; int ncm = 0;
    for (int s0 = 0; s0 < N && ncm < 16; s0++) {                           // the cut-outs, one by one
        if (cls[s0] != 2 || lab[s0] >= 0) continue;
        int sp = 0, c = 0; float sx = 0, sy = 0; st[sp++] = s0; lab[s0] = ncm;
        while (sp) {
            int p = st[--sp], x = p % LW, y = p / LW; c++; sx += x; sy += y;
            int nb[4] = { x > 0 ? p - 1 : -1, x < LW - 1 ? p + 1 : -1, p - LW, p + LW };
            for (int m = 0; m < 4; m++) { int q = nb[m]; if (q >= 0 && q < N && cls[q] == 2 && lab[q] < 0) { lab[q] = ncm; st[sp++] = q; } }
        }
        cm[ncm++] = { c, sx / c, sy / c };
    }
    int gap = 0; for (int i = 1; i < ncm; i++) if (cm[i].c > cm[gap].c) gap = i;   // the inner ring: no tube
    int order[NSEG_MAX]; float thr[NSEG_MAX]; nseg = 0;
    int chev = -1; float lowY = LH * .65f;
    for (int i = 0; i < ncm; i++) if (i != gap && cm[i].cy > lowY) { lowY = cm[i].cy; chev = i; }
    if (chev >= 0) { order[nseg] = chev; thr[nseg++] = 0; }
    order[nseg] = -2; thr[nseg++] = chev >= 0 ? .1f : 0;                     // -2 = the shield outline
    int rest[16], nr = 0; for (int i = 0; i < ncm; i++) if (i != gap && i != chev) rest[nr++] = i;
    for (int a = 0; a < nr; a++) for (int b = a + 1; b < nr; b++) if (cm[rest[b]].cx < cm[rest[a]].cx) { int t = rest[a]; rest[a] = rest[b]; rest[b] = t; }
    for (int i = 0; i < nr && nseg < NSEG_MAX; i++) { order[nseg] = rest[i]; thr[nseg++] = .28f + .42f * i / (nr > 1 ? nr - 1 : 1); }
    for (int y = 0; y < LH; y++) for (int x = 0; x < LW; x++) {              // tube = shield within 2 px of an edge
        if (cls[y * LW + x] != 1) continue;
        int hit = -1;
        for (int dy = -2; dy <= 2 && hit == -1; dy++) for (int dx = -2; dx <= 2; dx++) {
            int c = C(x + dx, y + dy);
            if (c == 0) { hit = -2; break; }
            if (c == 2) { int l = lab[(y + dy) * LW + x + dx]; if (l != gap) { hit = l; break; } }
        }
        if (hit == -1) continue;
        for (int s = 0; s < nseg; s++) if (order[s] == hit) { tube[(y + NP) * NW + x + NP] = s + 1; break; }
    }
    free(lab); free(st);
    float *a = (float *)LF_ALLOC(NW * NH2 * 4), *b = (float *)LF_ALLOC(NW * NH2 * 4), *t = (float *)LF_ALLOC(NW * NH2 * 4);
    if (!a || !b || !t) { free(a); free(b); free(t); return false; }
    for (int s = 0; s < nseg; s++) {
        SEG[s] = { thr[s], 0, 0, frand() * 9, false, (uint8_t *)LF_ALLOC(NW * NH2) };
        if (!SEG[s].glow) { free(a); free(b); free(t); return false; }
        for (int i = 0; i < NW * NH2; i++) a[i] = b[i] = tube[i] == s + 1 ? 1.f : 0.f;
        for (int p = 0; p < 3; p++) { boxBlur(a, t, NW, NH2, 7); boxBlur(b, t, NW, NH2, 2); }
        for (int i = 0; i < NW * NH2; i++) SEG[s].glow[i] = (uint8_t)clampi((int)((a[i] * 1.6f + b[i] * 1.1f) * 255));
    }
    free(a); free(b); free(t); return true;
}

// ---- FLAME JOB: hot-rod flame licks behind the shield edges ----
struct Lick { float x, y, side, ph, rowB; };
Lick JA[40]; int nja = 0;
static void mkJob() {
    nja = 0;
    for (int x = LX + 14; x <= LX + LW - 14 && nja < 40; x += 19) JA[nja++] = { (float)x, (float)LY + 6, 0, frand() * 6, 0 };
    for (int y = 26; y < LH - 34 && nja < 38; y += 26) {
        int a = -1, b = -1; for (int x = 0; x < LW; x++) if (cls[y * LW + x]) { if (a < 0) a = x; b = x; }
        JA[nja++] = { (float)(LX + a + 6), (float)(LY + y), -1, frand() * 6, 0 };
        JA[nja++] = { (float)(LX + b - 6), (float)(LY + y), 1, frand() * 6, 0 };
    }
    for (int i = 0; i < nja; i++) JA[i].rowB = (LY + LH - JA[i].y) / LH;
}

// ---- set-up (once; ~1.5 MB of PSRAM) ----
bool init() {
    if (ready) return true;
    cls = (uint8_t *)LF_ALLOC(LW * LH); if (!cls) return false;
    for (int i = 0, p = 0; i < LOGO_RLE_N; i++) { int c = LOGO_RLE[i] >> 6, n = (LOGO_RLE[i] & 63) + 1; memset(cls + p, c, n); p += n; }
    for (int i = 0; i < 256; i++) {
        int r, g, b; float t = i / 255.f;
        ramp(P_FIRE, 8, roundf(t * 36) / 36, r, g, b); PL[i * 3] = r; PL[i * 3 + 1] = g; PL[i * 3 + 2] = b;
        ramp(P_FIRE, 8, t, r, g, b); SL[i * 3] = r; SL[i * 3 + 1] = g; SL[i * 3 + 2] = b;
        ramp(P_IRON, 9, t, r, g, b); IL[i * 3] = r; IL[i * 3 + 1] = g; IL[i * 3 + 2] = b;
    }
    if (!mkGrid(GP, 3) || !mkGrid(GS, 2) || !mkRing(GS) || !mkGrid(GI, 2)) return false;
    GS.tmp = (uint8_t *)LF_ALLOC(GS.n); GS.tmp2 = (uint8_t *)LF_ALLOC(GS.n);
    GI.lt = (float *)LF_ALLOC(GI.n * 4); GI.ta = (uint8_t *)LF_ALLOC(GI.n); GI.tmp = (uint8_t *)LF_ALLOC(GI.n);
    if (!GS.tmp || !GS.tmp2 || !GI.lt || !GI.ta || !GI.tmp) return false;
    GI.nink = 0; for (int i = GI.gw; i < GI.n - GI.gw; i++) if (GI.ink[i]) GI.nink++;
    GI.inkI = (int32_t *)LF_ALLOC(GI.nink * 4 + 4); if (!GI.inkI) return false;
    { int k = 0; for (int i = GI.gw; i < GI.n - GI.gw; i++) if (GI.ink[i]) GI.inkI[k++] = i; }
    for (int i = 0; i < GI.n; i++) GI.lt[i] = .05f; memset(GI.ta, 0, GI.n); memset(GS.tmp2, 0, GS.n);
    ncaps = 0;
    for (int pass = 0; pass < 2; pass++) {
        int k = 0;
        for (int y = 0; y < LH; y++) for (int x = 0; x < LW; x++) {
            if (cls[y * LW + x] != 1 || C(x, y - 1) == 1) continue;
            int hh = 2 + ((x * 7 + y * 3) % 5 == 0 ? 1 : 0) + (sinf(x * .4f) > .6f ? 1 : 0);
            for (int j = 1; j <= hh; j++) { if (C(x, y - j) == 1) break; if (pass) caps[k] = (LY + y - j) * W + LX + x; k++; }
        }
        if (!pass) { ncaps = k; caps = (int32_t *)LF_ALLOC(k * 4 + 4); if (!caps) return false; }
    }
    for (int i = 0; i < NFLAKE; i++) F[i] = { frand() * W, frand() * H, .25f + frand() * .45f, frand() * 6, .8f + frand() * 1.6f, true };
    if (!mkBadge() || !mkNeon()) return false;
    mkJob();
    ready = true; return true;
}

// ---- what the heaters are doing -> how big the fire is ----
static inline float ease(float rate, float k60) { return 1 - powf(1 - rate, k60); }
void reset(const In &in) {                     // the saver just came up: start where the heaters are, no slow build
    Id = in.target; sA = capA = in.off ? 1 : 0; glowA = in.glow ? 1 : 0; cooling = in.cooling; offNow = in.off;
    cov = Id < .004f ? 0 : .05f + .95f * smooth(.08f, .9f, Id);
    if (!ready) return;
    for (int i = 0; i < GI.n; i++) if (GI.ink[i]) GI.lt[i] = (Id > .1f && GI.rowB[i / GI.gw] <= cov) ? .4f + .5f * Id : .05f;
    for (int s = 0; s < nseg; s++) { bool on = !in.off && (SEG[s].thr == 0 ? (in.glow || Id > .05f) : Id >= SEG[s].thr); SEG[s].tg = on; SEG[s].lv = on; SEG[s].strike = 0; }
}
void step(int style, float dt, const In &in) {
    if (dt > .25f) dt = .25f; float k60 = dt * 60;
    T += dt; offNow = in.off;
    float It = in.target, sT = in.off ? 1 : (in.cooling && !isnan(in.chamberC) && in.chamberC < 45) ? .4f : 0;
    Id += (It - Id) * ease(It > Id ? .025f : .02f, k60);
    sA += (sT - sA) * ease(sT > sA ? .006f : .03f, k60);
    capA = in.off ? fminf(1, capA + .0015f * k60) : fmaxf(0, capA - .02f * k60);
    glowA += ((in.glow ? 1 : 0) - glowA) * ease(.05f, k60);
    cooling = in.cooling || (in.off && Id > .01f);
    room = clampf(room + (Id > .2f ? .0006f : -.0004f) * k60, 0, 1);
    cov = Id < .004f ? 0 : .05f + .95f * smooth(.08f, .9f, Id);
    snowStep(k60);
    if (style == NEON) {
        bool hot = !(in.off && Id < .02f);
        for (int s = 0; s < nseg; s++) {
            Seg &g = SEG[s];
            bool on = hot && (g.thr == 0 ? (glowA > .3f || Id > .05f) : Id >= g.thr);
            if (on && !g.tg) { g.tg = true; g.strike = .75f; } else if (!on && g.tg) { g.tg = false; g.strike = .3f; }
            float b = g.tg ? 1.f : 0.f;
            if (g.strike > 0) { g.strike -= dt; b = frand() < .5f ? 1 : .08f; }        // a tube striking: it flickers
            else if (g.tg) b = .9f + .1f * sinf(T * 40 + g.ph) * (Id > .9f ? frand() : .3f);
            g.lv += (b - g.lv) * ease(.6f, k60);
        }
    }
    Grid *g = style == PIXEL ? &GP : style == SHARP ? &GS : style == IR ? &GI : nullptr;
    if (!g) return;
    simAcc += dt; int n = 0;
    while (simAcc >= 1 / 30.f && n < 3) { stepGrid(*g); if (g == &GI) thermStep(GI); simAcc -= 1 / 30.f; n++; }
    if (n == 3) simAcc = 0;
}

// ---- shared drawing ----
uint8_t GLR[1024], GLG[1024], GLB[1024]; float glCy = 0, glInv = 0; bool glOn = false;
static void glowPrep() {                                                  // the fire's glow on the wall, as a table by distance
    glOn = Id > .01f; if (!glOn) return;
    float r1 = 50 + 210 * Id, A = .28f * fminf(1, Id * 2.5f); glCy = LY + LH * (1 - cov * .55f); glInv = 1 / (r1 * r1);
    for (int k = 0; k < 1024; k++) {
        float d = sqrtf(k / 1023.f) * r1, t = clampf((d - 8) / (r1 - 8), 0, 1), a = A * (1 - t);
        GLR[k] = (uint8_t)(255 * a); GLG[k] = (uint8_t)((110 - 40 * t) * a); GLB[k] = (uint8_t)((25 - 15 * t) * a);
    }
}
static inline int glowIdx(int x, float dy2) { if (!glOn) return -1; float dx = x - 240.f, q = (dx * dx + dy2) * glInv; return q >= 1 ? -1 : (int)(q * 1023); }
static void bgGlow(uint16_t *buf) {
    glowPrep();
    for (int y = 0; y < H; y++) { float dy = y - glCy, dy2 = dy * dy; uint16_t *o = buf + y * W;
        for (int x = 0; x < W; x++) { int k = glowIdx(x, dy2); o[x] = k < 0 ? 0 : px(GLR[k], GLG[k], GLB[k]); } }
}
static void tipGlow(uint16_t *buf) {                                      // the glow plug: yellow glow at the shield's point
    if (glowA <= .01f) return;
    float A = .75f * glowA * (.85f + .15f * sinf(T * 7)); const float cx = 240, cy = LY + LH - 10;
    for (int y = (int)cy - 40; y < (int)cy + 40; y++) for (int x = 200; x < 280; x++) {
        if (y < 0 || y >= H) continue;
        float d = sqrtf((x - cx) * (x - cx) + (y - cy) * (y - cy)) / 40; if (d >= 1) continue;
        float a = A * (1 - d); addc(buf[y * W + x], (int)(255 * a), (int)((225 - 55 * d) * a), (int)((130 - 70 * d) * a));
    }
}
static void capsDraw(uint16_t *buf) { if (capA <= .01f) return; int a = (int)(capA * 256); for (int i = 0; i < ncaps; i++) blend(buf[caps[i]], 236, 244, 255, a); }
static void snowSoft(uint16_t *buf) {
    if (sA < .01f) return;
    for (int i = 0; i < NFLAKE; i++) {
        const Flake &f = F[i]; if (!f.on) continue;
        int cx = (int)f.x, cy = (int)f.y; float r2 = f.r * f.r + .5f, in2 = (f.r - .8f) * (f.r - .8f); int a = (int)(.85f * sA * 256);
        for (int dy = -2; dy <= 2; dy++) for (int dx = -2; dx <= 2; dx++) {
            int x = cx + dx, y = cy + dy; float d2 = (float)(dx * dx + dy * dy);
            if (x < 0 || y < 0 || x >= W || y >= H || d2 > r2) continue;
            blend(buf[y * W + x], 238, 244, 255, d2 <= in2 ? a : a / 2);
        }
    }
}
static void snowBlock(uint16_t *buf, int cell, int r, int g, int b, bool big) {
    if (sA < .01f) return; int a = (int)(sA * 256);
    for (int i = 0; i < NFLAKE; i++) {
        const Flake &f = F[i]; if (!f.on) continue;
        int s = big && f.r > 1.6f ? cell * 2 : cell, x0 = ((int)f.x / cell) * cell, y0 = ((int)f.y / cell) * cell;
        for (int y = y0; y < y0 + s; y++) for (int x = x0; x < x0 + s; x++) if (x >= 0 && y >= 0 && x < W && y < H) blend(buf[y * W + x], r, g, b, a);
    }
}
static void badge(uint16_t *buf, bool tint) {                             // the raised shield + its shadow (+ heat tint)
    float yTop = fmaxf(0, LH * (1 - cov) - 30), s = .3f + .6f * Id; bool doT = tint && Id > .01f && cov > 0;
    for (int by = 0; by < BH; by++) {
        int y = LY - PAD + by, ly = by - PAD; if (y < 0 || y >= H) continue;
        int tr = 0, tg = 0, tb = 0, ta = 0;
        if (doT && ly >= yTop && ly < LH) {
            float u = (LH - ly) / (LH - yTop + .001f), a;
            if (u < .6f) { float k = u / .6f; tr = 255; tg = (int)(110 + 50 * k); tb = (int)(25 + 45 * k); a = (.5f - .22f * k) * s; }
            else { float k = (u - .6f) / .4f; tr = 255; tg = (int)(160 + 30 * k); tb = (int)(70 + 50 * k); a = .28f * s * (1 - k); }
            ta = (int)(a * 256);
        }
        for (int bx = 0; bx < BW; bx++) {
            int x = LX - PAD + bx, lx = bx - PAD; uint16_t &p = buf[y * W + x];
            if (C(lx, ly) == 1) { p = bev[ly * LW + lx]; if (ta) blend(p, tr, tg, tb, ta); }
            else { int sh = shad[by * BW + bx]; if (sh) blend(p, 0, 0, 0, sh); }
        }
    }
}

// ---- PIXEL FIRE: 3 px blocks, the logo too ----
static void renderPixel(uint16_t *buf) {
    Grid &g = GP; float fa = .18f + .5f * smooth(.35f, 1, Id);
    for (int gy = 0; gy < g.gh; gy++) for (int gx = 0; gx < g.gw; gx++) {
        int i = gy * g.gw + gx, h = g.heat[i]; float r = PL[h * 3], gg = PL[h * 3 + 1], b = PL[h * 3 + 2];
        if (g.ink[i]) {
            float tt = Id > .01f ? clampf((cov - g.rowB[gy]) * 3, 0, 1) * (.3f + .45f * Id) : 0;
            float lr = 226 + 29 * tt, lg = 232 - 67 * tt, lb = 236 - 151 * tt, a = fa * fminf(1, h / 255.f * 1.2f);
            r = lr + (r - lr) * a; gg = lg + (gg - lg) * a; b = lb + (b - lb) * a;
        } else if (g.cap[i] && capA > 0) { r += (232 - r) * capA; gg += (242 - gg) * capA; b += (255 - b) * capA; }
        uint16_t c = px((int)r, (int)gg, (int)b);
        for (int y = gy * 3; y < gy * 3 + 3 && y < H; y++) for (int x = gx * 3; x < gx * 3 + 3 && x < W; x++) buf[y * W + x] = c;
    }
    snowBlock(buf, 3, 230, 240, 255, false);
}
// ---- SHARP FIRE: the same flames smoothed, round the raised badge (one pass: glow, fire, badge, a film of flame) ----
static void renderSharp(uint16_t *buf) {
    Grid &g = GS; const int gw = g.gw, gh = g.gh;
    for (int i = 1; i < g.n - 1; i++) g.tmp[i] = (uint8_t)((g.heat[i - 1] + 2 * g.heat[i] + g.heat[i + 1]) >> 2);
    for (int i = gw; i < g.n - gw; i++) g.tmp2[i] = (uint8_t)((g.tmp[i - gw] + 2 * g.tmp[i] + g.tmp[i + gw]) >> 2);
    const uint8_t *bl = g.tmp2;
    glowPrep();
    int fa = (int)((.08f + .2f * smooth(.35f, 1, Id)) * 256);
    float yTop = fmaxf(0, LH * (1 - cov) - 30), s = .3f + .6f * Id; bool doT = Id > .01f && cov > 0;
    for (int y = 0; y < H; y++) {
        int gy = y >> 1, gy1 = gy + 1 < gh ? gy + 1 : gy, fy = (y & 1) ? 128 : 0;
        float dy = y - glCy, dy2 = dy * dy;
        int ly = y - LY, by = y - (LY - PAD); bool inB = by >= 0 && by < BH;
        int tr = 0, tg = 0, tb = 0, ta = 0;
        if (doT && ly >= yTop && ly < LH) {
            float u = (LH - ly) / (LH - yTop + .001f), a;
            if (u < .6f) { float k = u / .6f; tr = 255; tg = (int)(110 + 50 * k); tb = (int)(25 + 45 * k); a = (.5f - .22f * k) * s; }
            else { float k = (u - .6f) / .4f; tr = 255; tg = (int)(160 + 30 * k); tb = (int)(70 + 50 * k); a = .28f * s * (1 - k); }
            ta = (int)(a * 256);
        }
        const uint8_t *r0 = bl + gy * gw, *r1 = bl + gy1 * gw; uint16_t *o = buf + y * W;
        for (int x = 0; x < W; x++) {
            int r = 0, gg = 0, b = 0, k = glowIdx(x, dy2); if (k >= 0) { r = GLR[k]; gg = GLG[k]; b = GLB[k]; }
            int gx = x >> 1, gx1 = gx + 1 < gw ? gx + 1 : gx, fx = (x & 1) ? 128 : 0;
            int f = ((r0[gx] * (256 - fx) + r0[gx1] * fx) * (256 - fy) + (r1[gx] * (256 - fx) + r1[gx1] * fx) * fy) >> 16;
            int a = f * 480 / 255; if (a > 256) a = 256;
            const uint8_t *c = SL + f * 3;
            if (f) { r += ((c[0] - r) * a) >> 8; gg += ((c[1] - gg) * a) >> 8; b += ((c[2] - b) * a) >> 8; }
            int bx = x - (LX - PAD);
            if (inB && bx >= 0 && bx < BW) {
                int lx = bx - PAD;
                if (C(lx, ly) == 1) { unpx(bev[ly * LW + lx], r, gg, b); if (ta) { r += ((tr - r) * ta) >> 8; gg += ((tg - gg) * ta) >> 8; b += ((tb - b) * ta) >> 8; } }
                else { int sh = 256 - shad[by * BW + bx]; r = (r * sh) >> 8; gg = (gg * sh) >> 8; b = (b * sh) >> 8; }
            }
            if (f) { int a2 = (a * fa) >> 8; r += ((c[0] - r) * a2) >> 8; gg += ((c[1] - gg) * a2) >> 8; b += ((c[2] - b) * a2) >> 8; }
            o[x] = px(r, gg, b);
        }
    }
    capsDraw(buf); tipGlow(buf); snowSoft(buf);
}
// ---- THERMAL CAM: heat seen through an infrared camera ----
static void renderIR(uint16_t *buf) {
    Grid &g = GI; float fa = .18f + .5f * smooth(.35f, 1, Id), amb = .13f + .08f * room;
    for (int i = 0; i < g.n; i++) {
        float h = g.heat[i] / 255.f, v;
        if (g.ink[i]) v = fmaxf(g.lt[i], h * .85f * (fa + .2f));
        else v = fmaxf(fmaxf(amb + (frand() - .5f) * .02f, h * .97f), g.ta[i] / 255.f);
        if (g.cap[i] && capA > 0) v += (.03f - v) * capA;
        if (g.edge[i]) v += (fmaxf(v, .62f) - v) * .35f;                      // the camera's edge outline
        g.tmp[i] = (uint8_t)clampi((int)(v * 255));
    }
    const uint8_t *v8 = g.tmp; const int gw = g.gw, gh = g.gh;
    for (int y = 0; y < H; y++) {
        int gy = y >> 1, gy1 = gy + 1 < gh ? gy + 1 : gy, fy = (y & 1) ? 128 : 0;
        for (int x = 0; x < W; x++) {
            int gx = x >> 1, gx1 = gx + 1 < gw ? gx + 1 : gx, fx = (x & 1) ? 128 : 0;
            int top = v8[gy * gw + gx] * (256 - fx) + v8[gy * gw + gx1] * fx, bot = v8[gy1 * gw + gx] * (256 - fx) + v8[gy1 * gw + gx1] * fx;
            int q = ((top * (256 - fy) + bot * fy) >> 16) * 3;
            buf[y * W + x] = px(IL[q], IL[q + 1], IL[q + 2]);
        }
    }
    snowBlock(buf, 2, 6, 0, 30, true);
    for (int k = 0; k < 2; k++) for (int d = 0; d < 9; d++) {                     // the crosshair
        blend(buf[(171 + k) * W + 224 + d], 255, 255, 255, 205); blend(buf[(171 + k) * W + 247 + d], 255, 255, 255, 205);
        blend(buf[(155 + d) * W + 239 + k], 255, 255, 255, 205); blend(buf[(178 + d) * W + 239 + k], 255, 255, 255, 205);
    }
    for (int y = 0; y < 180; y++) { int q = (int)((1 - y / 179.f) * 255) * 3; uint16_t c = px(IL[q], IL[q + 1], IL[q + 2]); for (int x = 458; x < 466; x++) buf[(70 + y) * W + x] = c; }
}
// ---- NEON SIGN ----
static void renderNeon(uint16_t *buf) {
    const uint16_t bg = px(6, 6, 6); for (int i = 0; i < W * H; i++) buf[i] = bg;
    int cr, cg, cb; ramp(P_NEON, 5, fmaxf(Id, glowA * .05f), cr, cg, cb);
    int kr = cr + (255 - cr) * 6 / 10, kg = cg + (255 - cg) * 6 / 10, kb = cb + (255 - cb) * 6 / 10;
    float tot = 0; for (int s = 0; s < nseg; s++) tot += SEG[s].lv;
    for (int by = 0; by < NH2; by++) for (int bx = 0; bx < NW; bx++) {
        int x = LX - NP + bx, y = LY - NP + by, bi = by * NW + bx, t = tube[bi];
        float r = 6, g = 6, b = 6;
        if (C(bx - NP, by - NP) == 1) r = g = 22, b = 23;                        // the sign's backing, barely there
        if (t) { r = r * .8f + 51; g = g * .8f + 51; b = b * .8f + 51; }      // unlit glass
        for (int s = 0; s < nseg; s++) {
            float lv = SEG[s].lv; if (lv < .02f) continue;
            float gl = SEG[s].glow[bi] * (2 * lv / 255.f);
            r += cr * gl; g += cg * gl; b += cb * gl;
            if (t == s + 1) { r += kr * lv; g += kg * lv; b += kb * lv; }
        }
        buf[y * W + x] = px((int)r, (int)g, (int)b);
    }
    if (tot > 0 && nseg) {                                                      // its light on the surface below
        float A = .3f * tot / nseg; const float cx = 240, cy = LY + LH + 34;
        for (int y = (int)cy - 38; y < H && y <= (int)cy + 38; y++) for (int x = 70; x < 410; x++) {
            float dx = (x - cx) / 170, dy = (y - cy) / 37.4f, d = sqrtf(dx * dx + dy * dy); if (d >= 1) continue;
            float a = A * (1 - d); addc(buf[y * W + x], (int)(cr * a), (int)(cg * a), (int)(cb * a));
        }
    }
    capsDraw(buf); snowSoft(buf);
}
// ---- FLAME JOB: flat hot-rod flames ----
float PXs[32], PYs[32]; int PN = 0;
static void bez(float x0, float y0, float ax, float ay, float bx, float by, float x1, float y1) {
    for (int k = 1; k <= 12; k++) { float t = k / 12.f, u = 1 - t;
        PXs[PN] = u * u * u * x0 + 3 * u * u * t * ax + 3 * u * t * t * bx + t * t * t * x1; PYs[PN] = u * u * u * y0 + 3 * u * u * t * ay + 3 * u * t * t * by + t * t * t * y1; PN++; }
}
static void tongue(float x, float y, float w, float h, float sw) {
    PN = 0; PXs[PN] = x - w / 2; PYs[PN] = y; PN++;
    bez(x - w / 2, y, x - w * .6f, y - h * .5f, x + sw * .4f - w * .45f, y - h * .75f, x + sw, y - h);
    bez(x + sw, y - h, x + sw * .3f + w * .05f, y - h * .62f, x + w * .62f, y - h * .42f, x + w / 2, y);
}
static void fillPoly(uint16_t *buf, uint16_t col, bool clip) {
    float ymin = 1e9f, ymax = -1e9f; for (int i = 0; i < PN; i++) { ymin = fminf(ymin, PYs[i]); ymax = fmaxf(ymax, PYs[i]); }
    int y0 = (int)fmaxf(0, ceilf(ymin - .5f)), y1 = (int)fminf(H - 1, floorf(ymax - .5f));
    for (int y = y0; y <= y1; y++) {
        float sy = y + .5f, xs[32]; int nx = 0;
        for (int i = 0; i < PN; i++) { int j = (i + 1) % PN; if ((PYs[i] <= sy) != (PYs[j] <= sy)) xs[nx++] = PXs[i] + (sy - PYs[i]) * (PXs[j] - PXs[i]) / (PYs[j] - PYs[i]); }
        for (int a = 1; a < nx; a++) { float v = xs[a]; int b = a - 1; while (b >= 0 && xs[b] > v) { xs[b + 1] = xs[b]; b--; } xs[b + 1] = v; }
        for (int k = 0; k + 1 < nx; k += 2) {
            int xa = (int)fmaxf(0, ceilf(xs[k] - .5f)), xb = (int)fminf(W - 1, floorf(xs[k + 1] - .5f));
            for (int x = xa; x <= xb; x++) if (!clip || C(x - LX, y - LY) == 1) buf[y * W + x] = col;
        }
    }
}
static void strokePoly(uint16_t *buf, uint16_t col, bool clip) {
    for (int i = 0; i < PN; i++) {
        int j = (i + 1) % PN; float dx = PXs[j] - PXs[i], dy = PYs[j] - PYs[i]; int n = (int)fmaxf(fabsf(dx), fabsf(dy)) + 1;
        for (int k = 0; k <= n; k++) {
            int x = (int)(PXs[i] + dx * k / n), y = (int)(PYs[i] + dy * k / n);
            for (int o = 0; o < 2; o++) { int xx = x + o; if (xx >= 0 && y >= 0 && xx < W && y < H && (!clip || C(xx - LX, y - LY) == 1)) buf[y * W + xx] = col; }
        }
    }
}
static void flame3(uint16_t *buf, float x, float y, float w, float h, float sw, bool clip) {
    if (h < 2) return;
    tongue(x, y, w, h, sw); fillPoly(buf, px(200, 22, 12), clip); strokePoly(buf, px(58, 10, 2), clip);
    tongue(x, y, w * .66f, h * .72f, sw * .8f); fillPoly(buf, px(255, 106, 0), clip);
    tongue(x, y, w * .34f, h * .46f, sw * .6f); fillPoly(buf, px(255, 210, 31), clip);
}
static void renderJob(uint16_t *buf) {
    bgGlow(buf);
    if (Id > .01f) for (int i = 0; i < nja; i++) {
        const Lick &a = JA[i]; if (a.rowB > cov + .03f) continue;
        float k = a.side != 0 ? .6f : 1, h = (12 + 70 * Id) * k * (.75f + .25f * sinf(T * 3.1f + a.ph)) * fminf(1, (cov + .03f - a.rowB) * 6);
        flame3(buf, a.x, a.y, 24 + 10 * Id, h * 1.15f, sinf(T * 2.3f + a.ph) * 9 + a.side * 8, false);
    }
    badge(buf, false);
    float hb = fmaxf(glowA * .07f, Id > .01f ? cov : 0) * LH * 1.12f;           // flames painted up the face
    if (hb > 1) for (int x = -10; x <= LW + 10; x += 27) {
        float ph = x * .37f, h = hb * (.72f + .28f * sinf(T * 2.7f + ph));
        flame3(buf, (float)(LX + x), (float)(LY + LH + 8), 44, h + 8, sinf(T * 1.9f + ph) * 16 + 6, true);
    }
    capsDraw(buf); tipGlow(buf); snowSoft(buf);
}

void render(int style, uint16_t *buf) {
    if (!ready || !buf) return;
    switch (style) {
        case PIXEL: renderPixel(buf); break;
        case SHARP: renderSharp(buf); break;
        case IR:    renderIR(buf); break;
        case NEON:  renderNeon(buf); break;
        default:    renderJob(buf); break;
    }
}
}  // namespace lf
