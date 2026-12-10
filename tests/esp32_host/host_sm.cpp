// Runs the REAL ESP32 sketch (heater_web_esp32_v20) on a PC: fake clock, fake Nano feeding
// status lines for two simulated heaters, the web handlers called directly. Checks the glow plug
// stagger end-to-end (page START on both, STOP on both, thermostat cold start) and writes
// /api/status snapshots to fixtures/ for the page render test.
//   ./run.sh
#include "Arduino.h"
#include <map>
#include <cstdarg>
#include "WiFi.h"
#include "WebServer.h"
#include "ESPmDNS.h"
#include "ArduinoOTA.h"
#include "LittleFS.h"
#include "esp_system.h"
#include "esp_task_wdt.h"
#include "esp_core_dump.h"
#include "esp_heap_caps.h"

static unsigned long gMs = 0;
unsigned long millis() { return gMs; }
void delay(unsigned long ms) { gMs += ms; }
HardwareSerial Serial, Serial2;
WiFiClass WiFi; MDNSClass MDNS; ArduinoOTAClass ArduinoOTA; LittleFSClass LittleFS; EspClass ESP;
void ArduinoOTAClass::setHostname(const char *) {} void ArduinoOTAClass::onStart(std::function<void()>) {}
void ArduinoOTAClass::onProgress(std::function<void(unsigned int, unsigned int)>) {} void ArduinoOTAClass::begin() {} void ArduinoOTAClass::handle() {}
uint32_t EspClass::getFreeHeap() { return 150000; } void EspClass::restart() { printf("ESP.restart()\n"); }
void rgbLedWrite(uint8_t, uint8_t, uint8_t, uint8_t) {}
void enableLoopWDT() {}
void configTzTime(const char *, const char *, const char *) {}
esp_reset_reason_t esp_reset_reason() { return ESP_RST_POWERON; }
int esp_task_wdt_reconfigure(const esp_task_wdt_config_t *) { return 0; } int esp_task_wdt_reset() { return 0; }
int esp_core_dump_image_check() { return 1; } int esp_core_dump_get_summary(esp_core_dump_summary_t *) { return 1; } void esp_core_dump_image_erase() {}
size_t heap_caps_get_largest_free_block(unsigned) { return 60000; }
float gRoomC = 10;

#include "shedlynk_s3.ino"

// ------------------------------------------------------------------ simulated heaters behind a Nano v2.0
struct SimH {
    bool present = true, lcd = true; int volts = 12;
    char st = 'O'; int ph = 0; double tPh = 0; int level = 5; double chamber = 20;
    // 0 idle 1 start 2 fan 3 preheat 4 ignition 5 run 6 shutdown 7 clearing 8 purge
    bool glow() const { return ph == 3 || ph == 4 || ph == 7; }
    const char *phase() const { static const char *N[] = { "IDLE", "START", "FAN", "PREHEAT", "IGNITION", "RUN", "SHUTDOWN", "CLEARING", "PURGE" }; return N[ph]; }
    void power(double t) { if (st == 'O' || st == 'F') { st = 'R'; ph = 1; tPh = t; } else if (st == 'R') { st = 'C'; ph = 6; tPh = t; } }
    void step(double t) {
        double in = t - tPh;
        static const double D[] = { 0, 2, 10, 40, 50, 0, 25, 35, 120 };
        if (ph >= 1 && ph <= 4 && in >= D[ph]) { ph++; tPh = t; }
        else if (ph >= 6 && ph <= 8 && in >= D[ph]) { ph = ph == 8 ? 0 : ph + 1; tPh = t; if (!ph) st = 'O'; }
        double target = ph == 5 ? 130 + 12 * level : ph == 4 ? 70 : 20;
        chamber += (target - chamber) * (1 - exp(-1.0 / (ph == 5 ? 60.0 : 120.0)));
    }
};
static SimH sim[2];
static double simT = 0;
static int bridge = 20;
static std::vector<std::string> sent;           // lines the ESP32 sent to the Nano
static int glowOverlap = 0;
static bool simDeaf = false;
static std::vector<double> sentAt;              // v2.2.1 test: when each line went out (sim seconds)
static int simLevelCmds = 0;                    // v2.2.1 test: LEVEL n must never go out any more
static int simTooFast = 0;                      // v2.2.1 test: presses to one heater < 3 s apart (heater 2's display flips to temp mode)
static double simLastPress[2] = { -1e9, -1e9 };
static int simIgnored = 0;                      // v2.1.4 test: LEVELs sent to a heater that wasn't listening                    // v2.1.3 test: heater ignores level commands

static int rawFor(double c) {                   // inverse of the sketch's CAL table
    if (c <= CAL[0].c) return CAL[0].raw + (int)((CAL[0].c - c) * 8);
    for (int i = 0; i < NCAL - 1; i++) if (c <= CAL[i + 1].c) return (int)lround(CAL[i].raw + (c - CAL[i].c) * (CAL[i + 1].raw - CAL[i].raw) / (CAL[i + 1].c - CAL[i].c));
    return CAL[NCAL - 1].raw;
}
static std::string injLine[2];                  // v2.0.1 test: replace the next status line once
static bool simJunk = false;                    // v1.3.6 test: every line from the Nano arrives garbled
static bool simStartHit = false;                // v1.3.8 test: the start of every line gets stepped on (Nov 24-25 nights)
static bool simGuard = false;                   // v1.3.8 test: bridge 2.1.1 guard bytes switched on by GUARD 1
static int simGuardCmds = 0, simErrs = 0;
static std::string lineNow(int b);
static void statusLine(int b) {
    SimH &h = sim[b];
    if (!injLine[b].empty()) { Serial2.in += injLine[b] + "\n"; injLine[b].clear(); return; }
    if (simStartHit || simGuard) {               // build the real line, then damage its start or guard it
        std::string keep = injLine[b]; injLine[b].clear();
        bool sj = simStartHit, sg = simGuard; simStartHit = simGuard = false;
        std::string l = lineNow(b) + "\n";
        simStartHit = sj; simGuard = sg; injLine[b] = keep;
        if (!injLine[b].empty()) { l = injLine[b] + "\n"; injLine[b].clear(); }
        if (simGuard) l = (simStartHit ? std::string("\xFF") : std::string("\xFF\xFF")) + l;   // a hit eats the 1st guard
        else if (simStartHit) { size_t c = l.find(',', l.find(',') + 1); l = std::string("\x2A\x69\x3D\x3D\x31\xB1") + l.substr(c + 1); }
        Serial2.in += l; return;
    }
    if (simJunk) { Serial2.in += std::string("\x83\xF0S,R\xA9N,5,1,1,0,9\xC1") + (b ? "2" : "1") + "\n"; return; }
    if (!h.present) {
        if (bridge >= 20) Serial2.in += "S2,UNK,0,0,0,0,0,SA,-1,999,5,0,999,UNK,-1,20,-1,0,0\n";
        return;
    }
    char lo[8]; int lvl = h.st == 'R' ? h.level : 0;
    bool fan = h.ph >= 2, pump = h.ph == 4 || h.ph == 5 || h.ph == 6, glow = h.glow();
    uint8_t flags = 0xF; if (fan) flags &= ~8; if (pump) flags &= ~4; if (glow) flags &= ~1; if (!h.ph) flags = 0xF;
    uint8_t l = h.st == 'O' ? 0xF3 : h.st == 'R' ? 0xC0 - h.level : 0x3F;
    snprintf(lo, sizeof lo, "%X", 0x9000 | (flags << 8) | l);
    const char *st = h.st == 'O' ? "OFF" : h.st == 'R' ? "RUN" : h.st == 'C' ? "COOL" : "FAULT";
    char b2[200];
    if (bridge >= 20)
        snprintf(b2, sizeof b2, "%s,%s,%d,%d,%d,%d,%s,%s,%d,0,5,%d,%d,%s,-1,%d,175,0,0\n", b ? "S2" : "S", st, lvl, fan, pump, glow, lo, h.lcd ? "PB" : "SA",
                 h.st == 'O' ? -1 : rawFor(h.chamber), h.st == 'O' ? h.volts : 0, h.st == 'O' ? 0 : 999, h.phase(), bridge);
    else
        snprintf(b2, sizeof b2, "S,%s,%d,%d,%d,%d,%s,PB,%d,0,5,%d,%d,%s,-1\n", st, lvl, fan, pump, glow, lo, h.st == 'O' ? -1 : rawFor(h.chamber), h.st == 'O' ? h.volts : 0, h.st == 'O' ? 0 : 999, h.phase());
    if (b && bridge < 20) return;
    Serial2.in += b2;
}
static std::string lineNow(int b) { std::string keep = Serial2.in; Serial2.in.clear(); statusLine(b); std::string l = Serial2.in; Serial2.in = keep; if (!l.empty() && l.back() == '\n') l.pop_back(); return l; }
static std::string setField(std::string l, int idx, const std::string &v) {
    std::vector<std::string> f; size_t p = 0, q; while ((q = l.find(',', p)) != std::string::npos) { f.push_back(l.substr(p, q - p)); p = q + 1; } f.push_back(l.substr(p));
    f[idx] = v; std::string o; for (size_t i = 0; i < f.size(); i++) { if (i) o += ','; o += f[i]; } return o;
}
static void nanoGotLine(const std::string &l) {
    sent.push_back(l); sentAt.push_back(simT);
    int b = 0; std::string c = l;
    if (c.rfind("H2 ", 0) == 0) { b = 1; c = c.substr(3); }
    SimH &h = sim[b];
    if (l == "GUARD 1" || l == "GUARD 0") {   // v1.3.8: bridge 2.1.1 only; older bridges say ERR
        simGuardCmds++;
        if (bridge >= 21) { simGuard = l == "GUARD 1"; Serial2.in += std::string("ACK ") + l + "\n"; } else { simErrs++; Serial2.in += "ERR unknown\n"; }
        return;
    }
    if (c == "ON" && (h.st == 'O' || h.st == 'F')) h.power(simT);
    else if (c == "OFF" && h.st == 'R') h.power(simT);
    // v2.1.3 sim: like the real heaters, level changes only take once it's burning (and not when 'deaf')
    // v2.1.4 sim: like heater 2, level changes only take once it's burning AND the chamber is over 100 C
    else if (c.rfind("LEVEL ", 0) == 0) { simLevelCmds++; if (h.st == 'R' && h.ph == 5 && h.chamber >= 100 && !simDeaf) h.level = atoi(c.c_str() + 6); }
    else if (c == "UP" || c == "DOWN") {
        if (simT - simLastPress[b] < 3) simTooFast++;
        if (h.st == 'R') Serial2.in += std::string(b ? "ACK2 " : "ACK ") + c + "\n";     // the Nano acks it (v2.0.2)
        simLastPress[b] = simT;
        if (!(h.st == 'R' && h.ph == 5 && h.chamber >= 100 && !simDeaf)) { if (h.st == 'R') simIgnored++; }
        else if (c == "UP" && h.level < 6) h.level++;
        else if (c == "DOWN" && h.level > 1) h.level--;
    }
}

static double shedTa = 10, shedTm = 10, outC = 0;
static void runFor(double seconds) {
    double end = simT + seconds;
    while (simT < end) {
        for (int k = 0; k < 20; k++) {               // 20 loop() passes a second
            gMs += 50; loop();
            size_t p;
            while ((p = Serial2.out.find('\n')) != std::string::npos) { nanoGotLine(Serial2.out.substr(0, p)); Serial2.out.erase(0, p + 1); }
        }
        simT += 1;
        for (int b = 0; b < 2; b++) if (sim[b].present) sim[b].step(simT);
        if (sim[0].glow() && sim[1].glow()) glowOverlap++;
        double q = 0; for (int b = 0; b < 2; b++) if (sim[b].ph == 5) q += 0.3 + 0.14 * (sim[b].level - 1);
        double qAM = 1329 * (shedTa - shedTm);
        shedTa += (5000 * q - qAM - 243 * (shedTa - outC)) / 268e3;
        shedTm += (qAM - 278 * (shedTm - outC)) / 604e3;
        gRoomC = (float)shedTa;
        statusLine(0); statusLine(1);
        Serial.out.clear();
    }
}
static int fails = 0;
static void expect(bool ok, const char *fmt, ...) {
    char b[200]; va_list a; va_start(a, fmt); vsnprintf(b, sizeof b, fmt, a); va_end(a);
    printf("  %s %s\n", ok ? "ok  " : "FAIL", b); if (!ok) fails++;
}
// v2.2.1: + / - presses to heater b (0/1) since sent[from], and the shortest gap between two of them
static int presses(int b, size_t from = 0) { int k = 0; for (size_t i = from; i < sent.size(); i++) { const std::string &l = sent[i]; bool h2 = l.rfind("H2 ", 0) == 0; if (h2 != (b == 1)) continue; std::string c = h2 ? l.substr(3) : l; if (c == "UP" || c == "DOWN") k++; } return k; }
static double minGap(int b, size_t from = 0) { double last = -1e9, m = 1e9; for (size_t i = from; i < sent.size(); i++) { const std::string &l = sent[i]; bool h2 = l.rfind("H2 ", 0) == 0; if (h2 != (b == 1)) continue; std::string c = h2 ? l.substr(3) : l; if (c != "UP" && c != "DOWN") continue; if (sentAt[i] - last < m) m = sentAt[i] - last; last = sentAt[i]; } return m; }
static int sentIdx(const char *s, int from = 0) { for (int i = from; i < (int)sent.size(); i++) if (sent[i] == s) return i; return -1; }
static std::string api(const char *path, std::map<std::string, std::string> a = {}) { return server.call(path, a); }
static void save(const char *name) {
    std::string j = api("/api/status");
    FILE *f = fopen((std::string("fixtures/") + name + ".json").c_str(), "w"); fputs(j.c_str(), f); fclose(f);
    std::string h = api("/api/history");
    f = fopen((std::string("fixtures/") + name + "_hist.json").c_str(), "w"); fputs(h.c_str(), f); fclose(f);
}
static void dumpLog(int n = 14) {
    std::string j = api("/api/status"); auto p = j.find("\"log\":\""); if (p == std::string::npos) return;
    std::string l = j.substr(p + 7); l = l.substr(0, l.size() - 2);
    size_t k = 0; int c = 0; while (c < n && (k = l.find("\\n")) != std::string::npos) { printf("      %s\n", l.substr(0, k).c_str()); l.erase(0, k + 2); c++; }
}

#include <functional>
#include "trace_scripts.inc"
int main(int argc, char **argv) {
    bool verbose = argc > 1;
    setenv("TZ", "PST8PDT", 1); tzset();
    setup();
    sim[0].lcd = sim[1].lcd = true;
    if (argc > 2 && !strcmp(argv[1], "trace")) return runTrace(argv[2]);
    if (argc > 1 && !strcmp(argv[1], "hist")) {
        printf("12) v2.1.1 history data: 24 h ring, levels, chamber per heater per day\n");
        auto dump = [&](const char *name, const std::string &body) { FILE *f = fopen((std::string("fixtures/") + name).c_str(), "w"); fputs(body.c_str(), f); fclose(f); };
        runFor(60);
        shedTa = shedTm = (45 - 32) / 1.8; outC = (28 - 32) / 1.8; runFor(30);
        api("/api/unit", { { "u", "F" } });
        api("/api/auto", { { "mode", "thermo" }, { "sp", "20" } });
        runFor(5 * 3600);                                   // a 5 h evening: lead + helper, then holding
        api("/api/auto", { { "mode", "manual" } }); api("/api/cmd", { { "c", "off" }, { "h", "all" } }); runFor(1800);
        sim[1].level = 3; api("/api/cmd", { { "c", "on" }, { "h", "2" } }); runFor(2400);
        std::string d = api("/api/history", { { "span", "day" } });
        std::string h = api("/api/history");
        std::string y = api("/api/hist");
        std::string st = api("/api/status");
        dump("v211_day.json", d); dump("v211_hour.json", h); dump("v211_hist.json", y); dump("v211_status.json", st);
        expect(d.find("\"step\":60") == 1 && d.size() > 20000, "24 h ring served (%zu bytes)", d.size());
        expect(h.find("\"l\":\"") != std::string::npos && h.find("\"l2\":\"") != std::string::npos, "hour data has levels");
        expect(y.find("\"cham\":[[") != std::string::npos, "daily chamber per heater in /api/hist");
        expect(st.find("\"fw\":221") != std::string::npos, "fw 213");
        printf(fails ? "\n%d check(s) FAILED\n" : "\nall checks passed\n", fails);
        return fails ? 1 : 0;
    }
    if (argc > 1 && !strcmp(argv[1], "battery")) {
        auto count = [](const std::string &j) { size_t p = 0; int n = 0; while ((p = j.find("H2 ALERT low battery", p)) != std::string::npos) { n++; p++; } return n; };
        auto up = [&]() { return api("/api/status").find("battery is getting low") != std::string::npos; };
        printf("8) v2.1 battery sag: heater 2 reads 11 V while heater 1 lights - no alert, no log\n");
        runFor(100);
        api("/api/cmd", { { "c", "on" }, { "h", "1" } });
        bool seen = false;
        for (int k = 0; k < 400; k++) { sim[1].volts = sim[0].glow() ? 11 : 12; runFor(1); if (up()) seen = true; }
        expect(!seen && count(api("/api/status")) == 0, "no low-battery alert from glow-plug sag (alert %d, logged %d)", seen, count(api("/api/status")));
        sim[1].volts = 11; runFor(200);
        expect(!up(), "and none while heater 1 runs either");
        sim[1].volts = 12; api("/api/cmd", { { "c", "off" }, { "h", "1" } }); runFor(700);
        printf("9) v2.1 real low battery at rest, whole volts flipping 11/12\n");
        int shownEarly = 0;
        for (int k = 0; k < 100; k++) { sim[1].volts = (k % 3 == 0) ? 11 : 12; runFor(1); if (up()) shownEarly++; }
        expect(shownEarly == 0, "not raised in the first 100 s (%d)", shownEarly);
        int shown = 0;
        for (int k = 0; k < 120; k++) { sim[1].volts = (k % 3 == 0) ? 11 : 12; runFor(1); if (k > 30 && up()) shown++; }
        expect(shown >= 85, "raised after 2 min and stays up while it keeps dipping (%d of 89)", shown);
        expect(count(api("/api/status")) == 1, "logged once (%d)", count(api("/api/status")));
        sim[1].volts = 12; runFor(200);
        expect(up(), "still held 3 min after the last low reading");
        runFor(160);
        expect(!up(), "cleared 5 min after the last low reading");
        printf(fails ? "\n%d check(s) FAILED\n" : "\nall checks passed\n", fails);
        return fails ? 1 : 0;
    }
    if (argc > 1 && !strcmp(argv[1], "life")) {
        printf("17) v2.2 heater_life: one answer to 'what is it doing', start to stop - and levels tapped in the gaps are kept\n");
        auto life = [&](int n) { std::string j = api("/api/status"); size_t s = j.find(n == 1 ? "{\"n\":1" : "{\"n\":2"), e = n == 1 ? j.find("{\"n\":2") : j.size();
                                 return jval(j, s, e == std::string::npos ? j.size() : e, "life"); };
        auto until = [&](int n, const char *want, double maxS) { double t0 = simT; while (life(n) != want && simT - t0 < maxS) runFor(1); return life(n) == want; };
        runFor(10);
        expect(life(1) == "off", "heater 1 off (%s)", life(1).c_str());
        api("/api/cmd", { { "c", "on" }, { "h", "1" } }); runFor(0.2);
        expect(life(1) == "on-sent", "ON sent, not showing RUN yet: on-sent (%s)", life(1).c_str());
        std::string r = api("/api/cmd", { { "c", "level" }, { "h", "1" }, { "n", "4" } });
        expect(r.find("once it's up to heat") != std::string::npos, "level 4 tapped in that gap is kept (%s)", r.c_str());
        expect(until(1, "starting", 10), "starting (fan)");
        expect(until(1, "lighting", 30), "lighting (glow plug)");
        expect(until(1, "warming", 120), "warming (glow plug off, chamber not hot)");
        int lvBefore = presses(0) + simLevelCmds;
        expect(lvBefore == 0, "no level sent while it warms");
        printf("    heater 2 START while heater 1 warms (waits its turn), level 2 tapped while it waits\n");
        api("/api/cmd", { { "c", "on" }, { "h", "2" } }); runFor(2);
        std::string j = api("/api/status");
        expect(j.find("\"pend\":\"on\"") != std::string::npos, "heater 2's start waits in the gate");
        r = api("/api/cmd", { { "c", "level" }, { "h", "2" }, { "n", "2" } });
        expect(r.find("level 2") != std::string::npos, "level 2 for heater 2 taken while its start waits (%s)", r.c_str());
        { bool ok = until(1, "ready", 400); expect(ok && sim[0].chamber >= 100, "heater 1 ready once its chamber is over 100 C (chamber %.0f C)", sim[0].chamber); }
        runFor(10);
        expect(sim[0].level == 4, "heater 1 went to level 4 once ready (sim L%d)", sim[0].level);
        expect(until(2, "ready", 600), "heater 2 started after heater 1 was ready, and is ready now");
        runFor(25);
        expect(sim[1].level == 2, "heater 2's level 2 survived its start going out (sim L%d)", sim[1].level);
        expect(presses(1) == 3 && minGap(1) >= 4 && simLevelCmds == 0, "5 -> 2 as 3 single presses, %.0f s+ apart, no LEVEL (%d presses)", minGap(1), presses(1));
        expect(glowOverlap == 0, "never both glow plugs (%d s)", glowOverlap);
        printf("    stop heater 1\n");
        api("/api/cmd", { { "c", "off" }, { "h", "1" } }); runFor(0.2);
        expect(life(1) == "off-sent", "OFF sent, still showing RUN: off-sent (%s)", life(1).c_str());
        expect(until(1, "burn-off", 10), "burning off fuel");
        expect(until(1, "clearing", 60), "clearing (glow plug)");
        expect(until(1, "cooling", 60), "cooling");
        expect(until(1, "off", 200), "off");
        sim[1].present = false; runFor(40);
        expect(life(2) == "silent", "heater 2 unplugged: silent (%s)", life(2).c_str());
        printf(fails ? "\n%d check(s) FAILED\n" : "\nall checks passed\n", fails);
        return fails ? 1 : 0;
    }
    if (argc > 1 && !strcmp(argv[1], "race")) {
        printf("16) Nov 20 evening: Thermostat on, then another setting tapped a second later (lead not running yet) - helper must still come\n");
        runFor(10);
        shedTa = shedTm = (45 - 32) / 1.8; outC = (25 - 32) / 1.8; runFor(30);
        sent.clear();
        api("/api/auto", { { "mode", "thermo" }, { "sp", "21.11" } });
        runFor(0.6);
        api("/api/auto", { { "sp", "21.11" } });              // e.g. a setpoint tap: makes the controller look again right away
        runFor(600);
        int h2on = 0; for (auto &l : sent) if (l == "H2 ON") h2on++;
        std::string j = api("/api/status");
        size_t hp = j.find("\"helper\":"); printf("    heater 1 %s, heater 2 %s, H2 ON sent %d, %s\n", sim[0].phase(), sim[1].phase(), h2on, hp == std::string::npos ? "?" : j.substr(hp, 11).c_str());
        expect(sim[0].ph == 5, "heater 1 burning");
        expect(h2on == 1 && sim[1].ph == 5, "heater 2 came in to help (H2 ON sent %d, heater 2 %s)", h2on, sim[1].phase());
        printf(fails ? "\n%d check(s) FAILED\n" : "\nall checks passed\n", fails);
        return fails ? 1 : 0;
    }
    if (argc > 1 && !strcmp(argv[1], "autolevel")) {
        printf("15) v2.1.4 thermostat cold start: no level sent to a heater before it's hot, both still end up at their levels\n");
        runFor(10);
        shedTa = shedTm = (40 - 32) / 1.8; outC = (25 - 32) / 1.8; runFor(30);
        api("/api/auto", { { "mode", "thermo" }, { "sp", "20.56" } });
        simIgnored = 0;
        runFor(900);
        std::string j = api("/api/status");
        printf("    heater 1 %s L%d %.0f C | heater 2 %s L%d %.0f C, ignored LEVELs %d\n", sim[0].phase(), sim[0].level, sim[0].chamber,
               sim[1].phase(), sim[1].level, sim[1].chamber, simIgnored);
        expect(simIgnored == 0, "no LEVEL sent to a heater that wasn't hot yet (%d)", simIgnored);
        expect(sim[0].ph == 5 && sim[1].ph == 5, "both burning");
        printf("    presses in 15 min: heater 1 %d (closest %.0f s), heater 2 %d (closest %.0f s)\n", presses(0), minGap(0), presses(1), minGap(1));
        expect(simLevelCmds == 0, "no LEVEL n sent (%d)", simLevelCmds);
        expect(simTooFast == 0 && minGap(0) >= 4 && minGap(1) >= 4, "never two presses to one heater closer than 4 s (%d too fast)", simTooFast);
        expect(presses(0) + presses(1) <= 24, "a sane number of presses (%d)", presses(0) + presses(1));
        printf(fails ? "\n%d check(s) FAILED\n" : "\nall checks passed\n", fails);
        return fails ? 1 : 0;
    }
    if (argc > 1 && !strcmp(argv[1], "blip")) {
        printf("10) v2.1 thermostat cold start, heater 1 drops off the bus for 8 s while lighting - helper must still come\n");
        runFor(10);
        shedTa = shedTm = (46 - 32) / 1.8; outC = (25 - 32) / 1.8; runFor(30);
        api("/api/auto", { { "mode", "thermo" }, { "sp", "20.56" }, { "dAlt", "1" } });
        sent.clear();
        runFor(15);
        int lead = sentIdx("ON") >= 0 ? 0 : sentIdx("H2 ON") >= 0 ? 1 : -1;
        expect(lead >= 0, "lead started (heater %d)", lead + 1);
        sim[lead].present = false; runFor(8); sim[lead].present = true;
        runFor(400);
        expect(sentIdx(lead ? "ON" : "H2 ON") >= 0, "helper (heater %d) still started after the blip", 2 - lead);
        expect(glowOverlap == 0, "glow plugs never on together (%d s)", glowOverlap);
        dumpLog(14);
        printf("11) helper running, lead drops off for 8 s - helper keeps running\n");
        runFor(300); sent.clear();
        sim[lead].present = false; runFor(8); sim[lead].present = true; runFor(60);
        expect(sentIdx(lead ? "OFF" : "H2 OFF") < 0, "helper not stopped by the blip");
        printf(fails ? "\n%d check(s) FAILED\n" : "\nall checks passed\n", fails);
        return fails ? 1 : 0;
    }
    if (argc > 1 && !strcmp(argv[1], "lead")) {
        auto jget = [](const std::string &j, const char *key) {          // first "key": value in the auto block
            size_t p = j.find("\"auto\":{"); size_t q = j.find(std::string("\"") + key + "\":", p); q += strlen(key) + 3;
            return j.substr(q, j.find_first_of(",}", q) - q);
        };
        printf("7) v2.1 lead heater when not taking turns\n");
        runFor(10);
        std::string j = api("/api/status");
        expect(j.find("chGuard") == std::string::npos, "v2.2: no chamber guard any more");
        expect(j.find("\"fw\":221") != std::string::npos, "status says fw 221");
        std::string r = api("/api/auto", { { "dAlt", "0" }, { "dFix", "2" } });
        j = api("/api/status");
        expect(jget(j, "dAlt") == "false" && jget(j, "dFix") == "2" && jget(j, "lead") == "2", "dAlt off, dFix 2 -> next lead heater 2 (%s / %s / %s)", jget(j, "dAlt").c_str(), jget(j, "dFix").c_str(), jget(j, "lead").c_str());
        // thermostat, shed at 60F, sp 68F: only the lead should start (8 F short < 12 F band)
        sent.clear();
        shedTa = shedTm = (60 - 32) / 1.8; outC = (30 - 32) / 1.8; runFor(30);
        api("/api/auto", { { "mode", "thermo" }, { "sp", "20" } });
        runFor(120);
        expect(sentIdx("H2 ON") >= 0 && sentIdx("ON") < 0, "thermostat started heater 2 only");
        api("/api/auto", { { "mode", "manual" } }); api("/api/cmd", { { "c", "off" }, { "h", "all" } }); runFor(900);
        // and again: no turn-taking, so heater 2 again
        sent.clear();
        shedTa = shedTm = (60 - 32) / 1.8; runFor(5);
        api("/api/auto", { { "mode", "thermo" } }); runFor(1200);       // it waits out heater 2's rest - no hand-over
        { int a2 = sentIdx("H2 ON"), a1 = sentIdx("ON");
          expect(a2 >= 0 && (a1 < 0 || a1 > a2), "next warm-up: heater 2 again, after its rest (no turns)"); }
        api("/api/auto", { { "mode", "manual" } }); api("/api/cmd", { { "c", "off" }, { "h", "all" } }); runFor(900);
        // frost guard follows it too
        sent.clear();
        shedTa = shedTm = 0.5; outC = -5; runFor(5);
        api("/api/auto", { { "mode", "frost" } }); runFor(1200);
        { int a2 = sentIdx("H2 ON"), a1 = sentIdx("ON");
          expect(a2 >= 0 && (a1 < 0 || a1 > a2), "frost guard used heater 2"); }
        api("/api/auto", { { "mode", "manual" } }); api("/api/cmd", { { "c", "off" }, { "h", "all" } }); runFor(900);
        // heater 2 unplugged: heater 1 steps in
        sim[1].present = false; runFor(30); sent.clear();
        shedTa = shedTm = (60 - 32) / 1.8; outC = 0; runFor(5);
        api("/api/auto", { { "mode", "thermo" } }); runFor(120);
        expect(sentIdx("ON") >= 0 && sentIdx("H2 ON") < 0, "heater 2 not answering -> heater 1 leads instead");
        api("/api/auto", { { "mode", "manual" } }); api("/api/cmd", { { "c", "off" }, { "h", "all" } }); runFor(900);
        sim[1].present = true; runFor(30);
        // back to heater 1
        api("/api/auto", { { "dFix", "1" } }); sent.clear();
        shedTa = shedTm = (60 - 32) / 1.8; runFor(5);
        api("/api/auto", { { "mode", "thermo" } }); runFor(1200);
        { int a2 = sentIdx("H2 ON"), a1 = sentIdx("ON");
          expect(a1 >= 0 && (a2 < 0 || a2 > a1), "dFix 1 -> heater 1 leads (after its rest)"); }
        api("/api/auto", { { "mode", "manual" } }); api("/api/cmd", { { "c", "off" }, { "h", "all" } }); runFor(900);
        // helper off point must sit below the both-heaters point
        r = api("/api/auto", { { "dBand", "3" }, { "dOff", "2.5" } });
        expect(server.code == 400, "dOff too close to dBand refused (%d: %s)", server.code, r.c_str());
        r = api("/api/auto", { { "dBand", "6.67" }, { "dOff", "1.1" } });
        expect(server.code == 200, "sensible dBand / dOff accepted (%d)", server.code);
        r = api("/api/auto", { { "dFix", "3" } });
        expect(server.code == 400, "dFix 3 refused (%d)", server.code);
        r = api("/api/auto", { { "dAlt", "1" } });
        j = api("/api/status");
        expect(jget(j, "dAlt") == "true", "take turns back on");
        save("v21_turns_on");
        dumpLog(12);
        printf(fails ? "\n%d check(s) FAILED\n" : "\nall checks passed\n", fails);
        return fails ? 1 : 0;
    }
    if (argc > 1 && !strcmp(argv[1], "levels")) {
        printf("14) v2.1.4 level buttons: a target, held through the start, sent once it's hot (glow off + chamber over 100 C)\n");
        auto jnum = [](const std::string &j, int heater, const char *key) -> std::string {   // heaters[heater].key, "" if missing
            size_t p = j.find("\"heaters\":["); for (int k = 0; k <= heater; k++) p = j.find("{\"n\":", p + 1);
            size_t e = j.find("{\"n\":", p + 1); if (e == std::string::npos) e = j.size();
            size_t q = j.find(std::string("\"") + key + "\":", p); if (q == std::string::npos || q > e) return "";
            q += strlen(key) + 3; std::string v = j.substr(q, j.find_first_of(",}", q) - q);
            if (v.size() > 1 && v[0] == '"') v = v.substr(1, v.size() - 2);
            return v;
        };
        auto h2sent = [&](const char *what) { int k = 0; for (auto &l : sent) if (l.rfind(std::string("H2 ") + what, 0) == 0) k++; return k; };
        runFor(10); sim[1].level = 2;
        std::string r = api("/api/cmd", { { "c", "level" }, { "h", "2" }, { "n", "3" } });
        expect(r.find("Not running") != std::string::npos, "level on a heater that's off is refused (%s)", r.c_str());
        api("/api/cmd", { { "c", "on" }, { "h", "2" } }); runFor(15);
        expect(std::string(sim[1].phase()) == "PREHEAT" || std::string(sim[1].phase()) == "FAN", "heater 2 is lighting (%s)", sim[1].phase());
        r = api("/api/cmd", { { "c", "level" }, { "h", "2" }, { "n", "4" } });
        expect(r.find("once it's up to heat") != std::string::npos, "level 4 accepted for later (%s)", r.c_str());
        for (int k = 0; k < 6; k++) { api("/api/cmd", { { "c", "up" }, { "h", "2" } }); runFor(0.3); }
        std::string j = api("/api/status");
        expect(jnum(j, 1, "lvT") == "6", "spamming + while it lights just moves the target, capped at 6 (lvT %s)", jnum(j, 1, "lvT").c_str());
        api("/api/cmd", { { "c", "level" }, { "h", "2" }, { "n", "3" } }); runFor(5);
        expect(h2sent("LEVEL") == 0 && h2sent("UP") == 0 && h2sent("DOWN") == 0, "nothing sent to heater 2 while it's lighting");
        while (sim[1].ph != 5 && simT < 400) runFor(1);
        printf("    glow plug off, chamber %.0f C\n", sim[1].chamber);
        runFor(5);
        expect(presses(1) == 0, "glow plug off but chamber under 100 C: still nothing sent (chamber %.0f C)", sim[1].chamber);
        while (sim[1].chamber < 100 && simT < 600) runFor(1);
        printf("    chamber %.0f C after %.0f s burning, sim level %d\n", sim[1].chamber, simT, sim[1].level);
        int need = abs(sim[1].level - 3);
        runFor(20);
        expect(sim[1].level == 3, "level 3 once it's hot (sim level %d)", sim[1].level);
        expect(presses(1) == need && simIgnored == 0 && simLevelCmds == 0, "%d single press(es), none ignored, no LEVEL (%d presses, %d ignored)", need, presses(1), simIgnored);
        j = api("/api/status");
        expect(jnum(j, 1, "lvT") == "", "target cleared once it's there");
        printf("    while burning\n");
        api("/api/cmd", { { "c", "level" }, { "h", "2" }, { "n", "5" } }); runFor(2);
        expect(sim[1].level == 4, "first press right away (3 -> 4 in 2 s, sim %d)", sim[1].level);
        runFor(2);
        expect(sim[1].level == 4, "second press waits for the pause (sim %d)", sim[1].level);
        runFor(9);
        expect(sim[1].level == 5, "level 5 a few seconds later (sim %d)", sim[1].level);
        expect(simTooFast == 0 && minGap(1) >= 4, "never two presses closer than 4 s (closest %.0f s)", minGap(1));
        j = api("/api/status");
        expect(j.find("ACK UP") == std::string::npos && j.find("ACK DOWN") == std::string::npos, "the Nano's ACK UP / DOWN don't flood the log");
        printf("    heater ignores it -> wait 8 s, try again 20 s later, give up after 3 presses\n");
        simDeaf = true; int s0 = presses(1);
        api("/api/cmd", { { "c", "level" }, { "h", "2" }, { "n", "2" } }); runFor(25);
        expect(presses(1) - s0 == 1, "one press, nothing after it for 20 s+ (%d)", presses(1) - s0);
        runFor(25);
        expect(presses(1) - s0 == 2, "second try (%d)", presses(1) - s0);
        runFor(40);
        expect(presses(1) - s0 == 3, "third try and that's it (%d)", presses(1) - s0);
        j = api("/api/status");
        expect(j.find("didn't take") != std::string::npos && jnum(j, 1, "lvT") == "", "gave up and said so");
        runFor(90);
        expect(presses(1) - s0 == 3, "nothing more once it gave up (%d)", presses(1) - s0);
        simDeaf = false;
        printf("    thermostat takes over -> target dropped\n");
        simDeaf = true; api("/api/cmd", { { "c", "level" }, { "h", "2" }, { "n", "1" } }); runFor(2);
        api("/api/auto", { { "mode", "thermo" } }); runFor(2);
        expect(jnum(api("/api/status"), 1, "lvT") == "", "target dropped in Thermostat");
        simDeaf = false; api("/api/auto", { { "mode", "manual" } }); runFor(2);
        printf("    can't read heater 2 (temp mode) but it's hot -> START refused\n");
        for (int k = 0; k < 25; k++) { injLine[1] = setField(setField(lineNow(1), 1, "UNK"), 6, "93B9"); runFor(1); }
        j = api("/api/status");
        expect(jnum(j, 1, "state") == "UNK", "state UNK after 20 s (%s)", jnum(j, 1, "state").c_str());
        r = api("/api/cmd", { { "c", "on" }, { "h", "2" } });
        expect(r.find("Can't read heater 2") != std::string::npos, "START refused (%s)", r.c_str());
        expect(sim[1].st == 'R', "heater 2 still burning");
        runFor(3);
        expect(jnum(api("/api/status"), 1, "state") == "RUN", "back to RUN when the words come back");
        printf(fails ? "\n%d check(s) FAILED\n" : "\nall checks passed\n", fails);
        return fails ? 1 : 0;
    }
    if (argc > 1 && !strcmp(argv[1], "tempmode")) {
        printf("18) v2.2.1 Nov 20: a burning heater's display in temp mode - garbled words, then COOL / OFF readings.\n"
               "    Not 'lead stopped', no START / STOP pressed. A real stop still counts.\n");
        auto jnum = [](const std::string &j, int heater, const char *key) -> std::string {   // heaters[heater].key, "" if missing
            size_t p = j.find("\"heaters\":["); for (int k = 0; k <= heater; k++) p = j.find("{\"n\":", p + 1);
            size_t e = j.find("{\"n\":", p + 1); if (e == std::string::npos) e = j.size();
            size_t q = j.find(std::string("\"") + key + "\":", p); if (q == std::string::npos || q > e) return "";
            q += strlen(key) + 3; std::string v = j.substr(q, j.find_first_of(",}", q) - q);
            if (v.size() > 1 && v[0] == '"') v = v.substr(1, v.size() - 2);
            return v;
        };
        runFor(10);
        shedTa = shedTm = (30 - 32) / 1.8; outC = (0 - 32) / 1.8; runFor(30);
        api("/api/auto", { { "mode", "thermo" }, { "sp", "21.11" } });       // 70 F on a 0 F night: both stay on
        runFor(900);
        std::string j = api("/api/status");
        int lead; { size_t q = j.find("\"prim\":"); lead = q == std::string::npos ? -1 : atoi(j.c_str() + q + 7) - 1; }
        int help = lead ^ 1;
        if (lead < 0) { printf("  FAIL no lead heater (%s)\n", j.substr(j.find("\"auto\""), 300).c_str()); return 1; }
        printf("    lead heater %d, helper heater %d (H1 %s L%d, H2 %s L%d)\n", lead + 1, help + 1, sim[0].phase(), sim[0].level, sim[1].phase(), sim[1].level);
        expect(lead >= 0 && sim[0].ph == 5 && sim[1].ph == 5, "both burning");
        auto onoff = [&](size_t from) { int k = 0; for (size_t i = from; i < sent.size(); i++) { std::string c = sent[i].rfind("H2 ", 0) == 0 ? sent[i].substr(3) : sent[i]; if (c == "ON" || c == "OFF") k++; } return k; };
        auto garble = [&](int b, const char *st, const char *word, const char *ph, int secs) {
            for (int k = 0; k < secs; k++) { std::string l = lineNow(b); l = setField(setField(l, 1, st), 6, word);
                if (strcmp(st, "UNK")) l = setField(setField(setField(l, 2, "0"), 13, ph), 5, "0");
                injLine[b] = l; runFor(1); } };
        printf("    a) lead: 10 s garbled, then COOL 6 s, OFF 6 s, garbled 10 s, clean again\n");
        size_t s0 = sent.size();
        garble(lead, "UNK", "93B9", "", 10);
        garble(lead, "COOL", "AFFA", "PURGE", 6);
        j = api("/api/status");
        printf("    lead reads %s / %s\n", jnum(j, lead, "state").c_str(), jnum(j, lead, "life").c_str());
        expect(jnum(j, lead, "life") == "unreadable", "COOL right after garbled words: unreadable, not cooling (%s)", jnum(j, lead, "life").c_str());
        garble(lead, "OFF", "AFFD", "IDLE", 6);
        expect(jnum(api("/api/status"), lead, "life") == "unreadable", "OFF the same");
        garble(lead, "UNK", "AFFC", "", 10);
        runFor(90);
        expect(onoff(s0) == 0, "no START / STOP sent to either heater (%d)", onoff(s0));
        expect(sim[0].ph == 5 && sim[1].ph == 5, "both still burning (H1 %s, H2 %s)", sim[0].phase(), sim[1].phase());
        j = api("/api/status");
        expect(j.find("\"auto\":{\"mode\":\"thermo\"") != std::string::npos && j.find("stopped at its display") == std::string::npos, "still in Thermostat - not 'stopped at its display'");
        std::string w = api("/api/words");
        expect(w.find("93B9") != std::string::npos && w.find("AFFA") != std::string::npos && w.find("AFFD") != std::string::npos && w.find("AFFC") != std::string::npos,
               "/api/words has the garbled words, even the ones the ride-through hid");
        printf("    b) helper: same thing - no restart pressed on it\n");
        s0 = sent.size();
        garble(help, "UNK", "93B9", "", 8); garble(help, "OFF", "AFFD", "IDLE", 8); garble(help, "UNK", "AFFA", "", 8);
        runFor(90);
        expect(onoff(s0) == 0, "no START / STOP (%d)", onoff(s0));
        printf("    c) lead says OFF straight from burning (no purge), chamber 190 C, no garbled words first\n");
        runFor(70); s0 = sent.size();
        garble(lead, "OFF", "9FF3", "IDLE", 8);
        expect(jnum(api("/api/status"), lead, "life") == "unreadable", "not believed while the chamber's hot (%s)", jnum(api("/api/status"), lead, "life").c_str());
        runFor(30);
        expect(onoff(s0) == 0 && sim[0].ph == 5 && sim[1].ph == 5, "nothing pressed, both burning (%d)", onoff(s0));
        j = api("/api/status");
        expect(j.find("not warming") == std::string::npos && j.find("lit after 0s") == std::string::npos && j.find("flame-out") == std::string::npos,
               "no false start / 'not warming' / flame-out from the words it didn't believe");
        printf("    d) a REAL stop of the lead from its display (purge) - believed: Manual, as before\n");
        runFor(70); s0 = sent.size();
        sim[lead].power(simT); runFor(20);
        j = api("/api/status");
        printf("    lead %s / %s\n", jnum(j, lead, "state").c_str(), jnum(j, lead, "life").c_str());
        expect(jnum(j, lead, "state") == "COOL" && jnum(j, lead, "life") != "unreadable", "lead reads as stopping (%s)", jnum(j, lead, "life").c_str());
        j = api("/api/status");
        expect(j.find("stopped at its display") != std::string::npos && j.find("\"auto\":{\"mode\":\"manual\"") != std::string::npos, "'stopped at its display' -> Manual");
        dumpLog(8);
        printf(fails ? "\n%d check(s) FAILED\n" : "\nall checks passed\n", fails);
        return fails ? 1 : 0;
    }
    if (argc > 1 && !strcmp(argv[1], "relight")) {
        printf("13) v2.1.2 one noisy line with the glow plug bit set mid-burn - no re-light alert, no flame-out\n");
        runFor(10); api("/api/cmd", { { "c", "on" }, { "h", "2" } }); runFor(500);
        std::string j0 = api("/api/status");
        expect(j0.find("re-lighting") == std::string::npos, "burning, no alert to start with");
        for (int k = 0; k < 5; k++) {                 // five separate single-line glitches, 20 s apart
            injLine[1] = setField(setField(lineNow(1), 5, "1"), 13, "PREHEAT"); runFor(1); runFor(19);
        }
        std::string j = api("/api/status");
        expect(j.find("re-lighting") == std::string::npos, "no re-light alert from single noisy lines");
        expect(j.find("flame-out?") == std::string::npos, "no flame-out logged");
        std::string h = api("/api/hist");
        printf("    two-line pairs (2 noisy lines in a row):\n");
        injLine[1] = setField(setField(lineNow(1), 5, "1"), 13, "PREHEAT"); runFor(1);
        injLine[1] = setField(setField(lineNow(1), 5, "1"), 13, "PREHEAT"); runFor(1); runFor(10);
        expect(api("/api/status").find("re-lighting") == std::string::npos, "two noisy lines in a row still under the 5 s bar");
        printf("    a real re-light: glow plug back on for 30 s\n");
        for (int k = 0; k < 30; k++) { injLine[1] = setField(setField(lineNow(1), 5, "1"), 13, k < 15 ? "PREHEAT" : "IGNITION"); runFor(1); }
        runFor(3);
        j = api("/api/status");
        expect(j.find("re-lighting") != std::string::npos, "real re-light raises the alert");
        expect(j.find("H2 ALERT flame-out?") != std::string::npos, "and logs it once");
        printf(fails ? "\n%d check(s) FAILED\n" : "\nall checks passed\n", fails);
        return fails ? 1 : 0;
    }
    if (argc > 1 && !strcmp(argv[1], "bogus")) {
        auto jstr = [](const std::string &j, int heater, const char *key) {   // heaters[heater].key from /api/status
            size_t p = j.find("\"heaters\":["); for (int k = 0; k <= heater; k++) p = j.find("{\"n\":", p + 1);
            size_t q = j.find(std::string("\"") + key + "\":", p); q += strlen(key) + 3;
            return j.substr(q, j.find_first_of(",}", q) - q);
        };
        printf("13) v1.3.6: scrambled chamber reads (the 'dropped 281 C' alert) vs a real flame-out\n");
        runFor(10); api("/api/cmd", { { "c", "on" }, { "h", "1" } }); runFor(500);
        float c0 = atof(jstr(api("/api/status"), 0, "chamberC").c_str());
        printf("    heater 1 burning, chamber %.1f C\n", c0);
        injLine[0] = setField(lineNow(0), 8, "2500"); runFor(1);       // 350 C (table top)
        injLine[0] = setField(lineNow(0), 8, "2600"); runFor(2);       // a different raw, also 350 C - used to "agree"
        float c1 = atof(jstr(api("/api/status"), 0, "chamberC").c_str());
        expect(c1 < 260, "two scrambled 350 C reads in a row never show (%.1f C)", c1);
        injLine[0] = setField(lineNow(0), 8, "4095"); runFor(1);       // a cold blip the other way (~6 C)
        runFor(60);
        injLine[0] = setField(lineNow(0), 8, "3041"); runFor(1);       // Nov 25: two bad reads just under the 260 cap
        injLine[0] = setField(lineNow(0), 8, "3043"); runFor(1);
        runFor(30);
        injLine[0] = setField(lineNow(0), 8, "3042"); runFor(1);
        injLine[0] = setField(lineNow(0), 8, "3044"); runFor(1);
        runFor(150);
        std::string j = api("/api/status");
        expect(jstr(j, 0, "alert").find("dropped") == std::string::npos, "no flame-out alert from the blips (%s)", jstr(j, 0, "alert").c_str());
        printf("    real flame-out: chamber falls 2.5 C a second\n");
        for (int k = 0; k < 70; k++) { sim[0].chamber -= 2.5; runFor(1); }
        j = api("/api/status");
        std::string al = jstr(j, 0, "alert");
        printf("    alert: %s\n", al.c_str());
        expect(al.find("dropped") != std::string::npos, "a real drop that keeps going still raises the alert");
        expect(al.find(unitF ? "\xC2\xB0" "F" : "\xC2\xB0" "C") != std::string::npos, "the drop is told in the unit's own units");
        hideAlert(); runFor(2);
        expect(jstr(api("/api/status"), 0, "alert") == "\"\"", "tapping the banner hides it (%s)", jstr(api("/api/status"), 0, "alert").c_str());
        expect(api("/api/status").find("alert hidden on the screen") != std::string::npos, "the hide is logged");
        api("/api/cmd", { { "c", "off" }, { "h", "1" } }); runFor(240);
        printf(fails ? "\n%d check(s) FAILED\n" : "\nall checks passed\n", fails);
        return fails ? 1 : 0;
    }
    if (argc > 1 && !strcmp(argv[1], "junk")) {
        printf("14) v1.3.6: the Nano link goes to junk - record it, reopen, both speeds, one restart, recovery\n");
        runFor(30);
        simJunk = true; runFor(25);
        std::string j = api("/api/status");
        expect(j.find("only junk coming in - recording it") != std::string::npos, "junk episode noticed and recorded");
        expect(junkHex.startsWith("53 2C 52 A9"), "raw junk bytes kept for the black box, leading 0x80+ bytes dropped as guard (%s)", junkHex.c_str());
        runFor(30);
        j = api("/api/status");
        expect(j.find("reopened the port") != std::string::npos, "port reopened");
        expect(j.find("trying 115200 baud") != std::string::npos, "other speed tried");
        runFor(20);
        expect(api("/api/status").find("back to 117647 baud") != std::string::npos && nanoBaud == 117647UL, "back to the Nano's real speed");
        runFor(70);
        expect(LK.step == 4, "restart step reached after 2 min (step %d)", LK.step);
        simJunk = false; runFor(15);
        j = api("/api/status");
        expect(j.find("Nano link back") != std::string::npos && !LK.on, "recovery logged, episode closed");
        expect(heaterLive(0), "heater 1 readable again");
        printf(fails ? "\n%d check(s) FAILED\n" : "\nall checks passed\n", fails);
        return fails ? 1 : 0;
    }
    if (argc > 1 && !strcmp(argv[1], "guard")) {
        printf("15) v1.3.8: line starts stepped on (heaters off) - guard bytes from bridge 2.1.1 vs an old bridge\n");
        bridge = 21; runFor(20);
        expect(guardAck, "the Nano acked GUARD 1 at start (bridge %d)", bridgeVer);
        uint32_t j0 = junkLines; simStartHit = true; runFor(180);
        std::string j = api("/api/status");
        expect(junkLines - j0 == 0, "no junk with the guard on while the line starts are hit (%u)", (unsigned)(junkLines - j0));
        expect(heaterLive(0) && heaterLive(1), "both heaters readable all along");
        expect(guardBytes > 300, "guard bytes dropped by the S3 (%u)", (unsigned)guardBytes);
        expect(simGuardCmds >= 3 && simGuardCmds <= 6, "GUARD re-sent about once a minute (%d)", simGuardCmds);
        size_t c = 0, p = 0; while ((p = j.find("guard bytes on", p)) != std::string::npos) { c++; p++; }
        expect(c == 1 && j.find("ACK GUARD") == std::string::npos, "logged once, no ACK spam");
        printf("    the Nano resets (guard off until asked again)\n");
        simGuard = false; injLine[0] = "HEATER BRIDGE v2.1.1 ready (2 heaters: D2, D3) ShedlYnk Nano 1.1"; runFor(75);
        expect(guardAck && simGuard, "guard back on after the Nano restarted");
        printf("    old bridge 2.0.2, same damage\n");
        bridge = 20; simGuard = false; guardAck = false; injLine[0] = "HEATER BRIDGE v2.0.2 ready"; runFor(10);
        int e0 = simErrs; uint32_t j1 = junkLines; runFor(120);
        expect(junkLines - j1 > 100, "old bridge: still junk (%u) - needs 2.1.1", (unsigned)(junkLines - j1));
        expect(simErrs - e0 <= 6, "old bridge only gets GUARD while the link is junk (minute timer + port reopens) (%d)", simErrs - e0);
        simStartHit = false; runFor(30);
        e0 = simErrs; runFor(180);
        expect(simErrs == e0, "old bridge, clean link: no more GUARD (no ERR spam)");
        printf(fails ? "\n%d check(s) FAILED\n" : "\nall checks passed\n", fails);
        return fails ? 1 : 0;
    }
    if (argc > 1 && !strcmp(argv[1], "lowbatt")) {
        printf("18) v1.5.0: battery amber at 11.8 V, no new starts at 11.5 V (3 min each), glow plug dips ignored\n");
        hostBattV = 12.6f; runFor(30);
        expect(!lbs.warn && !lbs.block, "12.6 V: nothing");
        hostBattV = 11.7f; runFor(150);
        expect(!lbs.warn, "11.7 V for 2.5 min: not yet");
        runFor(60);
        std::string j = api("/api/status");
        expect(lbs.warn && !lbs.block && j.find("\"warn\":true") != std::string::npos && j.find("Battery low (11.70 V) - under 11.8 V") != std::string::npos, "11.7 V for 3.5 min: amber warning in status + banner");
        hostBattV = 11.4f; runFor(120);
        expect(!lbs.block, "11.4 V for 2 min: starts still allowed");
        runFor(90);
        expect(lbs.block, "11.4 V for 3.5 min: no new starts");
        sent.clear();
        std::string r = api("/api/cmd", { { "c", "on" }, { "h", "1" } }); runFor(5);
        expect(r.find("Battery low") != std::string::npos && sentIdx("ON") < 0, "START refused with a reason (%s)", r.c_str());
        api("/api/auto", { { "mode", "thermo" }, { "sp", "21.11" } }); gRoomC = 10; runFor(120);
        expect(sentIdx("ON") < 0 && sentIdx("H2 ON") < 0, "thermostat cold but doesn't start a heater");
        j = api("/api/status");
        expect(j.find("no new starts") != std::string::npos, "banner says no new starts");
        expect(j.find("Cold - but the battery is low") != std::string::npos, "the thermostat wanted to start and says why it didn't");
        api("/api/auto", { { "mode", "manual" } });
        printf("    back up: 12.2 V for 3 min\n");
        hostBattV = 12.2f; runFor(200);
        expect(!lbs.warn && !lbs.block, "cleared above 12.0 V");
        printf("    a running heater isn't stopped, and its glow plug dip doesn't count\n");
        sent.clear(); api("/api/cmd", { { "c", "on" }, { "h", "1" } }); runFor(5);
        hostBattV = 11.0f; runFor(95);                         // the start's glow plug window (fan + preheat + ignition)
        expect(!lbs.warn && !lbs.block, "11.0 V while the glow plug is on: ignored");
        runFor(300);
        expect(lbs.block && sim[0].ph == 5 && sentIdx("OFF") < 0, "low under load later: blocked, but heater 1 keeps burning (%s)", sim[0].phase());
        printf(fails ? "\n%d check(s) FAILED\n" : "\nall checks passed\n", fails);
        return fails ? 1 : 0;
    }
    if (argc > 1 && !strcmp(argv[1], "ring")) {
        printf("19) v1.5.0: the 1 h / 24 h rings packed to flash and lined up again after a restart\n");
        gRoomC = 15; runFor(600);
        uint16_t hh = histHead, dh = dayHead; int16_t lastRoom = roomHist[(histHead + HIST_N - 1) % HIST_N], lastDay = dayR[(dayHead + DAY_N - 1) % DAY_N];
        uint32_t T = 1795700000UL; ringLastSec = T; ringLastMin = T / 60;
        std::vector<uint8_t> buf(ringBytes()); ringPack(buf.data());
        ringBlankAll(); histHead = (hh + 5) % HIST_N; dayHead = (dh + 5) % DAY_N;   // "restart" (heads somewhere else)
        bool up = ringUnpack(buf.data(), buf.size());
        expect(up && histHead == hh && dayHead == dh, "unpacked: heads back (%u/%u, saved %u/%u)", histHead, dayHead, hh, dh);
        expect(roomHist[(histHead + HIST_N - 1) % HIST_N] == lastRoom && dayR[(dayHead + DAY_N - 1) % DAY_N] == lastDay && lastDay != INT16_MIN, "last samples back (%d, %d)", lastRoom, lastDay);
        ringAlign(T + 600);                                              // off for 10 min
        expect(histHead == (hh + 39) % HIST_N && dayHead == (dh + 9) % DAY_N, "10 min off: 39 blank 15 s samples, 9 blank minutes (%u, %u)", histHead, dayHead);
        expect(roomHist[(histHead + HIST_N - 1) % HIST_N] == INT16_MIN && roomHist[(hh + HIST_N - 1) % HIST_N] == lastRoom, "gap blank, older data kept");
        buf.assign(ringBytes(), 0); ringPack(buf.data()); ringUnpack(buf.data(), buf.size());
        ringAlign(ringLastSec + 2 * 86400UL);
        bool all = true; for (uint16_t i = 0; i < DAY_N; i++) if (dayR[i] != INT16_MIN) all = false;
        expect(all, "off for 2 days: the 24 h starts empty");
        buf[0] ^= 0xFF; expect(!ringUnpack(buf.data(), buf.size()), "a file from another layout is ignored");
        printf(fails ? "\n%d check(s) FAILED\n" : "\nall checks passed\n", fails);
        return fails ? 1 : 0;
    }
    if (argc > 1 && !strcmp(argv[1], "swap")) {
        printf("17) v1.4.0: heater 1 on Nano D3 (blue wires swapped at the Nano) - numbers follow the heater\n");
        runFor(20);
        std::string r = api("/api/auto", { { "swap", "1" } });
        std::string j = api("/api/status");
        expect(busSwap && j.find("\"swap\":true") != std::string::npos, "swap on (%s)", r.c_str());
        expect(j.find("\"n\":1,") != std::string::npos && j.find("\"pin\":3") != std::string::npos, "heater 1 reports pin D3");
        runFor(5);
        sent.clear();
        api("/api/cmd", { { "c", "on" }, { "h", "1" } });
        runFor(2);
        expect(sentIdx("H2 ON") >= 0 && sentIdx("ON") < 0, "START heater 1 goes to the D3 bus (sent: %s)", sent.empty() ? "-" : sent[0].c_str());
        runFor(200);
        expect(sim[1].ph == 5 && sim[0].ph == 0, "the D3 heater is burning, the D2 one is off (D2 %s, D3 %s)", sim[0].phase(), sim[1].phase());
        expect(HT[0].state == "RUN" && HT[1].state == "OFF", "heater 1 card = the D3 heater (H1 %s, H2 %s)", HT[0].state.c_str(), HT[1].state.c_str());
        r = api("/api/auto", { { "swap", "0" } });
        expect(busSwap && r.find("have to be off") != std::string::npos, "can't swap back while one is running (%s)", r.c_str());
        sent.clear();
        api("/api/cmd", { { "c", "off" }, { "h", "1" } });
        runFor(2);
        expect(sentIdx("H2 OFF") >= 0, "STOP heater 1 goes to D3 too");
        runFor(240);
        expect(HT[0].state == "OFF", "heater 1 off and cooled (%s)", HT[0].state.c_str());
        r = api("/api/auto", { { "swap", "0" } });
        runFor(5);
        j = api("/api/status");
        expect(!busSwap && j.find("\"swap\":false") != std::string::npos, "swapped back with both off (%s)", r.c_str());
        sent.clear();
        api("/api/cmd", { { "c", "on" }, { "h", "1" } }); runFor(2);
        expect(sentIdx("ON") >= 0, "normal again: START heater 1 goes to D2");
        printf(fails ? "\n%d check(s) FAILED\n" : "\nall checks passed\n", fails);
        return fails ? 1 : 0;
    }
    if (argc > 1 && !strcmp(argv[1], "glitch")) {
        auto jnum = [](const std::string &j, int heater, const char *key) {   // heaters[heater].key from /api/status
            size_t p = j.find("\"heaters\":["); for (int k = 0; k <= heater; k++) p = j.find("{\"n\":", p + 1);
            size_t q = j.find(std::string("\"") + key + "\":", p); q += strlen(key) + 3;
            return j.substr(q, j.find_first_of(",}", q) - q);
        };
        printf("6) v2.0.1 filters: one bad reading must not show or count\n");
        runFor(10); api("/api/cmd", { { "c", "on" }, { "h", "1" } }); runFor(400);
        std::string j = api("/api/status");
        float c0 = atof(jnum(j, 0, "chamberC").c_str()); std::string st0 = jnum(j, 0, "state"); int lv0 = atoi(jnum(j, 0, "level").c_str());
        printf("    heater 1: %s L%d chamber %.1f C\n", st0.c_str(), lv0, c0);
        injLine[0] = setField(lineNow(0), 8, "2500"); runFor(1);   // reads as 350 C (the 662 F blip)
        float c1 = atof(jnum(api("/api/status"), 0, "chamberC").c_str());
        expect(fabsf(c1 - c0) < 15, "one wild chamber reading held back (%.1f -> %.1f C)", c0, c1);
        runFor(3);
        injLine[0] = setField(setField(lineNow(0), 1, "COOL"), 2, "0"); runFor(1);
        expect(jnum(api("/api/status"), 0, "state") == "\"RUN\"", "one COOL line doesn't stop it (%s)", jnum(api("/api/status"), 0, "state").c_str());
        runFor(3);
        injLine[0] = setField(lineNow(0), 2, std::to_string(lv0 - 1)); runFor(1);
        expect(atoi(jnum(api("/api/status"), 0, "level").c_str()) == lv0, "one wrong level line ignored");
        runFor(3);
        std::string lg = api("/api/status");
        expect(lg.find("stopped at the heater") == std::string::npos && lg.find("RUN->COOL") == std::string::npos, "no stop logged");
        sim[0].level = 3; runFor(3);
        expect(atoi(jnum(api("/api/status"), 0, "level").c_str()) == 3, "a real level change shows within 3 s");
        sim[0].chamber = 60; runFor(3);              // a real drop (flame out) that stays
        float c2 = atof(jnum(api("/api/status"), 0, "chamberC").c_str());
        expect(c2 < 100, "a real chamber drop that stays is accepted (%.1f C)", c2);
        api("/api/cmd", { { "c", "off" }, { "h", "1" } }); runFor(5);
        expect(jnum(api("/api/status"), 0, "state") == "\"COOL\"", "a real stop shows (%s)", jnum(api("/api/status"), 0, "state").c_str());
        printf(fails ? "\n%d check(s) FAILED\n" : "\nall checks passed\n", fails);
        return fails ? 1 : 0;
    }

    printf("1) Manual: START on both at once from the page\n");
    runFor(10);
    save("both_off");
    std::string r = api("/api/cmd", { { "c", "on" }, { "h", "all" } });
    printf("    page answer: %s\n", r.c_str());
    runFor(30);
    save("h1_preheat_h2_waiting");
    int i1 = sentIdx("ON"), i2 = sentIdx("H2 ON");
    expect(i1 >= 0 && i2 < 0, "heater 1 started, heater 2 waiting while heater 1 lights");
    runFor(150);
    i2 = sentIdx("H2 ON");
    expect(i2 > i1, "heater 2 started after heater 1 was lit and hot");
    runFor(60);
    save("h1_run_h2_lighting");
    runFor(400);
    save("both_running");
    expect(glowOverlap == 0, "glow plugs never on together (%d s)", glowOverlap);

    printf("2) Manual: STOP on both at once\n");
    sent.clear();
    api("/api/cmd", { { "c", "off" }, { "h", "all" } });
    runFor(20);
    save("h1_stopping_h2_waiting");
    int o1 = sentIdx("OFF"), o2 = sentIdx("H2 OFF");
    expect(o1 >= 0 && o2 < 0, "heater 1 stopping first, heater 2 waits");
    runFor(120);
    o2 = sentIdx("H2 OFF");
    expect(o2 > o1, "heater 2 stopped once heater 1 finished clearing");
    expect(glowOverlap == 0, "glow plugs never on together (%d s)", glowOverlap);
    runFor(400);

    printf("3) Thermostat 68F, shed at 45F (out 30F): lead + helper\n");
    sent.clear();
    shedTa = shedTm = (45 - 32) / 1.8; outC = (30 - 32) / 1.8; runFor(30);
    api("/api/unit", { { "u", "F" } });
    r = api("/api/auto", { { "mode", "thermo" }, { "sp", "20" } });
    printf("    auto answer: %s\n", r.c_str());
    runFor(40);
    save("thermo_resting");                          // both stopped a few minutes ago: 15 min rest first
    runFor(15 * 60);
    save("thermo_lead_starting");
    int lead = sentIdx("ON") >= 0 ? 0 : sentIdx("H2 ON") >= 0 ? 1 : -1;
    expect(lead >= 0, "a lead started (heater %d)", lead + 1);
    runFor(240);
    save("thermo_both");
    expect(sentIdx(lead ? "ON" : "H2 ON") >= 0, "helper (heater %d) started", 2 - lead);
    expect(glowOverlap == 0, "glow plugs never on together (%d s)", glowOverlap);
    if (verbose) dumpLog(20);
    runFor(4 * 3600);
    save("thermo_holding");
    expect(glowOverlap == 0, "glow plugs never on together after 4 h (%d s)", glowOverlap);
    printf("    room now %.1f F\n", shedTa * 1.8 + 32);
    dumpLog(12);

    printf("4) Back to Manual, both off, heater 2 unplugged\n");
    api("/api/auto", { { "mode", "manual" } });
    api("/api/cmd", { { "c", "off" }, { "h", "all" } });
    runFor(600);
    sim[1].present = false;
    runFor(20);
    save("h2_unplugged");
    r = api("/api/cmd", { { "c", "on" }, { "h", "2" } });
    printf("    page answer for heater 2: %d %s\n", server.code, r.c_str());

    { std::string hh = api("/api/hist"); FILE *f = fopen("fixtures/hist_api.json", "w"); fputs(hh.c_str(), f); fclose(f); }
    printf("5) Old Nano (bridge v1.2)\n");
    bridge = 12; runFor(10);
    r = api("/api/cmd", { { "c", "on" }, { "h", "2" } });
    expect(server.code == 409, "heater 2 refused on bridge v1.2 (%d: %s)", server.code, r.c_str());
    save("old_bridge");
    printf(fails ? "\n%d check(s) FAILED\n" : "\nall checks passed\n", fails);
    return fails ? 1 : 0;
}
