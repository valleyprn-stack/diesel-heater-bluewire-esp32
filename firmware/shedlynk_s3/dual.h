// ============================================================================
//  TWO HEATERS - v2.0. Pure logic (no Arduino calls), so it's simulated on a PC
//  with the real thermostat.h against the shed model (tools/dual_sim).
//
//  GLOW PLUG STAGGER (every mode, every start and stop the controller sends)
//    The shed's power can't run both glow plugs at once. A heater's glow plug is
//    on (or about to be) while it's starting up (start, fan, preheat, ignition),
//    right after it lights until the chamber reaches 100 C, and while it shuts
//    down (fuel burn-off, then the glow plug clears the chamber). While one
//    heater is in any of that, a start OR a stop for the other one waits in a
//    queue and goes out by itself as soon as the first one is clear. The page
//    shows it ("starts when heater 1 is lit"). A wait for a stop never lasts
//    more than 10 min (then it's sent anyway - a stop always wins in the end);
//    a start that's still waiting after 20 min is dropped.
//    Starts made at a heater's own display can't be held back - if both glow
//    plugs end up on together the page says so.
//
//  THERMOSTAT WITH TWO HEATERS
//    - Each warm-up starts with ONE heater, the "lead". The lead takes turns:
//      heater 1 one time, heater 2 the next, so they wear evenly.
//      v2.1: with taking turns OFF, `fix` picks which heater always leads
//      (heater 1 or heater 2) - for thermostat AND frost guard. It waits out its
//      own rest / cool-down rather than handing over; only if it isn't answering
//      or has faulted does the other one lead instead.
//      v2.1: a heater that stops answering for a few seconds keeps its place -
//      the warm-up isn't reset and the helper isn't stopped or written off.
//    - Only if the room is far below the setpoint (more than `band`, default
//      12 F) does the other heater join in, as the "helper". It starts once the
//      lead is lit and its chamber is at 100 C, runs at full power while the room
//      is far off, follows the lead's level in the last few degrees, and shuts
//      off when the room reaches the setpoint (or `offAt` below it). v1.3.9: right
//      away - it only waits if it's been running under 10 min (D_HELPER_MIN_MS),
//      not the thermostat's 30 min minimum run like before.
//    - The lead stays on and holds the room exactly like one heater always has
//      (smooth hold, chamber guard, shut-off when warm - all as before).
//    - Power up as needed: if the lead has been on full power 20 min and the
//      room is still 5 F (`ease`) or more below, one heater isn't keeping up -
//      the helper is called in (again, if it already helped this warm-up), with
//      its rest time and at most 2 helper starts an hour. Called in like that,
//      it STAYS on with the lead (same level as the lead) instead of cycling,
//      and drops out once both have idled at level 1-2 for 20 min with the
//      room up to temperature.
//    - Helper faults, or gets stopped at its own display / the page: it's left
//      off for the rest of that warm-up. Lead faults: the other heater takes
//      over as lead if it can (else back to Manual, like before).
//    - Frost guard and Manual never start a second heater. Frost guard still
//      takes turns which heater it uses.
// ============================================================================
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "heater_life.h"      // v2.2: DView, phases, busy / ready - one place


#define D_GAP_MS        3000UL    // never two commands closer than this
#define D_ON_EXPIRE_MS 1200000UL  // a start still waiting after 20 min is dropped
#define D_OFF_FORCE_MS 600000UL   // a stop waiting 10 min goes out anyway
#define D_RECALL_MS   1200000UL   // lead at level 6 this long and still well below: bring the helper in
#define D_LOST_BUSY_MS  60000UL   // v2.1: busy heater stops answering -> still counts as busy this long
#define D_HELPER_MIN_MS 600000UL  // v1.3.9: the helper's own minimum run (10 min). It shuts off as soon as the room is
                                  // up - the thermostat's 30 min minimum run is for the lead's on / off cycles
#define D_LOW_GRACE_MS  120000UL  // v1.3.9: called-back helper: a dip under the line shorter than this keeps its 20 min going


// Glow plug on, or about to be, or only just lit: the other heater must wait. (v2.2: heater_life.h decides)
static inline bool dBusy(const DView &v, uint32_t now) { return lifeBusy(lifeOf(v, now)); }
static inline const char *dBusyWhy(const DView &v, uint32_t now) { return lifeWhy(lifeOf(v, now)); }

// ---------------------------------------------------------------------------
// The queue in front of the Nano: every ON / OFF for either heater goes through it.
// ---------------------------------------------------------------------------
enum DCmd : uint8_t { DC_NONE = 0, DC_ON = 1, DC_OFF = 2 };
enum DWhy : uint8_t { DW_PAGE = 0, DW_AUTO = 1, DW_SAFE = 2, DW_HELPER = 3 };

struct DPend { DCmd cmd = DC_NONE; uint32_t sinceMs = 0; uint8_t why = DW_PAGE; };

struct DGate {
    DPend    p[2];
    uint32_t lastSendMs = 0;
    char     msg[2][72] = { "", "" };   // why it's waiting, for the page
    char     log[96] = "";
    uint32_t busyAt[2] = { 0, 0 };      // v2.1: last time each heater was seen busy (glow plug / lighting)
};

// v2.1: busy - or it WAS busy and has stopped answering in the last minute. A heater that drops off the
// bus mid-start (its display browned out while the glow plug pulled the battery down) is still lighting:
// before, "not answering" counted as not busy and the other heater's start went straight out on top of it.
static inline bool dBusyG(DGate &g, const DView v[2], int i, uint32_t now) {
    if (dBusy(v[i], now)) { g.busyAt[i] = now ? now : 1; return true; }
    return !v[i].live && v[i].seen && g.busyAt[i] && now - g.busyAt[i] < D_LOST_BUSY_MS;
}
static inline const char *dBusyWhyG(const DView &v, uint32_t now) { return dBusyWhy(v, now); }   // v2.2: silent -> "answering again" comes from lifeWhy

static inline void dRequest(DGate &g, uint8_t i, DCmd c, uint8_t why, uint32_t now) {
    if (g.p[i].cmd == c) { if (why == DW_SAFE) g.p[i].why = why; return; }   // already waiting
    g.p[i].cmd = c; g.p[i].sinceMs = now ? now : 1; g.p[i].why = why;
}
static inline void dCancel(DGate &g, uint8_t i) { g.p[i] = DPend(); g.msg[i][0] = 0; }

// Once a second. Returns which heater to send `out` to right now (-1 = nothing).
static int dGateStep(DGate &g, const DView v[2], uint32_t now, DCmd &out, uint8_t *whyOut = nullptr) {
    out = DC_NONE; g.log[0] = 0;
    bool bz[2] = { dBusyG(g, v, 0, now), dBusyG(g, v, 1, now) };
    for (int i = 0; i < 2; i++) {
        DPend &p = g.p[i]; g.msg[i][0] = 0;
        if (p.cmd == DC_NONE) continue;
        if ((int32_t)(now - p.sinceMs) < 0) p.sinceMs = now;          // asked for "after" now (clock read order)
        // not needed any more?
        if (p.cmd == DC_ON && (v[i].st == 'R' || !v[i].seen)) { if (!v[i].seen) snprintf(g.log, sizeof g.log, "H%d start dropped - heater %d isn't answering", i + 1, i + 1); dCancel(g, i); continue; }
        if (p.cmd == DC_OFF && (v[i].st == 'O' || v[i].st == 'C' || v[i].st == 'F')) { dCancel(g, i); continue; }
        if (p.cmd == DC_ON && now - p.sinceMs > D_ON_EXPIRE_MS) {
            snprintf(g.log, sizeof g.log, "H%d start dropped - waited 20 min for heater %d", i + 1, 2 - i);
            dCancel(g, i); continue;
        }
    }
    // order: stops before starts; among the same kind, the one waiting longest
    int pick = -1;
    for (int k = 0; k < 2 && pick < 0; k++) {
        DCmd want = k == 0 ? DC_OFF : DC_ON;
        int best = -1;
        for (int i = 0; i < 2; i++) if (g.p[i].cmd == want && (best < 0 || g.p[i].sinceMs < g.p[best].sinceMs)) best = i;
        if (best < 0) continue;
        const DView &me = v[best], &other = v[best ^ 1];
        bool ready = me.live && (want == DC_OFF ? me.st == 'R' : (me.st == 'O' || me.st == 'F'));
        bool busy = bz[best ^ 1];
        bool force = want == DC_OFF && busy && now - g.p[best].sinceMs > D_OFF_FORCE_MS;
        if (!ready) {                                   // e.g. a start asked for while it's still cooling down
            snprintf(g.msg[best], sizeof g.msg[best], want == DC_ON && me.st == 'C' ? "starts after its cool-down" : "waiting for the heater");
            continue;                                   // (a start for the other heater may still go)
        }
        if (busy && !force) {
            snprintf(g.msg[best], sizeof g.msg[best], want == DC_ON ? "starts when heater %d is done %s" : "stops when heater %d is done %s",
                     (best ^ 1) + 1, dBusyWhyG(other, now));
            continue;
        }
        if (g.lastSendMs && now - g.lastSendMs < D_GAP_MS) { snprintf(g.msg[best], sizeof g.msg[best], "sending..."); continue; }
        pick = best;
        if (force) snprintf(g.log, sizeof g.log, "H%d stop sent anyway - heater %d still busy after 10 min", best + 1, (best ^ 1) + 1);
    }
    if (pick < 0) return -1;
    out = g.p[pick].cmd;
    if (whyOut) *whyOut = g.p[pick].why;
    g.p[pick] = DPend(); g.msg[pick][0] = 0;
    g.lastSendMs = now ? now : 1;
    return pick;
}

// What each waiting command is waiting for, in words for the page (call with fresh views,
// e.g. right after dGateStep sent something - the heater it went to now counts as busy).
static void dGateMsgs(DGate &g, const DView v[2], uint32_t now) {
    for (int i = 0; i < 2; i++) {
        const DPend &p = g.p[i]; g.msg[i][0] = 0;
        if (p.cmd == DC_NONE) continue;
        const DView &me = v[i], &other = v[i ^ 1];
        bool on = p.cmd == DC_ON;
        if (on && me.st == 'C') snprintf(g.msg[i], sizeof g.msg[i], "starts after its cool-down");
        else if (!me.live) snprintf(g.msg[i], sizeof g.msg[i], "waiting for heater %d to answer", i + 1);
        else if (dBusyG(g, v, i ^ 1, now)) snprintf(g.msg[i], sizeof g.msg[i], on ? "starts when heater %d is done %s" : "stops when heater %d is done %s", (i ^ 1) + 1, dBusyWhyG(other, now));
        else snprintf(g.msg[i], sizeof g.msg[i], "next in line");
    }
}

// ---------------------------------------------------------------------------
// Thermostat staging: who leads this warm-up, does the helper come in, when it goes.
// ---------------------------------------------------------------------------
struct DualCfg {
    bool  on = true;          // let a second heater help on a cold start
    float band = 6.67f;       // ...when the room is this far below the setpoint, C (12 F)
    float offAt = 0.0f;       // helper shuts off this far below the setpoint, C (0 = at the setpoint)
    bool  alt = true;         // take turns which heater leads
    uint8_t fix = 0;          // v2.1: the heater that leads when not taking turns (0 = heater 1, 1 = heater 2)
};

struct DualIn {
    uint32_t now = 0;
    uint8_t  mode = 0;         // AM_MANUAL / AM_THERMO / AM_FROST (thermostat.h)
    float    roomC = NAN, sp = NAN, ease = 2.8f;
    uint16_t minRunMin = 30, minOffMin = 15;
    bool     noStart = false;  // master shut-off holding
    bool     noNewStart = false;   // v1.5.0: battery low - the helper isn't started (one already running carries on)
    DView    v[2];
    uint32_t runStartMs[2] = { 0, 0 }, offSinceMs[2] = { 0, 0 };
    bool     stopByOther[2] = { false, false };   // it just went RUN -> COOL and it wasn't us (display / page STOP)
    bool     faultBlock[2] = { false, false };    // faulted this session (cleared from the page)
    bool     startPend[2] = { false, false };     // v2.1.5: a start for it is waiting in the gate
};

struct DualState {
    uint8_t  lead = 0;          // next warm-up's lead (saved)
    int8_t   prim = -1;         // this warm-up's lead (-1 = none yet)
    bool     want = false;      // helper wanted this warm-up
    bool     done = false;      // helper is finished for this warm-up (reached, faulted, stopped by hand)
    bool     helping = false;   // helper started by us and running
    bool     stay = false;      // helper was called back because one heater isn't keeping up: it stays on with the lead
    uint32_t lowSinceMs = 0;    // ...both down at low levels with the room up to temperature since
    uint32_t lowLostMs = 0;     // v1.3.9: ...and when it last dipped out of that (a short dip doesn't reset it)
    uint32_t fullSinceMs = 0;   // lead at level 6 since (power up as needed)
    uint32_t lastLvlMs = 0;     // last level we gave the helper
    uint32_t quietMs = 0;       // v2.1: when both heaters last looked off with one of them not answering
    uint8_t  helperStarts = 0; uint32_t winMs = 0;
    bool     leadChanged = false;   // save `lead`
};

struct DualOut {
    int8_t   prim = -1;         // heater the thermostat / frost guard drives this tick
    int8_t   helper = -1;       // the helper (-1 none)
    DCmd     helperCmd = DC_NONE;
    int8_t   helperLevel = -1;  // level the helper should be at (-1 = leave it)
    char     msg[96] = "";
    char     log[96] = "";
    char     note[28] = "";     // v1.3.9: short helper note for the screen's heater card ("off in 4 min")
};

static inline bool dUsable(const DualIn &in, int i) {
    const DView &v = in.v[i];
    return v.seen && v.live && v.st != 'F' && v.st != 'U' && !in.faultBlock[i];
}
// running or cooling down (v2.2: heater_life.h decides)
static inline bool dActive(const DView &v, uint32_t now) { return lifeActive(lifeOf(v, now)); }
// v2.1.5/2.2: asked to start but not running yet (waiting in the gate, or ON sent and it hasn't shown RUN yet)
static inline bool dStarting(const DualIn &in, int i) { return in.startPend[i] || lifeOf(in.v[i], in.now) == LF_ONSENT; }

// Pick the lead for a warm-up that's about to start. Prefers whichever's turn it is - unless that
// one is still resting after its last run and the other one isn't (then no point waiting).
static inline int8_t dPickLead(const DualCfg &c, const DualState &s, const DualIn &in) {
    if (!c.alt) {                       // v2.1: not taking turns - the chosen heater, unless it can't run at all
        int f = c.fix ? 1 : 0;
        if (dUsable(in, f)) return (int8_t)f;
        if (dUsable(in, f ^ 1)) return (int8_t)(f ^ 1);
        return (int8_t)(in.v[f].seen ? f : (in.v[f ^ 1].seen ? f ^ 1 : f));
    }
    int a = s.lead, b = a ^ 1;
    const uint32_t rest = (uint32_t)in.minOffMin * 60000UL;
    auto rested = [&](int i) { return !in.offSinceMs[i] || in.now - in.offSinceMs[i] >= rest; };
    if (dUsable(in, a) && in.v[a].st == 'O' && !rested(a) && dUsable(in, b) && in.v[b].st == 'O' && rested(b)) return (int8_t)b;
    if (dUsable(in, a) && in.v[a].st == 'O') return (int8_t)a;
    if (dUsable(in, b) && in.v[b].st == 'O') return (int8_t)b;
    if (dUsable(in, a)) return (int8_t)a;
    if (dUsable(in, b)) return (int8_t)b;
    return (int8_t)(in.v[a].seen ? a : (in.v[b].seen ? b : a));
}

// Before the thermostat / frost guard step: which heater does it drive this tick?
static void dualPrimary(const DualCfg &c, DualState &s, const DualIn &in) {
    if (in.mode == 0) { s.prim = -1; s.want = s.done = s.helping = false; return; }
    // v2.1.5: a lead that's been asked to start counts as on. Nov 20: Thermostat switched on, a setting tapped a
    // second later made the controller look again before heater 1 showed RUN - "both off" wiped the warm-up
    // (helper plan gone), re-picked heater 2 as lead, then followed heater 1 as "done": no helper all night.
    bool anyOn = dActive(in.v[0], in.now) || dActive(in.v[1], in.now) || dStarting(in, 0) || dStarting(in, 1);
    int h = s.helping && s.prim >= 0 ? s.prim ^ 1 : -1;
    if (!anyOn) {
        // v2.1: a heater that stops answering for a few seconds (Nano lost its display while the glow plug
        // pulled the battery down, Nov 18) is NOT off. Keep this warm-up as it is for up to a minute;
        // before, the blip reset it and the helper was written off for the night.
        bool unknown = (in.v[0].seen && in.v[0].st == 'U') || (in.v[1].seen && in.v[1].st == 'U');
        if (unknown && s.prim >= 0) {
            if (!s.quietMs) s.quietMs = in.now ? in.now : 1;
            if (in.now - s.quietMs < 60000UL) return;
        }
        s.quietMs = 0;
        s.want = false; s.done = false; s.helping = false; s.stay = false; s.prim = dPickLead(c, s, in); return;
    }
    s.quietMs = 0;
    if (s.prim < 0) {                       // joined part-way (ESP32 restart, or auto switched on with heaters running)
        bool r0 = dActive(in.v[0], in.now), r1 = dActive(in.v[1], in.now);
        if (r0 && r1) s.prim = (int8_t)(c.alt ? (s.lead ^ 1) : (c.fix ? 1 : 0));     // the lead's turn flipped when this warm-up started
        else s.prim = r0 ? 0 : 1;
        return;
    }
    // the lead is off but the other one is running (started at its display, or the lead faulted): follow the one that's on
    if (!dActive(in.v[s.prim], in.now) && !dStarting(in, s.prim) && in.v[s.prim].st != 'U' && dActive(in.v[s.prim ^ 1], in.now) && h < 0) { s.prim ^= 1; s.helping = false; s.done = true; }
}

// The thermostat / frost guard just asked the lead to start (it's going through the gate now).
static void dualLeadStart(const DualCfg &c, DualState &s, const DualIn &in, DualOut &out) {
    if (c.alt && s.prim >= 0) { s.lead = (uint8_t)(s.prim ^ 1); s.leadChanged = true; }
    s.want = false; s.done = false; s.helping = false; s.stay = false; s.fullSinceMs = 0;
    int o = s.prim ^ 1;
    if (in.mode == 1 && c.on && !isnan(in.roomC) && in.roomC <= in.sp - c.band && dUsable(in, o) && in.v[o].st == 'O') {
        s.want = true;
        snprintf(out.log, sizeof out.log, "DUAL room %.1f C, %.1f below: heater %d leads, heater %d helps once it's lit",
                 in.roomC, in.sp - in.roomC, s.prim + 1, o + 1);
    } else if (s.prim >= 0) {
        snprintf(out.log, sizeof out.log, "DUAL heater %d leads this %s", s.prim + 1, in.mode == 1 ? "warm-up" : "run");
    }
}

// After the thermostat step: the helper. `leadLevel` = what the lead is (going to be) at.
static void dualHelper(const DualCfg &c, DualState &s, const DualIn &in, uint8_t leadLevel, DualOut &out) {
    const uint32_t now = in.now ? in.now : 1;
    out.prim = s.prim;
    if (in.mode != 1 || s.prim < 0) { s.want = false; s.helping = false; return; }
    const int p = s.prim, o = p ^ 1;
    const DView &L = in.v[p], &H = in.v[o];
    out.helper = (int8_t)o;
    if (!s.winMs || now - s.winMs > 3600000UL) { s.winMs = now; s.helperStarts = 0; }
    const float T = in.roomC;
    const bool leadOn = L.st == 'R';
    const bool leadGone = L.st == 'O' || L.st == 'C' || L.st == 'F';   // v2.1: not answering ('U') is not "gone"

    // the other heater running alongside the lead is the helper - however it got started (by us, from the
    // page, at its own display, or it was already going when the ESP32 restarted)
    if (!s.helping && H.st == 'R' && leadOn) { s.helping = true; s.want = true; s.done = false; }

    if (s.helping) {
        if (H.st == 'F') { s.helping = false; s.done = true; snprintf(out.log, sizeof out.log, "DUAL helper (heater %d) faulted - lead carries on alone", o + 1); return; }
        if (in.stopByOther[o]) { s.helping = false; s.done = true; snprintf(out.log, sizeof out.log, "DUAL helper (heater %d) stopped by hand - done for this warm-up", o + 1); return; }
        if (H.st == 'O' && H.onSentMs && now - H.onSentMs < 30000UL) { snprintf(out.msg, sizeof out.msg, "Starting heater %d to help", o + 1); return; }
        if (H.st == 'O') { s.helping = false; return; }               // the start didn't take: it may try again
        if (H.st == 'C') { s.helping = false; s.want = false; s.stay = false; return; }  // we stopped it (room reached) - it may be called back
        if (H.st != 'R') return;
        uint32_t ranMs = in.runStartMs[o] ? now - in.runStartMs[o] : 0;
        if (s.stay) {
            // called back because one heater couldn't keep up: it stays on and runs at the lead's level, so the
            // two share the work instead of the helper cycling on and off all night. It drops out once both
            // have sat at level 1-2 for 20 min with the room up to temperature (one heater can manage again).
            // v1.3.9: "up to temperature" = the helper's own shut-off line (setpoint - offAt), and a dip under it
            // shorter than 2 min doesn't start the 20 min over - with smooth hold sitting right on the setpoint the
            // old "at or over the setpoint for 20 min straight" could go all night without happening.
            bool low = !isnan(T) && T >= in.sp - c.offAt && leadLevel <= 2;
            if (low) { if (!s.lowSinceMs) s.lowSinceMs = now; s.lowLostMs = 0; }
            else if (s.lowSinceMs) { if (!s.lowLostMs) s.lowLostMs = now; if (now - s.lowLostMs >= D_LOW_GRACE_MS) { s.lowSinceMs = 0; s.lowLostMs = 0; } }
            if (leadGone || in.noStart || (low && s.lowSinceMs && now - s.lowSinceMs >= 1200000UL && ranMs >= D_HELPER_MIN_MS)) {
                out.helperCmd = DC_OFF;
                snprintf(out.msg, sizeof out.msg, "Heater %d (helper) shutting off - one heater can hold it now", o + 1);
                if (H.offSentMs == 0 || now - H.offSentMs > 60000UL)
                    snprintf(out.log, sizeof out.log, "DUAL helper heater %d off: %s", o + 1, leadGone ? "lead heater stopped" : in.noStart ? "master shut-off" : "both idling, room warm");
                return;
            }
            if (H.ph == DP_RUN) {
                int want = leadLevel >= 1 ? leadLevel : 1;
                if (want != H.level && (!s.lastLvlMs || now - s.lastLvlMs >= 90000UL)) { out.helperLevel = (int8_t)want; s.lastLvlMs = now; }
            }
            snprintf(out.msg, sizeof out.msg, H.ph == DP_RUN ? "Heater %d helping - one heater isn't keeping up" : "Heater %d (helper) lighting", o + 1);
            return;
        }
        bool reached = !isnan(T) && T >= in.sp - c.offAt;
        if (reached || leadGone || in.noStart) {
            // v1.3.9: off as soon as the room is up (Nov 25: it sat at level 1 for its 30 min minimum run - the warm-up
            // only took 21 min - and the room overshot to 70.5 F). Only a helper that's barely lit waits, 10 min at most.
            if (ranMs >= D_HELPER_MIN_MS || leadGone || in.noStart) {
                out.helperCmd = DC_OFF;
                snprintf(out.msg, sizeof out.msg, "Heater %d (helper) shutting off - %s", o + 1, reached ? "room reached" : "lead stopped");
                snprintf(out.note, sizeof out.note, reached ? "room's up - stopping" : "stopping");
                if (H.offSentMs == 0 || now - H.offSentMs > 60000UL)
                    snprintf(out.log, sizeof out.log, "DUAL helper heater %d off: %s", o + 1, reached ? "room up to temperature" : leadGone ? "lead heater stopped" : "master shut-off");
                return;
            }
            if (H.ph == DP_RUN) out.helperLevel = 1;
            unsigned left = (unsigned)((D_HELPER_MIN_MS - ranMs) / 60000UL) + 1;
            snprintf(out.msg, sizeof out.msg, "Room's there - heater %d (helper) only just lit, idles %u min more, then off", o + 1, left);
            snprintf(out.note, sizeof out.note, "room's up - off in %u min", left);
            return;
        }
        if (H.ph == DP_RUN) {
            int want = (!isnan(T) && T >= in.sp - in.ease) ? (leadLevel >= 1 ? leadLevel : 1) : 6;
            if (want != H.level && (!s.lastLvlMs || now - s.lastLvlMs >= 90000UL)) { out.helperLevel = (int8_t)want; s.lastLvlMs = now; }
        }
        snprintf(out.msg, sizeof out.msg, H.ph == DP_RUN ? "Heater %d helping - shuts off when the room is %s" : "Heater %d (helper) lighting", o + 1,
                 c.offAt > 0.05f ? "just under the setpoint" : "at the setpoint");
        return;
    }

    if (!leadOn) return;
    // power up as needed: the lead has been flat out 20 min and the room is still `ease` (5 F) or more
    // below - one heater isn't keeping up (bitter night, door open): call the other one in
    if (L.ph == DP_RUN && L.level >= 6) { if (!s.fullSinceMs) s.fullSinceMs = now; } else s.fullSinceMs = 0;
    if (!s.want && !s.done && c.on && !isnan(T) && T <= in.sp - in.ease && s.fullSinceMs && now - s.fullSinceMs >= D_RECALL_MS &&
        dUsable(in, o) && H.st == 'O') {
        s.want = true; s.stay = true; s.lowSinceMs = 0; s.lowLostMs = 0;
        snprintf(out.log, sizeof out.log, "DUAL lead flat out 20 min, room still %.1f C below - calling heater %d", in.sp - T, o + 1);
    }
    if (!s.want || s.done) return;
    // still worth it?
    if (isnan(T) || T > in.sp - (s.stay ? 0.5f * in.ease : in.ease) || !c.on) {
        s.want = false; s.stay = false;
        if (H.st == 'O') snprintf(out.log, sizeof out.log, "DUAL helper not needed after all (room %.1f C)", isnan(T) ? 0.f : T);
        return;
    }
    if (!dUsable(in, o)) return;
    if (H.st != 'O') return;                                    // cooling from an earlier run: wait
    uint32_t offFor = in.offSinceMs[o] ? now - in.offSinceMs[o] : 0xFFFFFFFFUL;
    if (offFor < (uint32_t)in.minOffMin * 60000UL) {
        snprintf(out.msg, sizeof out.msg, "Heater %d helps after its rest (%u min)", o + 1, (unsigned)(((uint32_t)in.minOffMin * 60000UL - offFor) / 60000UL) + 1);
        return;
    }
    if (in.noStart) return;
    if (in.noNewStart) { snprintf(out.msg, sizeof out.msg, "Heater %d would help - battery low, no new starts", o + 1); return; }   // v1.5.0
    if (s.helperStarts >= 2) { snprintf(out.msg, sizeof out.msg, "Helper started twice this hour - not again"); return; }
    if (H.onSentMs && now - H.onSentMs < 60000UL) return;      // just asked
    out.helperCmd = DC_ON;
    if (dBusy(L, now)) snprintf(out.msg, sizeof out.msg, "Heater %d helps once heater %d is lit and at 100\xC2\xB0" "C", o + 1, p + 1);
    else snprintf(out.msg, sizeof out.msg, "Starting heater %d to help", o + 1);
}

// The helper's start actually went out (the gate sent it).
static inline void dualHelperSent(DualState &s) { s.helping = true; s.helperStarts++; }
