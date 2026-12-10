// ============================================================================
//  LOW BATTERY - v1.5.0 (JR, Nov 27 2026). ShedlYnk's own calibrated battery reading (IO2), not the heaters'
//  whole-volt reports. Pure logic (no Arduino calls), so the PC tests run it as it is.
//    WARN   under 11.8 V for 3 min  -> amber banner, app, log
//    BLOCK  under 11.5 V for 3 min  -> no NEW starts (app, screen, thermostat, frost guard, helper);
//           heaters already running keep running
//    CLEAR  both come off once it's back above 12.0 V for 3 min (the charger / solar pull it up fast
//           once the heaters stop)
//  Glow plug dips don't count: while any glow plug is on (or a heater is starting / clearing) and for
//  60 s after, readings are skipped - a normal start pulls 8-10 A for a couple of minutes.
//  "Under for 3 min" = every reading in those 3 min under the line (a reading back over by 0.05 V+ starts
//  it again), so one noisy sample can't trip it.
// ============================================================================
#pragma once
#include <stdint.h>
#include <math.h>

struct LowBattCfg {
    float    warnV = 11.8f, blockV = 11.5f, clearV = 12.0f;
    uint32_t holdMs = 180000UL;       // 3 min
    uint32_t glowSkipMs = 60000UL;    // ignore readings this long after a glow plug was on
};
struct LowBattState {
    uint32_t warnSince = 0, blockSince = 0, clearSince = 0, glowMs = 0;
    bool     warn = false, block = false;
    float    low = NAN;               // lowest counted reading since the warning came on
};
enum LBEvt : uint8_t { LB_NONE = 0, LB_WARN_ON, LB_BLOCK_ON, LB_CLEAR };

// Once every few seconds. v = battery volts (NAN = no reading), busy = a glow plug on / a heater starting or clearing.
static inline uint8_t lowBattStep(const LowBattCfg &c, LowBattState &s, float v, bool busy, uint32_t now) {
    if (!now) now = 1;
    if (busy) { s.glowMs = now; return LB_NONE; }
    if (s.glowMs && now - s.glowMs < c.glowSkipMs) return LB_NONE;
    if (isnan(v)) return LB_NONE;
    uint8_t ev = LB_NONE;
    // under the warning line
    if (v < c.warnV) { if (!s.warnSince) s.warnSince = now; }
    else if (v >= c.warnV + 0.05f) s.warnSince = 0;
    if (v < c.blockV) { if (!s.blockSince) s.blockSince = now; }
    else if (v >= c.blockV + 0.05f) s.blockSince = 0;
    if ((s.warn || s.block) && (isnan(s.low) || v < s.low)) s.low = v;
    if (!s.warn && s.warnSince && now - s.warnSince >= c.holdMs) { s.warn = true; s.low = v; ev = LB_WARN_ON; }
    if (!s.block && s.blockSince && now - s.blockSince >= c.holdMs) { s.block = true; s.warn = true; if (isnan(s.low) || v < s.low) s.low = v; ev = LB_BLOCK_ON; }
    // back up
    if (v >= c.clearV) { if (!s.clearSince) s.clearSince = now; }
    else s.clearSince = 0;
    if ((s.warn || s.block) && s.clearSince && now - s.clearSince >= c.holdMs) {
        s.warn = s.block = false; s.low = NAN; s.warnSince = s.blockSince = 0; ev = LB_CLEAR;
    }
    return ev;
}
