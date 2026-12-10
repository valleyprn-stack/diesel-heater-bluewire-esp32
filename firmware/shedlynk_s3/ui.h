// ============================================================================
//  SHEDLYNK - the touch screen (device build only; the PC tests never see it)
//
//  Screens:  HOME   big dial (lit up to the room temperature), heater cards, ON / OFF, MODE, SETUP
//            MODE   what ON runs: Manual / Thermostat / Frost guard, and which heater leads
//            HEATER one heater: live cutaway from the card, state, level 1-6, START / STOP
//            SETUP  SCREEN | ART | DIAG | VOLTS | SYSTEM
//            savers: heater (the art style's saver clip), night clock, fire, big temp, bounce, and the five
//            JR's logo savers (v1.3.7, ui_logofire.h); then the screen goes off
//            SHOWREEL (SETUP > ART > TRY IT): every clip of the picked style, one after another
//  Art styles are folders on the card (3D, cartoon, thermal, neon, pixel...): SETUP > ART picks one, and
//  says where animations play (startup / ON-OFF / heater screen); the saver is picked on SCREEN.
//  ON / OFF play a short ignition / shutdown clip, boot plays the intro (if the card has them).
//
//  The art and fonts are in the firmware; only the animations come from the SD card, so a
//  missing card just means no animations. The screen never decides anything about the heaters:
//  its buttons call the same coreCmd / setMode the web page and the app call.
// ============================================================================
#pragma once
#include "ui_gfx.h"
#include "ui_anim.h"
#include "ui_sdweb.h"
#define LF_ALLOC(n) ps_malloc(n)
#include "ui_logofire.h"          // v1.3.7: the JR's logo savers (pure pixel work, the PC test builds it too)

#define VBAT_RATIO 5.0f                  // the 0-25 V module divides by 5
// v1.3.7: GEARS and STYLE TOUR are gone; the five JR's logo savers are in (saved under a new key, see smLoad)
enum { SAV_NONE, SAV_3D, SAV_NIGHT, SAV_FIRE, SAV_BIG, SAV_BOUNCE, SAV_LPIX, SAV_LSHARP, SAV_LIR, SAV_LNEON, SAV_LJOB, SAV_COUNT };
const char *const SAVER_NAME[SAV_COUNT] = { "NONE", "HEATER", "NIGHT", "FIRE", "BIG TEMP", "BOUNCE",
                                            "PIXEL FIRE", "SHARP FIRE", "THERMAL CAM", "NEON SIGN", "FLAME JOB" };
const char *const SAVER_NOTE[SAV_COUNT] = { "just goes dark", "art style, live", "dim clock", "infrared flames", "huge room temp", "drifts around",
                                            "logo, retro", "logo, 3D badge", "logo, infrared", "logo, tubes", "logo, hot rod" };

// ---------------------------------------------------------------------------
// Saved screen settings (same Preferences store as everything else: "heater")
// ---------------------------------------------------------------------------
struct SmCfg {
    float   trim = 1.0f;
    bool    invert = true, swapRB = false;
    uint8_t rot = 1, bl = 200, toff = 0;
    uint8_t saver = SAV_3D, saverMin = 2, offMin = 10;
    uint8_t uiMode = AM_THERMO;
    bool    sfxOn = false, anim = true, bootAnim = true, animOnOff = true, animHeater = true;
    char    style[16] = "";            // art style folder on the card ("" = the 3D set)
} sm;
void smLoad() {
    sm.trim = prefs.getFloat("vTrim", 1.0f);   if (!(sm.trim > 0.8f && sm.trim < 1.25f)) sm.trim = 1.0f;
    sm.invert = prefs.getBool("scInv", true);  sm.swapRB = prefs.getBool("scBgr", false);
    sm.rot = prefs.getUChar("scRot", 1);       if (sm.rot != 1 && sm.rot != 3) sm.rot = 1;
    sm.bl = prefs.getUChar("scBl", 200);       if (sm.bl < 10) sm.bl = 10;
    sm.toff = prefs.getUChar("scToff", 0) & 7;
    if (prefs.isKey("scSav3")) sm.saver = prefs.getUChar("scSav3", SAV_3D);
    else {                                                   // v1.3.7: the old numbering (gears -> pixel fire, style tour -> heater)
        static const uint8_t OLD[8] = { SAV_NONE, SAV_LPIX, SAV_3D, SAV_NIGHT, SAV_FIRE, SAV_BIG, SAV_3D, SAV_BOUNCE };
        uint8_t o = prefs.getUChar("scSav2", 2); sm.saver = o < 8 ? OLD[o] : SAV_3D;
    }
    if (sm.saver >= SAV_COUNT) sm.saver = SAV_3D;
    sm.saverMin = prefs.getUChar("scSavM", 2); if (sm.saverMin != 1 && sm.saverMin != 2 && sm.saverMin != 5) sm.saverMin = 2;
    sm.offMin = prefs.getUChar("scOffM", 10);  if (sm.offMin != 0 && sm.offMin != 5 && sm.offMin != 10 && sm.offMin != 20) sm.offMin = 10;
    sm.uiMode = prefs.getUChar("uiMode", AM_THERMO); if (sm.uiMode > AM_FROST) sm.uiMode = AM_THERMO;
    sm.sfxOn = prefs.getBool("sfx", false); sm.anim = prefs.getBool("scAnim", true); sm.bootAnim = prefs.getBool("scBoot", true);
    sm.animOnOff = prefs.getBool("scAnOO", true); sm.animHeater = prefs.getBool("scAnHt", true);
    strlcpy(sm.style, prefs.getString("scStyle", "").c_str(), sizeof(sm.style));
    strlcpy(animStyle, sm.style, sizeof(animStyle));
}
void smSave() {
    prefs.putFloat("vTrim", sm.trim); prefs.putBool("scInv", sm.invert); prefs.putBool("scBgr", sm.swapRB);
    prefs.putUChar("scRot", sm.rot);  prefs.putUChar("scBl", sm.bl);     prefs.putUChar("scToff", sm.toff);
    prefs.putUChar("scSav3", sm.saver); prefs.putUChar("scSavM", sm.saverMin); prefs.putUChar("scOffM", sm.offMin);
    prefs.putUChar("uiMode", sm.uiMode); prefs.putBool("sfx", sm.sfxOn); prefs.putBool("scAnim", sm.anim); prefs.putBool("scBoot", sm.bootAnim);
    prefs.putBool("scAnOO", sm.animOnOff); prefs.putBool("scAnHt", sm.animHeater); prefs.putString("scStyle", sm.style);
}

bool smTouchFound = false;
int  smLastTx = -1, smLastTy = -1; uint32_t smTaps = 0;
bool smRestartPending = false; uint32_t smRestartAt = 0;
LGFX_Sprite *panelSpr = nullptr, *spinSpr = nullptr;     // last decoded heater / spinner frame

// ---- sounds: the events are wired, the speaker driver comes when the speaker is plugged in ----
enum Sfx : uint8_t { SFX_TAP, SFX_LIT, SFX_FAULT, SFX_SHUTOFF };
void sfx(uint8_t what) {
    if (!sm.sfxOn) return;
    (void)what;                          // TODO(speaker): play it. Amp enable = PIN_AMP_EN (LOW = on), I2S on IO4-8.
}

// ---- battery voltage on IO2 ----
float smPinV = NAN;
float battV() { return isnan(smPinV) ? NAN : smPinV * VBAT_RATIO * sm.trim; }
void vbatTick() {
    static uint32_t last = 0;
    if (millis() - last < 200) return;
    last = millis();
    uint32_t mv = 0;
    for (int i = 0; i < 16; i++) mv += analogReadMilliVolts(PIN_VBAT);
    float v = mv / 16000.0f;
    smPinV = isnan(smPinV) ? v : smPinV * 0.8f + v * 0.2f;
}
bool calToMeter(float meter) {
    if (isnan(smPinV) || smPinV < 0.3f || meter < 5 || meter > 20) return false;
    float t = meter / (smPinV * VBAT_RATIO);
    if (t < 0.8f || t > 1.25f) return false;
    sm.trim = t; return true;
}
bool battPlausible() { float v = battV(); return !isnan(v) && smPinV >= 0.15f && smPinV <= 3.05f && v >= 9 && v <= 16; }

// ---------------------------------------------------------------------------
// Hardware diagnostics table (screen, /diag.txt)
// ---------------------------------------------------------------------------
enum { ST_OK = 0, ST_WAIT = 1, ST_BAD = 2 };
struct DRow { const char *name; uint8_t st; char text[80]; char hint[96]; };
#define DROWS 10
DRow drows[DROWS] = { {"Nano link"}, {"Heater 1"}, {"Heater 2"}, {"Room DHT22"}, {"Battery"},
                      {"WiFi"}, {"Touch"}, {"SD card"}, {"Memory"}, {"System"} };
uint8_t smWorst = 0;
#define SETROW(i, s, ...) do { drows[i].st = (s); snprintf(drows[i].text, sizeof(drows[i].text), __VA_ARGS__); drows[i].hint[0] = 0; } while (0)
#define HINT(i, ...) snprintf(drows[i].hint, sizeof(drows[i].hint), __VA_ARGS__)
const char *smResetWhy() {
    switch (esp_reset_reason()) {
        case ESP_RST_POWERON: return "power-on";  case ESP_RST_SW: return "restart";
        case ESP_RST_PANIC:   return "CRASH";     case ESP_RST_INT_WDT: case ESP_RST_TASK_WDT: case ESP_RST_WDT: return "WATCHDOG";
        case ESP_RST_BROWNOUT: return "BROWN-OUT (5 V sagged)"; case ESP_RST_USB: return "USB"; case ESP_RST_EXT: return "reset button";
        default: return "other";
    }
}
void buildDiag() {
    uint32_t now = millis();
    bool link = !linkStale();
    if (!lastNanoLineMs) {
        SETROW(0, ST_BAD, "Nothing readable from the Nano yet (%lu junk lines)", (unsigned long)junkLines);
        HINT(0, "Nano: check its power, then TX1 > divider > S3 RXD (tap 3.0-3.4 V).");
    } else if (!link && LK.on) {                    // v1.3.6: bytes are arriving, just not readable
        SETROW(0, ST_BAD, "Only junk for %lu s (%lu framing errors) - signal, not silence", (unsigned long)((now - lastNanoLineMs) / 1000), (unsigned long)(uartFrame - LK.fe0));
        HINT(0, guardAck ? "Nano: guard is on and still junk - check wiring. Logged at /diag." : "Nano: needs bridge 2.1.1 (guard bytes). Fixing itself; logged at /diag.");
    } else if (!link) {
        SETROW(0, ST_BAD, "Went quiet %lu s ago", (unsigned long)((now - lastNanoLineMs) / 1000));
        HINT(0, "Nano: was talking, stopped. Loose plug or the Nano lost power.");
    } else SETROW(0, ST_OK, "Talking at %lu baud. Bridge v%d.%d, guard %s, %lu junk lines", (unsigned long)nanoBaud, bridgeVer / 10, bridgeVer % 10, guardAck ? "on" : "off", (unsigned long)junkLines);
    for (int h = 0; h < NH; h++) {
        int r = 1 + h; Life l = lifeNow(h);
        if (!link) SETROW(r, ST_WAIT, "Needs the Nano link first");
        else if (l == LF_ABSENT) SETROW(r, ST_WAIT, "Not answering on D%d (fine if it isn't plugged in)", 2 + h);
        else if (l == LF_SILENT) { SETROW(r, ST_BAD, "Stopped answering"); HINT(r, "Heater %d: was answering, stopped. Blue wire / ground at D%d.", h + 1, 2 + h); }
        else if (l == LF_UNREADABLE) { SETROW(r, ST_BAD, "Answering, but can't read it (word %s)", HT[h].word.c_str()); HINT(r, "Heater %d: unreadable words. Display in temp mode? Hold its settings button.", h + 1); }
        else SETROW(r, l == LF_FAULT ? ST_BAD : ST_OK, "%s  L%d  %d V  %s  word %s", lifeName(l), HT[h].level, HT[h].volts,
                    HT[h].mode == "PB" ? "display on" : "no display", HT[h].word.c_str());
    }
    if (room.fresh(15000)) SETROW(3, ST_OK, "%.1f F  %.0f %%   (%lu reads, %lu misses)", room.tC * 9 / 5 + 32, room.rh, (unsigned long)room.reads, (unsigned long)room.fails);
    else if (room.okMs) { SETROW(3, ST_BAD, "Lost it %lu s ago (%lu misses)", (unsigned long)((now - room.okMs) / 1000), (unsigned long)room.fails);
                          HINT(3, "DHT22: was reading, stopped. Loose wire on IO21 / 3.3V / GND."); }
    else if (room.fails >= 2) { SETROW(3, ST_BAD, "No answer on IO21 (%lu tries)", (unsigned long)room.fails);
                                HINT(3, "DHT22: + to 3.3V, - to GND, data to IO21 (bare sensor: 10k pull-up)."); }
    else SETROW(3, ST_WAIT, "Waiting for the first read");
    float bv = battV();
    if (isnan(smPinV)) SETROW(4, ST_WAIT, "Measuring");
    else if (smPinV < 0.15f) { SETROW(4, ST_BAD, "IO2 reads %.2f V - nothing there", smPinV); HINT(4, "Battery: module S > IO2, - > GND, and 12 V on its screw terminals."); }
    else if (smPinV > 3.05f) { SETROW(4, ST_BAD, "IO2 at %.2f V - over range", smPinV); HINT(4, "Battery: too high for the pin. UNPLUG IO2 - is 12 V on the pin side?"); }
    else if (bv < 9 || bv > 16) { SETROW(4, ST_WAIT, "%.2f V ? (pin %.3f V) - not a 12 V battery reading", bv, smPinV); HINT(4, "Battery: odd reading. A loose S wire floats around like this."); }
    else SETROW(4, ST_OK, "%.2f V   (pin %.3f V x5, trim %.4f)", bv, smPinV, sm.trim);
    if (WiFi.status() == WL_CONNECTED) SETROW(5, ST_OK, "%s  %s  %d dBm", WIFI_SSID, WiFi.localIP().toString().c_str(), WiFi.RSSI());
    else if (WiFi.getMode() & WIFI_AP) SETROW(5, ST_WAIT, "Not on %s. Hotspot %s at 192.168.4.1", WIFI_SSID, AP_SSID);
    else SETROW(5, ST_WAIT, "Not connected to %s", WIFI_SSID);
    if (smTouchFound) SETROW(6, ST_OK, "Chip found. %lu taps, last at %d, %d", (unsigned long)smTaps, smLastTx, smLastTy);
    else { SETROW(6, ST_BAD, "Touch chip not answering"); HINT(6, "Touch: no answer on I2C (IO15/IO16). The web page still works."); }
    if (smSdOk) {
        SETROW(7, animOnCard > 0 ? ST_OK : ST_WAIT, "%s %llu MB, %d style%s, %s %d/%d%s", smSdType == CARD_SDHC ? "SDHC" : "SD",
               (unsigned long long)smSdMB, nStyles, nStyles == 1 ? "" : "s", styleName(animStyle).c_str(), animOnCard < 0 ? 0 : animOnCard, ANIM_COUNT,
               themeFromCard ? ", theme" : "");
        if (animOnCard < ANIM_COUNT) HINT(7, "Card: copy the shedlynk folder to the card (or upload at /files).");
    } else SETROW(7, ST_WAIT, "No card - the screen works, the animations are off");
    SETROW(8, canvas ? ST_OK : ST_WAIT, "heap %lu KB, PSRAM %lu of %lu KB free, flash %lu MB", (unsigned long)(ESP.getFreeHeap() / 1024),
           (unsigned long)(ESP.getFreePsram() / 1024), (unsigned long)(ESP.getPsramSize() / 1024), (unsigned long)(ESP.getFlashChipSize() >> 20));
    uint32_t s = now / 1000; const char *why = smResetWhy();
    bool okStart = !strcmp(why, "power-on") || !strcmp(why, "restart") || !strcmp(why, "USB") || !strcmp(why, "reset button");
    SETROW(9, okStart ? ST_OK : ST_BAD, "v" FW_VER "  up %lu:%02lu:%02lu  start: %s", (unsigned long)(s / 3600), (unsigned long)(s / 60 % 60), (unsigned long)(s % 60), why);
    if (!okStart) HINT(9, "Last start was a %s. Open /diag on the web page for the black box.", why);
    smWorst = 0;
    for (int i = 0; i < DROWS; i++) if (drows[i].st == ST_BAD) smWorst = 2;
}
const char *diagTop() {
    for (int i = 0; i < DROWS; i++) if (drows[i].st == ST_BAD && drows[i].hint[0]) return drows[i].hint;
    for (int i = 0; i < DROWS; i++) if (drows[i].st == ST_WAIT && drows[i].hint[0]) return drows[i].hint;
    return smWorst ? "Something is red - see below." : "Nothing red.";
}

// ---------------------------------------------------------------------------
// Buttons: every control drawn this frame is also where a tap can land
// ---------------------------------------------------------------------------
enum Act : uint8_t { A_NONE, A_GOTO, A_ON, A_OFF, A_SP_DN, A_SP_UP, A_HEATER, A_MODE_PICK, A_LEAD, A_H_START, A_H_STOP, A_H_LEVEL,
                     A_TAB, A_SAVER, A_SAVMIN, A_OFFMIN, A_BL_DN, A_BL_UP, A_FLIP, A_V_STEP, A_V_SAVE, A_V_RESET,
                     A_UNITS, A_SFX, A_ANIM, A_BOOTANIM, A_RESTART, A_RELOAD,
                     A_STYLE, A_ANIM_OO, A_ANIM_HT, A_DEMO_REEL, A_DEMO_SAVER, A_PICKSAV, A_HIDEALERT,
                     A_SWAP, A_MSG_PAGE };       // v1.4.0
struct Hit { int16_t x, y, w, h; uint8_t act; int16_t arg; uint8_t cut; };
Hit hits[48]; int nHits = 0;
Hit pressed = {}; uint32_t pressedMs = 0; uint8_t pressedScr = 0;
void hit(int x, int y, int w, int h, uint8_t act, int arg = 0, int cut = 8) {
    if (nHits < 48) hits[nHits++] = { (int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h, act, (int16_t)arg, (uint8_t)cut };
}
// a control drawn over a frame baked into the background (state = 0 plain, or a colour to light it)
void ctl(int x, int y, int w, int h, uint8_t act, int arg, uint16_t litCol = 0, int cut = 8) {
    if (litCol) lit(x, y, w, h, cut, litCol);
    if (act != A_NONE) hit(x, y, w, h, act, arg, cut);
}
// a control with no baked frame (drawn whole)
void ctlDraw(int x, int y, int w, int h, uint8_t act, int arg, uint16_t litCol = 0, int cut = 8) {
    chamfTint(x, y, w, h, cut, C_BTN, 255); chamfLine(x, y, w, h, cut, C_BORDER);
    ctl(x, y, w, h, act, arg, litCol, cut);
}

// ---------------------------------------------------------------------------
// Screen state
// ---------------------------------------------------------------------------
enum Scr : uint8_t { S_HOME, S_MODE, S_HEATER, S_SETUP, S_SAVER, S_OFF, S_DEMO, S_PICK, S_MSG };
enum { TAB_SCREEN, TAB_ART, TAB_DIAG, TAB_VOLTS, TAB_SYSTEM, TAB_BACK };
bool demoSaver = false;          // the saver was started from SETUP: a tap goes back there, and it never turns the screen off
uint8_t demoBack = 3;            // where a tap on a demo saver goes (S_SETUP or S_PICK)
void saverLeave();               // the style tour puts the picked style back
void drawFire(float dt); void drawBigTemp(); void drawBounce(float dt); void fireInit();
void drawLogoSaver(int style, float dt); int lfStyleOf(uint8_t sav); extern bool lfWanted;
uint8_t scr = S_HOME, setTab = 0, selH = 0;
uint32_t lastTouchMs = 0, saverSinceMs = 0, restartArmMs = 0;
bool smDirty = true;
String toast; uint32_t toastMs = 0; bool toastBad = false;
void say(const String &m, bool bad = false) { toast = m; toastMs = millis(); toastBad = bad; smDirty = true; }
bool toastOn() { return toast.length() && millis() - toastMs < 5000; }

// ---------------------------------------------------------------------------
// v1.4.0: MESSAGES - what happened lately, newest first, for when something flashes by on the screen.
// Fed from the event log (alerts, faults, odd state changes, starts and stops, mode changes - not the chatter)
// and from what the heater cards showed (a heater that stopped answering, LIGHTING while burning, and how long
// until it was back). The same message again within a minute just counts up ("x3").
// ---------------------------------------------------------------------------
struct SmMsg { char t[10]; uint16_t col; uint8_t n; uint32_t ms; char s[60]; };
#define SMMSG_N 60
SmMsg smMsgs[SMMSG_N]; uint8_t smMsgHead = 0, smMsgN = 0; int msgTop = 0;
void smMsgPush(const String &s, uint16_t col) {
    if (smMsgN) {
        SmMsg &last = smMsgs[(smMsgHead + SMMSG_N - 1) % SMMSG_N];
        if (!strncmp(last.s, s.c_str(), sizeof last.s - 1) && millis() - last.ms < 60000UL) {
            if (last.n < 255) last.n++;
            last.ms = millis(); snprintf(last.t, sizeof last.t, "%s", stamp().c_str()); smDirty = true; return;
        }
    }
    SmMsg &m = smMsgs[smMsgHead];
    snprintf(m.t, sizeof m.t, "%s", stamp().c_str());
    snprintf(m.s, sizeof m.s, "%s", s.c_str());
    m.col = col; m.n = 1; m.ms = millis();
    smMsgHead = (smMsgHead + 1) % SMMSG_N; if (smMsgN < SMMSG_N) smMsgN++;
    if (msgTop) msgTop++;                       // reading older ones: keep the same lines on screen
    smDirty = true;
}
void smMsgFromLog(const String &s) {
    auto has = [&](const char *k) { return s.indexOf(k) >= 0; };
    // chatter: not messages
    if (s.startsWith("  (screen)") || has(" REQ ") || s.startsWith("REQ") || has(" MODE ") || has("EVT CODE") ||
        has(" ACK ") || s.startsWith("ACK") || s.startsWith("PONG") || s.startsWith("HEATER BRIDGE") || has("guard") ||
        has(" level ") || has("CHAMBER") || has("heater answering")) return;
    uint16_t col = C_SOFT;
    if (has("FAULT") || has("fault") || has("SAFE") || has("UNK") || has("no reply") || has("not answering") ||
        has("isn't answering") || has("both glow")) col = C_RED;
    else if (has("ALERT") || has("ERR") || has("GATE") || has("didn't") || has("skipped") || has("dropped") ||
             has("RUN->OFF") || has("COOL->RUN")) col = C_AMBER;
    smMsgPush(s, col);
}
uint32_t msgOddMs[2] = { 0, 0 };
void smMsgLife(int i, Life from, Life to) {      // what the heater card just changed to - only the odd ones
    String h = "H" + String(i + 1) + " ";
    bool burning = from == LF_WARMING || from == LF_READY;
    if (to == LF_FAULT) { smMsgPush(h + "card: FAULT", C_RED); return; }
    if (to == LF_SILENT) { smMsgPush(h + "card: stopped answering", C_RED); msgOddMs[i] = millis() | 1; return; }
    if (to == LF_UNREADABLE) { smMsgPush(h + "card: answering, but unreadable", C_AMBER); msgOddMs[i] = millis() | 1; return; }
    if (burning && to == LF_LIGHTING) { smMsgPush(h + "card: LIGHTING while burning (glow plug bit)", C_AMBER); msgOddMs[i] = millis() | 1; return; }
    if (msgOddMs[i] && (from == LF_SILENT || from == LF_UNREADABLE || from == LF_LIGHTING)) {
        String nm = lifeName(to); nm.toUpperCase();
        smMsgPush(h + "card: back to " + nm + " after " + String((millis() - msgOddMs[i] + 500) / 1000) + " s", C_SOFT);
        msgOddMs[i] = 0;
    }
}

int  uT(float c)    { return (int)lroundf(unitF ? c * 9 / 5 + 32 : c); }
String uTs(float c) { return isnan(c) ? String("--") : String(uT(c)) + (unitF ? "\xC2\xB0" "F" : "\xC2\xB0" "C"); }
bool sysOn() {
    if (acfg.mode != AM_MANUAL) return true;
    for (int i = 0; i < NH; i++) if (lifeGoing(lifeNow(i)) || gate.p[i].cmd == DC_ON) return true;
    return false;
}
const char *modeTitle(uint8_t m) { return m == AM_THERMO ? "THERMOSTAT" : m == AM_FROST ? "FROST GUARD" : "MANUAL"; }
const char *modeShort(uint8_t m) { return m == AM_THERMO ? "THERMO" : m == AM_FROST ? "FROST" : "MANUAL"; }
String timeStr() {
    if (!clockOk()) return "";
    time_t t = time(nullptr); struct tm tmv; localtime_r(&t, &tmv);
    char b[8]; snprintf(b, sizeof(b), "%d:%02d", tmv.tm_hour % 12 ? tmv.tm_hour % 12 : 12, tmv.tm_min); return b;
}

// a heater's state: long label, short label for cards, colour
String lifeLabel(int i, uint16_t &col, bool shortForm = false) {
    Life l = lifeNow(i); col = C_DIM;
    switch (l) {
        case LF_ABSENT:     return shortForm ? "NOT SEEN" : "NOT CONNECTED";
        case LF_SILENT:     col = C_RED;   return "NO ANSWER";
        case LF_UNREADABLE: col = C_RED;   return "CAN'T READ";
        case LF_OFF:        return "OFF";
        case LF_FAULT:      col = C_RED;   return HT[i].ecode >= 0 ? "FAULT E" + String(HT[i].ecode) : String("FAULT");
        case LF_ONSENT: case LF_STARTING: col = C_AMBER; return "STARTING";
        case LF_LIGHTING:   col = C_AMBER; return "LIGHTING";
        case LF_WARMING:    col = C_GREEN; return shortForm ? "WARMING" : "WARMING  L" + String(HT[i].level);
        case LF_READY:      col = C_GREEN; return shortForm ? "RUNNING" : "RUNNING  L" + String(HT[i].level);
        case LF_OFFSENT: case LF_BURNOFF: case LF_CLEARING: col = C_AMBER; return "STOPPING";
        case LF_COOLING:    col = C_CYAN;  return "COOLING";
    }
    return "?";
}
String roleTag(int i) {
    if (acfg.mode == AM_THERMO && dst.prim >= 0 && twoHeaters()) return i == dst.prim ? "LEADS" : (dst.helping || dst.want) && !dst.done ? "HELPS" : "";
    return "";
}
// the icon that says what a heater is doing (animated)
void heaterIcon(int i, int x, int y) {
    Life l = lifeNow(i); uint32_t t = millis();
    switch (l) {
        case LF_WARMING: case LF_READY: icon(*IC_FLAME[(t / 110) % 4], x, y, C_AMBER); break;
        case LF_ONSENT: case LF_STARTING: case LF_LIGHTING: {
            uint8_t p = 128 + 127 * sinf(t * 0.006f);
            icon(IC_bolt, x, y, mix565(C_FAINT, C_ORANGE, p)); break; }
        case LF_OFFSENT: case LF_BURNOFF: case LF_CLEARING: case LF_COOLING: icon(*IC_FAN[(t / 45) % 8], x, y, C_CYAN); break;
        case LF_FAULT: case LF_SILENT: case LF_UNREADABLE: icon(IC_alert, x, y, C_RED); break;
        default: icon(IC_fan0, x, y, C_FAINT); break;
    }
}
bool anyAnimatedIcon() {
    for (int i = 0; i < NH; i++) { Life l = lifeNow(i); if (l >= LF_ONSENT && l != LF_FAULT) return true; }
    return false;
}

// ---------------------------------------------------------------------------
// Status bar (home, mode, heater)
// ---------------------------------------------------------------------------
void drawStatusBar() {
    txt(F_SB, "ShedlYnk", 12, 15, ML, C_INK);
    String p; uint16_t col = C_CYAN; bool canHide = false;
    if (toastOn()) { p = toast; col = toastBad ? C_RED : C_AMBER; }
    else if (sst.hiLatched) { p = "MASTER SHUT-OFF \xC2\xB7 ROOM OVER " + uTs(HI_LIMIT_C); col = C_RED; }
    else if (linkStale()) { p = "NO NANO \xC2\xB7 CAN'T SEE THE HEATERS"; col = C_RED; }
    else if (alertTxt.length()) { p = alertTxt; col = alertLvl == "bad" ? C_RED : C_AMBER; canHide = alertHideable(); }
    else if (HT[0].alertTxt.length()) { p = "H1: " + HT[0].alertTxt; col = HT[0].alertLvl == "bad" ? C_RED : C_AMBER; }
    else if (HT[1].alertTxt.length()) { p = "H2: " + HT[1].alertTxt; col = HT[1].alertLvl == "bad" ? C_RED : C_AMBER; }
    else if (acfg.mode == AM_THERMO) p = "THERMOSTAT \xC2\xB7 HOLDING " + uTs(acfg.sp);
    else if (acfg.mode == AM_FROST) p = "FROST GUARD \xC2\xB7 " + String(uT(acfg.frostOn)) + "-" + uTs(acfg.frostOff);
    else if (sysOn()) { p = "MANUAL \xC2\xB7 RUNNING"; col = C_GREEN; }
    else { p = String("OFF \xC2\xB7 ") + modeTitle(sm.uiMode) + (sm.uiMode == AM_THERMO ? " " + uTs(acfg.sp) : String("")); col = C_AMBER; }
    upperAscii(p);
    int w = min(244, tw(F_LBL, p) + 26 + (canHide ? 16 : 0)), x = 236 - w / 2;
    chamfTint(x, 5, w, 21, 6, col, 26); chamfLine(x, 5, w, 21, 6, col);
    if (canHide) {                                  // v1.3.6: tap the banner to hide it (comes back if it changes)
        txt(F_LBL, p, 236 - 8, 16, MC, col, w - 32);
        int cx = x + w - 14, cy = 15;
        g->drawWideLine(cx - 3, cy - 3, cx + 3, cy + 3, 1.2f, col); g->drawWideLine(cx - 3, cy + 3, cx + 3, cy - 3, 1.2f, col);
        hit(x, 0, w, 34, A_HIDEALERT, 0, 6);
    } else {
        txt(F_LBL, p, 236, 16, MC, col, w - 16);
        if (scr == S_HOME) hit(x, 0, w, 34, A_GOTO, S_MSG, 6);      // v1.4.0: tap the banner - what happened lately
    }
    int rx = 470;
    String ts = timeStr();
    if (ts.length()) { txt(F_M, ts, rx, 15, MR, C_INK); rx -= tw(F_M, ts) + 8; }
    icon(IC_wifi, rx - 16, 7, WiFi.status() == WL_CONNECTED ? C_MUTED : C_RED); rx -= 24;
    if (battPlausible()) txt(F_S, String(battV(), 1) + " V", rx, 15, MR, battV() < 11.8f ? C_AMBER : C_MUTED);
}

// ---------------------------------------------------------------------------
// HOME
// ---------------------------------------------------------------------------
void drawDialScale() {
    const float r = DIAL_R;
    auto tick = [&](float f, bool major, const String &lab) {
        float a = dialAngleOfF(f), x0, y0, x1, y1;
        dialPolar(a, major ? r - 21 : r - 15, x0, y0); dialPolar(a, r - 9, x1, y1);
        g->drawWideLine(x0, y0, x1, y1, major ? 1.0f : 0.6f, major ? C_DIM : C_FAINT);
        if (lab.length()) { float lx, ly; dialPolar(a, r - 33, lx, ly); txt(F_LBL, lab, (int)lx, (int)ly, MC, C_DIM); }
    };
    if (unitF) for (int v = 40; v <= 90; v += 2) tick(v, v % 10 == 0, v % 10 == 0 ? String(v) : String(""));
    else for (int c = 5; c <= 32; c++) tick(c * 9.0f / 5 + 32, c % 5 == 0, c % 5 == 0 ? String(c) : String(""));
}
void drawSetMarker(float cF, uint16_t col) {
    float a = dialAngleOfF(cF), tx, ty, b1x, b1y, b2x, b2y, lx0, ly0, lx1, ly1;
    dialPolar(a, DIAL_R + 8, tx, ty); dialPolar(a - 4, DIAL_R + 20, b1x, b1y); dialPolar(a + 4, DIAL_R + 20, b2x, b2y);
    g->fillTriangle(tx, ty, b1x, b1y, b2x, b2y, col);
    dialPolar(a, DIAL_R - 7, lx0, ly0); dialPolar(a, DIAL_R + 7, lx1, ly1);
    g->drawWideLine(lx0, ly0, lx1, ly1, 1.2f, col);
}
void drawHeaterCard(int i, int y) {
    const int x = H1_X, w = HC_W, h = HC_H;
    Life l = lifeNow(i);
    if (l == LF_WARMING || l == LF_READY) chamfLine(x, y, w, h, 12, mix565(C_BORDER, C_GREEN, 140));
    else if (l == LF_FAULT || l == LF_SILENT || l == LF_UNREADABLE) chamfLine(x, y, w, h, 12, C_RED);
    heaterIcon(i, x + 9, y + 19);
    txt(F_SB, "HEATER " + String(i + 1), x + 42, y + 14, ML, C_INK);
    String tag = roleTag(i); if (tag.length()) txt(F_LBL, tag, x + w - 8, y + 14, MR, C_CYAN);
    uint16_t col; String lab = lifeLabel(i, col, true);
    bool going = lifeGoing(l);
    txt(F_SB, lab, x + 42, y + 32, ML, col, going ? 70 : w - 50);
    if (going) for (int k = 0; k < 6; k++) g->fillRect(x + w - 54 + k * 8, y + 28, 5, 9, HT[i].level > k ? C_AMBER : C_FAINT);
    String sub;
    if (gate.p[i].cmd) sub = String(gate.p[i].cmd == DC_ON ? "start: " : "stop: ") + gate.msg[i];
    else if (HT[i].alertTxt.length()) sub = HT[i].alertTxt;
    else if (acfg.mode == AM_THERMO && dout.helper == i && dout.note[0]) sub = dout.note;    // v1.3.9: "room's up - off in 4 min"
    else { float c = chamberNow(i); if (!isnan(c) && l != LF_OFF && l != LF_ABSENT) sub = "chamber " + uTs(c); else if (HT[i].todayRunS) sub = "today " + fmtDur(HT[i].todayRunS); }
    txt(F_S, sub, x + 42, y + 49, ML, C_DIM, w - 50);
    hit(x, y, w, h, A_HEATER, i, 12);
}
void drawHome() {
    bgCopy(BG_HOME);
    float room_ = roomNow();
    if (!isnan(room_)) dialReveal(room_ * 9 / 5 + 32);
    drawDialScale();
    bool frostLook = (acfg.mode != AM_MANUAL ? acfg.mode : sm.uiMode) == AM_FROST;
    if (frostLook) { drawSetMarker(acfg.frostOn * 9 / 5 + 32, C_CYAN); drawSetMarker(acfg.frostOff * 9 / 5 + 32, C_STEEL); }
    else drawSetMarker(acfg.sp * 9 / 5 + 32, acfg.mode == AM_THERMO ? C_AMBER : mix565(C_FAINT, C_AMBER, 150));
    const int cx = DIAL_CX, cy = DIAL_CY;
    if (isnan(room_)) { txt(F_BIG, "--", cx, cy - 6, MC, C_FAINT); txt(F_LBL, "NO SENSOR", cx, cy + 30, MC, C_AMBER); }
    else {
        String v = String(uT(room_));
        txt(F_BIG, v, cx, cy - 6, MC, C_INK);
        txt(F_M, unitF ? "\xC2\xB0" "F" : "\xC2\xB0" "C", cx + tw(F_BIG, v) / 2 + 3, cy - 30, ML, C_MUTED);
        txt(F_LBL, "ROOM", cx, cy + 36, MC, C_DIM);
        if (!isnan(room.rh) && room.fresh(15000)) txt(F_S, String(room.rh, 0) + "% RH", cx, cy + 54, MC, C_FAINT);
    }
    if (frostLook) { txt(F_LBL, "FROST GUARD", cx, SP_Y + 10, MC, C_DIM); txt(F_L, String(uT(acfg.frostOn)) + "-" + uTs(acfg.frostOff), cx, SP_Y + 32, MC, C_CYAN); }
    else { txt(F_LBL, "SETPOINT", cx, SP_Y + 10, MC, C_DIM); txt(F_L, uTs(acfg.sp), cx, SP_Y + 32, MC, acfg.mode == AM_THERMO ? C_PEACH : C_MUTED); }
    ctl(SPM_X, SP_Y, SP_W, SP_H, frostLook ? A_NONE : A_SP_DN, 0); ctl(SPP_X, SP_Y, SP_W, SP_H, frostLook ? A_NONE : A_SP_UP, 0);
    txt(F_XL, "-", SPM_X + SP_W / 2, SP_Y + SP_H / 2, MC, frostLook ? C_FAINT : C_SOFT);
    txt(F_XL, "+", SPP_X + SP_W / 2, SP_Y + SP_H / 2, MC, frostLook ? C_FAINT : C_SOFT);
    drawHeaterCard(0, H1_Y); drawHeaterCard(1, H2_Y);
    bool on = sysOn();
    ctl(ON_X, ONOFF_Y, ONOFF_W, ONOFF_H, A_ON, 0, on ? C_GREEN : 0, 10);
    ctl(OFF_X, ONOFF_Y, ONOFF_W, ONOFF_H, A_OFF, 0, on ? 0 : C_AMBER, 10);
    icon(IC_power, ON_X + 28, ONOFF_Y + 10, on ? C_GREEN : C_SOFT);  txt(F_M, "ON", ON_X + ONOFF_W / 2, ONOFF_Y + 46, MC, on ? C_GREEN : C_INK);
    icon(IC_power, OFF_X + 28, ONOFF_Y + 10, on ? C_SOFT : C_AMBER); txt(F_M, "OFF", OFF_X + ONOFF_W / 2, ONOFF_Y + 46, MC, on ? C_INK : C_AMBER);
    ctl(MODE_X, MS_Y, MS_W, MS_H, A_GOTO, S_MODE, 0, 10);
    ctl(SET_X, MS_Y, MS_W, MS_H, A_GOTO, S_SETUP, 0, 10);
    icon(IC_sliders, MODE_X + 28, MS_Y + 8, C_SOFT); txt(F_SB, "MODE", MODE_X + MS_W / 2, MS_Y + 42, MC, C_INK);
    txt(F_LBL, modeShort(sm.uiMode), MODE_X + MS_W / 2, MS_Y + 57, MC, C_CYAN);
    icon(IC_gear, SET_X + 28, MS_Y + 8, C_SOFT);      txt(F_SB, "SETUP", SET_X + MS_W / 2, MS_Y + 42, MC, C_INK);
    if (smWorst) txt(F_LBL, "CHECK", SET_X + MS_W / 2, MS_Y + 57, MC, C_RED);
    drawStatusBar();
}

// ---------------------------------------------------------------------------
// MODE
// ---------------------------------------------------------------------------
void drawMode() {
    bgCopy(BG_MODE);
    drawStatusBar();
    txt(F_L, "MODE", 14, 52, ML, C_INK);
    txt(F_S, "same as the app - a tap switches it", 82, 53, ML, C_DIM);
    ctl(MB_X, MB_Y, MB_W, MB_H, A_GOTO, S_HOME); icon(IC_back, MB_X + 6, MB_Y + 4, C_SOFT); txt(F_SB, "BACK", MB_X + 32, MB_Y + 16, ML, C_INK);
    for (int m = 0; m < 3; m++) {
        int y = MC_Y0 + m * MC_DY; bool sel = sm.uiMode == m;
        if (sel) lit(10, y, 460, MC_H, 10, C_CYAN, 30);
        txt(F_L, modeTitle(m), 26, y + 19, ML, sel ? C_CYAN : C_INK);
        String d = m == AM_MANUAL ? String("One heater, you pick the level") :
                   m == AM_THERMO ? "Holds " + uTs(acfg.sp) + "; the second heater helps on a cold start" :
                                    "Starts at " + uTs(acfg.frostOn) + ", stops at " + uTs(acfg.frostOff);
        txt(F_S, d, 26, y + 39, ML, C_DIM, 380);
        if (acfg.mode == m && m != AM_MANUAL) txt(F_LBL, "RUNNING", 452, y + 19, MR, C_GREEN);
        else if (sel) icon(IC_check, 438, y + 15, C_CYAN);
        hit(10, y, 460, MC_H, A_MODE_PICK, m, 10);
    }
    txt(F_LBL, "LEAD HEATER", 14, LEAD_Y + 17, ML, C_DIM);
    txt(F_S, "starts first", 14, LEAD_Y + 35, ML, C_FAINT);
    const char *const nm[3] = { "TAKE TURNS", "HEATER 1", "HEATER 2" };
    int cur = dcfg.alt ? 0 : dcfg.fix + 1;
    for (int k = 0; k < 3; k++) {
        int x = LEAD_X0 + k * LEAD_DX;
        ctl(x, LEAD_Y, LEAD_W, LEAD_H, A_LEAD, k, cur == k ? C_CYAN : 0);
        txt(F_SB, nm[k], x + LEAD_W / 2, LEAD_Y + LEAD_H / 2, MC, cur == k ? C_CYAN : C_INK);
    }
}

// ---------------------------------------------------------------------------
// HEATER detail, with the live cutaway from the card
// ---------------------------------------------------------------------------
struct HClip { const char *cur = nullptr; bool once = false; const char *then = nullptr; uint32_t t0 = 0; bool started = false; int lastK = -1; int8_t heater = -1;
               const char *family = nullptr; bool onceDone = false; } hclip;
const char *burnClip(int lv) { return lv <= 2 ? "c_burn_lo" : lv <= 4 ? "c_burn_md" : "c_burn_hi"; }
void clipFor(int i, const char *&clip, bool &once, const char *&then) {
    Life l = lifeNow(i); once = false; then = nullptr; clip = nullptr;
    switch (l) {
        case LF_ONSENT: case LF_STARTING: clip = "c_glow"; break;
        case LF_LIGHTING: clip = "c_light"; once = true; then = burnClip(HT[i].level); break;
        case LF_WARMING: case LF_READY: clip = burnClip(HT[i].level); break;
        case LF_OFFSENT: case LF_BURNOFF: case LF_CLEARING: clip = "c_stop"; once = true; then = "c_cool"; break;
        case LF_COOLING: clip = "c_cool"; break;
        case LF_OFF: case LF_FAULT: clip = "c_off"; break;
        default: break;
    }
}
const char *clipCaption(int i) {
    switch (lifeNow(i)) {
        case LF_ONSENT: case LF_STARTING: return "STARTING \xC2\xB7 GLOW PLUG HEATING";
        case LF_LIGHTING: return "LIGHTING \xC2\xB7 FUEL ON";
        case LF_WARMING: return "WARMING UP";
        case LF_READY: return "RUNNING";
        case LF_OFFSENT: case LF_BURNOFF: case LF_CLEARING: return "STOPPING \xC2\xB7 BURNING OFF";
        case LF_COOLING: return "COOLING DOWN \xC2\xB7 FAN PURGE";
        case LF_OFF: return "OFF";
        case LF_FAULT: return "FAULT";
        default: return "";
    }
}
// keeps panelSpr showing the right frame; returns true if there's a picture to show
bool heaterClipTick(int i) {
    if (!sm.anim || !sm.animHeater || !panelSpr) return false;
    if (hclip.heater != i) { hclip = HClip(); hclip.heater = i; panelSpr->fillScreen(C_DEEP); }
    const char *want; bool once; const char *then;
    clipFor(i, want, once, then);
    // a one-shot (lighting, stopping) plays once per time the heater gets there, then its loop holds
    if (!hclip.family || !want || strcmp(hclip.family, want)) { hclip.family = want; hclip.onceDone = false; }
    if (once && hclip.onceDone) { want = then; once = false; then = nullptr; }
    // a one-shot still playing that leads to what we want now: let it finish
    bool keep = hclip.cur && hclip.once && hclip.started && hclip.then && want && !strcmp(hclip.then, want);
    if (!keep && (!hclip.cur || !want || strcmp(hclip.cur, want))) {
        hclip.cur = want; hclip.once = once; hclip.then = then; hclip.started = false; hclip.lastK = -1;
    }
    if (!hclip.cur) return false;
    if (!packWant(packSmall, hclip.cur)) return hclip.lastK >= 0 || packSmall.loading;   // loading: keep the last picture
    if (!hclip.started) { hclip.t0 = millis(); hclip.started = true; }
    bool done = false;
    int k = packFrameAt(packSmall, hclip.t0, &done);
    if (hclip.once && done) {
        hclip.onceDone = true;
        if (hclip.then) { hclip.cur = hclip.then; hclip.once = false; hclip.then = nullptr; hclip.started = false; }
        return true;
    }
    if (k != hclip.lastK && packDraw(packSmall, k, panelSpr, 0, 0)) hclip.lastK = k;
    return hclip.lastK >= 0;
}
void drawHeater() {
    int i = selH; Htr &h = HT[i]; Life l = lifeNow(i);
    bgCopy(BG_HEATER);
    drawStatusBar();
    // the picture
    const int px = HA_X + 2, py = HA_Y + 2;
    if (heaterClipTick(i)) {
        panelSpr->pushSprite(g, px, py);
        String cap = clipCaption(i);
        if (l == LF_READY || l == LF_WARMING) cap += "  \xC2\xB7  LEVEL " + String(h.level);
        if (cap.length()) { darken(px, py + 160 - 24, 264, 24, 150); txt(F_LBL, cap, px + 10, py + 160 - 12, ML, l == LF_FAULT ? C_RED : C_INK, 244); }
    } else {
        heaterIcon(i, px + 120, py + 50);
        uint16_t col; String lab = lifeLabel(i, col);
        txt(F_M, lab, px + 132, py + 94, MC, col, 240);
        txt(F_S, !sm.anim || !sm.animHeater ? "Animations are off here (SETUP > ART)" : !smSdOk ? "No SD card - no animation" :
                 (l == LF_ABSENT ? "Nothing on Nano D" + String(busOf(i) + 2) : String("")), px + 132, py + 118, MC, C_FAINT, 240);
    }
    // right column
    txt(F_L, "HEATER " + String(i + 1), HR_X + 2, 52, ML, C_INK);
    String tag = roleTag(i); if (tag.length()) txt(F_LBL, tag, HR_X + 4 + tw(F_L, "HEATER 1") + 8, 53, ML, C_CYAN);
    ctl(HB_X, HB_Y, HB_W, HB_H, A_GOTO, S_HOME); icon(IC_back, HB_X + 17, HB_Y + 4, C_SOFT);
    uint16_t col; String lab = lifeLabel(i, col);
    txt(F_L, lab, HR_X + 10, 92, ML, col, 170);
    String why;
    if (gate.p[i].cmd) why = String(gate.p[i].cmd == DC_ON ? "Start waits: " : "Stop waits: ") + gate.msg[i];
    else if (l == LF_ABSENT) why = "Nothing answering on Nano D" + String(busOf(i) + 2) + " (its blue wire)";
    else if (h.alertTxt.length()) why = h.alertTxt;
    else if (l >= LF_ONSENT && l != LF_READY && l != LF_COOLING) { why = lifeWhy(l); why.replace("\xC2\xB0", " "); }
    else if (acfg.mode == AM_THERMO && dout.helper == i && dout.msg[0] && l == LF_READY) { why = dout.msg; why.replace("\xC2\xB0", " "); }   // v1.3.9: the helper - when it shuts off
    txtWrap(F_S, why, HR_X + 10, 112, 15, C_DIM, 170, 2);
    float c = chamberNow(i);
    txt(F_LBL, "CHAMBER", HR_X + 10, 146, ML, C_FAINT);  txt(F_SB, uTs(c), HR_X + 10, 160, ML, C_INK);
    txt(F_LBL, "SUPPLY", HR_X + 96, 146, ML, C_FAINT);   txt(F_SB, h.volts > 0 ? String(h.volts) + " V" : String("--"), HR_X + 96, 160, ML, C_INK);
    txt(F_LBL, "TODAY", HR_X + 10, 176, ML, C_FAINT);    txt(F_SB, fmtDur(h.todayRunS), HR_X + 10, 190, ML, C_INK);
    txt(F_LBL, "STARTS", HR_X + 96, 176, ML, C_FAINT);   txt(F_SB, String(h.starts), HR_X + 96, 190, ML, C_INK);
    // levels
    int target = acfg.mode == AM_MANUAL ? h.lvT : (h.autoT >= 1 ? h.autoT : 0);
    bool going = lifeGoing(l) || gate.p[i].cmd == DC_ON;
    for (int k = 1; k <= 6; k++) {
        int x = LV_X0 + (k - 1) * LV_DX; bool cur = going && h.level == k;
        ctl(x, LV_Y, LV_W, LV_H, going ? A_H_LEVEL : A_NONE, k, cur ? C_CYAN : 0);
        if (target == k && !cur && going) chamfLine(x, LV_Y, LV_W, LV_H, 8, C_AMBER);
        txt(F_XL, String(k), x + LV_W / 2, LV_Y + LV_H / 2 - 2, MC, cur ? C_CYAN : going ? C_INK : C_FAINT);
    }
    bool running = h.state == "RUN" || gate.p[i].cmd == DC_ON;
    bool canStart = l == LF_OFF || l == LF_FAULT || l == LF_COOLING;
    String ss = running ? (gate.p[i].cmd == DC_ON ? "CANCEL" : "STOP") : "START";
    uint16_t sc = running ? C_AMBER : canStart ? C_GREEN : C_FAINT;
    ctl(SS_X, LV_Y, SS_W, LV_H, running ? A_H_STOP : A_H_START, i, 0, 10);
    icon(IC_power, SS_X + SS_W / 2 - 12, LV_Y + 7, sc); txt(F_SB, ss, SS_X + SS_W / 2, LV_Y + 45, MC, sc);
    txt(F_S, going ? (acfg.mode == AM_MANUAL ? "Levels: one press at a time once it's hot" : "A level button here switches to MANUAL") : "Levels work once it's running",
        LV_X0, 292, ML, C_FAINT, 460);
}

// ---------------------------------------------------------------------------
// SETUP
// ---------------------------------------------------------------------------
void optRow(int y, const char *label, const char *const *names, const int *vals, int n, int cur, uint8_t act, const bool *dim = nullptr) {
    txt(F_SB, label, 24, y + 20, ML, C_SOFT);
    const int x0 = 150, span = 470 - 12 - x0; int bw = span / n - 6;
    for (int k = 0; k < n; k++) {
        bool sel = vals[k] == cur; int x = x0 + k * (bw + 6);
        ctlDraw(x, y, bw, 40, act, vals[k], sel ? C_CYAN : 0);
        txt(F_LBL, names[k], x + bw / 2, y + 21, MC, sel ? C_CYAN : (dim && dim[k]) ? C_FAINT : C_INK, bw - 6);
    }
}
void drawSetup() {
    bgCopy(BG_SETUP);
    const char *tabs[6] = { "SCREEN", "ART", "DIAG", "VOLTS", "SYSTEM", "" };
    for (int t = 0; t < 6; t++) {
        int x = t * TAB_W + (t == 0 ? 2 : 1), w = TAB_W - 3; bool sel = t == setTab;
        ctl(x, 2, w, TAB_H - 4, t == TAB_BACK ? A_GOTO : A_TAB, t == TAB_BACK ? S_HOME : t, sel ? C_CYAN : 0);
        if (t == TAB_BACK) icon(IC_back, x + w / 2 - 12, 8, C_SOFT);
        else txt(F_SB, tabs[t], x + w / 2, 21, MC, sel ? C_CYAN : C_INK, w - 4);
    }
    if (toastOn()) txt(F_S, toast, 24, 60, ML, toastBad ? C_RED : C_AMBER, 430);
    if (setTab == TAB_SCREEN) {
        static const char *const n2[] = { "1 MIN", "2 MIN", "5 MIN" };            static const int v2[] = { 1, 2, 5 };
        static const char *const n3[] = { "5 MIN", "10 MIN", "20 MIN", "NEVER" };  static const int v3[] = { 5, 10, 20, 0 };
        txt(F_SB, "Screen saver", 24, 94, ML, C_SOFT);
        ctlDraw(150, 74, 308, 40, A_GOTO, S_PICK, C_CYAN);
        txt(F_SB, SAVER_NAME[sm.saver < SAV_COUNT ? sm.saver : 0], 166, 94, ML, C_CYAN);
        txt(F_LBL, "CHOOSE / TRY  >", 446, 95, MR, C_INK);
        optRow(122, "Saver after", n2, v2, 3, sm.saverMin, A_SAVMIN);
        optRow(170, "Then off", n3, v3, 4, sm.offMin, A_OFFMIN);
        txt(F_SB, "Brightness", 24, 238, ML, C_SOFT);
        ctlDraw(150, 218, 62, 40, A_BL_DN, 0); txt(F_XL, "-", 181, 236, MC, C_SOFT);
        ctlDraw(218, 218, 62, 40, A_BL_UP, 0); txt(F_XL, "+", 249, 236, MC, C_SOFT);
        txt(F_M, String((int)lroundf(sm.bl * 100.0f / 255)) + "%", 296, 238, ML, C_INK);
        ctlDraw(368, 218, 90, 40, A_FLIP, 0); txt(F_LBL, "FLIP 180", 413, 239, MC, C_INK);
        txt(F_SB, "Try it", 24, 286, ML, C_SOFT);
        ctlDraw(150, 266, 150, 40, A_DEMO_SAVER, 0, 0); txt(F_SB, "SAVER NOW", 225, 286, MC, sm.saver == SAV_NONE ? C_FAINT : C_INK);
        txt(F_S, sm.saver == SAV_3D && animOnCard <= 0 ? "No card art: pixel fire instead" : "a tap ends it", 312, 286, ML, C_FAINT, 150);
    } else if (setTab == TAB_ART) {
        // style picker
        txt(F_SB, "Style", 24, 94, ML, C_SOFT);
        ctlDraw(150, 74, 48, 40, A_STYLE, -1); txt(F_L, "<", 174, 92, MC, nStyles > 1 ? C_INK : C_FAINT);
        ctlDraw(410, 74, 48, 40, A_STYLE, 1);  txt(F_L, ">", 434, 92, MC, nStyles > 1 ? C_INK : C_FAINT);
        hit(204, 74, 200, 40, A_STYLE, 1);
        txt(F_L, nStyles ? styleName(animStyle) : String("NO CARD ART"), 304, 86, MC, nStyles ? C_CYAN : C_FAINT, 200);
        int si = styleIndex(animStyle);
        txt(F_LBL, nStyles ? String(si + 1) + " OF " + String(nStyles) + "  \xC2\xB7  " + String(animOnCard) + "/" + String(ANIM_COUNT) + " CLIPS" : String("PUT THE ART ON THE CARD (/files)"),
            304, 106, MC, nStyles && animOnCard < ANIM_COUNT ? C_AMBER : C_DIM, 200);
        // where it plays
        const int bx = 150, bw = 98, dx = 104;
        auto tog = [&](int k, int y, const char *lab, bool on, uint8_t act) {
            ctlDraw(bx + k * dx, y, bw, 40, act, 0, on && sm.anim ? C_CYAN : 0);
            txt(F_LBL, lab, bx + k * dx + bw / 2, y + 14, MC, on && sm.anim ? C_CYAN : C_FAINT, bw - 6);
            txt(F_LBL, on ? "ON" : "OFF", bx + k * dx + bw / 2, y + 28, MC, on && sm.anim ? C_INK : C_FAINT);
        };
        txt(F_SB, "Play at", 24, 142, ML, C_SOFT);
        tog(0, 122, "STARTUP", sm.bootAnim, A_BOOTANIM);
        tog(1, 122, "ON / OFF", sm.animOnOff, A_ANIM_OO);
        tog(2, 122, "HEATER", sm.animHeater, A_ANIM_HT);
        txt(F_SB, "Animations", 24, 190, ML, C_SOFT);
        ctlDraw(bx, 170, bw * 2 + 6, 40, A_ANIM, 0, sm.anim ? C_CYAN : 0); txt(F_SB, sm.anim ? "ALL ON" : "ALL OFF", bx + bw + 3, 190, MC, sm.anim ? C_CYAN : C_INK);
        ctlDraw(bx + 2 * dx, 170, bw, 40, A_RELOAD, 0); txt(F_LBL, "RELOAD ART", bx + 2 * dx + bw / 2, 191, MC, C_INK, bw - 6);
        txt(F_SB, "Try it", 24, 238, ML, C_SOFT);
        ctlDraw(bx, 218, bw * 2 + 6, 40, A_DEMO_REEL, 0); txt(F_SB, "SHOWREEL", bx + bw + 3, 238, MC, animOnCard > 0 ? C_INK : C_FAINT);
        ctlDraw(bx + 2 * dx, 218, bw, 40, A_DEMO_SAVER, 0); txt(F_LBL, "SAVER", bx + 2 * dx + bw / 2, 239, MC, C_INK);
        txt(F_S, "Showreel plays every clip in this style; < > change style while it runs. The saver's own pick is on SCREEN.",
            24, 282, ML, C_FAINT, 440);
    } else if (setTab == TAB_DIAG) {
        if (!toastOn()) txt(F_S, diagTop(), 24, 60, ML, smWorst ? C_AMBER : C_GREEN, 316);
        for (int i = 0; i < DROWS; i++) {
            int y = 74 + i * 23;
            if (i) g->drawFastHLine(20, y, 440, C_TRACK);
            g->fillSmoothCircle(28, y + 12, 5, drows[i].st == ST_OK ? C_GREEN : drows[i].st == ST_BAD ? C_RED : C_AMBER);
            txt(F_LBL, drows[i].name, 40, y + 12, ML, C_DIM);
            txt(F_S, drows[i].text, 132, y + 12, ML, C_INK, 330);
        }
        ctlDraw(350, 45, 114, 28, A_GOTO, S_MSG, 0, 6); txt(F_LBL, "MESSAGES  >", 407, 59, MC, smMsgN ? C_INK : C_FAINT);   // v1.4.0
    } else if (setTab == TAB_VOLTS) {
        float v = battV();
        txt(F_S, "Battery - press + / - until this matches your volt meter, then SAVE", 24, 66, ML, C_DIM, 430);
        txt(F_BIG, isnan(v) ? String("--.--") : String(v, 2), 22, 118, ML, battPlausible() ? C_INK : C_AMBER);
        txt(F_L, "V", 26 + tw(F_BIG, isnan(v) ? String("--.--") : String(v, 2)), 132, ML, C_DIM);
        txt(F_S, "pin IO2 " + String(isnan(smPinV) ? 0.0f : smPinV, 3) + " V  x 5", 300, 104, ML, C_DIM);
        txt(F_S, "trim " + String(sm.trim, 4), 300, 124, ML, C_DIM);
        bool dirty = fabsf(sm.trim - prefs.getFloat("vTrim", 1.0f)) > 0.00005f;
        txt(F_S, dirty ? "Changed - not saved yet" : battPlausible() ? "Saved value in use" : drows[4].text, 24, 164, ML,
            dirty ? C_AMBER : battPlausible() ? C_GREEN : C_AMBER, 430);
        static const char *const nm[4] = { "- 0.10", "- 0.01", "+ 0.01", "+ 0.10" }; static const int st[4] = { -10, -1, 1, 10 };
        for (int k = 0; k < 4; k++) { ctlDraw(20 + k * 110, 180, 102, 50, A_V_STEP, st[k]); txt(F_M, nm[k], 71 + k * 110, 205, MC, C_INK); }
        ctlDraw(20, 242, 212, 56, A_V_SAVE, 0, dirty ? C_GREEN : 0, 10); txt(F_M, "SAVE", 126, 270, MC, dirty ? C_GREEN : C_INK);
        ctlDraw(240, 242, 212, 56, A_V_RESET, 0, 0, 10);                 txt(F_SB, "RESET TO 1.000", 346, 270, MC, C_INK);
    } else {
        String ip = WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString() : String("192.168.4.1 (hotspot)");
        txt(F_L, "ShedlYnk  v" FW_VER, 24, 76, ML, C_INK);
        txt(F_S, "heater logic 2.2.1  \xC2\xB7  Nano bridge v" + String(bridgeVer / 10) + "." + String(bridgeVer % 10), 24, 100, ML, C_DIM, 430);
        txt(F_M, "http://shedlynk.local", 24, 126, ML, C_CYAN);
        txt(F_S, ip + "   \xC2\xB7   card files: /files", 24, 148, ML, C_DIM, 430);
        txt(F_S, drows[9].text, 24, 168, ML, C_FAINT, 430);
        const int bw = 138, bx = 20, dx = 146;
        auto onoff = [&](int k, int y, const String &lab, bool on, uint8_t act) {
            ctlDraw(bx + k * dx, y, bw, 46, act, 0, on ? C_CYAN : 0);
            txt(F_SB, lab, bx + k * dx + bw / 2, y + 23, MC, on ? C_CYAN : C_INK, bw - 8);
        };
        ctlDraw(bx, 188, bw, 46, A_UNITS, 0); txt(F_SB, String("UNITS  ") + (unitF ? "\xC2\xB0" "F" : "\xC2\xB0" "C"), bx + bw / 2, 211, MC, C_INK);
        onoff(1, 188, String("SOUNDS ") + (sm.sfxOn ? "ON" : "OFF"), sm.sfxOn, A_SFX);
        bool armed = restartArmMs && millis() - restartArmMs < 4000;
        ctlDraw(bx + 2 * dx, 188, bw, 46, A_RESTART, 0, armed ? C_AMBER : 0);
        txt(F_SB, armed ? "TAP AGAIN" : "RESTART", bx + 2 * dx + bw / 2, 211, MC, armed ? C_AMBER : C_INK);
        // v1.4.0: heater wires - which Nano pin is heater 1 (so the numbers follow the heaters, not the pins)
        txt(F_SB, "Heater 1 on", 24, 264, ML, C_SOFT);
        ctlDraw(150, 244, 150, 40, A_SWAP, 0, !busSwap ? C_CYAN : 0); txt(F_SB, "NANO D2", 225, 264, MC, !busSwap ? C_CYAN : C_INK);
        ctlDraw(308, 244, 150, 40, A_SWAP, 1, busSwap ? C_CYAN : 0);  txt(F_SB, "NANO D3", 383, 264, MC, busSwap ? C_CYAN : C_INK);
        txt(F_S, busSwap ? "Wires swapped at the Nano - heater 2 is on D2" : "Normal wiring - heater 2 is on D3", 150, 298, ML, C_FAINT, 310);
        if (sm.sfxOn) txt(F_S, "No speaker driver yet - silent", 24, 298, ML, C_FAINT, 120);
    }
}

// ---------------------------------------------------------------------------
// Savers
// ---------------------------------------------------------------------------
int saverHeater() {           // the busiest heater
    int best = 0, score = -1;
    for (int i = 0; i < NH; i++) {
        Life l = lifeNow(i);
        int s = (l == LF_WARMING || l == LF_READY) ? 4 : (l >= LF_ONSENT && l <= LF_LIGHTING) ? 3 : (l >= LF_OFFSENT && l <= LF_COOLING) ? 2 : l == LF_OFF ? 1 : 0;
        if (s > score) { score = s; best = i; }
    }
    return best;
}
const char *spinClip() {
    Life l = lifeNow(saverHeater());
    if (l == LF_WARMING || l == LF_READY) return "spin_burn";
    if (l == LF_ONSENT || l == LF_STARTING || l == LF_LIGHTING) return "spin_glow";
    if (l >= LF_OFFSENT && l <= LF_COOLING) return "spin_cool";
    return "spin_off";
}
int saverMaxLevel() {
    int m = 0;
    for (int i = 0; i < NH; i++) { Life l = lifeNow(i); if ((l == LF_WARMING || l == LF_READY) && HT[i].level > m) m = HT[i].level; }
    return m;
}
void drawSaverInfo() {
    const int cx = 390;
    String ts = timeStr();
    txt(F_XL, ts.length() ? ts : String("--:--"), cx, 62, MC, C_INK);
    txt(F_LBL, "ROOM", cx, 104, MC, C_DIM);
    float r = roomNow();
    String v = isnan(r) ? String("--") : String(uT(r));
    txt(F_BIG, v, cx, 144, MC, isnan(r) ? C_FAINT : C_INK);
    if (!isnan(r)) txt(F_M, unitF ? "\xC2\xB0" "F" : "\xC2\xB0" "C", cx + tw(F_BIG, v) / 2 + 3, 120, ML, C_MUTED);
    String sp = acfg.mode == AM_THERMO ? "SET " + uTs(acfg.sp) : acfg.mode == AM_FROST ? "FROST " + String(uT(acfg.frostOn)) + "-" + uTs(acfg.frostOff) : String("MANUAL");
    txt(F_SB, sp, cx, 190, MC, acfg.mode == AM_MANUAL ? C_DIM : C_PEACH);
    for (int i = 0; i < NH; i++) {
        int y = 212 + i * 32;
        heaterIcon(i, 318, y);
        uint16_t col; String lab = lifeLabel(i, col, true);
        txt(F_SB, "H" + String(i + 1) + "  " + lab, 350, y + 12, ML, col, 124);
    }
    if (battPlausible()) txt(F_S, String(battV(), 1) + " V", cx, 296, MC, C_DIM);
}
bool drawSaver3D() {
    if (!spinSpr || !sm.anim) return false;
    static uint32_t t0 = 0; static int lastK = -1; static const char *lastClip = nullptr; static char lastStyle[16] = "";
    const char *clip = spinClip();
    if (strcmp(lastStyle, animStyle)) { strlcpy(lastStyle, animStyle, sizeof(lastStyle)); lastK = -1; }
    if (!packWant(packBig, clip)) return lastK >= 0 && packBig.loading;      // loading: keep the last frame
    if (clip != lastClip) { lastClip = clip; if (!t0) t0 = millis(); }
    int k = packFrameAt(packBig, t0);                                        // a loop, by the clock (3D: one turn per 15 s)
    if (k != lastK && packDraw(packBig, k, spinSpr, 0, 0)) lastK = k;
    if (lastK < 0) return false;
    spinSpr->pushSprite(g, SV_X, SV_Y);
    int hi = saverHeater(); uint16_t col; String lab = lifeLabel(hi, col);
    txt(F_LBL, "HEATER " + String(hi + 1) + "  \xC2\xB7  " + lab, SV_X + SV_W / 2, 296, MC, col, 290);
    return true;
}
void drawSaver(float dt) {
    int ls = lfStyleOf(sm.saver); if (ls >= 0) { drawLogoSaver(ls, dt); return; }
    if (sm.saver == SAV_FIRE) { drawFire(dt); return; }
    if (sm.saver == SAV_BIG) { drawBigTemp(); return; }
    if (sm.saver == SAV_BOUNCE) { drawBounce(dt); return; }
    if (sm.saver == SAV_NIGHT) {
        g->fillScreen(0x0000);
        String ts = timeStr();
        txt(F_BIG, ts.length() ? ts : String("--:--"), 240, 134, MC, 0x6BF1 /* #6f7d8a */);
        float r = roomNow();
        txt(F_L, isnan(r) ? String("--") : uTs(r), 240, 200, MC, 0x4A49);
        String h; for (int i = 0; i < NH; i++) { uint16_t c; h += (i ? "    H2 " : "H1 ") + lifeLabel(i, c, true); }
        txt(F_LBL, h, 240, 236, MC, 0x3186);
        return;
    }
    bgCopy(BG_SAVER);
    txt(F_LBL, String("ShedlYnk"), SV_X + SV_W / 2, 22, MC, C_FAINT);
    if (!drawSaver3D()) { drawLogoSaver(lf::PIXEL, dt); return; }       // no card art: the pixel logo fire instead
    drawSaverInfo();
}

// ---------------------------------------------------------------------------
// ON / OFF clips
// ---------------------------------------------------------------------------
struct Overlay { bool on = false; const char *clip = nullptr; String title, sub; uint16_t col = C_AMBER; uint32_t asked = 0, t0 = 0; bool started = false; } ov;
void ovStart(const char *clip, const String &title, const String &sub, uint16_t col) {
    if (!sm.anim || !sm.animOnOff || !smSdOk || animOnCard <= 0) return;
    ov.on = true; ov.clip = clip; ov.title = title; ov.sub = sub; ov.col = col; ov.asked = millis(); ov.started = false;
    packWant(packBig, clip);
}
bool drawOverlay() {
    if (!ov.on) return false;
    if (!packWant(packBig, ov.clip)) {
        if (!packBig.loading || millis() - ov.asked > 2500) { ov.on = false; return false; }     // not on the card / too slow: skip it
    } else if (!ov.started) { ov.started = true; ov.t0 = millis(); }
    g->fillScreen(C_BG);
    bool done = false;
    if (ov.started) packDraw(packBig, packFrameAt(packBig, ov.t0, &done), g, 0, OV_Y);
    txt(F_L, ov.title, 240, 20, MC, ov.col);
    txt(F_S, ov.sub, 240, 300, MC, C_DIM, 460);
    if (done) { ov.on = false; smForcePush = true; }
    return true;
}

// ---------------------------------------------------------------------------
// SHOWREEL: every clip of the picked style in turn, so styles can be compared on the glass
// ---------------------------------------------------------------------------
struct ReelItem { const char *clip, *title; uint16_t holdMs; };
const ReelItem REEL[] = {
    { "boot", "STARTUP", 0 },                          { "w_ignite", "ON PRESSED", 0 },
    { "c_off", "HEATER \xC2\xB7 OFF", 3000 },          { "c_glow", "HEATER \xC2\xB7 GLOW PLUG", 3000 },
    { "c_light", "HEATER \xC2\xB7 LIGHTING", 0 },       { "c_burn_lo", "HEATER \xC2\xB7 LEVEL 1-2", 3500 },
    { "c_burn_md", "HEATER \xC2\xB7 LEVEL 3-4", 3500 }, { "c_burn_hi", "HEATER \xC2\xB7 LEVEL 5-6", 3500 },
    { "c_stop", "HEATER \xC2\xB7 STOPPING", 0 },        { "c_cool", "HEATER \xC2\xB7 COOLING", 3000 },
    { "w_shutdown", "OFF PRESSED", 0 },                { "spin_off", "SAVER \xC2\xB7 OFF", 4000 },
    { "spin_glow", "SAVER \xC2\xB7 STARTING", 4000 },   { "spin_burn", "SAVER \xC2\xB7 BURNING", 5000 },
    { "spin_cool", "SAVER \xC2\xB7 COOLING", 4000 } };
const int REEL_N = sizeof(REEL) / sizeof(REEL[0]);
struct Reel { int i = 0; uint32_t t0 = 0, asked = 0; bool started = false; } reel;
void reelGo(int i) { reel.i = (i % REEL_N + REEL_N) % REEL_N; reel.started = false; reel.asked = millis(); packWant(packBig, REEL[reel.i].clip); smForcePush = true; }
void drawReel() {
    const ReelItem &it = REEL[reel.i];
    g->fillScreen(C_BG);
    bool ready = packWant(packBig, it.clip), full = false;
    if (ready) {
        if (!reel.started) { reel.started = true; reel.t0 = millis(); }
        int w = packBig.w, h = packBig.h; full = h >= SCR_H;
        int x = (SCR_W - w) / 2, y = full ? 0 : 40 + (240 - h) / 2;
        bool done = false; int k = packFrameAt(packBig, reel.t0, &done);
        packDraw(packBig, k, g, x, y);
        if (!full) chamfLine(x - 2, y - 2, w + 4, h + 4, 6, C_BORDER);
        uint32_t el = millis() - reel.t0, dur = (uint32_t)packBig.n * 1000 / (packBig.fps ? packBig.fps : 12);
        if (packBig.loop ? el >= it.holdMs : el >= dur + 700) reelGo(reel.i + 1);
    } else if (!packBig.loading && millis() - reel.asked > 900) {
        reelGo(reel.i + 1);                                                       // not in this style: skip it
    } else txt(F_S, String("loading ") + it.clip + "...", SCR_W / 2, 160, MC, C_DIM);
    if (full) { darken(0, 0, SCR_W, 34, 170); darken(0, 280, SCR_W, 40, 170); }
    txt(F_SB, "SHOWREEL  \xC2\xB7  " + styleName(animStyle), 12, 18, ML, C_CYAN, 230);
    txt(F_SB, it.title, SCR_W - 12, 18, MR, C_INK, 230);
    ctlDraw(8, 284, 112, 32, A_STYLE, -1);  txt(F_SB, "< STYLE", 64, 300, MC, nStyles > 1 ? C_INK : C_FAINT);
    ctlDraw(360, 284, 112, 32, A_STYLE, 1); txt(F_SB, "STYLE >", 416, 300, MC, nStyles > 1 ? C_INK : C_FAINT);
    txt(F_S, String(reel.i + 1) + " / " + String(REEL_N) + "  \xC2\xB7  tap to stop", SCR_W / 2, 300, MC, C_DIM);
}
// ---------------------------------------------------------------------------
// SAVER PICKER: a tile per saver; a tap picks it and plays it straight away (tap again to come back)
// ---------------------------------------------------------------------------
// ---------------------------------------------------------------------------
// v1.4.0: MESSAGES screen (tap the banner on HOME, or SETUP > DIAG > MESSAGES)
// ---------------------------------------------------------------------------
void drawMsgs() {
    bgCopy(BG_SAVER);
    darken(0, 0, SCR_W, SCR_H, 110);
    drawStatusBar();
    txt(F_L, "MESSAGES", 14, 52, ML, C_INK);
    txt(F_S, smMsgN ? "newest first  \xC2\xB7  since the last restart" : "nothing yet since the last restart", 150, 53, ML, C_DIM, 320);
    const int rows = 9, y0 = 72, dy = 22;
    int maxTop = smMsgN > rows ? smMsgN - rows : 0;
    if (msgTop > maxTop) msgTop = maxTop;
    if (msgTop < 0) msgTop = 0;
    for (int r = 0; r < rows && msgTop + r < smMsgN; r++) {
        const SmMsg &m = smMsgs[(smMsgHead + SMMSG_N - 1 - (msgTop + r)) % SMMSG_N];
        int y = y0 + r * dy;
        if (r) g->drawFastHLine(14, y - 2, 452, C_TRACK);
        txt(F_S, m.t, 16, y + 9, ML, C_FAINT);
        String s = m.s; if (m.n > 1) s += "  x" + String(m.n);
        txt(F_S, s, 92, y + 9, ML, m.col, 376);
    }
    ctlDraw(8, 276, 120, 38, A_GOTO, S_HOME); icon(IC_back, 18, 283, C_SOFT); txt(F_SB, "BACK", 78, 295, MC, C_INK);
    bool newer = msgTop > 0, older = msgTop + rows < smMsgN;
    ctlDraw(220, 276, 120, 38, A_MSG_PAGE, msgTop - rows); txt(F_SB, "NEWER", 280, 295, MC, newer ? C_INK : C_FAINT);
    ctlDraw(348, 276, 120, 38, A_MSG_PAGE, msgTop + rows); txt(F_SB, "OLDER", 408, 295, MC, older ? C_INK : C_FAINT);
}

void drawPick() {
    bgCopy(BG_SAVER);
    darken(0, 0, SCR_W, TAB_H, 90);
    txt(F_SB, "SCREEN SAVERS", 14, 21, ML, C_CYAN);
    txt(F_S, "tap one to pick it and try it", SCR_W - 14, 21, MR, C_DIM);
    for (int i = 0; i < SAV_COUNT; i++) {                                    // v1.3.7: 11 savers, 4 x 3 smaller tiles
        int c = i % 4, r = i / 4, x = 8 + c * 118, y = 44 + r * 76, w = 110, h = 70, iy = y + 7;
        bool sel = sm.saver == i, dim = i == SAV_3D && animOnCard <= 0;
        ctl(x, y, w, h, A_PICKSAV, i, sel ? C_CYAN : 0);
        uint16_t ic = sel ? C_CYAN : dim ? C_FAINT : C_SOFT;
        int cx = x + w / 2;
        switch (i) {
            case SAV_NONE:   icon(IC_power, cx - 12, iy, ic); break;
            case SAV_3D:     icon(*IC_FLAME[2], cx - 12, iy, ic); break;
            case SAV_NIGHT:  txt(F_XL, "12:00", cx, iy + 13, MC, ic); break;
            case SAV_FIRE:   icon(*IC_FLAME[(millis() / 150) % 4], cx - 12, iy, sel ? C_ORANGE : ic); break;
            case SAV_BIG:    txt(F_XL, "68\xC2\xB0", cx, iy + 13, MC, ic); break;
            case SAV_BOUNCE: { int t = (millis() / 60) % 40; int bx = t < 20 ? t : 40 - t; g->fillRoundRect(x + 30 + bx, iy + 6, 14, 10, 3, ic); } break;
            default: { static const uint16_t LC[5] = { C_ORANGE, C_AMBER, C_PEACH, C_CYAN, C_RED };
                       icon(*IC_FLAME[(millis() / 150 + i) % 4], cx - 12, iy, sel ? C_CYAN : LC[(i - SAV_LPIX) % 5]); } break;
        }
        txt(F_SB, SAVER_NAME[i], cx, y + 44, MC, sel ? C_CYAN : dim ? C_FAINT : C_INK, w - 8);
        txt(F_S, SAVER_NOTE[i], cx, y + 60, MC, dim ? C_FAINT : C_DIM, w - 8);
    }
    ctlDraw(8, 276, 150, 38, A_GOTO, S_SETUP); icon(IC_back, 18, 283, C_SOFT); txt(F_SB, "BACK", 90, 295, MC, C_INK);
    txt(F_S, toastOn() ? toast : String("Saver after ") + sm.saverMin + " min, then off " + (sm.offMin ? String(sm.offMin) + " min" : String("never")),
        320, 295, MC, toastOn() ? C_AMBER : C_FAINT, 300);
}

// ---------------------------------------------------------------------------
// The new savers: FIRE, BIG TEMP, BOUNCE (the TOUR is the HEATER saver walking through the styles)
// ---------------------------------------------------------------------------
// FIRE: the classic falling-heat fire at 1/3 size, in the infrared palette. Taller with the heater level,
// embers when everything is off.
const int FW = SCR_W / 3, FH = SCR_H / 3 + 1, FIRE_N = 40;
uint8_t *fireBuf = nullptr; uint16_t firePal[FIRE_N]; float fireSrc = 0; uint32_t fireRng = 0x1234567;
static inline uint32_t frnd() { fireRng ^= fireRng << 13; fireRng ^= fireRng >> 17; fireRng ^= fireRng << 5; return fireRng; }
void fireInit() {
    static const uint32_t ST[][2] = { {0, 0x05030f}, {5, 0x1a0a3d}, {11, 0x4a0c7a}, {17, 0x8e1670}, {22, 0xd4363a}, {28, 0xf77a12}, {33, 0xffc61a}, {37, 0xfff08a}, {39, 0xffffff} };
    for (int i = 0; i < FIRE_N; i++) {
        int j = 0; while (j < 7 && i > (int)ST[j + 1][0]) j++;
        float t = ST[j + 1][0] == ST[j][0] ? 0 : (float)(i - ST[j][0]) / (ST[j + 1][0] - ST[j][0]);
        uint32_t a = ST[j][1], b = ST[j + 1][1];
        int r = ((a >> 16) & 255) + (((int)((b >> 16) & 255) - (int)((a >> 16) & 255)) * t), gg = ((a >> 8) & 255) + (((int)((b >> 8) & 255) - (int)((a >> 8) & 255)) * t),
            bb = (a & 255) + (((int)(b & 255) - (int)(a & 255)) * t);
        firePal[i] = sw16(((r & 0xF8) << 8) | ((gg & 0xFC) << 3) | (bb >> 3));
    }
    if (!fireBuf) fireBuf = (uint8_t *)ps_malloc(FW * FH);
    if (fireBuf) memset(fireBuf, 0, FW * FH);
}
void drawFire(float dt) {
    if (!fireBuf || !canvas) { g->fillScreen(0x0000); return; }
    int lv = saverMaxLevel(); bool lighting = false, cooling = false;
    for (int i = 0; i < NH; i++) { Life l = lifeNow(i); if (l >= LF_ONSENT && l <= LF_LIGHTING) lighting = true; if (l >= LF_OFFSENT && l <= LF_COOLING) cooling = true; }
    float want = lv ? 24 + lv * 2.5f : lighting ? 20 : cooling ? 14 : 9;                 // off: a low bed of embers
    if (demoSaver) want = 10 + 29 * (0.5f - 0.5f * cosf(millis() * (2 * PI / 12000.0f)));  // preview: embers to full, every 12 s
    fireSrc += (want - fireSrc) * (dt * 1.5f > 1 ? 1 : dt * 1.5f);
    int src = (int)fireSrc; if (src >= FIRE_N) src = FIRE_N - 1;
    for (int x = 0; x < FW; x++) {                                                    // the bottom row feeds it
        int v = src - (int)(frnd() % 4); if (frnd() % 9 == 0) v -= 4;                       // a ragged edge
        fireBuf[(FH - 1) * FW + x] = v < 0 ? 0 : v;
    }
    for (int y = 1; y < FH; y++) for (int x = 0; x < FW; x++) {                     // heat rises, drifts, cools
        int s = y * FW + x, v = fireBuf[s];
        if (!v) { fireBuf[s - FW] = 0; continue; }
        uint32_t r = frnd() & 3; int d = s - FW - (int)r + 1; if (d < 0) d = 0;
        int nv = v - (int)(r & 1) - (src < 26 && (frnd() & 7) == 0 ? 1 : 0);
        fireBuf[d] = nv < 0 ? 0 : nv;
    }
    uint16_t *b = (uint16_t *)canvas->getBuffer();
    for (int y = 0; y < SCR_H; y++) {
        const uint8_t *row = fireBuf + (y / 3) * FW; uint16_t *o = b + y * SCR_W;
        for (int x = 0; x < FW; x++) { uint16_t c = firePal[row[x]]; o[0] = c; o[1] = c; o[2] = c; o += 3; }
    }
    String ts = timeStr(); float r = roomNow();
    darken(0, 0, SCR_W, 44, 120);
    txt(F_XL, ts.length() ? ts : String("--:--"), 16, 22, ML, C_INK);
    txt(F_XL, uTs(r), SCR_W - 16, 22, MR, C_INK);
    txt(F_LBL, demoSaver ? "PREVIEW  \xC2\xB7  FOLLOWS THE HEATERS" : "ShedlYnk", SCR_W / 2, 22, MC, demoSaver ? C_AMBER : C_DIM);
    String h; for (int i = 0; i < NH; i++) { uint16_t c; h += (i ? "     H2  " : "H1  ") + lifeLabel(i, c); }
    txt(F_LBL, h, SCR_W / 2, SCR_H - 14, MC, C_INK, 460);
}
// BIG TEMP: the room temperature as big as it gets, coloured by how far it is from the setpoint
void drawBigTemp() {
    bgCopy(BG_SAVER);
    int ox = ((millis() / 60000) % 5) * 3 - 6, oy = ((millis() / 60000) % 3) * 3 - 3;           // creep a little against burn-in
    float r = roomNow();
    String v = isnan(r) ? String("--") : String(uT(r));
    uint16_t col = C_INK;
    if (!isnan(r) && acfg.mode == AM_THERMO) { float d = r - acfg.sp; col = d < -2.5f ? C_CYAN : d > 1.5f ? C_AMBER : C_INK; }
    int w = tw(F_HUGE, v);
    txt(F_HUGE, v, SCR_W / 2 - 14 + ox, 140 + oy, MC, isnan(r) ? C_FAINT : col);
    txt(F_XL, unitF ? "\xC2\xB0" "F" : "\xC2\xB0" "C", SCR_W / 2 - 14 + w / 2 + 8 + ox, 84 + oy, ML, C_MUTED);
    txt(F_LBL, isnan(r) ? "NO ROOM SENSOR" : "ROOM", SCR_W / 2 + ox, 34 + oy, MC, C_DIM);
    String ts = timeStr(); txt(F_M, ts.length() ? ts : String("--:--"), SCR_W - 16 + ox, 22 + oy, MR, C_SOFT);
    String sp = acfg.mode == AM_THERMO ? "HOLDING " + uTs(acfg.sp) : acfg.mode == AM_FROST ? "FROST GUARD " + String(uT(acfg.frostOn)) + "-" + uTs(acfg.frostOff) : String("MANUAL");
    txt(F_SB, sp, SCR_W / 2 + ox, 236 + oy, MC, acfg.mode == AM_MANUAL ? C_DIM : C_PEACH);
    for (int i = 0; i < NH; i++) {
        int x = (NH == 1 ? 180 : 60 + i * 210) + ox, y = 262 + oy;
        heaterIcon(i, x, y); uint16_t c; String lab = lifeLabel(i, c);
        txt(F_SB, "H" + String(i + 1) + "  " + lab, x + 32, y + 12, ML, c, 170);
    }
}
// BOUNCE: name + room temp in a little panel drifting round the screen; it changes colour on each wall
float bncX = 60, bncY = 50, bncVX = 58, bncVY = 41; uint8_t bncCol = 0;
void drawBounce(float dt) {
    static const uint16_t COLS[] = { C_CYAN, C_AMBER, C_PEACH, C_GREEN, C_STEEL };
    const int W = 200, H = 112;
    bncX += bncVX * dt; bncY += bncVY * dt;
    if (bncX < 4) { bncX = 4; bncVX = fabsf(bncVX); bncCol++; } if (bncX > SCR_W - W - 4) { bncX = SCR_W - W - 4; bncVX = -fabsf(bncVX); bncCol++; }
    if (bncY < 4) { bncY = 4; bncVY = fabsf(bncVY); bncCol++; } if (bncY > SCR_H - H - 4) { bncY = SCR_H - H - 4; bncVY = -fabsf(bncVY); bncCol++; }
    uint16_t c = COLS[bncCol % 5];
    g->fillScreen(0x0000);
    int x = (int)bncX, y = (int)bncY;
    chamfTint(x, y, W, H, 10, C_DEEP, 255); chamfLine(x, y, W, H, 10, c);
    txt(F_SB, "ShedlYnk", x + W / 2, y + 16, MC, c);
    float r = roomNow();
    txt(F_BIG, isnan(r) ? String("--") : String(uT(r)), x + W / 2, y + 58, MC, C_INK);
    String h; for (int i = 0; i < NH; i++) { uint16_t cc; h += (i ? "  " : "") + String("H") + (i + 1) + " " + lifeLabel(i, cc, true); }
    txt(F_LBL, h, x + W / 2, y + 96, MC, C_DIM, W - 12);
}
void saverLeave() {}                     // v1.3.7: the style tour is gone; nothing to put back

// ---------------------------------------------------------------------------
// v1.3.7: the JR's logo savers - PIXEL FIRE, SHARP FIRE, THERMAL CAM, NEON SIGN, FLAME JOB
// ui_logofire.h draws them; this turns what the heaters are doing into how big the fire is.
// The busiest heater drives it: glow plug = the small yellow fire at the shield's point, then the fire
// follows the chamber (30 C small ... 190 C the whole logo burning), shut-down brings it back down,
// everything off = snow. SAVER NOW (the demo) runs one full heater cycle every 52 s instead.
// ---------------------------------------------------------------------------
bool lfWanted = true, lfFailed = false;
int lfStyleOf(uint8_t sav) {
    return sav == SAV_LPIX ? lf::PIXEL : sav == SAV_LSHARP ? lf::SHARP : sav == SAV_LIR ? lf::IR : sav == SAV_LNEON ? lf::NEON : sav == SAV_LJOB ? lf::JOB : -1;
}
static lf::In lfFrom(char st, float c) {                 // 'o' off, 'g' glow plug, 'r' burning, 'c' cooling, at chamber c
    lf::In in; in.chamberC = c; in.off = st == 'o'; in.glow = st == 'g'; in.cooling = st == 'c';
    if (st == 'g') in.target = .07f;
    else if (st == 'r') in.target = isnan(c) ? .5f : lf::clampf((c - 30) / 160, .1f, 1);
    else if (st == 'c') in.target = isnan(c) ? .15f : lf::clampf((c - 55) / 140, 0, 1);
    return in;
}
lf::In lfInput() {
    if (demoSaver) {                                      // the preview: off, glow plug, up to blazing, cool-down
        float s = fmodf((millis() - saverSinceMs) / 1000.0f + 3, 52), e;
        if (s < 7)  return lfFrom('o', 20);
        if (s < 12) return lfFrom('g', 20 + (s - 7) * 3);
        if (s < 28) { e = (s - 12) / 16; e = e < .5f ? 2 * e * e : 1 - powf(-2 * e + 2, 2) / 2; return lfFrom('r', 35 + 160 * e); }
        if (s < 35) return lfFrom('r', 195 + sinf(s * 1.5f) * 4);
        if (s < 49) { e = (s - 35) / 14; e = e < .5f ? 2 * e * e : 1 - powf(-2 * e + 2, 2) / 2; return lfFrom('c', 195 - 165 * e); }
        return lfFrom('o', 25);
    }
    lf::In in; float hot = NAN;
    for (int i = 0; i < NH; i++) {
        Life l = lifeNow(i); float c = chamberNow(i);
        if (!isnan(c) && (isnan(hot) || c > hot)) hot = c;
        lf::In h;
        if (l == LF_ONSENT || l == LF_STARTING) { h = lfFrom('g', c); h.glow = false; h.target = .03f; }
        else if (l == LF_LIGHTING) h = lfFrom('g', c);
        else if (l == LF_WARMING || l == LF_READY) { h = lfFrom('r', c); if (isnan(c)) h.target = lf::clampf(.25f + .12f * HT[i].level, .1f, 1); }
        else if (l >= LF_OFFSENT && l <= LF_COOLING) h = lfFrom('c', c);
        else continue;                                    // off, absent, silent: no say
        in.off = false; in.glow |= h.glow; in.cooling |= h.cooling; if (h.target > in.target) in.target = h.target;
    }
    in.chamberC = hot;
    return in;
}
void drawLogoSaver(int style, float dt) {
    uint16_t *b = cbuf();
    if (!b || lfFailed || !lf::init()) {
        if (b && !lfFailed) addLog("Logo saver: not enough PSRAM");
        lfFailed = true; g->fillScreen(0x0000); txt(F_SB, "LOGO SAVER: NOT ENOUGH MEMORY", 240, 160, MC, C_DIM); return;
    }
    lf::In in = lfInput();
    if (lfWanted) { lf::reset(in); lfWanted = false; }
    lf::step(style, dt, in); lf::render(style, b);
    if (style == lf::IR) {                                // the camera's read-outs
        txt(F_S, "Sp1  " + (isnan(in.chamberC) ? String("--") : String(in.chamberC, 1)) + "\xC2\xB0" "C", 12, 16, ML, C_INK);
        txt(F_S, "220", 452, 78, MR, C_INK); txt(F_S, "20", 452, 250, MR, C_INK);
    }
    String ts = timeStr(); float r = roomNow();
    txt(F_LBL, ts.length() ? ts : String("--:--"), 12, SCR_H - 14, ML, C_DIM);
    txt(F_LBL, uTs(r), SCR_W - 12, SCR_H - 14, MR, C_DIM);
    if (demoSaver) txt(F_LBL, "PREVIEW  \xC2\xB7  ONE FULL HEATER CYCLE", SCR_W / 2, style == lf::IR ? 34 : 14, MC, C_AMBER);
}

void setStyle(int dir) {
    if (nStyles < 1) { say("NO ART ON THE CARD", true); return; }
    int i = styleIndex(animStyle); i = ((i < 0 ? 0 : i + dir) % nStyles + nStyles) % nStyles;
    strlcpy(animStyle, styles[i].dir, sizeof(animStyle)); strlcpy(sm.style, animStyle, sizeof(sm.style)); smSave();
    animOnCard = styles[i].n; packBig.drop(); packSmall.drop(); hclip = HClip(); smForcePush = true;
    say("STYLE: " + styleName(animStyle));
}

// ---------------------------------------------------------------------------
// Frame, touch, actions
// ---------------------------------------------------------------------------
void smFrame(float dt = 0) {
    nHits = 0;
    if (drawOverlay()) { smPush(); return; }
    switch (scr) {
        case S_HOME:   drawHome(); break;
        case S_MODE:   drawMode(); break;
        case S_HEATER: drawHeater(); break;
        case S_SETUP:  drawSetup(); break;
        case S_SAVER:  drawSaver(dt); break;
        case S_DEMO:   drawReel(); break;
        case S_PICK:   drawPick(); break;
        case S_MSG:    drawMsgs(); break;
        default: break;
    }
    if (pressedMs && millis() - pressedMs < 170 && scr == pressedScr) lit(pressed.x, pressed.y, pressed.w, pressed.h, pressed.cut, C_CYAN, 70);
    smPush();
}
void cmdSay(const String &c, const String &h, int n = 0) {
    int code = 200; String m = coreCmd(c, h, n, code);
    if (code != 200) say(m, true); else if (m.startsWith("waiting")) say(m);
    addLog("  (screen) " + c + " " + h + (n ? " " + String(n) : String("")));
}
void smReloadArt() {
    packBig.drop(); packSmall.drop(); hclip = HClip(); themeFromCard = 0;
    // mount the card again, so one put in (or swapped) after power-up gets picked up
    SD_MMC.end(); smSdOk = false; smSdType = CARD_NONE; smSdMB = 0;
    if (SD_MMC.begin("/sdcard", false, false)) { smSdType = SD_MMC.cardType(); smSdOk = smSdType != CARD_NONE; smSdMB = SD_MMC.cardSize() / (1024ULL * 1024ULL); if (smSdOk) cardMigrate(); }
    for (int i = 0; i < BG_N; i++) loadBg(i);
    animScan(sm.style); smForcePush = true; smDirty = true;
}
void doAct(uint8_t act, int arg) {
    switch (act) {
        case A_GOTO: scr = arg; if (arg == S_MSG) msgTop = 0; break;
        case A_HEATER: selH = arg; scr = S_HEATER; break;
        case A_TAB: setTab = arg; break;
        case A_ON:
            if (sst.hiLatched) { say("MASTER SHUT-OFF: TOO WARM TO START", true); break; }
            if (sm.uiMode == AM_MANUAL) { cmdSay("on", String(dcfg.fix + 1)); ovStart("w_ignite", "IGNITION", "Manual \xC2\xB7 heater " + String(dcfg.fix + 1), C_AMBER); }
            else {
                setMode(sm.uiMode, "ON at the screen"); lastAutoMs = 0; say(String(modeTitle(sm.uiMode)) + " ON");
                ovStart("w_ignite", String(modeTitle(sm.uiMode)) + " ON",
                        sm.uiMode == AM_THERMO ? "Holding " + uTs(acfg.sp) + " \xC2\xB7 heaters start as needed" : "Keeping it above " + uTs(acfg.frostOn), C_AMBER);
            }
            break;
        case A_OFF:
            if (acfg.mode != AM_MANUAL) setMode(AM_MANUAL, "OFF at the screen");
            cmdSay("off", "all"); say("OFF - HEATERS COOL DOWN BY THEMSELVES");
            ovStart("w_shutdown", "SHUTTING DOWN", "Both heaters burn off and cool down by themselves", C_CYAN);
            break;
        case A_SP_DN: case A_SP_UP: {
            float stepC = unitF ? 5.0f / 9.0f : 0.5f, v = acfg.sp + (act == A_SP_UP ? stepC : -stepC);
            if (unitF) v = (lroundf(v * 9 / 5 + 32) - 32) * 5.0f / 9.0f;
            if (v > SP_MAX_C) { v = SP_MAX_C; say("70\xC2\xB0" "F IS THE HIGHEST SETPOINT"); }
            if (v < 4.4f) v = 4.4f;
            acfg.sp = v; saveAuto(); lastAutoMs = 0;
            break; }
        case A_MODE_PICK:                    // v1.4.0: the controller's real mode, same as the app (was: only what ON would run)
            sm.uiMode = arg; smSave();
            if (acfg.mode != arg) {
                setMode(arg, "picked at the screen"); lastAutoMs = 0;
                say(arg == AM_MANUAL ? String("MANUAL - HEATERS KEEP THEIR LEVELS") : String(modeTitle(arg)) + " ON");
            }
            break;
        case A_LEAD:
            if (arg == 0) dcfg.alt = true; else { dcfg.alt = false; dcfg.fix = arg - 1; }
            saveAuto(); addLog(dcfg.alt ? String("DUAL take turns leading: on (screen)") : "DUAL lead heater: heater " + String(dcfg.fix + 1) + " (screen)");
            break;
        case A_H_START: cmdSay("on", String(arg + 1)); break;
        case A_H_STOP:  if (gate.p[arg].cmd == DC_ON && HT[arg].state != "RUN") cmdSay("cancel", String(arg + 1)); else cmdSay("off", String(arg + 1)); break;
        case A_H_LEVEL: cmdSay("level", String(selH + 1), arg); break;
        case A_SAVER:  sm.saver = arg; smSave(); break;
        case A_SAVMIN: sm.saverMin = arg; smSave(); break;
        case A_OFFMIN: sm.offMin = arg; smSave(); break;
        case A_BL_DN:  sm.bl = sm.bl > 40 ? sm.bl - 25 : 15; tft->setBrightness(sm.bl); smSave(); break;
        case A_BL_UP:  sm.bl = sm.bl < 230 ? sm.bl + 25 : 255; tft->setBrightness(sm.bl); smSave(); break;
        case A_FLIP:   sm.rot = sm.rot == 1 ? 3 : 1; tft->setRotation(sm.rot); smSave(); smForcePush = true; break;
        case A_V_STEP: { float v = battV(); if (isnan(v) || smPinV < 0.3f) say("NOTHING ON IO2 TO CALIBRATE YET", true); else if (!calToMeter(v + arg / 100.0f)) say("THAT'S AS FAR AS THE TRIM GOES", true); break; }
        case A_V_SAVE:  smSave(); say("SAVED"); break;
        case A_V_RESET: sm.trim = 1.0f; say("TRIM BACK TO 1.000 - NOT SAVED YET"); break;
        case A_UNITS: unitF = !unitF; prefs.putBool("unitF", unitF); break;
        case A_SFX:   sm.sfxOn = !sm.sfxOn; smSave(); break;
        case A_ANIM:  sm.anim = !sm.anim; smSave(); if (!sm.anim) { packBig.drop(); packSmall.drop(); } break;
        case A_BOOTANIM: sm.bootAnim = !sm.bootAnim; smSave(); break;
        case A_RELOAD: smReloadArt(); say(String(nStyles) + " STYLES ON THE CARD  \xC2\xB7  " + styleName(animStyle) + " " + String(animOnCard) + "/" + String(ANIM_COUNT)); break;
        case A_STYLE:  setStyle(arg); if (scr == S_DEMO) reelGo(reel.i); break;
        case A_ANIM_OO: sm.animOnOff = !sm.animOnOff; smSave(); break;
        case A_ANIM_HT: sm.animHeater = !sm.animHeater; smSave(); if (!sm.animHeater) packSmall.drop(); break;
        case A_DEMO_REEL:
            if (!sm.anim || animOnCard <= 0) { say(!sm.anim ? "ANIMATIONS ARE OFF" : "NO ART ON THE CARD", true); break; }
            packSmall.drop(); scr = S_DEMO; reelGo(0); break;
        case A_HIDEALERT: hideAlert(); say("HIDDEN UNTIL SOMETHING CHANGES"); break;
        case A_SWAP:
            if ((arg != 0) == busSwap) break;
            if (!setBusSwap(arg != 0)) say("BOTH HEATERS OFF FIRST (NOT RUNNING OR COOLING)", true);
            else say(arg ? "SWAPPED - HEATER 1 IS ON NANO D3" : "NORMAL - HEATER 1 IS ON NANO D2");
            break;
        case A_MSG_PAGE: msgTop = arg < 0 ? 0 : arg; break;
        case A_PICKSAV:
            if (arg < 0 || arg >= SAV_COUNT) break;
            sm.saver = arg; smSave();
            if (arg == SAV_NONE) { say("NO SAVER: THE SCREEN JUST GOES OFF"); break; }
            if (arg == SAV_3D && animOnCard <= 0) say("NO CARD ART: PIXEL FIRE INSTEAD", true);
            demoBack = S_PICK; doAct(A_DEMO_SAVER, 0); demoBack = S_PICK; break;
        case A_DEMO_SAVER:
            if (sm.saver == SAV_NONE) { say("PICK A SAVER FIRST (SCREEN TAB)", true); break; }
            if (scr != S_PICK) demoBack = S_SETUP;
            if (sm.saver == SAV_FIRE) fireInit(); lfWanted = true;
            scr = S_SAVER; demoSaver = true; saverSinceMs = millis(); smForcePush = true;
            if (sm.saver == SAV_NIGHT) tft->setBrightness(max(8, sm.bl / 5));
            break;
        case A_RESTART:
            if (restartArmMs && millis() - restartArmMs < 4000) { say("RESTARTING..."); addLog("RESTART from the screen"); smRestartPending = true; smRestartAt = millis() + 800; }
            else restartArmMs = millis();
            break;
    }
    smDirty = true;
}
void smWake() {
    if (scr == S_OFF || (scr == S_SAVER && sm.saver == SAV_NIGHT)) tft->setBrightness(sm.bl);
    if (scr == S_SAVER) saverLeave();
    if (scr == S_OFF || scr == S_SAVER) { scr = S_HOME; smDirty = true; smForcePush = true; }
    demoSaver = false; lastTouchMs = millis();
}
void onTap(int x, int y) {
    smTaps++; smLastTx = x; smLastTy = y;
    if (scr == S_SAVER && demoSaver) {                                   // saver started from SETUP: back to it
        demoSaver = false; saverLeave(); tft->setBrightness(sm.bl); scr = demoBack; packBig.drop(); lastTouchMs = millis(); smDirty = true; smForcePush = true; return;
    }
    if (scr == S_SAVER || scr == S_OFF) { smWake(); return; }           // the waking touch presses nothing
    lastTouchMs = millis();
    if (ov.on) { ov.on = false; smForcePush = true; smDirty = true; return; }   // a tap skips the ON / OFF clip
    for (int i = nHits - 1; i >= 0; i--)
        if (x >= hits[i].x && x < hits[i].x + hits[i].w && y >= hits[i].y && y < hits[i].y + hits[i].h) {
            pressed = hits[i]; pressedMs = millis(); pressedScr = scr;
            sfx(SFX_TAP); doAct(hits[i].act, hits[i].arg); return;
        }
    if (scr == S_DEMO) { scr = S_SETUP; setTab = TAB_ART; packBig.drop(); smDirty = true; smForcePush = true; }
}
void smWatch() {
    static uint8_t lastLife[NH] = { 0, 0 }; static bool lastHi = false, first = true;
    for (int i = 0; i < NH; i++) {
        Life l = lifeNow(i);
        if (!first && l != lastLife[i]) {
            smMsgLife(i, (Life)lastLife[i], l);       // v1.4.0: MESSAGES
            if (l == LF_FAULT) { sfx(SFX_FAULT); smWake(); }
            if (l == LF_WARMING && lastLife[i] == LF_LIGHTING) sfx(SFX_LIT);
            smDirty = true;
        }
        lastLife[i] = l;
    }
    if (sst.hiLatched && !lastHi && !first) { sfx(SFX_SHUTOFF); smWake(); }
    lastHi = sst.hiLatched; first = false;
    if (sm.uiMode != acfg.mode) { sm.uiMode = acfg.mode; smSave(); smDirty = true; }   // v1.4.0: the screen always shows the real mode (app too)
}
// how often to draw: only as often as something on screen can change
uint32_t frameGapMs() {
    if (ov.on) return 70;
    switch (scr) {
        case S_SAVER:
            switch (sm.saver) {
                case SAV_NIGHT: case SAV_BIG: return 1000;
                case SAV_FIRE: return 66;
                case SAV_BOUNCE: return 40;
                case SAV_3D: return sm.anim && animOnCard > 0 ? 70 : 50;
                case SAV_LPIX: case SAV_LNEON: case SAV_LJOB: return 50;      // v1.3.7 logo savers: 20 fps
                case SAV_LSHARP: case SAV_LIR: return 66;                      //   the two heavy ones: 15 fps
                default: return saverMaxLevel() ? 100 : 1000;
            }
        case S_PICK:   return 150;
        case S_DEMO:   return 40;
        case S_HEATER: return sm.anim && sm.animHeater && smSdOk ? 70 : 250;
        case S_HOME:   return anyAnimatedIcon() ? 90 : 500;
        default:       return 500;
    }
}
void smTick() {
    static uint32_t lastTouchPoll = 0, lastDraw = 0, lastWatch = 0; static bool wasDown = false;
    vbatTick();
    packTick(packSmall); packTick(packBig);
    if (millis() - lastTouchPoll >= 20) {
        lastTouchPoll = millis();
        int32_t x = 0, y = 0;
        bool down = smTouchFound && tft->getTouch(&x, &y) > 0;
        if (down && !wasDown) onTap(x, y);
        wasDown = down;
    }
    uint32_t now = millis();                                        // after the touch: lastTouchMs is never ahead of it
    if (now - lastWatch >= 1000) { lastWatch = now; smWatch(); }
    uint32_t idle = now - lastTouchMs;
    if (scr != S_SAVER && scr != S_OFF && scr != S_DEMO && !ov.on && idle > sm.saverMin * 60000UL) {
        if (sm.saver != SAV_NONE) {
            scr = S_SAVER; saverSinceMs = now; smDirty = true; smForcePush = true;
            if (sm.saver == SAV_FIRE) fireInit(); lfWanted = true;
            if (sm.saver == SAV_NIGHT) tft->setBrightness(max(8, sm.bl / 5));
        } else if (sm.offMin && idle > (sm.saverMin + sm.offMin) * 60000UL) { scr = S_OFF; tft->setBrightness(0); }
    }
    if (scr == S_SAVER && !demoSaver && sm.offMin && now - saverSinceMs > sm.offMin * 60000UL) { saverLeave(); scr = S_OFF; tft->setBrightness(0); packBig.drop(); }
    if (scr == S_OFF) return;
    if (pressedMs && now - pressedMs >= 170 && now - pressedMs < 400) { smDirty = true; pressedMs = 0; }
    if (smDirty || now - lastDraw >= frameGapMs()) {
        float dt = lastDraw ? (now - lastDraw) / 1000.0f : 0; if (dt > 0.5f) dt = 0.5f;
        lastDraw = now; smDirty = false;
        if (scr == S_SETUP) buildDiag();
        smFrame(dt);
    }
    if (smRestartPending && (int32_t)(now - smRestartAt) > 0) { if (histFs) { hlog.checkpoint(); blog.checkpoint(); histRingSave(); } delay(100); ESP.restart(); }   // v1.5.0: keep the 24 h
}

// ---------------------------------------------------------------------------
// Boot, splash, OTA
// ---------------------------------------------------------------------------
void smSplash(const char *msg) {
    static uint32_t last = 0; if (millis() - last < 400 && last) return; last = millis();
    bgCopy(BG_SAVER);
    txt(F_XL, "ShedlYnk", SCR_W / 2, 132, MC, C_INK);
    g->fillRect(SCR_W / 2 - 90, 154, 180, 2, C_AMBER);
    txt(F_SB, "v" FW_VER, SCR_W / 2, 176, MC, C_DIM);
    txt(F_SB, msg, SCR_W / 2, 228, MC, C_CYAN);
    smForcePush = true; smPush();
}
void smOtaScreen() {
    tft->setBrightness(sm.bl); bgCopy(BG_SAVER);
    txt(F_L, "UPDATING OVER WIFI", SCR_W / 2, 144, MC, C_INK);
    txt(F_S, "The heaters keep doing what they were doing.", SCR_W / 2, 180, MC, C_DIM);
    smForcePush = true; smPush();
}
void playBoot() {
    if (!sm.anim || !sm.bootAnim || !smSdOk || !canvas) return;
    if (!packLoadNow(packBig, "boot")) { packBig.drop(); return; }
    uint32_t t0 = millis(); int lastK = -1; bool done = false;
    smForcePush = true;
    bool tapped = false;
    while (!done && millis() - t0 < 9000) {                 // never hold up WiFi/OTA for long, whatever is on the card
        int k = packFrameAt(packBig, t0, &done);
        if (k != lastK) { packDraw(packBig, k, canvas, 0, 0); smPush(); lastK = k; }
        if (smTouchFound && millis() - t0 > 400) { int32_t tx, ty; if (tft->getTouch(&tx, &ty)) { tapped = true; break; } }   // tap skips it
        delay(5);
    }
    if (!tapped) delay(600);
    packBig.drop();
}

void smBegin() {
    pinMode(PIN_AMP_EN, OUTPUT); digitalWrite(PIN_AMP_EN, HIGH);          // speaker amp off
    pinMode(PIN_TP_RST, OUTPUT); digitalWrite(PIN_TP_RST, LOW); delay(10); digitalWrite(PIN_TP_RST, HIGH); delay(250);
    prefs.begin("heater", false);                                         // (setup() opens it again - same store)
    smLoad();
    gfxBegin(sm.invert, sm.swapRB, sm.toff, sm.rot, sm.bl);
    smTouchFound = tft->touchChipFound();
    SD_MMC.setPins(PIN_SD_CLK, PIN_SD_CMD, PIN_SD_D0, PIN_SD_D1, PIN_SD_D2, PIN_SD_D3);
    if (SD_MMC.begin("/sdcard", false, false)) { smSdType = SD_MMC.cardType(); smSdOk = smSdType != CARD_NONE; smSdMB = SD_MMC.cardSize() / (1024ULL * 1024ULL); if (smSdOk) cardMigrate(); }
    for (int i = 0; i < BG_N; i++) loadBg(i);
    dialBegin();
    animScan();
    panelSpr = new LGFX_Sprite(tft); panelSpr->setPsram(true); panelSpr->setColorDepth(16);
    if (!panelSpr->createSprite(HA_W - 4, HA_H - 4)) { delete panelSpr; panelSpr = nullptr; } else panelSpr->fillScreen(C_DEEP);
    spinSpr = new LGFX_Sprite(tft); spinSpr->setPsram(true); spinSpr->setColorDepth(16);
    if (!spinSpr->createSprite(SV_W, SV_H)) { delete spinSpr; spinSpr = nullptr; }
    pinMode(PIN_VBAT, INPUT); analogSetPinAttenuation(PIN_VBAT, ADC_11db);
    playBoot();
    lastTouchMs = millis();
    smSplash("Starting...");
}

// ---------------------------------------------------------------------------
// Web: hardware diagnostics, calibration, screen settings, screenshot, card files
// ---------------------------------------------------------------------------
void hHwTxt() {
    buildDiag();
    String t = "ShedlYnk v" FW_VER " - hardware\nTOP: "; t += diagTop(); t += "\n\n";
    const char *sn[3] = { "OK  ", "WAIT", "BAD " };
    for (int i = 0; i < DROWS; i++) {
        char b[240]; snprintf(b, sizeof(b), "[%s] %-11s %s%s%s\n", sn[drows[i].st], drows[i].name, drows[i].text, drows[i].hint[0] ? "\n                   -> " : "", drows[i].hint);
        t += b;
    }
    t += "\nscreen: invert="; t += sm.invert; t += " swap_rb="; t += sm.swapRB; t += " rot="; t += sm.rot; t += " bl="; t += sm.bl; t += " toff="; t += sm.toff;
    t += " saver="; t += sm.saver; t += " saver_min="; t += sm.saverMin; t += " off_min="; t += sm.offMin; t += " showing="; t += scr; t += canvas ? " (canvas)" : " (direct, no PSRAM)";
    t += "\nanimations: "; t += sm.anim ? "on" : "off"; t += "  startup "; t += sm.bootAnim ? "on" : "off";
    t += "  on/off "; t += sm.animOnOff ? "on" : "off"; t += "  heater "; t += sm.animHeater ? "on" : "off";
    t += "\nart style: "; t += styleName(animStyle); t += " ("; t += animOnCard; t += "/"; t += ANIM_COUNT; t += ")  on the card:";
    for (int i = 0; i < nStyles; i++) { t += " "; t += styleName(styles[i].dir); t += "="; t += styles[i].n; }
    t += "\nloaded: big="; t += packBig.name; t += packBig.ready ? " ready" : packBig.loading ? " loading" : "";
    t += ", small="; t += packSmall.name; t += packSmall.ready ? " ready" : packSmall.loading ? " loading" : "";
    t += "\nlast animation problem: "; t += animLastErr.length() ? animLastErr : String("none");
    t += "\nscreen pushes: "; t += smPushes; t += ", pixels sent "; t += (uint32_t)(smPushedPx / 1000); t += "k, fonts "; t += fontsOk ? "ok" : "FAILED";
    t += "\nbattery: pin_v="; t += String(smPinV, 4); t += " trim="; t += String(sm.trim, 5); t += " volts="; t += String(battV(), 2);
    t += "\nmode: "; t += modeName(acfg.mode); t += "  ON runs: "; t += modeName(sm.uiMode); t += "  setpoint_c="; t += String(acfg.sp, 2);
    t += "\n\nOther pages: /diag (black box)  /api/status  /api/words  /shot.bmp (what the screen shows)  /files (SD card)\n";
    server.send(200, "text/plain", t);
}
void hCal() {
    String msg = "ok";
    if (server.hasArg("meter")) { if (!calToMeter(server.arg("meter").toFloat())) msg = "Couldn't use that: need a reading on IO2 and a meter value near it"; }
    if (server.hasArg("trim"))  { float t = server.arg("trim").toFloat(); if (t > 0.8f && t < 1.25f) sm.trim = t; else msg = "trim must be 0.8 - 1.25"; }
    if (server.hasArg("save") && msg == "ok") { smSave(); msg = "Saved. Reading now " + String(battV(), 2) + " V (trim " + String(sm.trim, 4) + ")"; }
    smDirty = true;
    server.send(200, "text/plain", msg);
}
void hScreen() {
    bool restart = false;
    auto flip = [&](const char *k, bool cur) { String a = server.arg(k); return a == "toggle" ? !cur : a == "1"; };
    if (server.hasArg("inv"))  { sm.invert = flip("inv", sm.invert); restart = true; }
    if (server.hasArg("bgr"))  { sm.swapRB = flip("bgr", sm.swapRB); restart = true; }
    if (server.hasArg("toff")) { sm.toff = server.arg("toff").toInt() & 7; restart = true; }
    if (server.hasArg("rot"))  { String a = server.arg("rot"); sm.rot = a == "toggle" ? (sm.rot == 1 ? 3 : 1) : (a == "3" ? 3 : 1); tft->setRotation(sm.rot); smForcePush = true; }
    if (server.hasArg("bl"))   { int v = server.arg("bl").toInt(); sm.bl = v < 10 ? 10 : v > 255 ? 255 : v; tft->setBrightness(sm.bl); }
    if (server.hasArg("saver")) { int v = server.arg("saver").toInt(); if (v >= 0 && v < SAV_COUNT) sm.saver = v; }
    if (server.hasArg("anim"))  { sm.anim = flip("anim", sm.anim); }
    if (server.hasArg("boot"))  { sm.bootAnim = flip("boot", sm.bootAnim); }
    if (server.hasArg("onoff")) { sm.animOnOff = flip("onoff", sm.animOnOff); }
    if (server.hasArg("heater")) { sm.animHeater = flip("heater", sm.animHeater); packSmall.drop(); }
    if (server.hasArg("style")) {                                    // style=cartoon / style=3d / style=next
        String a = server.arg("style"); a.toLowerCase();
        if (a == "next") setStyle(1); else if (a == "prev") setStyle(-1);
        else { String d = a == "3d" ? String("") : a; int i = styleIndex(d.c_str());
               if (i < 0) { server.send(404, "text/plain", "no style '" + a + "' on the card"); return; }
               if (i != styleIndex(animStyle)) { strlcpy(animStyle, d.c_str(), sizeof(animStyle)); strlcpy(sm.style, animStyle, sizeof(sm.style)); animOnCard = styles[i].n; packBig.drop(); packSmall.drop(); hclip = HClip(); } }
    }
    if (server.hasArg("demo")) { String a = server.arg("demo"); smWake(); if (a == "saver") doAct(A_DEMO_SAVER, 0); else { scr = S_SETUP; doAct(A_DEMO_REEL, 0); } }
    if (server.hasArg("show")) { int v = server.arg("show").toInt(); if ((v >= S_HOME && v <= S_SAVER) || v == S_PICK) { smWake(); scr = v; if (v == S_SAVER) { saverSinceMs = millis(); if (sm.saver == SAV_FIRE) fireInit(); lfWanted = true; } } }
    if (server.hasArg("tab"))  { int v = server.arg("tab").toInt(); if (v >= 0 && v <= TAB_SYSTEM) setTab = v; }
    if (server.hasArg("h"))    { selH = server.arg("h") == "2" ? 1 : 0; }
    smSave(); smDirty = true; smForcePush = true;
    server.send(200, "text/plain", restart ? "Saved - restarting" : "ok");
    if (restart) { smRestartPending = true; smRestartAt = millis() + 800; }
}
// what's on the screen right now, as a picture (16-bit BMP straight from the canvas)
void hShot() {
    if (!canvas) { server.send(503, "text/plain", "No canvas (no PSRAM) - nothing to send"); return; }
    if (scr == S_OFF) smWake();
    smFrame();
    const uint32_t rowB = SCR_W * 2, img = rowB * SCR_H, off = 14 + 40 + 12;
    uint8_t hd[66] = { 'B', 'M' };
    auto put32 = [&](int at, uint32_t v) { hd[at] = v; hd[at + 1] = v >> 8; hd[at + 2] = v >> 16; hd[at + 3] = v >> 24; };
    put32(2, off + img); put32(10, off); put32(14, 40); put32(18, SCR_W); put32(22, (uint32_t)(-(int32_t)SCR_H));
    hd[26] = 1; hd[28] = 16; put32(30, 3); put32(34, img); put32(54, 0xF800); put32(58, 0x07E0); put32(62, 0x001F);
    server.setContentLength(off + img);
    server.send(200, "image/bmp", "");
    server.sendContent((const char *)hd, off);
    const uint8_t *buf = (const uint8_t *)canvas->getBuffer();
    static uint8_t line[SCR_W * 2];
    for (int y = 0; y < SCR_H; y++) {
        const uint8_t *p = buf + (size_t)y * rowB;
        for (int x = 0; x < SCR_W; x++) { line[2 * x] = p[2 * x + 1]; line[2 * x + 1] = p[2 * x]; }
        server.sendContent((const char *)line, rowB);
        if ((y & 31) == 0) esp_task_wdt_reset();
    }
}
void smWebRoutes() {
    server.on("/diag.txt", hHwTxt);
    server.on("/api/cal", hCal);
    server.on("/api/screen", hScreen);
    server.on("/shot.bmp", hShot);
    sdWebRoutes();
}
