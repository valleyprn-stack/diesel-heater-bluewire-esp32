/*
 * ============================================================================
 *  HEATER WEB CONTROLLER  -  ESP32 WROOM  -  v2.2.2  (Nov 23 2026)  TWO HEATERS
 *
 *  v2.2.2 (Nov 23) - both heaters ran with no OEM displays (standalone on both wires) and a
 *  garbled word from heater 2 read as "glow plug on" while it was burning at level 6 -> a false
 *  "both glow plugs" alert. A heater that is RUNning with its chamber over 100 C can't have its
 *  glow plug on, so that report is ignored for the alert, and the alert needs 4 s (was 2 s).
 *  Pair with Nano bridge v2.1.0 (ShedlYnk Nano 1.1). Status JSON unchanged ("fw":221).
 * ============================================================================
 *  Two Ethovia 5 kW blue-wire heaters through the Nano bus bridge (v2.0.2):
 *  the phone app + PC page (/api/*), thermostat with a second heater on cold
 *  starts, frost guard, manual, master shut-off, keep-running check, glow plug
 *  gate (never both glow plugs at once), history, alerts, RGB LED, OTA.
 *
 *  v2.2.1 (Nov 20, late) - heater 2's display flipped to temp mode during
 *  level jumps (the bridge's LEVEL n steps it about a press a second); JR's
 *  own spaced-out taps never upset it. And while it was in temp mode two of
 *  its words read as COOL / OFF: the controller believed "lead stopped" and
 *  shut heater 1 down.
 *   - Every level change (buttons AND thermostat / helper) goes out as single
 *     + / - presses: one press, wait for the heater to show the new level
 *     (up to 8 s), then 4 s before the next. No answer: again in 20 s; 3 in a
 *     row: give up (the thermostat asks again on its next level check). The
 *     thermostat's level is kept as a target until the heater shows it.
 *     No more LEVEL n to the Nano.
 *   - A burning heater only counts as stopped once its words are clean: a
 *     stop read within a minute of garbled words, or OFF straight from
 *     burning with the chamber over 100 C, counts as unreadable. So no "lead
 *     stopped", no START / STOP pressed, no "stopped at its display" -> Manual,
 *     no false "started" / "not warming". A real stop (purge, clean words)
 *     reads as before; so do running heaters and heaters at rest.
 *   - Settings button = 0x5E on both displays (Nov 20 log). Not used yet.
 *   - /api/words: every status word both heaters sent (last 200 changes),
 *     unfiltered - to decode what temp mode / the settings screen send.
 *  v2.2 is a clean-up, not new features:
 *   - heater_life.h: ONE answer to "what is this heater doing" (off, ON sent,
 *     starting, lighting, warming, ready, stopping, cooling ...) that the glow
 *     plug gate, the level buttons, the thermostat's helper and the START lock
 *     all read. Before, each asked its own way - the Nov 20 bugs lived in the
 *     gaps. Ready = glow plug off AND chamber over 100 C (or 5 min burning).
 *   - A level tapped right after START (or while the start waits its turn) is
 *     kept now - before, it was lost in the second between ON sent and RUN.
 *   - Chamber guard removed (off since 2.1, JR doesn't need it) - code, page
 *     section and settings. Bridge v1.1 support removed (v1.2 / v2.x only).
 *   - Includes 2.1.5 (helper start race). Version history: CHANGELOG.txt.
 *
 *  Files: heater_life.h (what each heater is doing)  dual.h (glow plug gate +
 *  two-heater staging)  thermostat.h (thermostat / frost guard)  safety.h
 *  (master shut-off, keep-running)  histlog.h / diag.h / led_show.h / dht22.h
 *  heater_state.h (per-heater data)  web_*.h (pages, generated - page_sources)
 *
 *  WIRING (unchanged from v1.9.5 on the ESP32 side)
 *    GPIO4 (RX2) <- 10k/20k divider <- Nano TX     GPIO17 (TX2) -> Nano RX
 *    GPIO16 = the board's own RGB LED (leave nothing plugged into 16)
 *    GPIO32 <- DHT22 data   3.3V -> DHT22 +   GND -> DHT22 -
 *    5V -> Nano 5V               GND <-> Nano GND
 *    Heaters: heater 1 blue -> Nano D2, heater 2 blue -> Nano D3, both blacks -> Nano GND.
 *
 *  SETUP: WiFi password is in WIFI_PASS below. Upload by USB, or over WiFi:
 *  Tools > Port > network port "heater". Pages live in the web_*.h tabs
 *  (gzipped - edit page_sources and run build_pages.py).
 *  Libraries: Adafruit "DHT sensor library" + "Adafruit Unified Sensor".
 * ============================================================================
 */

#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <ArduinoOTA.h>
#include <Preferences.h>
#include <time.h>
#include <math.h>
#include <LittleFS.h>
#include "web_core.h"
#include "web_twin.h"
#include "web_hist.h"
#include "web_manifest.h"
#include "web_icons.h"
#include "led_show.h"
#include "dht22.h"
#include "thermostat.h"
#include "safety.h"
#include "histlog.h"
#include "dual.h"
#include "heater_state.h"   // v2.0: the per-heater record (its own tab so the IDE's auto-prototypes can see it)

// ---------------- CONFIG ----------------
const char* WIFI_SSID = "YOUR_WIFI_NAME";
constexpr char WIFI_PASS[] = "CHANGE_ME";   // <- your WiFi password (the sketch won't compile until it's in)
const char* HOSTNAME  = "heater";
const char* AP_SSID   = "HeaterCtl";
const char* AP_PASS   = "heater123";
const char* TZ_INFO   = "PST8PDT,M3.2.0,M11.1.0";   // Pacific, for "today" and log times
#define NANO_RX_PIN 4        // GPIO16 is the board's RGB LED
#define NANO_TX_PIN 17
#define RGB_PIN     16       // onboard RGB LED
#define LED_MAX     160      // LED brightness cap 0-255 (0 = LED off)
#define DHT_PIN     32       // DHT22 room sensor data
#define FW_VER      "2.2.2"
#define NH          2        // heaters
// Stops an OTA upload that would leave the ESP32 unable to get back on WiFi.
constexpr bool notSet(const char *s) { return !s[0] || (s[0]=='C' && s[1]=='H' && s[2]=='A' && s[3]=='N' && s[4]=='G' && s[5]=='E' && s[6]=='_' && s[7]=='M' && s[8]=='E'); }
static_assert(!notSet(WIFI_PASS), "Put your WiFi password in WIFI_PASS near the top of the sketch");
// ----------------------------------------

// ---------------- ALERT TUNING ----------------
#define IGN_PHASE_MAX_S    180   // still in IGNITION (glow + fuel) this long -> warn
#define IGN_PUMP_S         240   // fuel pump on this long...
#define IGN_RISE_C          20   // ...and chamber hasn't risen this much -> warn
#define FLAMEOUT_DROP_C     40   // chamber falls this much inside 2 min while running -> alert
#define LEVEL_DOWN_QUIET_S 180   // ignore drops this long after turning the level down
#define VOLTS_WARN          11
#define VOLTS_BAD           10
#define VOLTS_HIGH          15
#define LOWV_HOLD_MS    300000UL   // v2.1: low-battery alert stays up this long after the last low reading
#define LOWV_SURE_MS    120000UL   // v2.1: ...and only comes up once low readings at rest have kept coming this long
// ----------------------------------------------

// ---------------- CHAMBER CALIBRATION ----------------
// raw count from the heater (falls as it heats) -> degrees C, as the OEM display shows it.
// Same sensor on both heaters. Keep the list ordered from cold (high raw) to hot (low raw).
struct CalPt { int raw; float c; };
const CalPt CAL[] = {
    {3859,  34}, {3722,  50}, {3254, 114}, {3144, 160},
    {3118, 180}, {3110, 190}, {3100, 200},
};
const int NCAL = sizeof(CAL) / sizeof(CAL[0]);

float chamberC(int raw, bool &approx) {
    approx = (raw > CAL[0].raw) || (raw < CAL[NCAL - 1].raw);
    int i = 0;
    if (raw <= CAL[NCAL - 1].raw) {
        i = NCAL - 2;
    } else {
        while (i < NCAL - 2 && raw < CAL[i + 1].raw) i++;
    }
    float r0 = CAL[i].raw, r1 = CAL[i + 1].raw;
    float c = CAL[i].c + (raw - r0) * (CAL[i + 1].c - CAL[i].c) / (r1 - r0);
    if (c < -40) c = -40;
    if (c > 350) c = 350;
    return c;
}
// ------------------------------------------------------

WebServer server(80);
HardwareSerial &nano = Serial2;
Preferences prefs;
bool unitF = false;               // page shows F instead of C (saved)
int  pollPref = -1;               // chamber poll seconds the user picked (-1 = Nano's default)
unsigned long lastPollFixMs = 0;
int  bridgeVer = 0;               // Nano bridge version: 11, 12, 20 (0 = not heard yet)
unsigned long lastNanoLineMs = 0; // any status line from the Nano
uint32_t junkLines = 0;           // garbled lines from the Nano (boot noise is normal; a climbing count is not)

Htr HT[NH];
const char *STAT_KEYS[NH][4] = { { "totRun", "starts", "todRun", "light" }, { "totRun2", "starts2", "todRun2", "light2" } };

bool linkStale()         { return lastNanoLineMs == 0 || millis() - lastNanoLineMs > 5000; }
bool heaterLive(int i)   { return !linkStale() && HT[i].lastLineMs && millis() - HT[i].lastLineMs < 5000 && HT[i].age <= 5; }
bool chamberFresh(int i) { return heaterLive(i) && HT[i].chamber >= 0; }
float chamberNow(int i)  { bool ap; return chamberFresh(i) ? chamberC(HT[i].chamber, ap) : NAN; }
// v2.1: a heater at rest reads the SHARED battery. Only trust that reading once nothing has pulled on the
// battery for 90 s (no heater running, cooling or glowing) - otherwise it's sag from the other heater's
// glow plug / fan, not a flat battery (Nov 18: heater 2 warned "11 V" while heater 1 was lighting).
unsigned long batDrawMs = 0;            // last time any heater was drawing (0 = not checked yet)
bool restingVolts(int i) {
    unsigned long now = millis();
    bool draw = false;
    for (int k = 0; k < NH; k++) if (heaterLive(k) && (HT[k].state == "RUN" || HT[k].state == "COOL" || HT[k].glow)) draw = true;
    if (draw || !batDrawMs) batDrawMs = now ? now : 1;
    return !draw && now - batDrawMs >= 90000UL && heaterLive(i) && HT[i].state == "OFF" && HT[i].volts > 0 && HT[i].vage <= 60;
}
bool twoHeaters()        { return HT[1].seen; }
char stRaw(int i)        { const String &s = HT[i].state; return s == "OFF" ? 'O' : s == "RUN" ? 'R' : s == "COOL" ? 'C' : s == "FAULT" ? 'F' : 'U'; }
// v2.2.1: the state the controller ACTS on. Nov 20: heater 2's temp-mode words read as COOL / OFF for a few
// seconds -> "lead stopped" -> heater 1 shut down. So a heater that was burning doesn't count as stopped when
//  - it went from burning to "stopped" with garbled words in the last minute (it's still garbled = unreadable), or
//  - it says OFF straight from burning (no purge) with the chamber still over 100 C (a real stop purges first).
// RUN is always believed, and so is a heater that was already at rest - its blips don't block a START.
// Everything that decides (the glow plug gate, the helper, the thermostat, frost guard, the START lock) reads this.
char stChar(int i) {
    char c = stRaw(i);
    if (c == 'U' || c == 'R') return c;
    const Htr &h = HT[i];
    if (h.stopFromRun && h.unreadMs && millis() - h.unreadMs < 60000UL) return 'U';
    if (c == 'O' && h.offSkip && chamberNow(i) > 100.0f) return 'U';
    return c;
}
String hName(int i)      { return twoHeaters() ? "heater " + String(i + 1) : String("heater"); }
String hTag(int i)       { return "H" + String(i + 1) + " "; }
void nanoCmd(int i, const String &c) { nano.println(i ? "H2 " + c : c); }   // heater 1 = plain (works with bridge v1.2 too)
void tickLevels();
bool levelReady(int i, unsigned long now);
Life lifeNow(int i);

// ---- clock ----
bool clockOk() { return time(nullptr) > 1700000000; }
String stamp() {
    if (!clockOk()) return String(millis() / 1000) + "s";
    time_t n = time(nullptr); struct tm t; localtime_r(&n, &t);
    char b[12]; strftime(b, sizeof b, "%H:%M:%S", &t); return String(b);
}
int dayKey() {
    if (!clockOk()) return -1;
    time_t n = time(nullptr); struct tm t; localtime_r(&n, &t);
    return (t.tm_year + 1900) * 1000 + t.tm_yday;
}

#define LOG_N 40
String eventLog[LOG_N]; uint8_t logHead = 0;
void addLog(const String &s) {
    eventLog[logHead] = stamp() + " " + s;
    logHead = (logHead + 1) % LOG_N;
}

// ---- v2.2.1 diag: the raw status word stream -> /api/words (text). Every time a heater's word changes, both
// heaters, BEFORE any filtering (the 20 s ride-through hides unreadable words from everything else). For decoding
// temp mode / the settings screen: Nov 20, hold settings = 0x5E, words AFFC / AFFA / 93B9, 30 s unreadable.
struct WRec { uint32_t t; uint16_t w; char st; int8_t lv; uint8_t h; };
#define WREC_N 200
WRec wrec[WREC_N]; uint16_t wHead = 0, wCount = 0; long lastWord[NH] = { -1, -1 };
void noteWord(int i, const String &st, const String &lv, const String &w) {
    long v = strtol(w.c_str(), nullptr, 16);
    if (v == lastWord[i]) return;
    lastWord[i] = v;
    WRec &r = wrec[wHead];
    r.t = clockOk() ? (uint32_t)time(nullptr) : millis() / 1000;
    r.w = (uint16_t)v; r.st = st.length() ? st[0] : '?'; r.lv = (int8_t)lv.toInt(); r.h = (uint8_t)i;
    wHead = (wHead + 1) % WREC_N; if (wCount < WREC_N) wCount++;
}
void handleWords() {
    String b; b.reserve(wCount * 22 + 80);
    b = "time heater state level word (oldest first; a line each time the word changed)\n";
    for (uint16_t k = 0; k < wCount; k++) {
        const WRec &r = wrec[(wHead + WREC_N - wCount + k) % WREC_N];
        char ts[12], line[40];
        if (r.t > 1600000000UL) { time_t n = r.t; struct tm tm; localtime_r(&n, &tm); strftime(ts, sizeof ts, "%H:%M:%S", &tm); }
        else snprintf(ts, sizeof ts, "%lus", (unsigned long)r.t);
        snprintf(line, sizeof line, "%s H%d %c L%d %04X\n", ts, r.h + 1, r.st, (int)r.lv, (unsigned)r.w);
        b += line;
    }
    server.send(200, "text/plain", b);
}

// ---- stats (saved in NVS; heater 1 keeps the v1.9.5 names) ----
int todayKey = -1;
void saveStats(int i) {
    Htr &h = HT[i];
    prefs.putUInt(STAT_KEYS[i][0], h.totRunS);
    prefs.putUInt(STAT_KEYS[i][1], h.starts);
    prefs.putUInt(STAT_KEYS[i][2], h.todayRunS);
    prefs.putInt(STAT_KEYS[i][3], h.lastLightS);
    prefs.putInt("todKey", todayKey);
    h.statsDirty = false; h.lastSaveMs = millis();
}

// ---- room sensor + auto modes + two-heater staging ----
uint32_t ledBootMs = 0, ledFlashMs = 0, lastLedMs = 0;   // LED timing
RoomSensor room;
AutoCfg acfg;
AutoState ast;
AutoOut aout;
DualCfg dcfg;
DualState dst;
DualOut dout;
DGate gate;
unsigned long lastAutoMs = 0;
float roomNow() { return room.fresh(120000) ? room.tC : NAN; }
void flashLed() { ledFlashMs = millis(); if (!ledFlashMs) ledFlashMs = 1; }

// ---- history (histlog.h), kept in flash ----
HistLog hlog;
bool histFs = false;
const char *HIST_H = "/hist_h.bin", *HIST_D = "/hist_d.bin", *HIST_S = "/hist_s.bin", *HIST_C = "/hist_c.bin";
struct HistHdr { uint32_t magic; uint16_t recSize, count; };
SplitRec split[HL_DAYS];
int splitSlot = -1; unsigned long splitSaveMs = 0;
ChamRec cham[HL_DAYS];                              // v2.1.1
int chamSlot = -1;
// Load one ring from flash, or start it fresh if it's missing / from a different layout.
bool histLoad(const char *path, uint32_t magic, void *buf, uint16_t recSize, uint16_t count) {
    HistHdr want = { magic, recSize, count };
    File f = LittleFS.open(path, "r");
    if (f && f.size() == sizeof want + (size_t)recSize * count) {
        HistHdr h; f.read((uint8_t *)&h, sizeof h);
        if (!memcmp(&h, &want, sizeof h) && f.read((uint8_t *)buf, (size_t)recSize * count) == (size_t)recSize * count) { f.close(); return true; }
    }
    if (f) f.close();
    memset(buf, 0, (size_t)recSize * count);
    f = LittleFS.open(path, "w");
    if (!f) return false;
    f.write((const uint8_t *)&want, sizeof want);
    f.write((const uint8_t *)buf, (size_t)recSize * count);
    f.close();
    return false;
}
void histSaveTo(const char *path, uint16_t slot, const void *rec, uint16_t n) {
    if (!histFs) return;
    File f = LittleFS.open(path, "r+");
    if (!f) return;
    f.seek(sizeof(HistHdr) + (size_t)slot * n);
    f.write((const uint8_t *)rec, n);
    f.close();
}
void histSave(bool isDay, uint16_t slot, const void *rec, uint16_t n) { histSaveTo(isDay ? HIST_D : HIST_H, slot, rec, n); }
void histBegin() {
    hlog.clear();
    hlog.save = histSave;
    histFs = LittleFS.begin(true);                 // formats the data partition the first time
    if (!histFs) { addLog("HIST no flash storage - history won't survive a restart"); return; }
    bool h = histLoad(HIST_H, 0x31484C48UL, hlog.hours, sizeof(HourRec), HL_HOURS);   // "HLH1"
    bool d = histLoad(HIST_D, 0x31444C48UL, hlog.days, sizeof(DayRec), HL_DAYS);      // "HLD1"
    histLoad(HIST_S, 0x31534C48UL, split, sizeof(SplitRec), HL_DAYS);                 // "HLS1" (v2.0)
    histLoad(HIST_C, 0x31434C48UL, cham, sizeof(ChamRec), HL_DAYS);                   // "HLC1" (v2.1.1)
    int n = 0; for (auto &x : hlog.days) if (x.day) n++;
    addLog(h && d ? "HIST loaded " + String(n) + " days" : String("HIST started fresh"));
}
SplitRec *splitToday() {
    uint32_t d = hlog.dayNow();
    if (!d) return nullptr;
    int s = (int)(d % HL_DAYS);
    if (split[s].day != d) {
        if (splitSlot >= 0 && splitSlot != s) histSaveTo(HIST_S, (uint16_t)splitSlot, &split[splitSlot], sizeof(SplitRec));
        memset(&split[s], 0, sizeof(SplitRec)); split[s].day = d;
    }
    splitSlot = s;
    return &split[s];
}
void splitStart(int i) { SplitRec *r = splitToday(); if (r && r->starts[i] < 65000) r->starts[i]++; }
ChamRec *chamToday() {                               // v2.1.1
    uint32_t d = hlog.dayNow();
    if (!d) return nullptr;
    int s = (int)(d % HL_DAYS);
    if (cham[s].day != d) {
        if (chamSlot >= 0 && chamSlot != s) histSaveTo(HIST_C, (uint16_t)chamSlot, &cham[chamSlot], sizeof(ChamRec));
        memset(&cham[s], 0, sizeof(ChamRec)); cham[s].day = d;
        for (int i = 0; i < 2; i++) { cham[s].cMax[i] = CH_NONE_HI; cham[s].cMin[i] = CH_NONE_LO; }
    }
    chamSlot = s;
    return &cham[s];
}
// once a second
void tickHist() {
    HistIn in;
    if (clockOk()) {
        time_t t = time(nullptr); struct tm lt; localtime_r(&t, &lt);
        in.utc = (uint32_t)t;
        in.day = hlDay(lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday);
    }
    int vmin = 0;
    for (int i = 0; i < NH; i++) {
        Htr &h = HT[i];
        bool live = heaterLive(i);
        bool running = live && h.state == "RUN", lit = running && h.phase == "RUN";
        if (running) in.running = true;
        if (lit) { in.lit = true; if (h.level > in.level) in.level = h.level; }
        if (restingVolts(i) && (!vmin || h.volts < vmin)) vmin = h.volts;     // v2.1: at rest only, no sag
    }
    in.roomC = roomNow();
    in.idleVolts = vmin;
    hlog.tick(in, millis());
    SplitRec *r = in.utc ? splitToday() : nullptr;
    ChamRec *cr = in.utc ? chamToday() : nullptr;
    if (cr) {                                        // v2.1.1: chamber + level while lit, per heater
        unsigned long now = millis();
        for (int i = 0; i < NH; i++) {
            Htr &h = HT[i];
            if (!(heaterLive(i) && h.state == "RUN" && h.phase == "RUN")) continue;
            float c = chamberNow(i);
            if (isnan(c) || c < 0) continue;
            int ci = (int)lroundf(c);
            cr->litS[i]++; cr->cSum[i] += (uint32_t)ci; cr->lvlSum[i] += (uint32_t)(h.level > 0 ? h.level : 0);
            if (ci > cr->cMax[i]) cr->cMax[i] = (int16_t)ci;
            if (h.litAtMs && now - h.litAtMs >= 600000UL && ci < cr->cMin[i]) cr->cMin[i] = (int16_t)ci;
        }
    }
    if (r) {
        for (int i = 0; i < NH; i++) if (heaterLive(i) && HT[i].state == "RUN") r->runS[i]++;
        if (millis() - splitSaveMs >= HL_SAVE_MS) {
            splitSaveMs = millis(); histSaveTo(HIST_S, (uint16_t)splitSlot, r, sizeof(SplitRec));
            if (cr) histSaveTo(HIST_C, (uint16_t)chamSlot, cr, sizeof(ChamRec));
        }
    }
}

#include "diag.h"

// ---- master shut-off + keep-running check ----
SafeCfg scfg;
SafeState sst;
void saveSafe() { prefs.putBool("sMtOn", scfg.mtOn); prefs.putUShort("sMtMin", scfg.mtMin); }
void loadSafe() {
    SafeCfg d;
    scfg.mtOn = prefs.getBool("sMtOn", d.mtOn); scfg.mtMin = prefs.getUShort("sMtMin", d.mtMin);
    if (scfg.mtMin < 60 || scfg.mtMin > 720) scfg.mtMin = d.mtMin;
}
String tF(float c) {                // a temperature in the page's unit, for messages
    if (isnan(c)) return "--";
    return unitF ? String((int)lroundf(c * 9 / 5 + 32)) + "\xC2\xB0" "F" : String(c, 1) + "\xC2\xB0" "C";
}
String fmtDur(long s) {
    if (s < 60) return "under a minute";
    if (s < 3600) return String(s / 60) + " min";
    long m = (s % 3600) / 60;
    return String(s / 3600) + "h " + (m < 10 ? "0" : "") + String(m) + "m";
}

const char *modeName(uint8_t m) { return m == AM_THERMO ? "thermo" : (m == AM_FROST ? "frost" : "manual"); }

void saveAuto() {
    prefs.putUChar("aMode", acfg.mode);
    prefs.putFloat("aSp", acfg.sp);       prefs.putFloat("aEase", acfg.ease);
    prefs.putFloat("aOnB", acfg.onBand);  prefs.putFloat("aOffB", acfg.offBand);
    prefs.putBool("aShut", acfg.shutoff);
    prefs.putFloat("aFOn", acfg.frostOn); prefs.putFloat("aFOff", acfg.frostOff);
    prefs.putUChar("aFLvl", acfg.frostLvl);
    prefs.putUShort("aMinR", acfg.minRunMin); prefs.putUShort("aMinO", acfg.minOffMin);
    prefs.putBool("aThS", acfg.thStart);  prefs.putBool("aThF", acfg.thFull);  prefs.putBool("aThM", acfg.thSmooth);
    prefs.putBool("aFrB", acfg.frBoost);  prefs.putBool("aFrI", acfg.frIdle);
    prefs.putUShort("aCold", acfg.coldRestMin); prefs.putBool("aDisp", acfg.dispManual);
    prefs.putBool("dOn", dcfg.on); prefs.putFloat("dBand", dcfg.band); prefs.putFloat("dOff", dcfg.offAt); prefs.putBool("dAlt", dcfg.alt);
    prefs.putUChar("dFix", dcfg.fix);
}
void loadAuto() {
    AutoCfg d;
    acfg.mode = prefs.getUChar("aMode", d.mode);
    acfg.sp = prefs.getFloat("aSp", d.sp);           acfg.ease = prefs.getFloat("aEase", d.ease);
    acfg.onBand = prefs.getFloat("aOnB", d.onBand);  acfg.offBand = prefs.getFloat("aOffB", d.offBand);
    acfg.shutoff = prefs.getBool("aShut", d.shutoff);
    acfg.frostOn = prefs.getFloat("aFOn", d.frostOn); acfg.frostOff = prefs.getFloat("aFOff", d.frostOff);
    acfg.frostLvl = prefs.getUChar("aFLvl", d.frostLvl);
    acfg.minRunMin = prefs.getUShort("aMinR", d.minRunMin); acfg.minOffMin = prefs.getUShort("aMinO", d.minOffMin);
    acfg.thStart = prefs.getBool("aThS", d.thStart);  acfg.thFull = prefs.getBool("aThF", d.thFull);
    acfg.thSmooth = prefs.getBool("aThM", d.thSmooth);
    acfg.frBoost = prefs.getBool("aFrB", d.frBoost);  acfg.frIdle = prefs.getBool("aFrI", d.frIdle);
    acfg.coldRestMin = prefs.getUShort("aCold", d.coldRestMin); acfg.dispManual = prefs.getBool("aDisp", d.dispManual);
    DualCfg dd;
    dcfg.on = prefs.getBool("dOn", dd.on); dcfg.band = prefs.getFloat("dBand", dd.band);
    dcfg.offAt = prefs.getFloat("dOff", dd.offAt); dcfg.alt = prefs.getBool("dAlt", dd.alt);
    dst.lead = prefs.getUChar("dLead", 0) ? 1 : 0;
    dcfg.fix = prefs.getUChar("dFix", 0) ? 1 : 0;
    if (acfg.mode > AM_FROST) acfg.mode = AM_MANUAL;
    {   // a NaN saved by an older version would break the page's status data - put defaults back
        float *fs[] = { &acfg.sp, &acfg.ease, &acfg.onBand, &acfg.offBand, &acfg.frostOn, &acfg.frostOff, &dcfg.band, &dcfg.offAt };
        float  df[] = { d.sp, d.ease, d.onBand, d.offBand, d.frostOn, d.frostOff, dd.band, dd.offAt };
        for (int i = 0; i < 8; i++) if (isnan(*fs[i]) || isinf(*fs[i])) *fs[i] = df[i];
    }
    if (acfg.sp > SP_MAX_C) acfg.sp = SP_MAX_C;                 // v1.8: nothing above 70 F
    if (acfg.frostOff > SP_MAX_C) acfg.frostOff = SP_MAX_C;
    if (acfg.frostOn > acfg.frostOff - 1.0f) acfg.frostOn = acfg.frostOff - 1.0f;
}
void setMode(uint8_t m, const String &why) {
    if (m == acfg.mode) return;
    acfg.mode = m; autoReset(ast); saveAuto();
    addLog(String("AUTO ") + modeName(m) + (why.length() ? " - " + why : ""));
}

// ---- requests to start / stop go through the glow plug gate (dual.h) ----
void askOn(int i, uint8_t why)  { dRequest(gate, (uint8_t)i, DC_ON, why, millis()); }
void askOff(int i, uint8_t why) { dRequest(gate, (uint8_t)i, DC_OFF, why, millis()); }

// v2.2: what each heater is doing - heater_life.h works it out from this view, in one place
DView viewOf(int i) {
    Htr &h = HT[i]; DView v;
    v.seen = h.seen; v.live = heaterLive(i);
    v.st = v.live ? stChar(i) : 'U';
    v.ph = dPhaseFromName(h.phase.c_str());
    v.glow = v.live && h.glow;
    v.level = (uint8_t)h.level;
    v.chamberC = chamberNow(i);
    v.litMs = h.litAtMs;
    v.onSentMs = h.lastOnCmdMs; v.offSentMs = h.lastOffCmdMs;
    return v;
}

// ---- alert watchers ----

void raiseFlame(int i, const String &t) {
    Htr &h = HT[i];
    if (h.flameMs) return;           // once per run
    h.flameMs = millis(); if (!h.flameMs) h.flameMs = 1;
    h.flameTxt = t;
    addLog(hTag(i) + "ALERT flame-out?");
    hlog.addFlame();
}

// Called after every status line: starts, light-up time, watchers.
void onUpdate(int i, const String &prev, const String &prevPhase, int prevLevel) {
    Htr &h = HT[i];
    unsigned long now = millis();
    const char was = h.trusted;                                                            // v2.2.1: believed before this line
    { char s = stRaw(i);                                                                   // v2.2.1 (see stChar)
      if (s != 'U' && s != h.solid) {
          if (s == 'R') h.stopFromRun = false; else if (h.solid == 'R') h.stopFromRun = true;
          h.offSkip = s == 'O' && h.solid == 'R';
          h.solid = s;
      }
      h.trusted = stChar(i); }
    if (h.state != prev) {
        if (h.state == "RUN") {
            h.runStartMs = now ? now : 1;
            if ((prev == "OFF" || prev == "FAULT") && was != 'U') {      // v2.2.1: not an OFF we didn't believe (temp-mode words)
                h.starts++; h.lightPending = true; saveStats(i); hlog.addStart(); splitStart(i); h.runFromOff = true;
            } else { h.lightPending = false; h.runFromOff = false; }   // ESP32 joined mid-run: start time unknown, already lit
            h.flameMs = 0; h.foCount = 0; h.foHead = 0; h.pumpSinceMs = 0; h.ignSinceMs = 0; h.pumpStartC = NAN; h.relightMs = 0;
        }
        if (prev == "RUN") { h.runStartMs = 0; h.lightPending = false; saveStats(i); }
        if (h.state == "FAULT" && prev != "UNK") hlog.addFault();
        if (h.state == "OFF" && (prev == "COOL" || prev == "RUN" || prev == "FAULT")) h.offSinceMs = now ? now : 1;
        // someone hit STOP on the OEM display (v2.2.1: and it's a clean reading - temp-mode words can look like COOL)
        if (prev == "RUN" && h.state == "COOL" && stChar(i) == 'C' && now - h.lastOffCmdMs > 15000UL) {
            h.stopByOther = true;
            if (acfg.mode != AM_MANUAL && acfg.dispManual && dst.prim == i) setMode(AM_MANUAL, hName(i) + " stopped at its display");
        }
    }
    if (h.phase == "RUN") { if (!h.litAtMs) { h.litAtMs = now ? now : 1; } } else h.litAtMs = 0;
    if (h.state != "RUN") { h.pumpSinceMs = 0; h.ignSinceMs = 0; h.foCount = 0; h.foHead = 0; return; }

    if (h.lightPending && h.phase == "RUN") {
        h.lastLightS = (now - h.runStartMs) / 1000; h.lightPending = false;
        addLog(hTag(i) + "EVT lit after " + String(h.lastLightS) + "s");
        hlog.addLight(h.lastLightS);
        saveStats(i);
    }
    // v2.1.2: only once it's really been re-lighting for 5 s - not on one noisy line
    if (h.phase == "PREHEAT" || h.phase == "IGNITION") {
        if (prevPhase == "RUN" && !h.relightMs) h.relightMs = now ? now : 1;
        if (h.relightMs && now - h.relightMs >= 5000UL)
            raiseFlame(i, "Glow plug came back on mid-run - it's re-lighting. The flame may have gone out (fuel?).");
    } else h.relightMs = 0;
    if (prevLevel > 0 && h.level < prevLevel) h.lastLevelDownMs = now;

    if (h.phase == "IGNITION") { if (!h.ignSinceMs) h.ignSinceMs = now ? now : 1; } else h.ignSinceMs = 0;
    if (h.pump) {
        if (!h.pumpSinceMs) { h.pumpSinceMs = now ? now : 1; h.pumpStartC = chamberNow(i); }
        else if (isnan(h.pumpStartC)) h.pumpStartC = chamberNow(i);
    } else { h.pumpSinceMs = 0; h.pumpStartC = NAN; }
}

// S[2],<state>,<level>,<run>,<pump>,<glow>,<word>,<mode>,<chamber_raw>,<age_s>[,<poll_s>[,<volts>,<vage>,<phase>,<ecode>
//      [,<bridge>,<slot_ms>,<missed>,<overruns>]]]
// v2.0.1: one chopped pulse on heater 2's wire can turn a good chamber reading into a wild
// one (the 662 F blips = the table's 350 C top). A jump of more than CH_JUMP_C from the last
// good reading is held back until a second, NEW reading (the Nano repeats the last value
// between readings) agrees with it within CH_AGREE_C. Real warm-ups move a few C a second.
#define CH_JUMP_C   50.0f
#define CH_AGREE_C  25.0f
int filterChamber(Htr &h, int raw) {
    if (raw < 0 || h.chamber < 0) { h.chPend = -1; return raw; }
    bool ap; float c = chamberC(raw, ap), p = chamberC(h.chamber, ap);
    if (fabsf(c - p) <= CH_JUMP_C) { h.chPend = -1; return raw; }
    if (h.chPend >= 0 && raw != h.chPend && fabsf(c - chamberC(h.chPend, ap)) <= CH_AGREE_C) { h.chPend = -1; return raw; }
    if (raw != h.chPend) { h.chPend = raw; DG.busBlips++; }
    return h.chamber;                                   // keep showing the last good one
}

void parseStatus(int i, const String &l) {
    String f[20]; int n = 0, from = 0;
    while (n < 20) {
        int c = l.indexOf(',', from);
        if (c < 0) { f[n++] = l.substring(from); break; }
        f[n++] = l.substring(from, c);
        from = c + 1;
    }
    if (n < 15) { if (n >= 10) junkLines++; return; }    // v2.2: bridge v1.2+ lines only (v1.1 had no phase)
    if (f[1] != "OFF" && f[1] != "RUN" && f[1] != "COOL" && f[1] != "FAULT" && f[1] != "UNK") { junkLines++; return; }
    Htr &h = HT[i];
    lastNanoLineMs = millis();
    noteWord(i, f[1], f[2], f[6]);                                  // v2.2.1 diag (/api/words)
    if (f[1] == "UNK") h.unreadMs = millis() ? millis() : 1;    // v2.2.1: every unreadable line counts (see stChar)
    String prev = h.state, prevPhase = h.phase; int prevLevel = h.level;
    // One garbled reply on the bus shows up as UNK for a second or two (seen Nov 4: RUN->UNK->RUN).
    // Ride through it instead of treating it as a stop and a new start. UNK for 20 s+ is real.
    if (f[1] == "UNK" && h.state != "UNK" && h.lastLineMs && f[9].toInt() <= 5) {
        if (!h.unkSinceMs) { h.unkSinceMs = millis() ? millis() : 1; DG.busBlips++; }
        if (millis() - h.unkSinceMs < 20000UL) { h.lastLineMs = millis(); return; }
    } else if (f[1] != "UNK") h.unkSinceMs = 0;
    // v2.0.1: a state or level change counts once two status lines in a row agree on it
    // (one garbled reply can look like a level step or a stop for a second). Lines come ~1 s apart.
    {
        int nl = f[2].toInt(), ng = f[5].toInt();
        String np = f[13];                                   // v2.1.2: phase + glow plug flag too
        if (h.state != "UNK" && h.lastLineMs && millis() - h.lastLineMs < 5000UL && (f[1] != h.state || nl != h.level || np != h.phase || ng != h.glow)) {
            if (f[1] != h.pendSt || nl != h.pendLv || np != h.pendPh || ng != h.pendGl) {
                h.pendSt = f[1]; h.pendLv = nl; h.pendPh = np; h.pendGl = ng; DG.busBlips++;
                h.lastLineMs = millis();
                int nc = filterChamber(h, f[8].toInt()); h.chamber = nc;     // the chamber reading is still good news
                return;
            }
        }
        h.pendSt = ""; h.pendLv = -1; h.pendPh = ""; h.pendGl = -1;
    }
    h.state   = f[1];
    h.level   = f[2].toInt();
    h.run     = f[3].toInt();
    h.pump    = f[4].toInt();
    h.glow    = f[5].toInt();
    h.word    = f[6];
    h.mode    = f[7];
    h.chamber = filterChamber(h, f[8].toInt());
    h.age     = f[9].toInt();
    h.poll    = f[10].toInt();
    h.volts = f[11].toInt(); h.vage = f[12].toInt();
    h.phase = f[13]; h.ecode = f[14].toInt();
    bridgeVer = n >= 16 ? f[15].toInt() : 12;
    if (n >= 19) { h.slot = f[16].toInt(); h.missed = f[17].toInt(); h.ovr = f[18].toInt(); }
    h.lastLineMs = millis();
    if (h.age <= 5 && h.state != "UNK" && !h.seen) { h.seen = true; addLog(hTag(i) + "heater answering (" + h.mode + ")"); }
    onUpdate(i, prev, prevPhase, prevLevel);

    // Nano restarted with its default poll? Put the user's choice back.
    if (i == 0 && pollPref >= 0 && h.poll >= 0 && h.poll != pollPref && millis() - lastPollFixMs > 5000) {
        lastPollFixMs = millis();
        nano.println("CHAMBER " + String(pollPref));
    }
}

String lineBuf;
bool lineBad = false;

// Which heater a Nano message line is about: "EVT2 ..." / "ACK2 ..." = heater 2. -1 = not a known line.
int knownLine(const String &l) {
    static const char *K[] = { "EVT", "ACK", "ERR", "REQ", "MODE" };
    for (auto k : K) {
        size_t n = strlen(k);
        if (!l.startsWith(k)) continue;
        if (l.length() > n && l[n] == '2' && l.length() > n + 1 && l[n + 1] == ' ') return 1;
        if (l.length() > n && l[n] == ' ') return 0;
    }
    if (l.startsWith("PONG") || l.startsWith("HEATER BRIDGE")) return 0;
    return -1;
}

void pollNano() {
    while (nano.available()) {
        char c = nano.read();
        if (c == '\n' || c == '\r') {
            if (lineBuf.length() || lineBad) {
                int k;
                if (lineBad)                         { junkLines++; Serial.println("[nano junk] " + lineBuf); }
                else if (lineBuf.startsWith("S,"))   parseStatus(0, lineBuf);
                else if (lineBuf.startsWith("S2,"))  parseStatus(1, lineBuf.substring(1));
                else if (lineBuf.startsWith("R,") || lineBuf.startsWith("R2,")) Serial.println("[nano] " + lineBuf);   // raw frames: monitor only
                else if ((k = knownLine(lineBuf)) >= 0) {
                    Serial.println("[nano] " + lineBuf);
                    String body = lineBuf;
                    if (k == 1) { int sp = body.indexOf(' '); body = body.substring(0, sp - 1) + body.substring(sp); }   // "ACK2 ON" -> "ACK ON"
                    bool autoEcho = (body.startsWith("ACK LEVEL") || body == "ACK UP" || body == "ACK DOWN") && millis() < HT[k].autoEchoUntil;   // v2.2.1: our own presses
                    bool sys = body.startsWith("PONG") || body.startsWith("HEATER BRIDGE") || body.startsWith("ACK CHAMBER") || body.startsWith("ACK RAW");
                    if (!autoEcho) addLog(sys ? body : hTag(k) + body);
                    if (body.startsWith("HEATER BRIDGE")) bridgeVer = body.indexOf("v2.") > 0 ? 20 : 12;
                }
                else                                 { junkLines++; Serial.println("[nano junk] " + lineBuf); }
            }
            lineBuf = ""; lineBad = false;
        } else if (c < 0x20 || c > 0x7E) lineBad = true;     // the Nano only ever sends plain text
        else if (lineBuf.length() < 140) lineBuf += c;
    }
}

// ---------------- once a second: stats, alerts, history ----------------
void tickStats() {
    static unsigned long lastMs = 0, acc[NH] = { 0, 0 };
    unsigned long now = millis();
    if (!lastMs) lastMs = now;
    for (int i = 0; i < NH; i++) {
        Htr &h = HT[i];
        if (h.state == "RUN" && heaterLive(i)) acc[i] += now - lastMs;
        while (acc[i] >= 1000) { acc[i] -= 1000; h.totRunS++; h.todayRunS++; h.statsDirty = true; }
    }
    lastMs = now;
    int k = dayKey();
    if (k >= 0 && k != todayKey) {
        bool newDay = todayKey != -1;      // (first clock since a different day counts too)
        todayKey = k;
        for (int i = 0; i < NH; i++) { if (newDay) HT[i].todayRunS = 0; saveStats(i); }
    }
    for (int i = 0; i < NH; i++) if (HT[i].statsDirty && now - HT[i].lastSaveMs > 300000UL) saveStats(i);   // every 5 min while running
}

String two(int n) { return n < 10 ? "0" + String(n) : String(n); }

String faultHint(int e) {
    if (e == 8) return " E-08 is the code seen when a heater ran out of fuel / couldn't light.";
    return " Check the heater manual for this code.";
}

// One heater's own alert (fault, flame-out, lighting trouble, cold chamber, battery).
void heaterAlert(int i) {
    Htr &h = HT[i];
    unsigned long now = millis();
    float c = chamberNow(i);
    // flame-out by temperature: sample every 10 s while burning
    if (h.state == "RUN" && h.phase == "RUN" && !isnan(c)) {
        if (now - h.foLastMs >= 10000) {
            h.foLastMs = now;
            h.foBuf[h.foHead] = c; h.foHead = (h.foHead + 1) % FO_N; if (h.foCount < FO_N) h.foCount++;
            if (h.foCount >= 6) {
                float mx = -1000; for (uint8_t k = 0; k < h.foCount; k++) mx = max(mx, h.foBuf[k]);
                bool quiet = h.lastLevelDownMs && now - h.lastLevelDownMs < LEVEL_DOWN_QUIET_S * 1000UL;
                if (mx - c >= FLAMEOUT_DROP_C && !quiet)
                    raiseFlame(i, "Chamber dropped " + String((int)(mx - c)) + "\xC2\xB0" "C in under 2 min while running - the flame may have gone out.");
            }
        }
    } else if (h.state != "RUN") { h.foCount = 0; h.foHead = 0; }

    String txt, lvl, tag;
    bool live = heaterLive(i);
    // v2.1 LOW BATTERY: only readings taken at rest (restingVolts - nothing drawing for 90 s) count, low
    // readings have to keep coming for 2 min before it warns (the heater reports whole volts, so a tired
    // battery flips 11 <-> 12 V), and once up it stays up 5 min after the last low reading - no flicker.
    static unsigned long lowFirstMs[NH] = { 0 }, lowVMs[NH] = { 0 }; static int lowV[NH] = { 0 }; static bool lowUp[NH] = { false };
    if (restingVolts(i) && h.volts <= VOLTS_WARN) {
        if (!lowVMs[i] || now - lowVMs[i] > 60000UL) { lowFirstMs[i] = now ? now : 1; if (!lowUp[i]) lowV[i] = h.volts; }
        if (h.volts < lowV[i]) lowV[i] = h.volts;
        lowVMs[i] = now ? now : 1;
        if (now - lowFirstMs[i] >= LOWV_SURE_MS) lowUp[i] = true;
    }
    if (lowUp[i] && (!lowVMs[i] || now - lowVMs[i] >= LOWV_HOLD_MS)) { lowUp[i] = false; lowVMs[i] = 0; }
    if (live && h.state == "FAULT") {
        lvl = "bad"; tag = "fault";
        txt = "Stopped on a fault";
        if (h.ecode >= 0) { txt += " E-" + two(h.ecode) + " (tentative)."; txt += faultHint(h.ecode); tag += " E-" + two(h.ecode); }
        else txt += ".";
        txt += bridgeVer >= 12 ? " Tap START to clear it and restart." : " Clear it on the heater's own display.";
    } else if (h.flameMs && h.state == "RUN" && now - h.flameMs < 600000UL) {
        lvl = "bad"; tag = "flame-out?"; txt = h.flameTxt;
    } else if (live && h.state == "RUN" && h.ignSinceMs && now - h.ignSinceMs > IGN_PHASE_MAX_S * 1000UL) {
        lvl = "warn"; tag = "slow ignition";
        txt = "Still trying to light after " + String((now - h.ignSinceMs) / 60000) + " min (glow plug + fuel on). Check the fuel supply.";
    } else if (live && h.state == "RUN" && h.runFromOff && h.pumpSinceMs && now - h.pumpSinceMs > IGN_PUMP_S * 1000UL &&
               !isnan(c) && !isnan(h.pumpStartC) && c < h.pumpStartC + IGN_RISE_C) {
        lvl = "warn"; tag = "not warming";
        txt = "Fuel pump on " + String((now - h.pumpSinceMs) / 60000) + " min but the chamber has only warmed " +
              String((int)(c - h.pumpStartC)) + "\xC2\xB0" "C. It may not have lit.";
    } else if (live && h.state == "OFF" && lowUp[i]) {
        lvl = lowV[i] <= VOLTS_BAD ? "bad" : "warn"; tag = "low battery";
        txt = "Supply was " + String(lowV[i]) + " V at idle - the battery is getting low.";
    } else if (restingVolts(i) && h.volts >= VOLTS_HIGH) {
        lvl = "warn"; tag = "high volts";
        txt = "Supply is " + String(h.volts) + " V at idle - check the charger.";
    }
    if (tag != h.alertTag) {               // log each new alert once, not every time its minutes tick
        // v2.1: and the same alert coming back within 10 min isn't logged again (kept the log readable)
        static String logged[NH]; static unsigned long loggedMs[NH] = { 0 };
        if (tag.length() && tag != "flame-out?" && (tag != logged[i] || now - loggedMs[i] >= 600000UL)) {
            addLog(hTag(i) + "ALERT " + tag);   // flame-out logs when raised
            logged[i] = tag; loggedMs[i] = now ? now : 1;
        }
        h.alertTag = tag;
    }
    h.alertTxt = txt; h.alertLvl = lvl;
}

String alertTxt, alertLvl;          // the banner: system alert, or the worst heater alert
void tickAlerts() {
    for (int i = 0; i < NH; i++) heaterAlert(i);
    String txt, lvl, tag;
    bool anyRun = false, anyFault = false;
    for (int i = 0; i < NH; i++) { if (heaterLive(i) && HT[i].state == "RUN") anyRun = true; if (heaterLive(i) && HT[i].state == "FAULT") anyFault = true; }
    String them = twoHeaters() ? "the heaters were" : "the heater was";
    static unsigned long bothGlowMs = 0;
    // v2.2.2: a heater burning with a hot chamber can't have its glow plug on - that's a bad read, not a reason to alarm
    auto glowReal = [](int i) { float c = chamberNow(i); return HT[i].glow && !(HT[i].state == "RUN" && !isnan(c) && c > 100.0f); };
    bool bothGlow = heaterLive(0) && heaterLive(1) && glowReal(0) && glowReal(1);
    if (bothGlow) { if (!bothGlowMs) { bothGlowMs = millis() ? millis() : 1; } } else bothGlowMs = 0;
    if (sst.hiLatched && sst.hiTrips && !anyFault) {
        lvl = "bad"; tag = "master shut-off";
        txt = "Master shut-off: the room hit " + tF(HI_LIMIT_C) + " so " + them + " turned off. No starts until it's under " + tF(HI_CLEAR_C) + " (room " + tF(roomNow()) + " now).";
    } else if (sst.mtAsking && anyRun) {
        lvl = "warn"; tag = "keep running?";
        long left = safeLeftS(scfg, sst, millis());
        unsigned long longest = 0;
        for (int i = 0; i < NH; i++) if (HT[i].runStartMs && HT[i].state == "RUN") longest = max(longest, (millis() - HT[i].runStartMs) / 1000);
        txt = "Running " + fmtDur(longest) + " in Manual. Still need it? It shuts off in " + String(left / 60 + 1) + " min unless you tap Keep running.";
    } else if (bothGlowMs && millis() - bothGlowMs > 4000) {
        lvl = "warn"; tag = "both glow plugs";
        txt = "Both glow plugs on at once (started at their own displays?) - stop one until the other has lit.";
    } else if (acfg.mode != AM_MANUAL && aout.alert) {
        lvl = aout.alert >= 2 ? "bad" : "warn"; tag = "auto"; txt = String(aout.msg);
        if (String(aout.msg).startsWith("No room")) txt = "No room sensor reading - auto is paused (no starts). Check the DHT22 wiring.";
    } else if (acfg.mode == AM_MANUAL && !anyRun && !isnan(roomNow()) && roomNow() <= 1.0f) {
        lvl = "warn"; tag = "near freezing";
        float r = roomNow();
        txt = "The room is at " + String(unitF ? r * 9 / 5 + 32 : r, 0) + (unitF ? "\xC2\xB0" "F" : "\xC2\xB0" "C") + " and frost guard is off.";
    }
    static String lastTag;
    if (tag != lastTag) { if (tag.length()) addLog("ALERT " + tag); lastTag = tag; }
    if (!tag.length()) {                   // no system alert: show the worst heater one
        int pick = -1;
        for (int i = 0; i < NH; i++) if (HT[i].alertLvl.length() && (pick < 0 || (HT[i].alertLvl == "bad" && HT[pick].alertLvl != "bad"))) pick = i;
        if (pick >= 0) { txt = (twoHeaters() ? "Heater " + String(pick + 1) + ": " : String("")) + HT[pick].alertTxt; lvl = HT[pick].alertLvl; }
    }
    alertTxt = txt; alertLvl = lvl;
}

int16_t roomHist[HIST_N]; uint16_t histHead = 0;   // room for the last hour, same 15 s steps (filled in setup)
// v2.1.1: the last 24 h a minute at a time (filled in setup)
int16_t dayC[NH][DAY_N], dayR[DAY_N]; char dayS[NH][DAY_N], dayL[NH][DAY_N]; uint16_t dayHead = 0;
void tickHistory() {
    static unsigned long lastHistMs = 0;
    if (millis() - lastHistMs < HIST_MS) return;
    lastHistMs = millis();
    for (int i = 0; i < NH; i++) {
        Htr &h = HT[i];
        float c = chamberNow(i);
        h.histC[histHead] = isnan(c) ? INT16_MIN : (int16_t)lroundf(c);
        char s = '-';
        if (heaterLive(i)) s = h.state == "RUN" ? 'R' : h.state == "COOL" ? 'C' : h.state == "FAULT" ? 'F' : h.state == "OFF" ? 'O' : '-';
        h.histS[histHead] = s;
        h.histL[histHead] = (s == 'R' && h.phase == "RUN" && h.level >= 1 && h.level <= 6) ? (char)('0' + h.level) : '0';
    }
    float r = roomNow();
    roomHist[histHead] = isnan(r) ? INT16_MIN : (int16_t)lroundf(r * 10);
    static uint8_t sub = 0;                          // v2.1.1: every 4th sample (once a minute) into the 24 h ring
    if (++sub >= 4) {
        sub = 0;
        for (int i = 0; i < NH; i++) { dayC[i][dayHead] = HT[i].histC[histHead]; dayS[i][dayHead] = HT[i].histS[histHead]; dayL[i][dayHead] = HT[i].histL[histHead]; }
        dayR[dayHead] = roomHist[histHead];
        dayHead = (dayHead + 1) % DAY_N;
    }
    histHead = (histHead + 1) % HIST_N;
}

// ---------------- the glow plug gate, every second ----------------
void tickGate() {
    DView v[NH] = { viewOf(0), viewOf(1) };
    DCmd c; uint8_t why = 0;
    int i = dGateStep(gate, v, millis(), c, &why);
    if (gate.log[0]) addLog(String("GATE ") + gate.log);
    if (i < 0) { DView w[NH] = { viewOf(0), viewOf(1) }; dGateMsgs(gate, w, millis()); return; }
    unsigned long now = millis(); if (!now) now = 1;
    static const char *W[] = { "page", "auto", "safety", "helper" };
    if (c == DC_ON) {
        if (i == 1 && bridgeVer < 20) { addLog("H2 start skipped - the Nano needs bridge v2.0 for heater 2"); return; }
        nanoCmd(i, "ON"); HT[i].lastOnCmdMs = now;
        if (why == DW_HELPER) dualHelperSent(dst);
    } else {
        nanoCmd(i, "OFF"); HT[i].lastOffCmdMs = now;
    }
    addLog(String("> ") + hTag(i) + (c == DC_ON ? "ON" : "OFF") + " (" + W[why < 4 ? why : 0] + ")");
    flashLed();
    DView w[NH] = { viewOf(0), viewOf(1) };               // the one we just sent to now counts as busy
    dGateMsgs(gate, w, millis());
}

// ---------------- auto modes, every 5 s ----------------
void tickAuto() {
    if (millis() - lastAutoMs < 5000) return;
    lastAutoMs = millis();
    unsigned long now = millis(); if (!now) now = 1;


    DualIn di;
    di.now = now; di.mode = acfg.mode; di.roomC = roomNow(); di.sp = acfg.sp; di.ease = acfg.ease;
    di.minRunMin = acfg.minRunMin; di.minOffMin = acfg.minOffMin; di.noStart = sst.hiLatched;
    for (int i = 0; i < NH; i++) {
        di.v[i] = viewOf(i);
        di.runStartMs[i] = HT[i].runStartMs; di.offSinceMs[i] = HT[i].offSinceMs; di.stopByOther[i] = HT[i].stopByOther;
        di.startPend[i] = gate.p[i].cmd == DC_ON;                             // v2.1.5
    }
    if (bridgeVer < 20) { di.v[1].seen = false; di.v[1].live = false; }      // old Nano: heater 1 only
    dualPrimary(dcfg, dst, di);
    int p = dst.prim;
    int8_t want[NH] = { -1, -1 };
    aout = AutoOut(); dout = DualOut();

    if (acfg.mode != AM_MANUAL && p >= 0) {
        Htr &L = HT[p];
        // a start for the lead still waiting in the gate (other heater lighting / clearing): keep the thermostat
        // patient - it would otherwise send it again every 30 s and count each one against its 3 starts an hour
        if (gate.p[p].cmd == DC_ON) { ast.startPending = true; ast.startCmdMs = now; }
        AutoIn in;
        in.now = now;
        in.heaterLive = heaterLive(p);
        in.st = stChar(p);
        in.lit = lifeLit(lifeNow(p));                 // v2.2: burning, glow plug off (heater_life.h)
        in.level = (uint8_t)L.level;
        in.roomC = roomNow();
        in.runStartMs = L.runStartMs;
        in.offSinceMs = L.offSinceMs;
        in.noStart = sst.hiLatched;
        autoStep(acfg, in, ast, aout, unitF);
        if (aout.log[0]) addLog((twoHeaters() ? hTag(p) : String("")) + aout.log);
        if (aout.toManual && in.st == 'F' && dUsable(di, p ^ 1)) {
            addLog("AUTO " + hName(p) + " faulted - heater " + String((p ^ 1) + 1) + " takes over");
            dst.prim = (int8_t)(p ^ 1); dst.helping = false; dst.done = true; autoReset(ast);
            aout = AutoOut();
        } else if (aout.toManual) {
            setMode(AM_MANUAL, "");
        } else {
            switch (aout.cmd) {
                case AC_ON:
                    askOn(p, DW_AUTO);
                    dualLeadStart(dcfg, dst, di, dout);
                    if (dst.leadChanged) { prefs.putUChar("dLead", dst.lead); dst.leadChanged = false; }
                    if (dout.log[0] && twoHeaters()) addLog(dout.log);
                    break;
                case AC_OFF: askOff(p, DW_AUTO); break;
                case AC_LEVEL: want[p] = (int8_t)aout.level; break;
                default: break;
            }
            uint8_t leadLevel = aout.cmd == AC_LEVEL ? aout.level : (uint8_t)L.level;
            DualOut keep = dout;
            dualHelper(dcfg, dst, di, leadLevel, dout);
            if (dout.log[0] && strcmp(dout.log, keep.log)) addLog(dout.log);
            int hh = dout.helper;
            if (hh >= 0 && di.v[hh].seen) {
                if (dout.helperCmd == DC_ON) askOn(hh, DW_HELPER);
                else if (dout.helperCmd == DC_OFF) askOff(hh, DW_HELPER);
                if (dout.helperLevel >= 1) want[hh] = dout.helperLevel;
            }
        }
    }
    for (int i = 0; i < NH; i++) HT[i].stopByOther = false;      // seen

    // the thermostat's / helper's levels (a new one at most every 90 s): kept as the target until the heater
    // shows it - tickLevels presses toward it one press at a time. Dropped in Manual / once the heater stops.
    for (int i = 0; i < NH; i++) {
        Htr &h = HT[i];
        if (want[i] >= 1) h.autoT = want[i] > 6 ? 6 : want[i];
        if (acfg.mode == AM_MANUAL || !(lifeGoing(lifeNow(i)) || gate.p[i].cmd == DC_ON)) h.autoT = -1;
    }
}

// ---------------- master shut-off + keep-running check, every second ----------------
void tickSafety() {
    SafeIn in;
    in.now = millis();
    bool anyLive = heaterLive(0) || heaterLive(1), anyRun = false, anyCool = false, anyFault = false;
    for (int i = 0; i < NH; i++) if (heaterLive(i)) {
        if (HT[i].state == "RUN") anyRun = true; else if (HT[i].state == "COOL") anyCool = true; else if (HT[i].state == "FAULT") anyFault = true;
    }
    in.st = !anyLive ? 'U' : anyRun ? 'R' : anyCool ? 'C' : anyFault ? 'F' : 'O';
    in.roomC = roomNow();
    in.manual = acfg.mode == AM_MANUAL;
    SafeOut o;
    static bool hadTrip = false;
    safeStep(scfg, in, sst, o);
    if (o.sendOff) {
        for (int i = 0; i < NH; i++) if (heaterLive(i) && HT[i].state == "RUN") askOff(i, DW_SAFE);
        addLog(o.evt == SE_MT_STOP ? "SAFE > OFF (no answer to keep-running)" : "SAFE > OFF (room over " + tF(HI_LIMIT_C) + ")");
    }
    switch (o.evt) {
        case SE_HI_TRIP:  hadTrip = true; hlog.addHiTrip(); addLog("SAFE master shut-off: room " + tF(in.roomC)); break;
        case SE_HI_AGAIN: hlog.addHiTrip(); addLog("SAFE stopped a restart at the display: room " + tF(in.roomC)); break;
        case SE_HI_CLEAR: if (hadTrip) { addLog("SAFE room under " + tF(HI_CLEAR_C) + " - starts allowed"); hadTrip = false; } break;
        case SE_MT_ASK:   addLog("SAFE keep-running? asked"); break;
        case SE_MT_STOP:  hlog.addMtStop(); break;
        default: break;
    }
}

// ---------------- RGB LED ----------------
// The LED shows the heater that's doing the most: lighting > fault > running > cooling > off.
int busiest() {
    int best = 0, bs = -1;
    for (int i = 0; i < NH; i++) {
        if (!HT[i].seen && i) continue;
        const Htr &h = HT[i]; int s = 0;
        if (!heaterLive(i)) s = 0;
        else if (h.state == "RUN" && h.phase != "RUN") s = 5;
        else if (h.state == "FAULT") s = 4;
        else if (h.state == "RUN") s = 3;
        else if (h.state == "COOL") s = 2;
        else s = 1;
        if (s > bs) { bs = s; best = i; }
    }
    return best;
}
uint8_t ledR = 1, ledG = 1, ledB = 1;
void ledTick(bool force = false) {
    uint32_t now = millis();
    if (!force && now - lastLedMs < 20) return;          // 50 frames a second
    lastLedMs = now;
    uint8_t r = 0, g = 0, b = 0;
    if (LED_MAX > 0) {
        int k = busiest(); const Htr &h = HT[k];
        LedIn in;
        in.wifi   = (WiFi.getMode() == WIFI_AP) ? 2 : (WiFi.status() == WL_CONNECTED ? 1 : 0);
        in.link   = !linkStale();
        in.heater = heaterLive(k);
        in.st     = stChar(k);
        in.phase  = ledPhaseFromName(h.phase.c_str());
        in.level  = h.level;
        in.chamberC = chamberNow(k);
        in.alert  = alertLvl == "bad" ? 2 : (alertLvl == "warn" ? 1 : 0);
        in.flashMs = ledFlashMs;
        in.bootMs  = ledBootMs;
        in.armed   = acfg.mode != AM_MANUAL;
        ledToBytes(ledCompute(in, now), LED_MAX, r, g, b);
    }
    if (r != ledR || g != ledG || b != ledB) { rgbLedWrite(RGB_PIN, r, g, b); ledR = r; ledG = g; ledB = b; }
}

// ---------------- WEB ----------------
void sendGz(const char *type, const uint8_t *data, size_t len) {     // pages are stored gzipped (build_pages.py)
    server.sendHeader("Content-Encoding", "gzip");
    server.send_P(200, type, (PGM_P)data, len);
}
void handleRoot() { diagWebHit(); sendGz("text/html", PAGE_TWIN, PAGE_TWIN_LEN); }
void sendIcon(const uint8_t *data, size_t len) {
    server.sendHeader("Cache-Control", "max-age=604800");
    server.send_P(200, "image/png", (PGM_P)data, len);
}
void handleManifest() {
    server.sendHeader("Cache-Control", "max-age=86400");
    sendGz("application/manifest+json", MANIFEST_JSON, MANIFEST_JSON_LEN);
}
void handleCore() {
    server.sendHeader("Cache-Control", "max-age=86400");
    sendGz("application/javascript", CORE_JS, CORE_JS_LEN);
}

String jsonEsc(const String &in) {        // keep JSON valid no matter what ends up in a string
    String s; s.reserve(in.length());
    for (size_t i = 0; i < in.length(); i++) {
        char c = in[i];
        if (c == '\\') s += '/';
        else if (c == '"') s += '\'';
        else if ((uint8_t)c < 0x20) s += ' ';
        else s += c;                          // bytes 0x80+ are UTF-8 (the degree sign) - keep
    }
    return s;
}
const char *tf(bool b) { return b ? "true" : "false"; }

// One heater's live fields (shared by the heater list and the old single-heater fields).
void heaterCore(String &j, int i) {
    Htr &h = HT[i];
    j += "\"state\":\"";  j += jsonEsc(h.state); j += "\"";
    j += ",\"phase\":\""; j += jsonEsc(h.phase); j += "\"";
    j += ",\"level\":";   j += h.level;
    if (h.lvT) { j += ",\"lvT\":"; j += h.lvT; }
    j += ",\"run\":";     j += h.run;
    j += ",\"pump\":";    j += h.pump;
    j += ",\"glow\":";    j += h.glow;
    j += ",\"chamber\":"; j += h.chamber;
    j += ",\"chamberC\":";
    if (h.chamber >= 0) { bool ap; float c = chamberC(h.chamber, ap); j += String(c, 1); j += ",\"approx\":"; j += tf(ap); }
    else j += "null,\"approx\":false";
    j += ",\"volts\":";   j += h.volts;
    j += ",\"vage\":";    j += h.vage;
    j += ",\"ecode\":";   j += h.ecode;
    j += ",\"poll\":";    j += h.poll;
    j += ",\"age\":";     j += h.age;
    j += ",\"stale\":";   j += tf(linkStale() || !h.lastLineMs || millis() - h.lastLineMs > 5000);
    j += ",\"word\":\"";  j += jsonEsc(h.word); j += "\"";
    j += ",\"mode\":\"";  j += jsonEsc(h.mode); j += "\"";
}
void heaterStats(String &j, int i) {
    Htr &h = HT[i];
    j += "{\"today\":"; j += h.todayRunS;
    j += ",\"total\":";  j += h.totRunS;
    j += ",\"starts\":"; j += h.starts;
    j += ",\"light\":";  j += h.lastLightS;
    j += ",\"runFor\":"; j += (h.runStartMs && h.state == "RUN") ? (long)((millis() - h.runStartMs) / 1000) : -1L;
    j += ",\"clock\":";  j += tf(clockOk());
    j += "}";
}

void handleStatus() {
    diagWebHit();
    String lg;
    for (uint8_t i = 0; i < LOG_N; i++) {
        const String &e = eventLog[(logHead + LOG_N - 1 - i) % LOG_N];
        if (e.length()) { lg += jsonEsc(e); lg += "\\n"; }
    }
    int lb = busiest();                       // the old single-heater fields follow the busiest heater
    int role[NH] = { 0, 0 };                  // 1 lead, 2 helper
    if (acfg.mode != AM_MANUAL && dst.prim >= 0) {
        role[dst.prim] = 1;
        if (acfg.mode == AM_THERMO && dst.helping) role[dst.prim ^ 1] = 2;
    }
    String j; j.reserve(7600);
    j += "{\"fw\":221,\"nh\":"; j += twoHeaters() ? 2 : 1;
    j += ",\"bridge\":"; j += bridgeVer;
    j += ",\"heaters\":[";
    for (int i = 0; i < NH; i++) {
        Htr &h = HT[i];
        if (i) j += ',';
        j += "{\"n\":"; j += i + 1; j += ',';
        heaterCore(j, i);
        j += ",\"seen\":";  j += tf(h.seen);
        j += ",\"live\":";  j += tf(heaterLive(i));
        j += ",\"ok\":";    j += tf(!(i == 1 && bridgeVer && bridgeVer < 20));
        j += ",\"slot\":";  j += h.slot;
        j += ",\"missed\":"; j += h.missed;
        j += ",\"role\":\""; j += role[i] == 1 ? "lead" : role[i] == 2 ? "helper" : ""; j += "\"";
        j += ",\"life\":\""; j += lifeName(lifeNow(i)); j += "\"";                 // v2.2: what it's doing, one word
        j += ",\"pend\":\""; j += gate.p[i].cmd == DC_ON ? "on" : gate.p[i].cmd == DC_OFF ? "off" : ""; j += "\"";
        j += ",\"pendMsg\":\""; j += jsonEsc(gate.msg[i]); j += "\"";
        j += ",\"alert\":\""; j += jsonEsc(h.alertTxt); j += "\"";
        j += ",\"alertLvl\":\""; j += h.alertLvl; j += "\"";
        j += ",\"stats\":"; heaterStats(j, i);
        j += "}";
    }
    j += "],";
    heaterCore(j, lb);                        // v1.9.5 fields (v1.3 app, old bookmarks)
    j += ",\"junk\":";     j += junkLines;
    j += ",\"unit\":\"";   j += unitF ? "F" : "C"; j += "\"";
    j += ",\"theme\":\"twin\"";
    j += ",\"alert\":\"";  j += jsonEsc(alertTxt); j += "\"";
    j += ",\"alertLvl\":\""; j += alertLvl; j += "\"";
    j += ",\"stats\":";    heaterStats(j, lb);
    j += ",\"room\":{\"t\":";
    float rt = roomNow();
    if (isnan(rt)) j += "null,\"rh\":null"; else { j += String(rt, 1); j += ",\"rh\":"; j += String(room.rh, 0); }
    j += ",\"age\":";   j += room.okMs ? (long)((millis() - room.okMs) / 1000) : -1L;
    j += ",\"reads\":"; j += room.reads;
    j += ",\"fails\":"; j += room.fails;
    j += "}";
    j += ",\"auto\":{\"mode\":\""; j += modeName(acfg.mode); j += "\"";
    j += ",\"sp\":";       j += String(acfg.sp, 2);
    j += ",\"ease\":";     j += String(acfg.ease, 2);
    j += ",\"onBand\":";   j += String(acfg.onBand, 2);
    j += ",\"offBand\":";  j += String(acfg.offBand, 2);
    j += ",\"shutoff\":";  j += tf(acfg.shutoff);
    j += ",\"frostOn\":";  j += String(acfg.frostOn, 2);
    j += ",\"frostOff\":"; j += String(acfg.frostOff, 2);
    j += ",\"frostLvl\":"; j += acfg.frostLvl;
    j += ",\"minRun\":";   j += acfg.minRunMin;
    j += ",\"minOff\":";   j += acfg.minOffMin;
    j += ",\"thStart\":";  j += tf(acfg.thStart);
    j += ",\"thFull\":";   j += tf(acfg.thFull);
    j += ",\"thSmooth\":"; j += tf(acfg.thSmooth);
    j += ",\"frBoost\":";  j += tf(acfg.frBoost);
    j += ",\"frIdle\":";   j += tf(acfg.frIdle);
    j += ",\"coldRest\":"; j += acfg.coldRestMin;
    j += ",\"dispManual\":"; j += tf(acfg.dispManual);
    j += ",\"coldNight\":"; j += tf(ast.coldNight);
    j += ",\"target\":";   j += aout.target;
    j += ",\"need\":";     if (acfg.mode == AM_THERMO && acfg.thSmooth && !isnan(ast.need)) j += String(ast.need, 1); else j += "null";
    j += ",\"msg\":\"";    j += jsonEsc(acfg.mode == AM_MANUAL ? String("") : String(aout.msg)); j += "\"";
    j += ",\"dual\":";     j += tf(dcfg.on);
    j += ",\"dBand\":";    j += String(dcfg.band, 2);
    j += ",\"dOff\":";     j += String(dcfg.offAt, 2);
    j += ",\"dAlt\":";     j += tf(dcfg.alt);
    j += ",\"lead\":";     j += dcfg.alt ? dst.lead + 1 : dcfg.fix + 1;      // v2.1: who leads the next warm-up / frost run
    j += ",\"dFix\":";     j += dcfg.fix + 1;
    j += ",\"prim\":";     j += dst.prim + 1;
    j += ",\"helper\":";   j += (acfg.mode == AM_THERMO && dst.prim >= 0 && (dst.helping || dst.want)) ? (dst.prim ^ 1) + 1 : 0;
    j += ",\"dMsg\":\"";   j += jsonEsc(acfg.mode == AM_THERMO ? String(dout.msg) : String("")); j += "\"}";
    j += ",\"safe\":{\"hi\":";  j += tf(sst.hiLatched);
    j += ",\"trips\":";     j += sst.hiTrips;
    j += ",\"limit\":";     j += String(HI_LIMIT_C, 1);
    j += ",\"clear\":";     j += String(HI_CLEAR_C, 1);
    j += ",\"spMax\":";     j += String(SP_MAX_C, 2);
    j += ",\"mtOn\":";      j += tf(scfg.mtOn);
    j += ",\"mtMin\":";     j += scfg.mtMin;
    j += ",\"left\":";      j += safeLeftS(scfg, sst, millis());
    j += ",\"ask\":";       j += tf(sst.mtAsking);
    j += "}";
    j += ",\"ip\":\"";     j += (WiFi.getMode() == WIFI_AP ? WiFi.softAPIP().toString() : WiFi.localIP().toString()); j += "\"";
    j += ",\"log\":\"";    j += lg; j += "\"}";
    server.send(200, "application/json", j);
}

// /api/history?span=day (v2.1.1) - the last 24 h a minute at a time, streamed (~30 KB)
void handleHistoryDay() {
    diagWebHit();
    server.setContentLength(CONTENT_LENGTH_UNKNOWN);
    server.send(200, "application/json", "");
    String b; b.reserve(1800);
    auto flush = [&](bool force) { if (force || b.length() > 1400) { server.sendContent(b); b = ""; esp_task_wdt_reset(); } };
    auto nums = [&](const int16_t *a, bool tenths) {
        for (uint16_t i = 0; i < DAY_N; i++) {
            int16_t v = a[(dayHead + i) % DAY_N];
            if (i) b += ',';
            if (v == INT16_MIN) b += "null"; else if (tenths) b += String(v / 10.0f, 1); else b += v;
            flush(false);
        }
    };
    auto chars = [&](const char *a) { for (uint16_t i = 0; i < DAY_N; i++) { b += a[(dayHead + i) % DAY_N]; flush(false); } };
    b = "{\"step\":60,\"c\":["; nums(dayC[0], false);
    b += "],\"c2\":["; nums(dayC[1], false);
    b += "],\"r\":["; nums(dayR, true);
    b += "],\"s\":\""; chars(dayS[0]);
    b += "\",\"s2\":\""; chars(dayS[1]);
    b += "\",\"l\":\""; chars(dayL[0]);
    b += "\",\"l2\":\""; chars(dayL[1]);
    b += "\"}";
    flush(true);
    server.sendContent("");
}

// /api/history - the last hour every 15 s: chamber per heater (c, c2), room (r), state strips (s, s2), levels (l, l2)
void handleHistory() {
    if (server.arg("span") == "day") { handleHistoryDay(); return; }
    String j; j.reserve(HIST_N * 20 + 400);
    auto series = [&](const int16_t *a, bool tenths) {
        for (uint16_t i = 0; i < HIST_N; i++) {
            int16_t v = a ? a[(histHead + i) % HIST_N] : INT16_MIN;
            if (i) j += ',';
            if (v == INT16_MIN) j += "null"; else if (tenths) j += String(v / 10.0f, 1); else j += v;
        }
    };
    j += "{\"step\":15,\"c\":["; series(HT[0].histC, false);
    j += "],\"c2\":[";           series(HT[1].histC, false);
    j += "],\"r\":[";            series(roomHist, true);
    j += "],\"s\":\"";  for (uint16_t i = 0; i < HIST_N; i++) j += HT[0].histS[(histHead + i) % HIST_N];
    j += "\",\"s2\":\""; for (uint16_t i = 0; i < HIST_N; i++) j += HT[1].histS[(histHead + i) % HIST_N];
    j += "\",\"l\":\"";  for (uint16_t i = 0; i < HIST_N; i++) j += HT[0].histL[(histHead + i) % HIST_N];
    j += "\",\"l2\":\""; for (uint16_t i = 0; i < HIST_N; i++) j += HT[1].histL[(histHead + i) % HIST_N];
    j += "\"}";
    server.send(200, "application/json", j);
}

// /api/hist - every hour of the last 7 days and every day of the last year that has a record,
// oldest first. hours: [hr, runS, litS, avgLevel x10, starts, room avg tenths C | null]
// days: [day, runS, starts, avg light-up s | null, room low, room high, room avg (tenths C | null),
//        lowest idle volts | null, [s at L1..L6], master shut-offs, keep-running stops, faults, flame-outs]
// split (v2.0): [day, heater 1 run s, heater 2 run s, heater 1 starts, heater 2 starts]
// Run time / levels in hours + days are "either heater running"; split has each heater.
// Streamed in pieces - the whole year is ~40 KB.
void handleHist() {
    diagWebHit();
    server.setContentLength(CONTENT_LENGTH_UNKNOWN);
    server.send(200, "application/json", "");
    uint32_t hn = hlog.hourNow(), dn = hlog.dayNow();
    String b; b.reserve(1800);
    b = "{\"v\":2,\"nh\":"; b += twoHeaters() ? 2 : 1;
    b += ",\"clock\":"; b += tf(clockOk());
    b += ",\"hrNow\":"; b += hn; b += ",\"dayNow\":"; b += dn; b += ",\"hours\":[";
    bool first = true;
    auto t10 = [](int32_t sum, uint32_t n) -> String { return n ? String((int)lroundf((float)sum / n)) : String("null"); };
    auto flush = [&]() { if (b.length() > 1400) { server.sendContent(b); b = ""; esp_task_wdt_reset(); } };   // a slow phone can't trip the watchdog
    if (hn) for (uint32_t k = hn - (HL_HOURS - 1); k <= hn; k++) {
        const HourRec &h = hlog.hours[k % HL_HOURS];
        if (h.hr != k) continue;
        if (!first) b += ','; first = false;
        b += '['; b += h.hr; b += ','; b += h.runS; b += ','; b += h.litS; b += ',';
        b += h.litS ? (int)lroundf(h.lvlSum * 10.0f / h.litS) : 0; b += ','; b += h.starts; b += ','; b += t10(h.rSum, h.rN); b += ']';
        flush();
    }
    b += "],\"days\":["; first = true;
    if (dn) for (uint32_t k = dn - (HL_DAYS - 1); k <= dn; k++) {
        const DayRec &d = hlog.days[k % HL_DAYS];
        if (d.day != k) continue;
        if (!first) b += ','; first = false;
        b += '['; b += d.day; b += ','; b += d.runS; b += ','; b += d.starts; b += ',';
        b += d.lightN ? String(d.lightSum / d.lightN) : String("null"); b += ',';
        b += d.rMin == HL_NONE ? String("null") : String(d.rMin); b += ',';
        b += d.rMax == HL_NONE ? String("null") : String(d.rMax); b += ',';
        b += t10(d.rSum, d.rN); b += ',';
        b += d.vMin ? String(d.vMin) : String("null"); b += ",[";
        for (int i = 0; i < 6; i++) { if (i) b += ','; b += d.lvlS[i]; }
        b += "],"; b += d.hiTrips; b += ','; b += d.mtStops; b += ','; b += d.faults; b += ','; b += d.flames; b += ']';
        flush();
    }
    b += "],\"split\":["; first = true;
    if (dn) for (uint32_t k = dn - (HL_DAYS - 1); k <= dn; k++) {
        const SplitRec &s = split[k % HL_DAYS];
        if (s.day != k) continue;
        if (!first) b += ','; first = false;
        b += '['; b += s.day; b += ','; b += s.runS[0]; b += ','; b += s.runS[1]; b += ','; b += s.starts[0]; b += ','; b += s.starts[1]; b += ']';
        flush();
    }
    b += "],\"cham\":["; first = true;              // v2.1.1
    if (dn) for (uint32_t k = dn - (HL_DAYS - 1); k <= dn; k++) {
        const ChamRec &c = cham[k % HL_DAYS];
        if (c.day != k) continue;
        if (!first) b += ','; first = false;
        b += '['; b += c.day;
        for (int i = 0; i < 2; i++) {
            b += ','; b += c.litS[i];
            b += ','; b += c.litS[i] ? String((int)lround(c.cSum[i] * 10.0 / c.litS[i])) : String("null");
            b += ','; b += c.cMax[i] == CH_NONE_HI ? String("null") : String(c.cMax[i]);
            b += ','; b += c.cMin[i] == CH_NONE_LO ? String("null") : String(c.cMin[i]);
            b += ','; b += c.litS[i] ? (int)lround(c.lvlSum[i] * 10.0 / c.litS[i]) : 0;
        }
        b += ']';
        flush();
    }
    b += "]}";
    server.sendContent(b);
    server.sendContent("");                         // end of the chunked reply
}

// /api/cmd?c=on|off|up|down|level|cancel|chamber [&h=1|2|all] [&n=..]   (no h = heater 1)
void handleCmd() {
    diagWebHit();
    String c = server.arg("c"); c.toLowerCase();
    String hs = server.arg("h"); hs.toLowerCase();
    bool all = hs == "all";
    int hi = hs == "2" ? 1 : 0;
    if (c == "chamber") {
        int n = server.arg("n").toInt();
        if (n < 0 || n > 60) { server.send(400, "text/plain", "chamber 0-60"); return; }
        nano.println("CHAMBER " + String(n));
        pollPref = n; prefs.putInt("poll", n);
        addLog("> CHAMBER " + String(n));
        server.send(200, "text/plain", "sent CHAMBER " + String(n));
        return;
    }
    if (c != "on" && c != "off" && c != "up" && c != "down" && c != "level" && c != "cancel") { server.send(400, "text/plain", "unknown"); return; }
    if (!all && hi == 1 && bridgeVer && bridgeVer < 20) { server.send(409, "text/plain", "The Nano is still on bridge v1.2 - flash heater_bridge_nano_v20 to run heater 2"); return; }

    if (c == "cancel") {
        for (int i = 0; i < NH; i++) if (all || i == hi) { if (gate.p[i].cmd) addLog("> " + hTag(i) + "cancelled the waiting " + (gate.p[i].cmd == DC_ON ? "start" : "stop")); dCancel(gate, i); }
        server.send(200, "text/plain", "cancelled");
        return;
    }
    if (c == "on" || c == "off") {
        String out;
        for (int i = 0; i < NH; i++) {
            if (!all && i != hi) continue;
            Htr &h = HT[i];
            if (c == "on") {
                if (!heaterLive(i) && h.state != "COOL") {
                    if (!all) { server.send(409, "text/plain", "Heater " + String(i + 1) + (h.seen ? " isn't answering right now" : " isn't connected") + " - check its blue wire (Nano D" + String(i + 2) + "), its ground and its power"); return; }
                    continue;
                }
                if (sst.hiLatched) { server.send(409, "text/plain", "Master shut-off: room over " + tF(HI_LIMIT_C) + " - no starts until it's under " + tF(HI_CLEAR_C)); return; }
                if (lifeNow(i) == LF_UNREADABLE && chamberNow(i) > 60) {    // v2.1.3: can't read it but it's hot - START would be a power press on a burning heater
                    if (!all) { server.send(409, "text/plain", "Can't read heater " + String(i + 1) + "'s status but its chamber is hot - it's probably burning. If its display is in temp mode, hold its settings button to go back to fan speed."); return; }
                    continue;
                }
                if (h.state == "RUN") continue;
                askOn(i, DW_PAGE);                       // (still cooling down: it waits, then starts)
                // START leaves the thermostat / frost guard in charge; in Thermostat the other heater becomes the helper
                if (acfg.mode == AM_THERMO && dst.prim >= 0 && i == (dst.prim ^ 1)) { dst.done = false; }
            } else {
                if (h.state != "RUN") { if (gate.p[i].cmd == DC_ON) dCancel(gate, i); continue; }
                askOff(i, DW_PAGE);
                if (acfg.mode != AM_MANUAL && dst.prim >= 0) {
                    if (i == dst.prim) setMode(AM_MANUAL, "manual control from the page");     // STOP on the lead: you take over
                    else if (acfg.mode == AM_THERMO) { dst.done = true; addLog("DUAL helper stopped from the page - done for this warm-up"); }
                }
            }
        }
        tickGate();                              // send right away if nothing's in the way
        for (int i = 0; i < NH; i++) if ((all || i == hi) && gate.p[i].cmd) out += (out.length() ? "; " : "") + String("heater ") + String(i + 1) + " " + gate.msg[i];
        server.send(200, "text/plain", out.length() ? "waiting: " + out : String("sent"));
        return;
    }
    // v2.1.3: level changes set a TARGET (tickLevels sends it once the heater is burning); they hand control back to you
    int n = server.arg("n").toInt();
    if (c == "level" && (n < 1 || n > 6)) { server.send(400, "text/plain", "level 1-6"); return; }
    String out; bool any = false;
    for (int i = 0; i < NH; i++) {
        if (!all && i != hi) continue;
        Htr &h = HT[i];
        if (!(lifeGoing(lifeNow(i)) || gate.p[i].cmd == DC_ON)) continue;    // starting, lighting, burning, or a start waiting
        int base = h.lvT ? h.lvT : (h.level >= 1 ? h.level : 1);
        int t = c == "level" ? n : base + (c == "up" ? 1 : -1); if (t < 1) t = 1; if (t > 6) t = 6;
        h.lvT = t; h.stepMiss = 0; h.stepNextMs = 0; any = true;
        bool rdy = levelReady(i, millis());
        addLog("> " + hTag(i) + "level " + String(t) + (rdy ? "" : " (once it's hot)"));
        out += (out.length() ? "; " : "") + String("heater ") + String(i + 1) + " -> level " + String(t) + (rdy ? "" : " once it's up to heat");
    }
    if (!any) { server.send(409, "text/plain", "Not running - start it first"); return; }
    if (acfg.mode != AM_MANUAL) setMode(AM_MANUAL, "manual control from the page");
    tickLevels();
    flashLed();
    server.send(200, "text/plain", out);
}

// v2.1.4/2.2: a heater takes level changes once it's READY - glow plug off AND chamber over 100 C (heater 2 ignores
// them before that); no chamber reading: 90 s after the glow plug went off; always after 5 min burning. heater_life.h.
Life lifeNow(int i) { return lifeOf(viewOf(i), millis()); }
bool levelReady(int i, unsigned long now) { return HT[i].level >= 1 && lifeOf(viewOf(i), now) == LF_READY; }

// v2.2.1: walk each heater to its level ONE PRESS AT A TIME, like a person tapping: press, wait for the heater to
// show the new level, pause, next press. (The bridge's LEVEL n fired the presses back to back - heater 2's clock
// display flipped to temp mode during a 3 -> 6 jump.) Only once the heater is READY. Target: the level buttons in
// Manual, the thermostat's / helper's level otherwise. Every second.
#define STEP_WAIT_MS   8000UL     // a press: wait this long for the heater to show the new level
#define STEP_GAP_MS    4000UL     // it did: pause this long before the next press
#define STEP_RETRY_MS 20000UL     // it didn't: try again after this
#define STEP_MAX_MISS 3           // this many unanswered presses in a row: give up (thermostat: again in a minute)
void tickLevels() {
    unsigned long now = millis(); if (!now) now = 1;
    for (int i = 0; i < NH; i++) {
        Htr &h = HT[i];
        // a level-button target is kept while the heater is going (or its start waits); dropped if it stops / auto takes over
        if (h.lvT && (!(lifeGoing(lifeNow(i)) || gate.p[i].cmd == DC_ON) || acfg.mode != AM_MANUAL)) h.lvT = 0;
        int target = acfg.mode == AM_MANUAL ? h.lvT : (h.autoT >= 1 ? h.autoT : 0);
        if (!target || !levelReady(i, now)) { h.stepPend = false; continue; }     // nothing to do / not ready: hold it
        if (h.stepPend) {
            if (h.level != h.stepFrom) { h.stepPend = false; h.stepMiss = 0; h.stepNextMs = now + STEP_GAP_MS; }   // it answered
            else if (now - h.stepMs >= STEP_WAIT_MS) {                                                               // it didn't
                h.stepPend = false;
                if (++h.stepMiss >= STEP_MAX_MISS) {
                    addLog(hTag(i) + "level " + String(target) + " didn't take - left at " + String(h.level));
                    h.stepMiss = 0; h.lvT = 0; h.autoT = -1; h.stepNextMs = now + 60000UL;   // (the thermostat asks again)
                } else h.stepNextMs = now + STEP_RETRY_MS;
            }
            continue;
        }
        if (h.level == target) { h.lvT = 0; h.autoT = -1; continue; }
        if (now < h.stepNextMs) continue;
        nanoCmd(i, h.level < target ? "UP" : "DOWN");
        h.autoEchoUntil = now + 10000UL;
        h.stepPend = true; h.stepFrom = (int8_t)h.level; h.stepMs = now;
    }
}

// /api/auto?mode=manual|thermo|frost  and/or any of: sp ease onBand offBand frostOn frostOff frostLvl minRun minOff coldRest mtMin
//   dBand dOff (C degrees)   toggles (1/0): shutoff thStart thFull thSmooth frBoost frIdle dispManual mtOn dual dAlt
//   v2.1: dFix=1|2 (the heater that leads when dAlt is off)
// temperatures in C, bands in C degrees
void handleAuto() {
    String err;
    auto num = [&](const char *k, float lo, float hi, float &dst_) {
        if (!server.hasArg(k)) return;
        float v = server.arg(k).toFloat();
        if (isnan(v) || v < lo || v > hi) { err += String(k) + " out of range; "; return; }
        dst_ = v;
    };
    AutoCfg c = acfg;
    num("sp", 0, SP_MAX_C, c.sp);  num("ease", 0.5f, 10, c.ease);
    num("onBand", 0.3f, 5, c.onBand);  num("offBand", 0.3f, 6, c.offBand);
    num("frostOn", -20, 15, c.frostOn); num("frostOff", -15, SP_MAX_C, c.frostOff);
    float f;
    f = c.frostLvl;  num("frostLvl", 1, 6, f);  c.frostLvl = (uint8_t)lroundf(f);
    f = c.minRunMin; num("minRun", 10, 180, f); c.minRunMin = (uint16_t)lroundf(f);
    f = c.minOffMin; num("minOff", 5, 120, f);  c.minOffMin = (uint16_t)lroundf(f);
    f = c.coldRestMin; num("coldRest", 30, 360, f); c.coldRestMin = (uint16_t)lroundf(f);
    DualCfg dc = dcfg;
    num("dBand", 1.0f, 20.0f, dc.band); num("dOff", 0.0f, 5.6f, dc.offAt);
    f = dc.fix + 1; num("dFix", 1, 2, f); dc.fix = lroundf(f) >= 2 ? 1 : 0;
    if (dc.offAt > dc.band - 1.1f) err += "the helper must shut off at least 2 F below where both heaters start; ";
    auto flag = [&](const char *k, bool &dst_) { if (server.hasArg(k)) dst_ = server.arg(k) == "1" || server.arg(k) == "true"; };
    flag("shutoff", c.shutoff); flag("thStart", c.thStart); flag("thFull", c.thFull); flag("thSmooth", c.thSmooth);
    flag("frBoost", c.frBoost); flag("frIdle", c.frIdle); flag("dispManual", c.dispManual);
    flag("dual", dc.on); flag("dAlt", dc.alt);
    if (c.frostOff < c.frostOn + 1.0f) err += "stop temperature must be at least 1 C above start; ";
    SafeCfg sc = scfg;
    f = sc.mtMin; num("mtMin", 60, 720, f); sc.mtMin = (uint16_t)lroundf(f);
    flag("mtOn", sc.mtOn);
    if (err.length()) { server.send(400, "text/plain", err); return; }
    if (sc.mtOn != scfg.mtOn || sc.mtMin != scfg.mtMin) { scfg = sc; saveSafe(); }
    uint8_t m = acfg.mode;
    if (server.hasArg("mode")) {
        String s = server.arg("mode");
        if (s == "manual") m = AM_MANUAL; else if (s == "thermo") m = AM_THERMO; else if (s == "frost") m = AM_FROST;
        else { server.send(400, "text/plain", "mode=manual|thermo|frost"); return; }
    }
    c.mode = acfg.mode;
    if (dc.fix != dcfg.fix) addLog("DUAL lead heater (not taking turns): heater " + String(dc.fix + 1));
    if (dc.alt != dcfg.alt) addLog(dc.alt ? String("DUAL take turns leading: on") : "DUAL take turns leading: off - heater " + String(dc.fix + 1) + " leads");
    acfg = c; dcfg = dc;
    saveAuto();
    setMode(m, "from the page");
    lastAutoMs = 0;                          // act on it right away
    server.send(200, "text/plain", modeName(acfg.mode));
}

void handleKeep() {
    if (!safeKeep(sst, millis())) { server.send(409, "text/plain", "nothing to keep - no Manual run being timed"); return; }
    addLog("SAFE keep running (page)");
    server.send(200, "text/plain", "kept");
}

void handleUnit() {
    String u = server.arg("u"); u.toUpperCase();
    if (u != "C" && u != "F") { server.send(400, "text/plain", "u=C or u=F"); return; }
    unitF = (u == "F");
    prefs.putBool("unitF", unitF);
    server.send(200, "text/plain", unitF ? "F" : "C");
}

// ---------------- SETUP ----------------
void setup() {
    Serial.begin(115200);
    nano.begin(115200, SERIAL_8N1, NANO_RX_PIN, NANO_TX_PIN);
    delay(200);
    Serial.println("\nHEATER WEB v" FW_VER " (two heaters)");
    ledBootMs = millis();
    ledTick(true);

    for (int k = 0; k < NH; k++) for (uint16_t i = 0; i < HIST_N; i++) { HT[k].histC[i] = INT16_MIN; HT[k].histS[i] = '-'; HT[k].histL[i] = '0'; }
    for (uint16_t i = 0; i < HIST_N; i++) roomHist[i] = INT16_MIN;
    for (int k = 0; k < NH; k++) for (uint16_t i = 0; i < DAY_N; i++) { dayC[k][i] = INT16_MIN; dayS[k][i] = '-'; dayL[k][i] = '0'; }
    for (uint16_t i = 0; i < DAY_N; i++) dayR[i] = INT16_MIN;

    prefs.begin("heater", false);
    unitF      = prefs.getBool("unitF", false);
    pollPref   = prefs.getInt("poll", -1);
    todayKey   = prefs.getInt("todKey", -1);
    for (int i = 0; i < NH; i++) {
        HT[i].totRunS    = prefs.getUInt(STAT_KEYS[i][0], 0);
        HT[i].starts     = prefs.getUInt(STAT_KEYS[i][1], 0);
        HT[i].todayRunS  = prefs.getUInt(STAT_KEYS[i][2], 0);
        HT[i].lastLightS = prefs.getInt(STAT_KEYS[i][3], -1);
    }
    loadAuto();
    loadSafe();
    histBegin();
    diagBegin();
    room.begin(DHT_PIN);

    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);                          // v1.9.3: no modem sleep - phones couldn't find it (missed ARP)
    WiFi.setHostname(HOSTNAME);
    WiFi.begin(WIFI_SSID, WIFI_PASS);
    Serial.print("Joining "); Serial.print(WIFI_SSID);
    unsigned long t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < 20000) {
        for (int i = 0; i < 25; i++) { delay(20); ledTick(); }       // keep the LED animating
        Serial.print('.');
    }
    if (WiFi.status() == WL_CONNECTED) {
        Serial.println(); Serial.print("IP: "); Serial.println(WiFi.localIP());
        configTzTime(TZ_INFO, "pool.ntp.org", "time.nist.gov");
        addLog("WiFi " + WiFi.localIP().toString());
    } else {
        Serial.println("\nWiFi failed - starting hotspot");
        WiFi.mode(WIFI_AP);
        WiFi.softAP(AP_SSID, AP_PASS);
        Serial.print("AP IP: "); Serial.println(WiFi.softAPIP());
        addLog("AP mode " + WiFi.softAPIP().toString());
    }
    if (MDNS.begin(HOSTNAME)) Serial.println("mDNS: http://heater.local");

    ArduinoOTA.setHostname(HOSTNAME);
    ArduinoOTA.onStart(diagOtaStart);
    ArduinoOTA.onProgress([](unsigned int, unsigned int) { diagOtaTick(); });
    ArduinoOTA.begin();

    server.on("/", handleRoot);
    server.on("/twin", handleRoot);
    server.on("/burner", handleRoot);              // the retired single-heater styles: old bookmarks still work
    server.on("/lcd", handleRoot);
    server.on("/dash", handleRoot);
    server.on("/history", []() { sendGz("text/html", PAGE_HIST, PAGE_HIST_LEN); });
    server.on("/api/hist", handleHist);
    server.on("/api/ping", handlePing);
    server.on("/api/words", handleWords);                           // v2.2.1 diag
    server.on("/diag", handleDiag);
    server.on("/core.js", handleCore);
    server.on("/manifest.json", handleManifest);
    server.on("/icon-192.png", []() { sendIcon(ICON_192, ICON_192_LEN); });
    server.on("/icon-512.png", []() { sendIcon(ICON_512, ICON_512_LEN); });
    server.on("/apple-touch-icon.png", []() { sendIcon(ICON_192, ICON_192_LEN); });
    server.on("/favicon.ico", []() { sendIcon(ICON_48, ICON_48_LEN); });
    server.on("/api/status", handleStatus);
    server.on("/api/history", handleHistory);
    server.on("/api/cmd", handleCmd);
    server.on("/api/unit", handleUnit);
    server.on("/api/theme", []() { server.send(200, "text/plain", "twin"); });
    server.on("/api/auto", handleAuto);
    server.on("/api/keep", handleKeep);
    server.begin();

    nano.println("PING");
    if (pollPref >= 0) nano.println("CHAMBER " + String(pollPref));
    diagWatchdogOn();                              // last: from here a stuck loop restarts itself
}

void loop() {
    diagLoopStart();
    diagStage(DS_WEB);  server.handleClient();
    diagStage(DS_OTA);  ArduinoOTA.handle();
    diagStage(DS_NANO); pollNano();
    diagStage(DS_ROOM); room.tick();
    diagStage(DS_LED);  ledTick();
    static unsigned long lastTick = 0;
    if (millis() - lastTick >= 1000) {
        lastTick = millis();
        diagStage(DS_STATS);  tickStats();
        diagStage(DS_SAFETY); tickSafety();
        diagStage(DS_AUTO);   tickGate();
        diagStage(DS_AUTO);   tickLevels();
        diagStage(DS_HIST);   tickHist();
        diagStage(DS_ALERTS); tickAlerts();
        diagStage(DS_AUTO);   tickAuto();
        diagStage(DS_DIAG);   diagTick();
    }
    diagStage(DS_GRAPH); tickHistory();
    diagLoopEnd();
}
