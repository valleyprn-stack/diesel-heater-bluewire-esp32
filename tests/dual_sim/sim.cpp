// Two-heater sim (v2.0; ShedlYnk 1.3.9 adds scenario I = the Nov 25 warm-up): the controller's real thermostat.h + dual.h + safety.h against two
// simulated heaters in a model of JR's shed (the Nov 5 2026 fit, see tools/thermo_sim).
// Checks: the two glow plugs are never on together (for anything the controller starts or
// stops), who leads takes turns, the helper only comes in on a cold start and goes at the
// setpoint, the master shut-off stops both one after the other, a fault hands over.
//   g++ -O2 -std=c++17 -include cstdarg -I../../firmware/shedlynk_s3 -o sim sim.cpp && ./sim   (-v = every event)
#include <cstdio>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>
#include <functional>
#include "thermostat.h"
#include "dual.h"
#include "safety.h"

static double F2C(double f) { return (f - 32) * 5 / 9; }
static double C2F(double c) { return c * 9 / 5 + 32; }

// ---------------------------------------------------------------- heater model
// Scenario I uses a simpler shed fit to JR's Nov 25 two-heater warm-up (one air mass, 0.8 MJ/K, 100 W/K to
// outside, each heater's output lagging its level through two 2-min stages): 0.45 C rms over the real run.
static bool gFast = false;
static double gOutF = NAN;      // script can move the outside temperature (NAN = the scenario's)
struct Htr {
    bool present = true;
    char st = 'O'; DPhase ph = DP_IDLE; double tPh = 0; int level = 6; double chamber = 20; double q = 0, q2 = 0;
    double out() const { return gFast ? q2 : q; }
    bool faultAt = false; double faultTime = -1;
    bool glow() const { return ph == DP_PREHEAT || ph == DP_IGNITION || ph == DP_CLEARING; }
    void power(double t) {
        if (st == 'O' || st == 'F') { st = 'R'; ph = DP_START; tPh = t; }
        else if (st == 'R') { st = 'C'; ph = DP_SHUTDOWN; tPh = t; }
    }
    void step(double t, double dt) {
        double in = t - tPh;
        if (faultTime >= 0 && t >= faultTime && st == 'R') { st = 'F'; ph = DP_FAULT; faultTime = -1; }
        switch (ph) {
            case DP_START:    if (in >= 2)  { ph = DP_FAN; tPh = t; } break;
            case DP_FAN:      if (in >= 10) { ph = DP_PREHEAT; tPh = t; } break;
            case DP_PREHEAT:  if (in >= 40) { ph = DP_IGNITION; tPh = t; } break;
            case DP_IGNITION: if (in >= 50) { ph = DP_RUN; tPh = t; } break;
            case DP_SHUTDOWN: if (in >= 25) { ph = DP_CLEARING; tPh = t; } break;
            case DP_CLEARING: if (in >= 35) { ph = DP_PURGE; tPh = t; } break;
            case DP_PURGE:    if (in >= 120) { ph = DP_IDLE; st = 'O'; tPh = t; } break;
            default: break;
        }
        double want = ph == DP_RUN ? 0.3 + 0.14 * (level - 1) : (ph == DP_IGNITION ? 0.1 : 0);
        double tau = gFast ? 120 : 900;
        q += (want - q) * (1 - exp(-dt / tau));
        q2 += (q - q2) * (1 - exp(-dt / tau));
        double target = ph == DP_RUN ? 130 + 12 * level : (ph == DP_IGNITION ? 70 : 20);
        chamber += (target - chamber) * (1 - exp(-dt / (ph == DP_RUN ? 60.0 : 120.0)));
    }
};

struct Shed {   // fit10 (see tools/thermo_sim)
    double Ca = 268e3, Cm = 604e3, hAM = 1329, uaA = 243, uaM = 278, Ta, Tm;
    void step(double dt, double P, double out) {
        if (gFast) { Ta += dt * (P - 100 * (Ta - out)) / 0.8e6; Tm = Ta; return; }
        double qAM = hAM * (Ta - Tm);
        Ta += dt * (P - qAM - uaA * (Ta - out)) / Ca;
        Tm += dt * (qAM - uaM * (Tm - out)) / Cm;
    }
};

// ---------------------------------------------------------------- the controller (mirrors the sketch)
struct Ctl {
    AutoCfg acfg; AutoState ast; AutoOut aout;
    DualCfg dcfg; DualState dst; DualOut dout; DGate gate;
    SafeCfg scfg; SafeState sst;
    DView v[2]; uint32_t runStart[2] = { 0, 0 }, offSince[2] = { 0, 0 }; char prevSt[2] = { 'O', 'O' };
    uint32_t lastOffCmd[2] = { 0, 0 };
    bool stopByOther[2] = { false, false };
    std::vector<std::string> log;
    int leadsSeen[2] = { 0, 0 };
};

static Htr H[2]; static Shed shed; static Ctl C;
static double Tsim = 0;
static int glowOverlapS = 0, busyOverlapS = 0, onsSent[2] = { 0, 0 }, offsSent[2] = { 0, 0 };
static std::vector<std::string> events;
static int upAboveRising = 0;
static bool verbose = false;

static void ev(const char *fmt, ...) {
    char b[200]; va_list a; va_start(a, fmt); vsnprintf(b, sizeof b, fmt, a); va_end(a);
    char line[240]; snprintf(line, sizeof line, "%7.1f min  %s", Tsim / 60, b);
    events.push_back(line); if (verbose) puts(line);
}

static void buildViews(uint32_t now) {
    for (int i = 0; i < 2; i++) {
        DView &v = C.v[i];
        v.seen = H[i].present; v.live = H[i].present;
        v.st = H[i].present ? H[i].st : 'U'; v.ph = H[i].present ? H[i].ph : DP_UNK; v.glow = H[i].glow(); v.level = H[i].st == 'R' ? H[i].level : 0;
        v.chamberC = H[i].present ? (float)H[i].chamber : NAN;
        if (v.ph == DP_RUN) { if (!v.litMs) v.litMs = now; } else v.litMs = 0;
        // run start / off since / who stopped it
        char ps = C.prevSt[i];
        C.stopByOther[i] = false;
        if (v.st == 'R' && ps != 'R') C.runStart[i] = now;
        if (ps == 'R' && v.st == 'C' && now - C.lastOffCmd[i] > 15000) C.stopByOther[i] = true;
        if (v.st == 'O' && ps != 'O') C.offSince[i] = now;
        if (v.st != 'R') C.runStart[i] = v.st == 'R' ? C.runStart[i] : 0;
        C.prevSt[i] = v.st;
    }
}

static void send(int i, DCmd c, uint32_t now) {
    if (c == DC_ON) { H[i].power(Tsim); C.v[i].onSentMs = now; onsSent[i]++; ev("H%d ON  (room %.1fF, other: %s)", i + 1, C2F(shed.Ta), C.v[i ^ 1].st == 'R' ? "running" : "off"); }
    else { H[i].power(Tsim); C.v[i].offSentMs = now; C.lastOffCmd[i] = now; offsSent[i]++; ev("H%d OFF (room %.1fF)", i + 1, C2F(shed.Ta)); }
}

static void gateTick(uint32_t now) {
    DCmd c; uint8_t why = 0; int i = dGateStep(C.gate, C.v, now, c, &why);
    if (C.gate.log[0]) ev("gate: %s", C.gate.log);
    if (i >= 0) {
        if (c == DC_ON && why == DW_HELPER) dualHelperSent(C.dst);
        send(i, c, now);
    }
}

static void autoTick(uint32_t now, float room) {
    DualIn di; di.now = now; di.mode = C.acfg.mode; di.roomC = room; di.sp = C.acfg.sp; di.ease = C.acfg.ease;
    di.minRunMin = C.acfg.minRunMin; di.minOffMin = C.acfg.minOffMin; di.noStart = C.sst.hiLatched;
    for (int i = 0; i < 2; i++) { di.v[i] = C.v[i]; di.runStartMs[i] = C.runStart[i]; di.offSinceMs[i] = C.offSince[i]; di.stopByOther[i] = C.stopByOther[i]; }
    dualPrimary(C.dcfg, C.dst, di);
    int p = C.dst.prim;
    if (p < 0) return;
    AutoIn in; in.now = now; in.heaterLive = C.v[p].live; in.st = C.v[p].st; in.lit = C.v[p].ph == DP_RUN; in.level = C.v[p].level;
    in.roomC = room; in.runStartMs = C.runStart[p]; in.offSinceMs = C.offSince[p]; in.noStart = C.sst.hiLatched;
    autoStep(C.acfg, in, C.ast, C.aout, true);
    if (C.aout.log[0]) ev("auto: %s", C.aout.log);
    C.dout = DualOut();
    if (C.aout.toManual && C.v[p].st == 'F' && dUsable(di, p ^ 1)) {
        ev("lead H%d faulted - H%d takes over", p + 1, (p ^ 1) + 1);
        C.dst.prim = (int8_t)(p ^ 1); C.dst.helping = false; C.dst.done = true; autoReset(C.ast);
        return;
    }
    if (C.aout.toManual) { C.acfg.mode = AM_MANUAL; ev("auto -> manual"); return; }
    uint8_t leadLevel = C.v[p].level;
    switch (C.aout.cmd) {
        case AC_ON:  dRequest(C.gate, p, DC_ON, DW_AUTO, now); dualLeadStart(C.dcfg, C.dst, di, C.dout); C.leadsSeen[p]++; break;
        case AC_OFF: dRequest(C.gate, p, DC_OFF, DW_AUTO, now); break;
        case AC_LEVEL: if (H[p].st == 'R') { if (C.aout.level > H[p].level && room > C.acfg.sp && C.ast.rate >= 0) upAboveRising++;
                         ev("H%d level %d -> %d (room %.1fF, %+.2fF/min)", p + 1, H[p].level, C.aout.level, C2F(room), C.ast.rate * 1.8); H[p].level = C.aout.level; }
                       leadLevel = C.aout.level; break;
        default: break;
    }
    char keepLog[96]; strcpy(keepLog, C.dout.log);
    dualHelper(C.dcfg, C.dst, di, leadLevel, C.dout);
    if (keepLog[0]) ev("dual: %s", keepLog);
    if (C.dout.log[0] && strcmp(C.dout.log, keepLog)) ev("dual: %s", C.dout.log);
    int h = C.dout.helper;
    if (h >= 0) {
        if (C.dout.helperCmd == DC_ON) dRequest(C.gate, h, DC_ON, DW_HELPER, now);
        if (C.dout.helperCmd == DC_OFF) dRequest(C.gate, h, DC_OFF, DW_HELPER, now);
        if (C.dout.helperLevel >= 1 && H[h].st == 'R') H[h].level = C.dout.helperLevel;
    }
}

static void safetyTick(uint32_t now, float room) {
    SafeIn in; in.now = now; in.roomC = room; in.manual = C.acfg.mode == AM_MANUAL;
    bool any = C.v[0].st == 'R' || C.v[1].st == 'R';
    in.st = any ? 'R' : (C.v[0].st == 'C' || C.v[1].st == 'C') ? 'C' : 'O';
    SafeOut o; safeStep(C.scfg, in, C.sst, o);
    if (o.sendOff) for (int i = 0; i < 2; i++) if (C.v[i].st == 'R') { dRequest(C.gate, i, DC_OFF, DW_SAFE, now); }
    if (o.evt == SE_HI_TRIP) ev("SAFE master shut-off (room %.1fF)", C2F(room));
}

struct Scn {
    const char *name; double hours; double room0F, outF; double spF; uint8_t mode = AM_THERMO;
    std::function<void()> init; std::function<void(double)> script;
    bool shutoff = false; bool h2 = true; double extraW = 0; double scale = 1; float offAtF = 0; bool fast = false;
};

static void reset(const Scn &s) {
    H[0] = Htr(); H[1] = Htr(); H[1].present = s.h2;
    gFast = s.fast; gOutF = NAN;
    shed = Shed(); shed.Ca *= s.scale; shed.Cm *= s.scale; shed.uaA *= s.scale; shed.uaM *= s.scale; shed.hAM *= s.scale;
    shed.Ta = F2C(s.room0F); shed.Tm = F2C(s.room0F);
    C = Ctl(); C.acfg.mode = s.mode; C.acfg.sp = (float)F2C(s.spF); C.acfg.shutoff = s.shutoff;
    C.scfg.mtOn = false; C.dcfg.offAt = s.offAtF * 5.f / 9.f;
    Tsim = 0; upAboveRising = 0; glowOverlapS = busyOverlapS = 0; onsSent[0] = onsSent[1] = offsSent[0] = offsSent[1] = 0; events.clear();
}

struct Res { double maxF, minAfterF; int glowOv; int ons[2], offs[2]; int leads[2]; double h2RunMin, h1RunMin; double reachMin; };

static Res run(const Scn &s) {
    reset(s);
    if (s.init) s.init();
    double runS[2] = { 0, 0 }; double maxT = -99, minAfter = 99, reach = -1;
    const double dt = 1;
    for (Tsim = 0; Tsim < s.hours * 3600; Tsim += dt) {
        uint32_t now = (uint32_t)(Tsim * 1000) + 1;
        if (s.script) s.script(Tsim);
        for (int i = 0; i < 2; i++) if (H[i].present) H[i].step(Tsim, dt);
        double P = 5000 * (H[0].out() + H[1].out()) + s.extraW;
        shed.step(dt, P, F2C(std::isnan(gOutF) ? s.outF : gOutF));
        buildViews(now);
        float room = (float)(round(shed.Ta * 10) / 10);
        if (H[0].glow() && H[1].glow()) glowOverlapS++;
        gateTick(now);
        safetyTick(now, room);
        if (fmod(Tsim, 5.0) < dt) autoTick(now, room);
        for (int i = 0; i < 2; i++) if (H[i].st == 'R') runS[i] += dt;
        if (shed.Ta > maxT) maxT = shed.Ta;
        if (reach < 0 && shed.Ta >= C.acfg.sp - 0.05) reach = Tsim;
        if (reach >= 0 && Tsim > reach + 1800 && shed.Ta < minAfter) minAfter = shed.Ta;
    }
    Res r{}; r.maxF = C2F(maxT); r.minAfterF = minAfter < 90 ? C2F(minAfter) : NAN; r.glowOv = glowOverlapS;
    for (int i = 0; i < 2; i++) { r.ons[i] = onsSent[i]; r.offs[i] = offsSent[i]; r.leads[i] = C.leadsSeen[i]; }
    r.h1RunMin = runS[0] / 60; r.h2RunMin = runS[1] / 60; r.reachMin = reach >= 0 ? reach / 60 : -1;
    printf("%-52s reach %5.1f min  max %5.1fF  low-after %5.1fF  glow-overlap %ds  ON %d/%d OFF %d/%d  leads %d/%d  run %.0f/%.0f min\n",
           s.name, r.reachMin, r.maxF, r.minAfterF, r.glowOv, r.ons[0], r.ons[1], r.offs[0], r.offs[1], r.leads[0], r.leads[1], r.h1RunMin, r.h2RunMin);
    return r;
}

static int fails = 0;
static void expect(bool ok, const char *what) { if (!ok) { fails++; printf("   FAIL: %s\n", what); for (auto &e : events) printf("      %s\n", e.c_str()); } }
static bool evHas(const char *s) { for (auto &e : events) if (e.find(s) != std::string::npos) return true; return false; }
static double evTime(const char *s) { for (auto &e : events) if (e.find(s) != std::string::npos) return atof(e.c_str()); return -1; }

int main(int argc, char **argv) {
    verbose = argc > 1 && !strcmp(argv[1], "-v");

    // A. cold shed: 45 F inside, 30 F out, set 68 -> both heaters, helper off at the setpoint
    {
        Scn s{ "A cold start 45F -> 68F (out 30F)", 4, 45, 30, 68 };
        Res r = run(s);
        expect(r.glowOv == 0, "A: never both glow plugs");
        expect(r.ons[0] == 1, "A: lead started once");
        expect(r.offs[0] == 0, "A: lead kept running");
        expect(evHas("H2 OFF") && evHas("room up to temperature"), "A: helper off when the room got there");
        double on1 = evTime("H1 ON"), on2 = evTime("H2 ON"), off2 = evTime("H2 OFF");
        expect(on2 - on1 >= 1.6, "A: helper started after the lead was lit + hot (>= ~1.6 min later)");
        expect(off2 > 0, "A: helper switched off");
        expect(r.maxF < 71.5, "A: no big overshoot (< 71.5F)");
        expect(r.ons[1] <= 3, "A: helper not cycling (<= 3 starts in 4 h)");
        printf("    lead H1 on at %.1f, helper H2 on at %.1f, helper off at %.1f min\n", on1, on2, off2);
    }
    // B. mild: 60 F inside, set 68 -> only one heater
    {
        Scn s{ "B mild start 55F -> 62F (out 50F)", 3, 55, 50, 62 };
        Res r = run(s);
        expect(r.ons[0] + r.ons[1] == 1, "B: only one heater started");
        expect(r.glowOv == 0, "B: glow");
    }
    // C. taking turns: thermostat with shut-off on, cycling over a mild day - leads must alternate
    {
        Scn s{ "C shut-off cycles (out 57F) - leads take turns", 14, 58, 57, 60 };
        s.shutoff = true; s.init = []() { C.acfg.offBand = 1.0f; };
        Res r = run(s);
        printf("    leads: H1 %d, H2 %d\n", r.leads[0], r.leads[1]);
        expect(r.leads[0] >= 2 && r.leads[1] >= 2 && abs(r.leads[0] - r.leads[1]) <= 1, "C: leads alternate");
        expect(r.glowOv == 0, "C: glow");
    }
    // D. Manual: START pressed on both at the same moment (page) -> second waits for the first to be lit + 100 C
    {
        Scn s{ "D manual: START on both at once", 1, 50, 30, 68, AM_MANUAL };
        s.script = [](double t) {
            if (t == 30) { dRequest(C.gate, 0, DC_ON, DW_PAGE, (uint32_t)(t * 1000)); dRequest(C.gate, 1, DC_ON, DW_PAGE, (uint32_t)(t * 1000) + 5); }
            if (t == 1800) { dRequest(C.gate, 0, DC_OFF, DW_PAGE, (uint32_t)(t * 1000)); dRequest(C.gate, 1, DC_OFF, DW_PAGE, (uint32_t)(t * 1000) + 5); }
        };
        Res r = run(s);
        double on1 = evTime("H1 ON"), on2 = evTime("H2 ON"), off1 = evTime("H1 OFF"), off2 = evTime("H2 OFF");
        printf("    ON at %.2f / %.2f min, OFF at %.2f / %.2f min\n", on1, on2, off1, off2);
        expect(r.glowOv == 0, "D: never both glow plugs");
        expect(on2 - on1 > 1.5, "D: second start waited");
        expect(off2 - off1 > 0.9, "D: second stop waited for the first one's glow plug clearing");
    }
    // E. master shut-off with both running (Manual, a hot afternoon + the heaters)
    {
        Scn s{ "E master shut-off, both running", 3, 68, 72, 68, AM_MANUAL };
        s.init = []() { for (int i = 0; i < 2; i++) { H[i].st = 'R'; H[i].ph = DP_RUN; H[i].level = 6; H[i].chamber = 190; H[i].q = 1.0; } };
        Res r = run(s);
        double off1 = evTime("H1 OFF"), off2 = evTime("H2 OFF");
        printf("    OFF at %.2f / %.2f min\n", off1, off2);
        expect(evHas("SAFE master"), "E: tripped");
        expect(r.offs[0] == 1 && r.offs[1] == 1, "E: both stopped");
        expect(r.glowOv == 0, "E: never both glow plugs while stopping");
    }
    // F. only heater 1 connected
    {
        Scn s{ "F heater 2 not connected, cold start", 4, 45, 45, 58 };
        s.h2 = false;
        Res r = run(s);
        expect(r.ons[0] == 1 && r.ons[1] == 0, "F: heater 1 only");
        expect(r.reachMin > 0, "F: still reaches the setpoint");
    }
    // G. lead faults 20 min into a cold start -> the helper carries on as the lead
    {
        Scn s{ "G lead faults mid warm-up", 4, 40, 45, 58 };
        s.init = []() { H[0].faultTime = 1500; };
        Res r = run(s);
        expect(evHas("faulted - H2 takes over"), "G: hand-over logged");
        expect(C.dst.prim == 1, "G: heater 2 is the lead now");
        expect(r.reachMin > 0, "G: still gets there");
        expect(r.glowOv == 0, "G: glow");
    }
    // H. very cold night, door left open 10 min after warm-up: power up as needed brings in the helper
    {
        Scn s{ "H door open at 2 h on a cold night (out 15F)", 5, 66, 15, 66 };
        s.init = []() { H[0].st = 'R'; H[0].ph = DP_RUN; H[0].level = 4; H[0].chamber = 180; H[0].q = 0.72; };
        s.script = [](double t) { if (t > 7200 && t < 7800) shed.Ta -= 0.004; };
        Res r = run(s);
        printf("    helper on: %s\n", evHas("H2 ON") ? "yes" : "no");
        expect(r.glowOv == 0, "H: glow");
    }
    // I. Nov 25 2026 for real: 47.8 F, set 68 F, helper shut-off 1 F under. The real shed got there in ~25 min
    //    with both heaters (the Nov 5 fit was one heater on a colder day), so the model is scaled to match.
    {
        Scn s{ "I Nov 25: 47.8F -> 68F, helper off at 67F", 3, 47.8, 40, 68 };
        s.fast = true; s.offAtF = 1.0f;
        Res r = run(s);
        double on2 = evTime("H2 ON"), off2 = evTime("H2 OFF"), at67 = -1;
        for (auto &e : events) if (e.find("helper heater 2 off: room up") != std::string::npos) { at67 = atof(e.c_str()); break; }
        printf("    helper H2 on at %.1f, off at %.1f min (ran %.1f min), max %.1fF, lead stepped up over the setpoint while climbing: %d\n",
               on2, off2, off2 - on2, r.maxF, upAboveRising);
        expect(evHas("room up to temperature"), "I: helper off because the room got there");
        expect(off2 > 0 && off2 - on2 < 30, "I: helper off before its old 30 min minimum run");
        expect(upAboveRising == 0, "I: lead never stepped up with the room over the setpoint and still climbing");
        expect(r.glowOv == 0, "I: glow");
        expect(r.offs[0] == 0, "I: lead kept running");
        if (verbose) for (auto &e : events) puts(e.c_str());
    }
    // I2. same, but the lead remembers a one-heater holding level (the real unit has one from its single-heater runs)
    for (float lrn : { 3.5f, 4.5f, 5.5f }) {
        char nm[64]; snprintf(nm, sizeof nm, "I2 Nov 25, lead learned level %.1f", lrn);
        Scn s{ nm, 3, 47.8, 40, 68 };
        s.fast = true; s.offAtF = 1.0f; static float L; L = lrn; s.init = []() { C.ast.learned = L; };
        Res r = run(s);
        printf("    max %.1fF, lowest after %.1fF, lead stepped up over the setpoint while climbing: %d\n", r.maxF, r.minAfterF, upAboveRising);
        expect(upAboveRising == 0, "I2: lead never stepped up with the room over the setpoint and still climbing");
        expect(r.offs[1] == 1 && evHas("room up to temperature"), "I2: helper off at temperature");
        if (verbose) for (auto &e : events) if (e.find("level") != std::string::npos || e.find("OFF") != std::string::npos) puts(e.c_str());
    }
    // J. bitter night: lead can't keep up, the helper is called back and stays - then it warms up outside and one
    //    heater can hold it again: the helper has to drop out (before 1.3.9 it needed the room AT the setpoint for
    //    20 min straight, and smooth hold sits right on it, so a dip reset it).
    {
        Scn s{ "J bitter night, then milder: called-back helper drops out", 6, 66, 0, 68 };
        s.fast = true; s.offAtF = 1.0f;
        s.init = []() { H[0].st = 'R'; H[0].ph = DP_RUN; H[0].level = 6; H[0].chamber = 200; H[0].q = H[0].q2 = 1.0; };
        s.script = [](double t) { gOutF = t < 7200 ? -40 : (t < 10800 ? -40 + (t - 7200) / 3600 * 55 : 15); };
        Res r = run(s);
        double on2 = evTime("H2 ON"), off2 = evTime("H2 OFF");
        printf("    helper called at %.0f min, off at %.0f min (outside -40F, eased up to 15F from 120 to 180 min)\n", on2, off2);
        expect(evHas("calling heater 2"), "J: helper called back");
        expect(off2 > 120 && evHas("both idling"), "J: called-back helper dropped out once one heater could hold it");
        if (verbose) for (auto &e : events) puts(e.c_str());
    }
    printf(fails ? "\n%d check(s) FAILED\n" : "\nall checks passed\n", fails);
    return fails ? 1 : 0;
}
