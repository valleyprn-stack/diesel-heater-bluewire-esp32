// Thermostat sim: the real thermostat.h (old way and smooth hold) against a model of JR's shed
// fitted to his Nov 5 2026 data. Prints a summary per scenario and writes CSVs for charts.
//   g++ -O2 -o sim sim.cpp && ./sim
#include <cstdio>
#include <cmath>
#include <cstring>
#include <vector>
#include <string>
#include <random>
#include <functional>
#include "thermostat.h"

struct Model {            // fitted to the Nov 5 hour (see fit2.py)
    const char *name; double Ca, Cm, hAM, uaA, uaM, tau;
    double Cs = 0, hS = 0;   // optional slow mass (floor slab, tools) the 1-hour fit can't see
};

struct Shed {
    Model m; double Ta, Tm, Ts, q = 0; char st = 'O'; bool lit = false; int level = 6; double tState = 0;
    double sens = NAN, nextRead = 0; double med[3]; int medN = 0;
    std::mt19937 rng{11}; std::normal_distribution<double> nd{0, 1};
    double frac(int l) const { return 0.3 + 0.14 * (l - 1); }
    void step(double dt, double t, double out, double extraUA) {
        tState += dt;
        double want = 0;
        if (st == 'R') { if (!lit && tState >= 125) lit = true; want = lit ? frac(level) : 0.05; }
        else if (st == 'C' && tState >= 240) st = 'O';
        q += (want - q) * (1 - exp(-dt / m.tau));
        double P = 5000 * q;
        double qAM = m.hAM * (Ta - Tm), qAS = m.Cs > 0 ? m.hS * (Ta - Ts) : 0;
        Ta += dt * (P - qAM - qAS - (m.uaA + extraUA) * (Ta - out)) / m.Ca;
        Tm += dt * (qAM - m.uaM * (Tm - out)) / m.Cm;
        if (m.Cs > 0) Ts += dt * qAS / m.Cs;
        if (t >= nextRead) {                                   // DHT22: every 3 s, 0.1 C steps, median of 3
            nextRead = t + 3;
            double r = round((Ta + 0.03 * nd(rng)) * 10) / 10;
            med[medN % 3] = r; medN++;
            if (medN >= 3) { double a = med[0], b = med[1], c = med[2]; sens = std::max(std::min(a, b), std::min(std::max(a, b), c)); }
            else sens = r;
        }
    }
};

struct Scenario {
    const char *name; double hours; double startRoom, startMass;
    std::function<double(double)> out;           // outside C at t (s)
    std::function<double(double)> sp;            // setpoint C at t
    std::function<double(double)> door;          // extra loss W/C at t
};

struct Result { double mae, rms, over, under, pp; int changes; double atIdle, atFull; int starts, stops; double perHour; };

static const double F65 = 18.33;

bool gLit = false; bool gShutoff = false, gThFull = true; double gSwitchOnMin = -1;
Result run(const Model &m, const Scenario &sc, bool smooth, const char *csv, double settleMin = 20) {
    Shed sh; sh.m = m; sh.Ta = sc.startRoom; sh.Tm = sc.startMass; sh.Ts = sc.startMass;
    if (gLit) { sh.st = 'R'; sh.lit = true; sh.level = 6; sh.q = sh.frac(6); sh.tState = 1100; }
    AutoCfg cfg; cfg.mode = AM_THERMO; cfg.sp = F65; cfg.ease = 1.11f; cfg.onBand = 2.78f; cfg.offBand = 1.7f;
    cfg.shutoff = gShutoff; cfg.thFull = gThFull; cfg.minRunMin = 15; cfg.minOffMin = 5; cfg.thSmooth = smooth;
    AutoState st; AutoOut out;
    FILE *f = csv ? fopen(csv, "w") : nullptr;
    if (f) fprintf(f, "min,room,level,state,sp,out,need\n");
    uint32_t runStart = gLit ? 1 : 0, offSince = 0; int lastLevel = -1, changes = 0, starts = 0, stops = 0;
    double sumAbs = 0, sumSq = 0, n = 0, over = -99, under = 99, idle = 0, full = 0, runT = 0;
    double arrived = -1; double lastSp = sc.sp(0);
    const double dt = 1.0;
    for (double t = 0; t < sc.hours * 3600; t += dt) {
        double sp = sc.sp(t); cfg.sp = (float)sp;
        if (gSwitchOnMin >= 0) cfg.thSmooth = t >= gSwitchOnMin * 60;
        if (fabs(sp - lastSp) > 0.01) { arrived = -1; lastSp = sp; }
        sh.step(dt, t, sc.out(t), sc.door(t));
        uint32_t ms = (uint32_t)(t * 1000) + 1;
        if (fmod(t, 5.0) < dt) {
            AutoIn in; in.now = ms; in.heaterLive = true;
            in.st = sh.st == 'R' ? 'R' : sh.st == 'C' ? 'C' : 'O'; in.lit = sh.lit; in.level = sh.level;
            in.roomC = (float)sh.sens; in.runStartMs = runStart; in.offSinceMs = offSince;
            autoStep(cfg, in, st, out, true);
            if (out.cmd == AC_ON && sh.st != 'R') { sh.st = 'R'; sh.lit = false; sh.tState = 0; runStart = ms; starts++; }
            else if (out.cmd == AC_OFF && sh.st == 'R') { sh.st = 'C'; sh.lit = false; sh.tState = 0; offSince = ms; stops++; }
            else if (out.cmd == AC_LEVEL && sh.st == 'R') sh.level = out.level;
            if (sh.st == 'O' && !offSince) offSince = ms;
        }
        if (sh.st == 'R' && sh.lit) {
            if (lastLevel >= 0 && sh.level != lastLevel) changes++;
            lastLevel = sh.level;
            runT += dt; if (sh.level == 1) idle += dt; if (sh.level == 6) full += dt;
        }
        if (arrived < 0 && sh.Ta >= sp - 0.1) arrived = t;
        if (arrived >= 0 && t > arrived + settleMin * 60) {
            double e = sh.Ta - sp; sumAbs += fabs(e); sumSq += e * e; n++;
            if (e > over) over = e; if (e < under) under = e;
        }
        if (f && fmod(t, 30.0) < dt)
            fprintf(f, "%.1f,%.3f,%d,%c,%.2f,%.2f,%.2f\n", t / 60, sh.Ta, (sh.st == 'R' && sh.lit) ? sh.level : 0, sh.st, sp, sc.out(t), st.need);
    }
    if (f) fclose(f);
    Result r{};
    r.mae = n ? sumAbs / n : NAN; r.rms = n ? sqrt(sumSq / n) : NAN; r.over = over; r.under = under; r.pp = over - under;
    r.changes = changes; r.atIdle = runT ? idle / runT : 0; r.atFull = runT ? full / runT : 0; r.starts = starts; r.stops = stops;
    r.perHour = changes / sc.hours;
    return r;
}

int main(int argc, char **argv) {
    if (argc > 1 && !strcmp(argv[1], "edge")) {
        Model f4 = {"fit4", 17e3, 638e3, 2773, 112, 175, 900}, f10 = {"fit10", 268e3, 604e3, 1329, 243, 278, 849};
        auto none = [](double) { return 0.0; };
        Scenario mild = {"mild", 4, 14, 14, [](double) { return 14.0; }, [](double) { return F65; }, none};
        gShutoff = true; Result r = run(f4, mild, true, "out/edge_shutoff.csv");
        printf("shutoff on, very mild (L1 too warm): starts %d stops %d (want a stop, then restarts when it cools)\n", r.starts, r.stops);
        gShutoff = false; gThFull = false;
        Scenario cold = {"cold", 4, 12.0, 11.0, [](double) { return 9.0; }, [](double) { return F65; }, none};
        r = run(f10, cold, true, "out/edge_nofull.csv");
        printf("thFull off: avg err %.2f F, over %.2f F, changes/h %.1f\n", r.mae * 1.8, r.over * 1.8, r.perHour);
        gThFull = true; gSwitchOnMin = 70;
        r = run(f10, cold, false, "out/edge_switch.csv");
        printf("old logic, switched to smooth at 70 min: avg err %.2f F, over %.2f F, under %.2f F\n", r.mae * 1.8, r.over * 1.8, r.under * 1.8);
        return 0;
    }
    if (argc > 1 && !strcmp(argv[1], "replay")) {        // tonight's real hour: already lit at level 6, room 54.7 F
        gLit = true;
        Model f8 = {"fit8", 81e3, 679e3, 2678, 118, 300, 900}, f10 = {"fit10", 268e3, 604e3, 1329, 243, 278, 849};
        auto none = [](double) { return 0.0; };
        Scenario a = {"replay", 3, 12.6, 10.9, [](double) { return 8.0; }, [](double) { return F65; }, none};
        Scenario b = {"replay", 3, 12.6, 9.9, [](double) { return 10.0; }, [](double) { return F65; }, none};
        run(f8, a, false, "out/replay_fit8_old.csv"); run(f8, a, true, "out/replay_fit8_smooth.csv");
        run(f10, b, false, "out/replay_fit10_old.csv"); run(f10, b, true, "out/replay_fit10_smooth.csv");
        return 0;
    }
    // the five fits (outside 4..12 C) plus two with a slow mass added
    std::vector<Model> models = {
        {"fit4", 17e3, 638e3, 2773, 112, 175, 900},
        {"fit6", 17e3, 622e3, 2954, 231, 96, 900},
        {"fit8", 81e3, 679e3, 2678, 118, 300, 900},
        {"fit10", 268e3, 604e3, 1329, 243, 278, 849},
        {"fit12", 401e3, 601e3, 57979, 279, 305, 306},
        {"fit10+slab", 268e3, 604e3, 1329, 243, 278, 849, 8e6, 150},
        {"fit8+slab", 81e3, 679e3, 2678, 118, 300, 900, 8e6, 150},
    };
    auto flat = [](double v) { return [v](double) { return v; }; };
    auto none = [](double) { return 0.0; };
    std::vector<Scenario> scen = {
        {"tonight: 54F start, 4 h", 4, 12.0, 11.0, flat(9), flat(F65), none},
        {"cold night: 46F start, outside 46->34F over 10 h", 10, 8, 7, [](double t) { return 8 - 7 * t / 36000; }, flat(F65), none},
        {"door open 3 min at 2 h", 4, 12.0, 11.0, flat(9), flat(F65), [](double t) { return (t > 7200 && t < 7380) ? 600.0 : 0.0; }},
        {"setpoint 65 -> 62 at 2 h -> 68 at 3 h", 4.5, 12.0, 11.0, flat(9), [](double t) { return t < 7200 ? F65 : t < 10800 ? 16.67 : 20.0; }, none},
        {"mild: outside 54F", 4, 14, 14, flat(12), flat(F65), none},
    };
    printf("%-46s %-11s %-6s | %6s %6s %6s %6s | %5s %5s %5s | %s\n", "scenario", "model", "logic", "avg+-F", "overF", "undrF", "p-p F", "chg/h", "idle", "full", "start/stop");
    for (auto &sc : scen) {
        for (auto &m : models) {
            for (int sm = 0; sm < 2; sm++) {
                char csv[160]; snprintf(csv, sizeof csv, "out/%s_%s_%s.csv", m.name, sm ? "smooth" : "old", sc.name[0] == 't' ? "tonight" : sc.name[0] == 'c' ? "cold" : sc.name[0] == 'd' ? "door" : sc.name[0] == 's' ? "setpt" : "mild");
                Result r = run(m, sc, sm, csv);
                printf("%-46.46s %-11s %-6s | %6.2f %6.2f %6.2f %6.2f | %5.1f %4.0f%% %4.0f%% | %d/%d\n", sc.name, m.name, sm ? "smooth" : "old",
                       r.mae * 1.8, r.over * 1.8, r.under * 1.8, r.pp * 1.8, r.perHour, r.atIdle * 100, r.atFull * 100, r.starts, r.stops);
            }
        }
        printf("\n");
    }
}
