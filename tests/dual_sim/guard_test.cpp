// ShedlYnk 1.3.9: smooth hold must not add heat while the room is over the setpoint and still climbing.
// Replays the real Nov 25 lead (H1): 17:21-17:36 the real levels (primes the room average, rate and easing), then
// from 17:36 the thermostat drives the lead itself against the real room readings (helper easing, then off 17:42:35).
//   g++ -O2 -std=c++17 -I../../firmware/shedlynk_s3 -o guard_test guard_test.cpp && ./guard_test
#include <cstdio>
#include <initializer_list>
#include "thermostat.h"
#include "nov25_lead.inc"
int main() {
    const int n = sizeof N25_ROOM / sizeof N25_ROOM[0], own = 15 * 4;      // thermostat in charge from sample 60 (17:36)
    const float sp = (68 - 32) * 5.f / 9.f;
    int fails = 0;
    for (float need : { 3.0f, 4.0f, 4.5f, 5.0f, 6.0f }) {
        AutoCfg cfg; cfg.mode = AM_THERMO; cfg.sp = sp; cfg.thSmooth = true; cfg.shutoff = false;
        AutoState st; st.learned = need;
        int level = N25_LVL[0], ups = 0; uint32_t now = 1000;
        for (int k = 0; k < n; k++) for (int t = 0; t < 3; t++) {          // a step every 5 s, like tickAuto
            if (k < own) level = N25_LVL[k];
            AutoIn in; in.now = now; in.heaterLive = true; in.st = 'R'; in.lit = true; in.level = (uint8_t)level;
            in.roomC = (N25_ROOM[k] - 32) * 5.f / 9.f; in.runStartMs = 1; in.offSinceMs = 0;
            AutoOut out; autoStep(cfg, in, st, out, true);
            if (k >= own && out.cmd == AC_LEVEL) {
                bool bad = out.level > level && in.roomC > sp && st.rate >= 0;
                printf("   need %.1f: level %d -> %d at %.1fF (%+.2fF/min)%s\n", need, level, out.level, N25_ROOM[k], st.rate * 1.8f, bad ? "  <-- over 68F and climbing" : "");
                if (bad) ups++;
                level = out.level;
            }
            now += 5000;
        }
        if (ups) fails++;
        printf("need %.1f: %d step(s) up while the room was over 68F and climbing\n", need, ups);
    }
    printf(fails ? "FAILED\n" : "all passed\n");
    return fails ? 1 : 0;
}
