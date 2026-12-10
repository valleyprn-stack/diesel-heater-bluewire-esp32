// ============================================================================
//  SHEDLYNK - animations from the SD card (/shedlynk/anim/<name>.sma)
//  .sma = "SMA1", w, h, frames, fps, loop flag, then n+1 frame offsets, then JPEGs.
//  STYLES: the 3D set sits right in /shedlynk/anim/; every other style is a folder of the same
//  15 file names: /shedlynk/anim/cartoon/, /shedlynk/anim/pixel/ ... Add a folder = add a style.
//  A set is read into PSRAM a piece at a time (never more than ~48 KB per loop pass,
//  so the Nano link and the touch screen keep getting served), then frames are drawn
//  by the clock: a slow decode skips frames instead of slowing the animation down.
//  No card, no file, bad file: the caller just gets "not ready" and draws without it.
// ============================================================================
#pragma once
#include "ui_gfx.h"

#define ANIM_DIR (String(cardRoot) + "/anim/")

struct Pack {
    char name[40] = "";            // "<style>/<clip>" - a style change makes it a different set
    uint8_t *data = nullptr; size_t size = 0, got = 0;
    File f; bool loading = false, ready = false, failed = false; uint32_t failMs = 0;
    uint16_t w = 0, h = 0, n = 0, fps = 12; bool loop = true;
    const uint32_t *offs = nullptr;
    void drop() {
        if (f) f.close();
        if (data) free(data);
        data = nullptr; size = got = 0; loading = ready = false; offs = nullptr; n = 0;
    }
};
Pack packBig, packSmall;        // big: saver spinner / ON-OFF / boot.   small: the heater picture
uint32_t animMissing = 0;       // how many requested sets weren't on the card (diagnostics)
String animLastErr;
char animStyle[16] = "";        // folder of the style in use ("" = the 3D set in anim/ itself)
String styleName(const char *dir) { if (!dir || !dir[0]) return "3D"; String s = dir; upperAscii(s); return s; }

bool packParse(Pack &p) {
    if (p.size < 20 || memcmp(p.data, "SMA1", 4)) { animLastErr = String(p.name) + ": not a .sma file"; return false; }
    memcpy(&p.w, p.data + 4, 2); memcpy(&p.h, p.data + 6, 2); memcpy(&p.n, p.data + 8, 2); memcpy(&p.fps, p.data + 10, 2);
    p.loop = p.data[12] & 1;
    if (!p.n || p.w > SCR_W || p.h > SCR_H || 16 + 4 * (p.n + 1) > p.size) { animLastErr = String(p.name) + ": bad header"; return false; }
    p.offs = (const uint32_t *)(p.data + 16);
    if (p.offs[p.n] > p.size) { animLastErr = String(p.name) + ": cut short"; return false; }
    if (!p.fps || p.fps > 60) p.fps = 12;
    return true;
}
// ask for a set; returns true when it's ready to draw
bool packWant(Pack &p, const char *clip) {
    if (!clip) return false;
    char name[40]; snprintf(name, sizeof(name), "%s/%s", animStyle, clip);
    if (!strcmp(p.name, name)) {
        if (p.ready) return true;
        if (p.loading) return false;
        if (p.failed && millis() - p.failMs < 30000) return false;       // missing: look again in 30 s
    }
    p.drop(); strlcpy(p.name, name, sizeof(p.name)); p.failed = false;
    if (!smSdOk) { p.failed = true; p.failMs = millis(); return false; }
    p.f = SD_MMC.open(String(ANIM_DIR) + (animStyle[0] ? String(animStyle) + "/" : String("")) + clip + ".sma", FILE_READ);
    if (!p.f || p.f.size() < 20) { if (p.f) p.f.close(); p.failed = true; p.failMs = millis(); animMissing++; animLastErr = styleName(animStyle) + " " + clip + ".sma not on the card"; return false; }
    p.size = p.f.size();
    p.data = (uint8_t *)ps_malloc(p.size);
    if (!p.data) { p.f.close(); p.failed = true; p.failMs = millis(); animLastErr = String(name) + ": not enough memory"; return false; }
    p.got = 0; p.loading = true;
    return false;
}
void packTick(Pack &p, size_t chunk = 48 * 1024) {
    if (!p.loading) return;
    size_t want = min(chunk, p.size - p.got);
    int r = p.f.read(p.data + p.got, want);
    if (r <= 0) { p.drop(); p.failed = true; p.failMs = millis(); animLastErr = String(p.name) + ": read error"; return; }
    p.got += r;
    if (p.got >= p.size) {
        p.f.close(); p.loading = false;
        if (packParse(p)) p.ready = true; else { free(p.data); p.data = nullptr; p.failed = true; p.failMs = millis(); }
    }
}
// load the whole set now (boot only)
bool packLoadNow(Pack &p, const char *name) {
    packWant(p, name);
    while (p.loading) packTick(p, 256 * 1024);
    return p.ready;
}
// which frame the clock says, for a set that started at t0
int packFrameAt(const Pack &p, uint32_t t0, bool *done = nullptr) {
    uint32_t el = millis() - t0; int k = (int)((uint64_t)el * p.fps / 1000);
    if (done) *done = !p.loop && k >= p.n;
    if (p.loop) return k % p.n;
    return k < p.n ? k : p.n - 1;
}
bool packDraw(const Pack &p, int k, lgfx::LovyanGFX *dst, int x, int y) {
    if (!p.ready || k < 0 || k >= p.n) return false;
    return dst->drawJpg(p.data + p.offs[k], p.offs[k + 1] - p.offs[k], x, y);
}
// how many of the expected sets are on the card (diagnostics)
const char *const ANIM_ALL[] = { "spin_off", "spin_glow", "spin_burn", "spin_cool", "c_off", "c_glow", "c_light", "c_burn_lo",
                                 "c_burn_md", "c_burn_hi", "c_stop", "c_cool", "w_ignite", "w_shutdown", "boot" };
const int ANIM_COUNT = sizeof(ANIM_ALL) / sizeof(ANIM_ALL[0]);
int animOnCard = -1;            // sets found for the style in use
#define STYLE_MAX 8
struct AnimStyle { char dir[16]; uint8_t n; };
AnimStyle styles[STYLE_MAX]; int nStyles = 0;
int animSetsIn(const String &dir, String *subdirs = nullptr, int *nSub = nullptr) {
    int n = 0;
    File d = SD_MMC.open(dir);
    if (!d || !d.isDirectory()) { if (d) d.close(); return 0; }
    for (File e = d.openNextFile(); e; e = d.openNextFile()) {
        String nm = e.name(); int sl = nm.lastIndexOf('/'); if (sl >= 0) nm = nm.substring(sl + 1);
        if (e.isDirectory()) { if (subdirs && *nSub < STYLE_MAX && nm.length() && nm.length() < 16 && nm[0] != '.') subdirs[(*nSub)++] = nm; }
        else if (nm.endsWith(".sma")) { nm.remove(nm.length() - 4); for (int i = 0; i < ANIM_COUNT; i++) if (nm == ANIM_ALL[i]) { n++; break; } }
        e.close();
    }
    d.close();
    return n;
}
int styleIndex(const char *dir) { for (int i = 0; i < nStyles; i++) if (!strcmp(styles[i].dir, dir)) return i; return -1; }
// find every style on the card; use the saved one if it's there, else the first one found
void animScan(const char *want = nullptr) {
    nStyles = 0; animOnCard = 0;
    if (want) strlcpy(animStyle, want, sizeof(animStyle));
    if (!smSdOk) return;
    String sub[STYLE_MAX]; int nSub = 0;
    int n3 = animSetsIn(String(cardRoot) + "/anim", sub, &nSub);
    if (n3) { styles[0].dir[0] = 0; styles[0].n = n3; nStyles = 1; }
    for (int k = 0; k < nSub && nStyles < STYLE_MAX; k++) {
        int n = animSetsIn(String(ANIM_DIR) + sub[k]);
        if (!n) continue;
        int j = nStyles++;                                            // keep them in name order (3D first)
        while (j > 0 && styles[j - 1].dir[0] && strcmp(styles[j - 1].dir, sub[k].c_str()) > 0) { styles[j] = styles[j - 1]; j--; }
        strlcpy(styles[j].dir, sub[k].c_str(), sizeof(styles[j].dir)); styles[j].n = n;
    }
    int i = styleIndex(animStyle);
    if (i < 0 && nStyles) { i = 0; strlcpy(animStyle, styles[0].dir, sizeof(animStyle)); }
    animOnCard = i >= 0 ? styles[i].n : 0;
}
