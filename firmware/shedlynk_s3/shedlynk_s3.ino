/*
 * ============================================================================
 *  SHEDLYNK v1.5.0  (was "Shed Master")  -  ESP32-S3 LCD (ES3C40P)  -  Nov 27 2026  -  TWO HEATERS
 *  v1.5.0: (1) LOW BATTERY (lowbatt.h, JR Nov 27) from ShedlYnk's own battery reading: amber banner when it's under
 *  11.8 V for 3 min; under 11.5 V for 3 min = no NEW starts (app, screen, thermostat, frost guard, helper, and a start
 *  already waiting in the glow plug gate is dropped) - running heaters keep running; both clear once it's back above
 *  12.0 V for 3 min. Readings while a glow plug is on (or a heater is starting / clearing) and for 60 s after don't
 *  count. /api/status "lowBatt" {warn, block, low, warnV, blockV, clearV}. (2) The 1 h and 24 h graphs survive a
 *  restart / flash: /hist_ring.bin every 10 min and before OTA / restarts, lined up with the clock at boot (the
 *  minutes it was off stay blank).
 *  v1.4.0: (1) MODE on the screen is the controller's real mode, same as the app: a tap switches it right away
 *  (was: only what ON would run, so the app didn't follow), and the screen always shows what the app set, Manual
 *  too. (2) SETUP > SYSTEM "Heater 1 on NANO D2 / D3": swap which Nano pin is heater 1 without moving wires
 *  (both heaters off to change it) - numbers, run hours, lead / take turns follow the heater. /api/auto swap=1,
 *  status "swap" + per-heater "pin". (3) MESSAGES screen: tap the banner on HOME (or SETUP > DIAG > MESSAGES) -
 *  alerts, faults, odd readings, starts / stops, mode changes, newest first, and what a heater card flashed
 *  ("LIGHTING while burning", "stopped answering", back after N s). Nov 25: the H2 dropouts were a bad contact at
 *  the Nano end - gone after the blue wires were re-plugged (swapped) at the Nano.
 *  v1.3.9: the helper shuts off as soon as the room is up. Nov 25 (47.8 F -> set 68 F): the room hit 67 F (the helper's
 *  line, 1 F under) 21 min after the helper lit, and it sat at level 1 to finish the thermostat's 30 min minimum run
 *  - JR stopped it by hand; the room went on to 70.5 F. Now the helper only waits if it's been running under 10 min
 *  (dual.h D_HELPER_MIN_MS). Also: smooth hold never steps up while the room is over the setpoint and still climbing
 *  (the lead went 1 -> 2 at 68.4 F that night), or down while it's under and still dropping; a helper called back on a
 *  bitter night drops out at the helper's own line and a dip under it shorter than 2 min no longer restarts its 20 min.
 *  The helper's heater card says why it's still on ("room's up - off in 4 min"). Single-heater holding unchanged
 *  (tools/thermo_sim identical on every model); tests/dual_sim scenario I = the real Nov 25 run.
 *  v1.3.8: the junk nights. The link recorder showed every junk line was the real line with its first ~6
 *  characters mangled the same way every time, only while the heaters sat off (Nano polling them itself, "SA") -
 *  the S3 missed the first 1-3 bits of each line. Fix with Nano bridge 2.1.1: ShedlYnk sends "GUARD 1" (at start,
 *  on a port reopen, then every minute while the bridge is 2.1+ or the link is junk) and the Nano starts every line
 *  with two 0xFF bytes that soak up the hit; ShedlYnk drops 0x80-0xFF bytes at the start of a line. Flame-out alert:
 *  "where it was" is now the median of the older half of the last 2 min (two bad reads in a row tripped it at 259 C).
 *  1.5 s self-test at boot listens at the wrong speed on purpose, to prove the UART error counter works (/diag).
 *  v1.3.7: screen savers - GEARS and STYLE TOUR are gone; five JR's logo savers are in (PIXEL FIRE, SHARP FIRE,
 *  THERMAL CAM, NEON SIGN, FLAME JOB - ui_logofire.h + logo_jrs.h): snow when everything is off, a small yellow
 *  fire at the shield's point with the glow plug, the fire climbs the logo with the chamber until it's all burning,
 *  then dies back down on shut-down. The picker is 4 x 3 now. The saver choice moved to a new key (scSav3; the old
 *  one is read once: gears -> pixel fire, tour -> heater). With no card art the HEATER saver shows the pixel fire.
 *  /api/status answers with Access-Control-Allow-Origin: * so JR's PC wallpaper can read it (read-only).
 *  v1.3.6: (1) the BIG TEMP saver crashed the board (Nov 24 13:10): one 150 px digit needs 8.8 KB of stack to
 *  draw and the main loop only had 8 KB. Loop stack is now 24 KB; /diag shows how close it ever got.
 *  (2) the "Chamber dropped 281 C" alert was a scrambled reading (the table tops out at 350 C) - readings over
 *  260 C are thrown out, and the flame-out check needs a confirmed peak and two low samples in a row.
 *  (3) tap the top banner to hide a message (it comes back if it changes). (4) Nano link recorder: when only
 *  junk comes in, the black box (/diag, survives a power cut) gets the raw bytes, the UART's own framing /
 *  overflow counts and the state of things, then it heals itself: reopen the port, try the other speed, and
 *  after 2 min one restart (not again within 3 h). 2 KB receive buffer. (5) boot lines were stamped in UTC.
 *  v1.3.5: the Nano link runs at 117647 baud. A 16 MHz Nano can't make 115200 - its "115200" is really 117647
 *  (2.1 % fast), which the S3 just tolerated. At 42 F overnight the Nano's clock drifted far enough that every
 *  line came in garbled (49,000 junk lines from 2:50 am, heaters showing off-line). Listening at the Nano's real
 *  speed takes the 2.1 % away (and commands to it land exactly too). If 15 s go by with only junk, it tries the
 *  other speed (117647 <-> 115200) and logs it, so a board that really runs 115200 still works.
 *  v1.3.4: battery history. The calibrated battery goes into the last hour (every 15 s, /api/history "b"),
 *  the last 24 h (every minute, /api/history?span=day "b") and battlog.h: hour by hour for 7 days and day by
 *  day for a year, saved to flash (/api/hist "bh" / "bd"): low, high, average, resting readings (heaters off
 *  30 min, not on charge) and time on charge (13.0 V and up). Centivolts in /api/hist.
 *  v1.3.3: /api/status carries "batt": the battery from the voltage module on IO2, calibrated, to the
 *  hundredth (null when nothing sane is on the pin). The app shows it on its dashboard.
 *  v1.3.2: commands to the Nano go out on IO14 (IO header, the pigtail's yellow) instead of the UART plug's
 *  TXD (IO43). Some Nano clones hold RX0 up hard through their USB chip (one read 4.83 V, another 3.87 V with
 *  the S3 connected); TXD has a series resistor on the board, so it couldn't pull RX0 low enough and every
 *  command arrived garbled ("ERR unknown"). IO14 has no resistor and runs at full drive strength. Wiring:
 *  IO header yellow (IO14) -> Nano RX0; tape off the UART plug's yellow. The rest is unchanged.
 *  v1.3.1: no false "both glow plugs" alert from a garbled word (a heater RUNning with its chamber over
 *  100 C can't have its glow plug on; the alert needs 4 s). Use with Nano bridge v2.1.0 (shedlynk_nano_v1_1).
 *  (heater logic = the old WROOM unit's v2.2.1; its notes are kept below)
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
#include "battlog.h"          // v1.3.4: battery hour / day log
#include "dual.h"
#include "lowbatt.h"          // v1.5.0: amber at 11.8 V, no new starts at 11.5 V
#include "heater_state.h"   // v2.0: the per-heater record (its own tab so the IDE's auto-prototypes can see it)
// v1.3.6: the BIG TEMP saver's 150 px digits take 8.8 KB of stack each (LovyanGFX draws a glyph from a buffer on
// the stack). The Arduino default of 8 KB crashed it; 24 KB leaves room. /diag reports the lowest it got.
SET_LOOP_TASK_STACK_SIZE(24 * 1024);
#define LOOP_STACK_BYTES (24 * 1024)

// ---------------- BOARD ----------------
// SM_DEVICE = the real ES3C40P board. The PC test harness (tests\esp32_host) builds this same file without it,
// so everything that touches the screen / touch / battery pin sits behind it and the heater logic is tested as-is.
#ifdef ARDUINO_ARCH_ESP32
  #define SM_DEVICE 1
  #if !ARDUINO_USB_CDC_ON_BOOT
    #error "Tools > USB CDC On Boot must be Enabled (otherwise debug text goes out the Nano's wires)"
  #endif
  #define SM_FS_BEGIN() LittleFS.begin(true, "/littlefs", 10, "ffat")   // this board's data partition is labelled ffat
#else
  #define SM_FS_BEGIN() LittleFS.begin(true)
#endif

// ---------------- CONFIG ----------------
#include "secrets.h"            // SECRET_SSID / SECRET_PASS (keep that file off GitHub)
const char* WIFI_SSID = SECRET_SSID;
constexpr char WIFI_PASS[] = SECRET_PASS;
const char* HOSTNAME  = "shedlynk";
const char* AP_SSID   = "ShedlYnk";
const char* AP_PASS   = "heater123";
const char* TZ_INFO   = "PST8PDT,M3.2.0,M11.1.0";   // Pacific, for "today" and log times
#define NANO_RX_PIN 44       // UART plug RXD <- divider <- Nano TX1
#define NANO_TX_PIN 14       // v1.3.2: IO header IO14 (yellow) -> Nano RX0 (UART plug TXD/IO43 has a series R - too weak for some Nanos)
#define RGB_PIN     42       // on-board RGB LED (back of the board)
#define LED_MAX     160      // LED brightness cap 0-255 (0 = LED off)
#define DHT_PIN     21       // DHT22 room sensor data (IO header)
#define FW_VER      "1.5.0"   // shed master (controller logic = old unit 2.2.1)
#define NH          2        // heaters
// Stops an OTA upload that would leave the ESP32 unable to get back on WiFi.
constexpr bool notSet(const char *s) { return !s[0] || (s[0]=='C' && s[1]=='H' && s[2]=='A' && s[3]=='N' && s[4]=='G' && s[5]=='E' && s[6]=='_' && s[7]=='M' && s[8]=='E'); }
static_assert(!notSet(WIFI_PASS), "Put your WiFi password in secrets.h");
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
uint32_t nanoBaud = 117647UL;     // v1.3.5: the Nano's real speed (see nanoBaudTick)
// v1.3.6: what the UART itself saw. Framing errors = bad bits on the wire (signal level, noise, speed);
// overflow / buffer full = the loop didn't read in time (busy). Counted in the serial event task.
volatile uint32_t uartFrame = 0, uartOvf = 0, uartFull = 0, uartBreak = 0, uartParity = 0;
String junkHex;                   // the last junk line as raw bytes (hex), for the black box
uint32_t guardBytes = 0;          // v1.3.8: 0x80-0xFF bytes dropped at the start of lines (the Nano's guard)
bool guardAck = false;            // v1.3.8: the Nano said ACK GUARD 1 (bridge 2.1.1+)
unsigned long guardSentMs = 0;
int32_t uartSelfTest = -1;        // v1.3.8: framing errors counted while listening at the wrong speed (-1 = not run)
struct LinkEp { bool on = false; uint32_t startMs = 0, j0 = 0, fe0 = 0, ov0 = 0, fu0 = 0, br0 = 0; uint8_t step = 0, logged = 0;
                uint32_t lastStepMs = 0, jGood = 0, feGood = 0, ovGood = 0, fuGood = 0, brGood = 0, eps = 0; String fix; } LK;
String linkCounts(uint32_t j, uint32_t fe, uint32_t ov, uint32_t fu, uint32_t br) {
    return String(j) + " junk lines, UART: " + String(fe) + " framing errors, " + String(ov) + " overflows, " + String(fu) +
           " buffer-full, " + String(br) + " breaks";
}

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
#ifdef SM_DEVICE
float battV(); bool battPlausible();    // ui.h (battery pin) - v1.3.3: /api/status sends it
uint16_t battCV() { return battPlausible() ? (uint16_t)lroundf(battV() * 100) : 0; }   // v1.3.4: centivolts, 0 = none
#else
uint16_t battCV() { return 0; }
#endif
#ifdef SM_DEVICE
float battNowV() { return battPlausible() ? battV() : NAN; }   // v1.5.0
#else
float hostBattV = NAN; float battNowV() { return hostBattV; }
#endif
// v1.5.0 LOW BATTERY (lowbatt.h): amber at 11.8 V, no new starts at 11.5 V, both clear above 12.0 V - each held 3 min
LowBattCfg lbc; LowBattState lbs;
String lowBattWhy() {
    return "Battery low (" + String(isnan(lbs.low) ? battNowV() : lbs.low, 2) + " V) - no new starts until it's back above " + String(lbc.clearV, 1) + " V";
}
// v1.4.0: which Nano pin each heater is on. busSwap = heater 1 on D3, heater 2 on D2 (wires swapped at the Nano) -
// numbers, run hours, lead / take turns all follow the HEATER, whichever pin it's on. busOf() works both ways.
bool busSwap = false;
int busOf(int i) { return busSwap ? i ^ 1 : i; }
void nanoCmd(int i, const String &c) { nano.println(busOf(i) ? "H2 " + c : c); }   // bus D2 = plain (works with bridge v1.2 too)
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
#ifdef SM_DEVICE
void smMsgFromLog(const String &s);     // ui.h: the screen's MESSAGES list keeps the lines that matter
#endif
void addLog(const String &s) {
    eventLog[logHead] = stamp() + " " + s;
    logHead = (logHead + 1) % LOG_N;
#ifdef SM_DEVICE
    smMsgFromLog(s);
#endif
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
void histRingSave();                    // v1.5.0 (further down, next to the rings)
BattLog blog;                                       // v1.3.4
const char *HIST_BH = "/hist_bh.bin", *HIST_BD = "/hist_bd.bin";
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
void battSave(bool isDay, uint16_t slot, const void *rec, uint16_t n) { histSaveTo(isDay ? HIST_BD : HIST_BH, slot, rec, n); }
void histBegin() {
    hlog.clear();
    hlog.save = histSave;
    blog.clear();
    blog.save = battSave;
    histFs = SM_FS_BEGIN();                 // formats the data partition the first time
    if (!histFs) { addLog("HIST no flash storage - history won't survive a restart"); return; }
    bool h = histLoad(HIST_H, 0x31484C48UL, hlog.hours, sizeof(HourRec), HL_HOURS);   // "HLH1"
    bool d = histLoad(HIST_D, 0x31444C48UL, hlog.days, sizeof(DayRec), HL_DAYS);      // "HLD1"
    histLoad(HIST_S, 0x31534C48UL, split, sizeof(SplitRec), HL_DAYS);                 // "HLS1" (v2.0)
    histLoad(HIST_C, 0x31434C48UL, cham, sizeof(ChamRec), HL_DAYS);                   // "HLC1" (v2.1.1)
    histLoad(HIST_BH, 0x31484248UL, blog.hours, sizeof(BattHour), BL_HOURS);           // "HBH1" (v1.3.4)
    histLoad(HIST_BD, 0x31444248UL, blog.days, sizeof(BattDay), BL_DAYS);              // "HBD1" (v1.3.4)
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
    {                                                // v1.3.4: battery log
        static unsigned long busyMs = 0; static bool init = false;
        unsigned long now = millis();
        if (!init) { busyMs = now; init = true; }    // after a restart we don't know - wait the full 30 min
        for (int i = 0; i < NH; i++) if (heaterLive(i) && HT[i].state != "OFF") busyMs = now;
        blog.tick(in.utc, in.day, battCV(), now - busyMs >= 30UL * 60000UL, now);
    }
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
String tDiff(float dc) {            // v1.3.6: a temperature CHANGE in the page's unit (no +32)
    return String((int)lroundf(unitF ? dc * 9 / 5 : dc)) + (unitF ? "\xC2\xB0" "F" : "\xC2\xB0" "C");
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
    busSwap = prefs.getBool("busSwap", false);       // v1.4.0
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

// v1.4.0: swap which Nano pin is heater 1. Only with both heaters off (not running, not cooling) and nothing waiting
// in the gate - every heater's numbers then follow the heater. Both read as "not answering" for a second until the
// next status lines arrive on the new mapping.
bool setBusSwap(bool on) {
    if (on == busSwap) return true;
    for (int i = 0; i < NH; i++) {
        if (HT[i].state == "RUN" || HT[i].state == "COOL" || gate.p[i].cmd) return false;
    }
    busSwap = on; prefs.putBool("busSwap", on);
    for (int i = 0; i < NH; i++) { HT[i].lastLineMs = 0; HT[i].pendSt = ""; HT[i].pendLv = -1; lastWord[i] = -1; }
    addLog(on ? String("HEATERS swapped: heater 1 = Nano D3, heater 2 = Nano D2") : String("HEATERS normal: heater 1 = Nano D2, heater 2 = Nano D3"));
    return true;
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
// v1.3.6: the calibration's hottest point is 200 C and the heater shuts itself down well before 260 C. Anything
// hotter is a scrambled read (they all land on the table's 350 C top) - never shown, never used, never "agrees".
#define CH_MAX_C   260.0f
int filterChamber(Htr &h, int raw) {
    if (raw >= 0) { bool ap0; if (chamberC(raw, ap0) > CH_MAX_C) { DG.busBlips++; return h.chamber; } }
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

static char rawCap[24]; static uint8_t rawCapN = 0;     // v1.3.6: the line being read, as it arrived
void keepJunk() {
    static const char *HX = "0123456789ABCDEF";
    junkHex = ""; for (uint8_t k = 0; k < rawCapN; k++) { if (k) junkHex += ' '; junkHex += HX[(uint8_t)rawCap[k] >> 4]; junkHex += HX[rawCap[k] & 15]; }
}
void pollNano() {
    while (nano.available()) {
        char c = nano.read();
        if (c == '\n' || c == '\r') {
            if (lineBuf.length() || lineBad) {
                int k;
                if (lineBad)                         { junkLines++; keepJunk(); Serial.println("[nano junk] " + lineBuf); }
                else if (lineBuf.startsWith("S,"))   parseStatus(busOf(0), lineBuf);
                else if (lineBuf.startsWith("S2,"))  parseStatus(busOf(1), lineBuf.substring(1));
                else if (lineBuf.startsWith("R,") || lineBuf.startsWith("R2,")) Serial.println("[nano] " + lineBuf);   // raw frames: monitor only
                else if ((k = knownLine(lineBuf)) >= 0) {
                    Serial.println("[nano] " + lineBuf);
                    String body = lineBuf;
                    if (k == 1) { int sp = body.indexOf(' '); body = body.substring(0, sp - 1) + body.substring(sp); }   // "ACK2 ON" -> "ACK ON"
                    k = busOf(k);                                      // v1.4.0: bus -> heater
                    if (body.startsWith("ACK GUARD")) {                 // v1.3.8: answered every minute - log changes only
                        bool on = body.endsWith("1");
                        if (on != guardAck) addLog(on ? "Nano guard bytes on" : "Nano guard bytes off");
                        guardAck = on; lineBuf = ""; lineBad = false; rawCapN = 0; continue;
                    }
                    bool autoEcho = (body.startsWith("ACK LEVEL") || body == "ACK UP" || body == "ACK DOWN") && millis() < HT[k].autoEchoUntil;   // v2.2.1: our own presses
                    bool sys = body.startsWith("PONG") || body.startsWith("HEATER BRIDGE") || body.startsWith("ACK CHAMBER") || body.startsWith("ACK RAW");
                    if (!autoEcho) addLog(sys ? body : hTag(k) + body);
                    if (body.startsWith("HEATER BRIDGE")) {
                        int v = body.indexOf(" v"); bridgeVer = v < 0 ? 12 : (body[v + 2] - '0') * 10 + (body[v + 4] - '0');
                        if (bridgeVer < 11 || bridgeVer > 99) bridgeVer = body.indexOf("v2.") > 0 ? 20 : 12;
                        guardAck = false; guardSentMs = 0;          // the Nano just started: guard is off again
                    }
                }
                else                                 { junkLines++; keepJunk(); Serial.println("[nano junk] " + lineBuf); }
            }
            lineBuf = ""; lineBad = false; rawCapN = 0;
            continue;
        }
        if ((uint8_t)c >= 0x80 && !rawCapN && !lineBuf.length() && !lineBad) { guardBytes++; continue; }   // v1.3.8: guard
        if (rawCapN < sizeof rawCap) rawCap[rawCapN++] = c;
        if (c < 0x20 || c > 0x7E) lineBad = true;     // the Nano only ever sends plain text
        else if (lineBuf.length() < 140) lineBuf += c;
    }
}

// v1.3.5: link speed. 16 MHz / (8 x 17) = 117647 - what an Arduino Nano actually sends when told 115200.
// v1.3.6: open the port with a 2 KB receive buffer (was 256 B) and count what the UART itself complains about.
void nanoOpen() {
    nano.setRxBufferSize(2048);
    nano.begin(nanoBaud, SERIAL_8N1, NANO_RX_PIN, NANO_TX_PIN);
    gpio_set_drive_capability((gpio_num_t)NANO_TX_PIN, GPIO_DRIVE_CAP_3);   // v1.3.2: pull RX0 down as hard as the pin can
    nano.onReceiveError([](hardwareSerial_error_t e) {
        switch (e) {
            case UART_FRAME_ERROR:       uartFrame++;  break;
            case UART_FIFO_OVF_ERROR:    uartOvf++;    break;
            case UART_BUFFER_FULL_ERROR: uartFull++;   break;
            case UART_BREAK_ERROR:       uartBreak++;  break;
            case UART_PARITY_ERROR:      uartParity++; break;
            default: break;
        }
    });
}
void nanoGuard() { nano.println("GUARD 1"); guardSentMs = millis(); }   // v1.3.8: bridge 2.1.1 guard bytes
void nanoReopen(const String &why) {
    nano.end(); delay(20); nanoOpen();
    nano.println("PING"); nanoGuard();
    addLog("Nano link: " + why);
}
// v1.3.6 link recorder + self-heal (replaces the v1.3.5 speed flip). Once a second.
// "Only junk" = nothing readable for 10 s while junk keeps arriving (silence is a different problem: wiring/power).
// Then: write the episode to the black box with the raw bytes and the UART counts, and heal in steps -
//   +10 s reopen the port   +25 s try the other speed   +40 s back to 117647   +2 min restart (not within 3 h
//   of a restart for the same reason; otherwise reopen every 10 min). The end of the episode is logged too.
void nanoBaudTick() {
    unsigned long now = millis();
    // v1.3.8: keep the guard on (a Nano reset turns it off). Old bridges answer ERR, so only when it can help.
    if ((bridgeVer >= 21 || bridgeVer == 0 || LK.on) && (!guardSentMs || now - guardSentMs >= 60000UL)) nanoGuard();
    bool good = lastNanoLineMs && now - lastNanoLineMs < 10000UL;
    uint32_t j = junkLines, fe = uartFrame, ov = uartOvf, fu = uartFull, br = uartBreak;
    static uint32_t jr[10] = { 0 }; static uint8_t ji = 0;          // junk lines in the last 10 s
    uint32_t j10 = j - jr[ji]; jr[ji] = j; ji = (ji + 1) % 10;
    bool quietLog = LK.eps > 10;           // a flapping link can't flood the black box: first 10 episodes in full
    if (!LK.on) {
        if (good || (!lastNanoLineMs && now < 15000UL)) { LK.jGood = j; LK.feGood = fe; LK.ovGood = ov; LK.fuGood = fu; LK.brGood = br; return; }
        if (j10 < 5) return;               // quiet (or a stray line), not a stream of junk
        LK.on = true; LK.startMs = now; LK.step = 0; LK.lastStepMs = now; LK.fix = ""; LK.eps++;
        LK.j0 = LK.jGood; LK.fe0 = LK.feGood; LK.ov0 = LK.ovGood; LK.fu0 = LK.fuGood; LK.br0 = LK.brGood;
        String l = "NANO LINK: only junk for 10 s at " + String(nanoBaud) + " baud - " +
                   linkCounts(j - LK.j0, fe - LK.fe0, ov - LK.ov0, fu - LK.fu0, br - LK.br0) +
                   " | last junk bytes: " + (junkHex.length() ? junkHex : String("none")) +
                   " | slowest loop " + String(DG.loopMax) + " ms, free mem " + String(ESP.getFreeHeap() / 1024) + " KB, WiFi " + String(WiFi.RSSI()) + " dBm";
#ifdef SM_DEVICE
        l += ", battery " + (battPlausible() ? String(battV(), 2) + " V" : String("?"));
#endif
        float r = roomNow(); if (!isnan(r)) l += ", room " + tF(r);
        l += ", heaters last seen " + HT[0].state + "/" + HT[1].state;
        if (!quietLog) diagWrite(l); else if (LK.eps == 12) diagWrite("NANO LINK: more junk episodes - not logging each one now (totals on /diag)");
        addLog("Nano link: only junk coming in - recording it (/diag)");
        return;
    }
    uint32_t t = now - LK.startMs;
    if (good) {
        if (!quietLog) diagWrite("NANO LINK back after " + fmtDur((t + 10000UL) / 1000) + " (" + (LK.fix.length() ? LK.fix : String("on its own")) + ") - " +
                  linkCounts(j - LK.j0, fe - LK.fe0, ov - LK.ov0, fu - LK.fu0, br - LK.br0) + ", now at " + String(nanoBaud) + " baud");
        addLog("Nano link back (" + (LK.fix.length() ? LK.fix : String("on its own")) + ")");
        LK.on = false; LK.jGood = j; LK.feGood = fe; LK.ovGood = ov; LK.fuGood = fu; LK.brGood = br;
        return;
    }
    if (LK.step == 0 && t >= 10000UL) { LK.step = 1; LK.fix = "after reopening the port"; nanoReopen("only junk - reopened the port"); }
    else if (LK.step == 1 && t >= 25000UL) {
        LK.step = 2; nanoBaud = nanoBaud == 117647UL ? 115200UL : 117647UL; LK.fix = "at " + String(nanoBaud) + " baud";
        nanoReopen("only junk - trying " + String(nanoBaud) + " baud");
    } else if (LK.step == 2 && t >= 40000UL) {
        LK.step = 3; nanoBaud = 117647UL; LK.fix = "back at 117647 baud"; nanoReopen("only junk - back to 117647 baud");
    } else if (LK.step == 3 && t >= 110000UL) {
        LK.step = 4; LK.lastStepMs = now;
        String c = linkCounts(j - LK.j0, fe - LK.fe0, ov - LK.ov0, fu - LK.fu0, br - LK.br0);
        if (!DG.bootLink || now > 3UL * 3600000UL) {
            if (histFs) { hlog.checkpoint(); blog.checkpoint(); histRingSave(); }
            diagRestart(DW_LINK, "Nano link only junk for 2 min, port reopen and both speeds didn't help - " + c);
        }
        diagWrite("NANO LINK still junk after 2 min - " + c + ". Restarted for this less than 3 h ago, so not again; reopening every 10 min");
    } else if (LK.step == 4 && now - LK.lastStepMs >= 600000UL) {
        LK.lastStepMs = now; LK.fix = "after a 10-min reopen"; nanoReopen("still only junk - reopened the port");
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
                // v1.3.6: one wild sample can't do it any more. The peak is the 2nd highest sample (a single high
                // blip is ignored) and "now" is the higher of the last two (a single low blip is ignored).
                // v1.3.8: "where it was" = median of the older half of the window (Nov 25 two bad reads in a row at
                // 259 C beat the 2nd-highest rule). A pair of wild samples can't move a median of 3-6.
                uint8_t nOld = h.foCount / 2; float ov[FO_N];
                for (uint8_t k = 0; k < nOld; k++) ov[k] = h.foBuf[(h.foHead + FO_N - h.foCount + k) % FO_N];
                for (uint8_t a = 1; a < nOld; a++) { float t = ov[a]; int8_t b = a - 1; while (b >= 0 && ov[b] > t) { ov[b + 1] = ov[b]; b--; } ov[b + 1] = t; }
                float hi2 = nOld & 1 ? ov[nOld / 2] : (ov[nOld / 2 - 1] + ov[nOld / 2]) / 2;
                float last = h.foBuf[(h.foHead + FO_N - 1) % FO_N], prev = h.foBuf[(h.foHead + FO_N - 2) % FO_N];
                float cur = max(last, prev);
                bool quiet = h.lastLevelDownMs && now - h.lastLevelDownMs < LEVEL_DOWN_QUIET_S * 1000UL;
                if (hi2 - cur >= FLAMEOUT_DROP_C && !quiet)
                    raiseFlame(i, "Chamber dropped " + tDiff(hi2 - cur) + " in under 2 min while running - the flame may have gone out.");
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
              tDiff(c - h.pumpStartC) + ". It may not have lit.";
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
    // v1.3.6: hidden by a tap on the screen's banner - stays hidden until this heater's alert changes
    if (h.hideTag.length() && tag != h.hideTag) h.hideTag = "";
    if (tag.length() && tag == h.hideTag) { txt = ""; lvl = ""; }
    h.alertTxt = txt; h.alertLvl = lvl;
}

String alertTxt, alertLvl;          // the banner: system alert, or the worst heater alert
int8_t alertFrom = -2; String alertFromTag, sysHideTag;   // v1.3.6: banner source (-1 system, 0/1 heater, -2 none)
// v1.5.0: every 5 s. A glow plug on (or a heater starting / clearing) and the minute after it don't count.
void tickLowBatt() {
    static unsigned long last = 0;
    if (millis() - last < 5000UL) return;
    last = millis();
    bool busy = false;
    for (int i = 0; i < NH; i++) {
        Life l = lifeNow(i);
        if (l == LF_ONSENT || l == LF_STARTING || l == LF_LIGHTING || l == LF_OFFSENT || l == LF_BURNOFF || l == LF_CLEARING || (heaterLive(i) && HT[i].glow)) busy = true;
    }
    uint8_t ev = lowBattStep(lbc, lbs, battNowV(), busy, millis());
    if (ev == LB_WARN_ON)  addLog("BATTERY low: " + String(lbs.low, 2) + " V - under " + String(lbc.warnV, 1) + " V for 3 min");
    if (ev == LB_BLOCK_ON) addLog("BATTERY under " + String(lbc.blockV, 1) + " V for 3 min (" + String(lbs.low, 2) + " V) - no new starts");
    if (ev == LB_CLEAR)    addLog("BATTERY back above " + String(lbc.clearV, 1) + " V for 3 min - starts allowed");
}

void tickAlerts() {
    for (int i = 0; i < NH; i++) heaterAlert(i);
    String txt, lvl, tag;
    bool anyRun = false, anyFault = false;
    for (int i = 0; i < NH; i++) { if (heaterLive(i) && HT[i].state == "RUN") anyRun = true; if (heaterLive(i) && HT[i].state == "FAULT") anyFault = true; }
    String them = twoHeaters() ? "the heaters were" : "the heater was";
    static unsigned long bothGlowMs = 0;
    // v1.3.1: a heater burning with a hot chamber can't have its glow plug on - that's a bad read, not a reason to alarm
    auto glowReal = [](int i) { float c = chamberNow(i); return HT[i].glow && !(HT[i].state == "RUN" && !isnan(c) && c > 100.0f); };
    bool bothGlow = heaterLive(0) && heaterLive(1) && glowReal(0) && glowReal(1);
    if (bothGlow) { if (!bothGlowMs) { bothGlowMs = millis() ? millis() : 1; } } else bothGlowMs = 0;
    if (sst.hiLatched && sst.hiTrips && !anyFault) {
        lvl = "bad"; tag = "master shut-off";
        txt = "Master shut-off: the room hit " + tF(HI_LIMIT_C) + " so " + them + " turned off. No starts until it's under " + tF(HI_CLEAR_C) + " (room " + tF(roomNow()) + " now).";
    } else if (lbs.block) {                                    // v1.5.0
        lvl = "bad"; tag = "battery low - no starts";
        txt = "Battery low (" + String(isnan(lbs.low) ? battNowV() : lbs.low, 2) + " V) - under " + String(lbc.blockV, 1) + " V, so no new starts until it's back above " + String(lbc.clearV, 1) + " V." + (anyRun ? " Running heaters keep going." : "");
    } else if (sst.mtAsking && anyRun) {
        lvl = "warn"; tag = "keep running?";
        long left = safeLeftS(scfg, sst, millis());
        unsigned long longest = 0;
        for (int i = 0; i < NH; i++) if (HT[i].runStartMs && HT[i].state == "RUN") longest = max(longest, (millis() - HT[i].runStartMs) / 1000);
        txt = "Running " + fmtDur(longest) + " in Manual. Still need it? It shuts off in " + String(left / 60 + 1) + " min unless you tap Keep running.";
    } else if (bothGlowMs && millis() - bothGlowMs > 4000) {
        lvl = "warn"; tag = "both glow plugs";
        txt = "Both glow plugs on at once (started at their own displays?) - stop one until the other has lit.";
    } else if (lbs.warn) {                                     // v1.5.0
        lvl = "warn"; tag = "battery low";
        txt = "Battery low (" + String(isnan(lbs.low) ? battNowV() : lbs.low, 2) + " V) - under " + String(lbc.warnV, 1) + " V. New starts stop at " + String(lbc.blockV, 1) + " V.";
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
    if (sysHideTag.length() && tag != sysHideTag) sysHideTag = "";     // v1.3.6: hidden until it changes
    alertFrom = tag.length() ? -1 : -2; alertFromTag = tag;
    if (tag.length() && tag == sysHideTag) { tag = ""; txt = ""; lvl = ""; alertFrom = -2; alertFromTag = ""; }
    if (!tag.length()) {                   // no system alert: show the worst heater one
        int pick = -1;
        for (int i = 0; i < NH; i++) if (HT[i].alertLvl.length() && (pick < 0 || (HT[i].alertLvl == "bad" && HT[pick].alertLvl != "bad"))) pick = i;
        if (pick >= 0) { txt = (twoHeaters() ? "Heater " + String(pick + 1) + ": " : String("")) + HT[pick].alertTxt; lvl = HT[pick].alertLvl;
                         alertFrom = pick; alertFromTag = HT[pick].alertTag; }
    }
    alertTxt = txt; alertLvl = lvl;
}
// v1.3.6: the master shut-off and the keep-running question can't be tapped away - they need doing, not hiding.
bool alertHideable() {
    if (!alertTxt.length()) return false;
    if (alertFrom >= 0) return true;
    return alertFrom == -1 && alertFromTag != "master shut-off" && alertFromTag != "keep running?";
}
void hideAlert() {
    if (!alertHideable()) return;
    if (alertFrom == -1) sysHideTag = alertFromTag; else HT[alertFrom].hideTag = HT[alertFrom].alertTag;
    addLog((alertFrom >= 0 ? hTag(alertFrom) : String("")) + "alert hidden on the screen: " + alertFromTag);
    tickAlerts();
}

int16_t roomHist[HIST_N]; uint16_t histHead = 0;   // room for the last hour, same 15 s steps (filled in setup)
int16_t battHist[HIST_N], dayB[DAY_N];              // v1.3.4: battery, centivolts (filled in setup)
// v2.1.1: the last 24 h a minute at a time (filled in setup)
int16_t dayC[NH][DAY_N], dayR[DAY_N]; char dayS[NH][DAY_N], dayL[NH][DAY_N]; uint16_t dayHead = 0;

// ---- v1.5.0: the 1 h (15 s) and 24 h (1 min) rings survive a restart or a flash ----
// Saved to /hist_ring.bin every 10 min and before an OTA / restart; loaded at boot and, once the clock is set,
// moved forward by the minutes it was off (left blank), so the graphs line up with real time again.
const char *HIST_RING = "/hist_ring.bin";
#define RING_MAGIC 0x31474E52UL                 // "RNG1"
struct RingHdr { uint32_t magic; uint16_t histN, dayN, nh, ver; uint32_t lastSec, lastMin; uint16_t histHead, dayHead; };
uint32_t ringLastSec = 0, ringLastMin = 0;      // UTC of the newest 15 s / 1 min sample (0 = none yet)
bool ringPending = false;                       // loaded, waiting for the clock to line it up
// Ring arrays in file order: segment i -> its address + size (0 = no more). Plain function, no template (Arduino prototypes).
size_t ringSeg(int i, uint8_t **p) {
    const int per = 3;
    if (i < NH * per) { int k = i / per, w = i % per;
        if (w == 0) { *p = (uint8_t *)HT[k].histC; return sizeof HT[k].histC; }
        if (w == 1) { *p = (uint8_t *)HT[k].histS; return sizeof HT[k].histS; }
        *p = (uint8_t *)HT[k].histL; return sizeof HT[k].histL; }
    i -= NH * per;
    if (i == 0) { *p = (uint8_t *)roomHist; return sizeof roomHist; }
    if (i == 1) { *p = (uint8_t *)battHist; return sizeof battHist; }
    i -= 2;
    if (i < NH * per) { int k = i / per, w = i % per;
        if (w == 0) { *p = (uint8_t *)dayC[k]; return sizeof dayC[k]; }
        if (w == 1) { *p = (uint8_t *)dayS[k]; return sizeof dayS[k]; }
        *p = (uint8_t *)dayL[k]; return sizeof dayL[k]; }
    i -= NH * per;
    if (i == 0) { *p = (uint8_t *)dayR; return sizeof dayR; }
    if (i == 1) { *p = (uint8_t *)dayB; return sizeof dayB; }
    return 0;
}
size_t ringBytes() { size_t n = sizeof(RingHdr), m; uint8_t *q; for (int i = 0; (m = ringSeg(i, &q)); i++) n += m; return n; }
void ringPack(uint8_t *buf) {
    RingHdr h = { RING_MAGIC, HIST_N, DAY_N, NH, 1, ringLastSec, ringLastMin, histHead, dayHead };
    memcpy(buf, &h, sizeof h); size_t at = sizeof h, m; uint8_t *q;
    for (int i = 0; (m = ringSeg(i, &q)); i++) { memcpy(buf + at, q, m); at += m; }
}
bool ringUnpack(const uint8_t *buf, size_t len) {
    RingHdr h; if (len != ringBytes()) return false;
    memcpy(&h, buf, sizeof h);
    if (h.magic != RING_MAGIC || h.histN != HIST_N || h.dayN != DAY_N || h.nh != NH || h.histHead >= HIST_N || h.dayHead >= DAY_N) return false;
    size_t at = sizeof h, m; uint8_t *q;
    for (int i = 0; (m = ringSeg(i, &q)); i++) { memcpy(q, buf + at, m); at += m; }
    ringLastSec = h.lastSec; ringLastMin = h.lastMin; histHead = h.histHead; dayHead = h.dayHead;
    return true;
}
void ringBlank15(uint16_t i) { for (int k = 0; k < NH; k++) { HT[k].histC[i] = INT16_MIN; HT[k].histS[i] = '-'; HT[k].histL[i] = '0'; } roomHist[i] = INT16_MIN; battHist[i] = INT16_MIN; }
void ringBlank60(uint16_t i) { for (int k = 0; k < NH; k++) { dayC[k][i] = INT16_MIN; dayS[k][i] = '-'; dayL[k][i] = '0'; } dayR[i] = INT16_MIN; dayB[i] = INT16_MIN; }
void ringBlankAll() { for (uint16_t i = 0; i < HIST_N; i++) ringBlank15(i); for (uint16_t i = 0; i < DAY_N; i++) ringBlank60(i); }
// Line the loaded rings up with `nowSec`: the samples it missed while it was off are left blank.
void ringAlign(uint32_t nowSec) {
    // 15 s ring: the next sample goes in for "now", so (elapsed steps - 1) are missing
    if (!ringLastSec || nowSec + 60 < ringLastSec) { for (uint16_t i = 0; i < HIST_N; i++) ringBlank15(i); }
    else {
        uint32_t g = (nowSec - ringLastSec) / 15; if (g) g--;
        if (g >= HIST_N) for (uint16_t i = 0; i < HIST_N; i++) ringBlank15(i);
        else for (uint32_t k = 0; k < g; k++) { ringBlank15(histHead); histHead = (histHead + 1) % HIST_N; }
    }
    uint32_t nowMin = nowSec / 60;
    if (!ringLastMin || nowMin + 1 < ringLastMin) { for (uint16_t i = 0; i < DAY_N; i++) ringBlank60(i); }
    else {
        uint32_t g = nowMin - ringLastMin; if (g) g--;
        if (g >= DAY_N) for (uint16_t i = 0; i < DAY_N; i++) ringBlank60(i);
        else for (uint32_t k = 0; k < g; k++) { ringBlank60(dayHead); dayHead = (dayHead + 1) % DAY_N; }
    }
}
void histRingSave() {
    if (!histFs || !clockOk() || !ringLastMin) return;
    size_t n = ringBytes();
    uint8_t *buf = (uint8_t *)malloc(n); if (!buf) return;
    ringPack(buf);
    File f = LittleFS.open(HIST_RING, "w");
    if (f) { f.write(buf, n); f.close(); }
    free(buf);
}
void histRingLoad() {
    if (!histFs) return;
    File f = LittleFS.open(HIST_RING, "r"); if (!f) return;
    size_t n = ringBytes();
    if (f.size() != n) { f.close(); return; }
    uint8_t *buf = (uint8_t *)malloc(n); if (!buf) { f.close(); return; }
    bool ok = f.read(buf, n) == n && ringUnpack(buf, n);
    f.close(); free(buf);
    if (ok) ringPending = true;
}
void tickHistory() {
    static unsigned long lastHistMs = 0;
    if (millis() - lastHistMs < HIST_MS) return;
    lastHistMs = millis();
    if (ringPending) {                                   // v1.5.0: the saved rings need the clock to line up
        if (clockOk()) { ringAlign((uint32_t)time(nullptr)); ringPending = false; addLog("HIST last hour + 24 h back from flash"); }
        else if (millis() < 300000UL) return;
        else { ringPending = false; ringBlankAll(); addLog("HIST no clock after 5 min - dropped the saved 24 h"); }
    }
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
    { uint16_t cv = battCV(); battHist[histHead] = cv ? (int16_t)cv : INT16_MIN; }
    static uint8_t sub = 0;                          // v2.1.1: every 4th sample (once a minute) into the 24 h ring
    if (++sub >= 4) {
        sub = 0;
        for (int i = 0; i < NH; i++) { dayC[i][dayHead] = HT[i].histC[histHead]; dayS[i][dayHead] = HT[i].histS[histHead]; dayL[i][dayHead] = HT[i].histL[histHead]; }
        dayR[dayHead] = roomHist[histHead];
        dayB[dayHead] = battHist[histHead];
        dayHead = (dayHead + 1) % DAY_N;
        if (clockOk()) { ringLastMin = (uint32_t)(time(nullptr) / 60); if (ringLastMin % 10 == 0) histRingSave(); }   // v1.5.0
    }
    histHead = (histHead + 1) % HIST_N;
    if (clockOk()) ringLastSec = (uint32_t)time(nullptr);   // v1.5.0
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
    if (c == DC_ON && lbs.block) { addLog(hTag(i) + "start dropped - battery low"); return; }   // v1.5.0: queued before it went low
    if (c == DC_ON) {
        if (busOf(i) == 1 && bridgeVer < 20) { addLog(hTag(i) + "start skipped - the Nano needs bridge v2.0 for its D3 heater"); return; }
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
    di.noNewStart = lbs.block;                                                  // v1.5.0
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
        in.lowBatt = lbs.block;                       // v1.5.0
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
    server.sendHeader("Access-Control-Allow-Origin", "*");     // v1.3.7: the PC wallpaper reads this (read-only)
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
    j += "{\"fw\":221,\"unit\":\"shedlynk\",\"sm\":\"" FW_VER "\",\"nh\":"; j += twoHeaters() ? 2 : 1;
    j += ",\"bridge\":"; j += bridgeVer;
#ifdef SM_DEVICE
    j += ",\"batt\":"; j += battPlausible() ? String(battV(), 2) : String("null");   // v1.3.3: the battery, calibrated
#else
    j += ",\"batt\":null";
#endif
    j += ",\"heaters\":[";
    for (int i = 0; i < NH; i++) {
        Htr &h = HT[i];
        if (i) j += ',';
        j += "{\"n\":"; j += i + 1; j += ',';
        heaterCore(j, i);
        j += ",\"seen\":";  j += tf(h.seen);
        j += ",\"live\":";  j += tf(heaterLive(i));
        j += ",\"ok\":";    j += tf(!(busOf(i) == 1 && bridgeVer && bridgeVer < 20));
        j += ",\"pin\":";   j += busOf(i) + 2;          // v1.4.0: Nano pin D2 / D3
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
    j += ",\"swap\":";     j += tf(busSwap);
    j += ",\"lowBatt\":{\"warn\":"; j += tf(lbs.warn); j += ",\"block\":"; j += tf(lbs.block);        // v1.5.0
    j += ",\"low\":"; j += isnan(lbs.low) ? String("null") : String(lbs.low, 2);
    j += ",\"warnV\":"; j += String(lbc.warnV, 1); j += ",\"blockV\":"; j += String(lbc.blockV, 1); j += ",\"clearV\":"; j += String(lbc.clearV, 1); j += "}";                                      // v1.4.0: heater 1 on Nano D3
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
    b += "],\"b\":[";                               // v1.3.4: battery, volts
    for (uint16_t i = 0; i < DAY_N; i++) { int16_t v = dayB[(dayHead + i) % DAY_N]; if (i) b += ','; if (v == INT16_MIN) b += "null"; else b += String(v / 100.0f, 2); flush(false); }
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
    String j; j.reserve(HIST_N * 26 + 400);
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
    j += "],\"b\":[";                                // v1.3.4: battery, volts
    for (uint16_t i = 0; i < HIST_N; i++) { int16_t v = battHist[(histHead + i) % HIST_N]; if (i) j += ','; if (v == INT16_MIN) j += "null"; else j += String(v / 100.0f, 2); }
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
    // v1.3.4: battery, centivolts. bh: [hr, low, high, avg, last resting | null]
    // bd: [day, low, high, avg, lowest resting | null, highest resting | null, minutes on charge]
    uint32_t bhn = blog.hourNow(), bdn = blog.dayNow();
    auto cvOrNull = [](uint16_t v) -> String { return v ? String(v) : String("null"); };
    b += "],\"bh\":["; first = true;
    if (bhn) for (uint32_t k = bhn - (BL_HOURS - 1); k <= bhn; k++) {
        const BattHour &h = blog.hours[k % BL_HOURS];
        if (h.hr != k || !h.n) continue;
        if (!first) b += ','; first = false;
        b += '['; b += h.hr; b += ','; b += h.lo; b += ','; b += h.hi; b += ','; b += (uint32_t)((h.sum + h.n / 2) / h.n);
        b += ','; b += cvOrNull(h.rest); b += ']';
        flush();
    }
    b += "],\"bd\":["; first = true;
    if (bdn) for (uint32_t k = bdn - (BL_DAYS - 1); k <= bdn; k++) {
        const BattDay &d = blog.days[k % BL_DAYS];
        if (d.day != k || !d.n) continue;
        if (!first) b += ','; first = false;
        b += '['; b += d.day; b += ','; b += d.lo; b += ','; b += d.hi; b += ','; b += (uint32_t)((d.sum + d.n / 2) / d.n);
        b += ','; b += cvOrNull(d.restLo); b += ','; b += cvOrNull(d.restHi); b += ','; b += (d.chgS + 30) / 60; b += ']';
        flush();
    }
    b += "]}";
    server.sendContent(b);
    server.sendContent("");                         // end of the chunked reply
}

// /api/cmd?c=on|off|up|down|level|cancel|chamber [&h=1|2|all] [&n=..]   (no h = heater 1)
// The command logic, shared by the web page / app (handleCmd) and the touch screen (ui.h).
// c = on | off | up | down | level | cancel | chamber, hs = "1" | "2" | "all", n = level / chamber seconds.
String coreCmd(String c, String hs, int n, int &code) {
    code = 200;
    c.toLowerCase(); hs.toLowerCase();
    bool all = hs == "all";
    int hi = hs == "2" ? 1 : 0;
    if (c == "chamber") {
        if (n < 0 || n > 60) { { code = 400; return String("chamber 0-60"); } }
        nano.println("CHAMBER " + String(n));
        pollPref = n; prefs.putInt("poll", n);
        addLog("> CHAMBER " + String(n));
        { code = 200; return String("sent CHAMBER " + String(n)); }
    }
    if (c != "on" && c != "off" && c != "up" && c != "down" && c != "level" && c != "cancel") { { code = 400; return String("unknown"); } }
    if (!all && busOf(hi) == 1 && bridgeVer && bridgeVer < 20) { { code = 409; return String("The Nano is still on bridge v1.2 - flash heater_bridge_nano_v20 to run heater 2"); } }

    if (c == "cancel") {
        for (int i = 0; i < NH; i++) if (all || i == hi) { if (gate.p[i].cmd) addLog("> " + hTag(i) + "cancelled the waiting " + (gate.p[i].cmd == DC_ON ? "start" : "stop")); dCancel(gate, i); }
        { code = 200; return String("cancelled"); }
    }
    if (c == "on" || c == "off") {
        String out;
        for (int i = 0; i < NH; i++) {
            if (!all && i != hi) continue;
            Htr &h = HT[i];
            if (c == "on") {
                if (!heaterLive(i) && h.state != "COOL") {
                    if (!all) { { code = 409; return String("Heater " + String(i + 1) + (h.seen ? " isn't answering right now" : " isn't connected") + " - check its blue wire (Nano D" + String(busOf(i) + 2) + "), its ground and its power"); } }
                    continue;
                }
                if (sst.hiLatched) { { code = 409; return String("Master shut-off: room over " + tF(HI_LIMIT_C) + " - no starts until it's under " + tF(HI_CLEAR_C)); } }
                if (lbs.block) { { code = 409; return lowBattWhy(); } }     // v1.5.0
                if (lifeNow(i) == LF_UNREADABLE && chamberNow(i) > 60) {    // v2.1.3: can't read it but it's hot - START would be a power press on a burning heater
                    if (!all) { { code = 409; return String("Can't read heater " + String(i + 1) + "'s status but its chamber is hot - it's probably burning. If its display is in temp mode, hold its settings button to go back to fan speed."); } }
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
        { code = 200; return String(out.length() ? "waiting: " + out : String("sent")); }
    }
    // v2.1.3: level changes set a TARGET (tickLevels sends it once the heater is burning); they hand control back to you
    if (c == "level" && (n < 1 || n > 6)) { { code = 400; return String("level 1-6"); } }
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
    if (!any) { { code = 409; return String("Not running - start it first"); } }
    if (acfg.mode != AM_MANUAL) setMode(AM_MANUAL, "manual control from the page");
    tickLevels();
    flashLed();
    return out;
}

void handleCmd() {
    diagWebHit();
    int code = 200;
    String msg = coreCmd(server.arg("c"), server.arg("h"), server.arg("n").toInt(), code);
    server.send(code, "text/plain", msg);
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
    if (server.hasArg("swap")) {                                     // v1.4.0: heater 1 = Nano D3 (wires swapped)
        bool want = server.arg("swap") == "1" || server.arg("swap") == "true";
        if (want != busSwap && !setBusSwap(want)) { server.send(409, "text/plain", "both heaters have to be off (not running or cooling) to swap them"); return; }
    }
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

#ifdef SM_DEVICE
#include "ui.h"                 // the touch screen, battery pin, hardware diagnostics (uses everything above)
#endif

// ---------------- SETUP ----------------
void setup() {
    Serial.begin(115200);
    setenv("TZ", TZ_INFO, 1); tzset();          // v1.3.6: the clock survives a restart - stamp boot lines in local time, not UTC
#ifdef SM_DEVICE
    smBegin();                  // screen on first, so there's something to look at while WiFi joins
#endif
    // v1.3.8: prove the UART error counter works - listen at a third of the Nano's speed for 1.5 s (its lines
    // are guaranteed framing errors there), then open properly and start counting from zero.
    { uint32_t keep = nanoBaud; nanoBaud = 38400; nanoOpen();
      unsigned long t0 = millis(); while (millis() - t0 < 1500) { while (nano.available()) nano.read(); delay(5); }
      delay(50); uartSelfTest = (int32_t)(uartFrame + uartBreak); nano.end(); delay(20);
      uartFrame = uartOvf = uartFull = uartBreak = uartParity = 0; nanoBaud = keep; }
    nanoOpen();                 // v1.3.5: 117647 = the Nano's real "115200"; v1.3.6: 2 KB buffer + error counts
    delay(200);
    Serial.println("\nShedlYnk v" FW_VER " (S3 LCD, two heaters)");
    ledBootMs = millis();
    ledTick(true);

    for (int k = 0; k < NH; k++) for (uint16_t i = 0; i < HIST_N; i++) { HT[k].histC[i] = INT16_MIN; HT[k].histS[i] = '-'; HT[k].histL[i] = '0'; }
    for (uint16_t i = 0; i < HIST_N; i++) { roomHist[i] = INT16_MIN; battHist[i] = INT16_MIN; }
    for (int k = 0; k < NH; k++) for (uint16_t i = 0; i < DAY_N; i++) { dayC[k][i] = INT16_MIN; dayS[k][i] = '-'; dayL[k][i] = '0'; }
    for (uint16_t i = 0; i < DAY_N; i++) { dayR[i] = INT16_MIN; dayB[i] = INT16_MIN; }

    prefs.begin("heater", false);
#ifdef SM_DEVICE
    unitF      = prefs.getBool("unitF", true);     // this unit starts in Fahrenheit
#else
    unitF      = prefs.getBool("unitF", false);
#endif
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
    histRingLoad();                                      // v1.5.0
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
#ifdef SM_DEVICE
        smSplash("Joining WiFi...");
#endif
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
    if (MDNS.begin(HOSTNAME)) Serial.println("mDNS: http://shedlynk.local");

    ArduinoOTA.setHostname(HOSTNAME);
#ifdef SM_DEVICE
    ArduinoOTA.onStart([]() { diagOtaStart(); if (histFs) { hlog.checkpoint(); blog.checkpoint(); histRingSave(); } smOtaScreen(); });   // v1.3.4: keep the last 10 min
#else
    ArduinoOTA.onStart(diagOtaStart);
#endif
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
#ifdef SM_DEVICE
    smWebRoutes();
#endif
    server.begin();

    nano.println("PING"); nanoGuard();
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
#ifdef SM_DEVICE
    diagStage(DS_SCREEN); smTick();
#endif
    static unsigned long lastTick = 0;
    if (millis() - lastTick >= 1000) {
        lastTick = millis();
        diagStage(DS_NANO);   nanoBaudTick();
        diagStage(DS_STATS);  tickStats();
        diagStage(DS_SAFETY); tickSafety();
        diagStage(DS_ALERTS); tickLowBatt();                    // v1.5.0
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
