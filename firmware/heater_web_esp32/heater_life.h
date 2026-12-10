// ============================================================================
//  HEATER LIFE - v2.2. One answer to "what is this heater doing right now?",
//  worked out in ONE place and read by everything else: the glow plug gate,
//  the level buttons, the thermostat's helper, the START lock, the page.
//
//  Before 2.2 each of those asked the question its own way (phase RUN here,
//  chamber over 100 C there, ON sent in the last 20 s / 45 s somewhere else).
//  The gaps between those answers were where the Nov 20 bugs lived: a level
//  sent before heater 2 would take it, and the helper plan wiped in the second
//  between "ON sent" and the heater showing RUN.
//
//  Pure logic, no Arduino calls - runs in the PC tests as it is.
// ============================================================================
#pragma once
#include <stdint.h>
#include <string.h>
#include <math.h>

// Phases, same names as the Nano's
enum DPhase : uint8_t { DP_UNK, DP_IDLE, DP_START, DP_FAN, DP_PREHEAT, DP_IGNITION, DP_RUN, DP_SHUTDOWN, DP_CLEARING,
                        DP_PURGE, DP_COOL, DP_FAULT };

static inline DPhase dPhaseFromName(const char *p) {
    static const char *N[] = { "UNK", "IDLE", "START", "FAN", "PREHEAT", "IGNITION", "RUN", "SHUTDOWN", "CLEARING", "PURGE", "COOL", "FAULT" };
    for (uint8_t i = 0; i < 12; i++) if (!strcmp(p, N[i])) return (DPhase)i;
    return DP_UNK;
}

#define LF_HOT_C       100.0f     // burning AND the chamber this hot = ready (JR's rule: the other heater may fire,
                                  // and a level change will take)
#define LF_HOT_NOCH_MS  90000UL   // no chamber reading: burning this long counts as hot
#define LF_HOT_MAX_MS  300000UL   // and anything burning 5 min counts as hot, whatever the chamber says
#define LF_CMD_MS       20000UL   // after we send ON / OFF, it counts as on its way until it shows it

struct DView {                    // one heater, as the controller sees it right now
    bool     seen = false;        // has ever answered since boot (heater plugged in)
    bool     live = false;        // answering now
    char     st = 'U';            // 'O' off, 'R' run (start-up too), 'C' cooling, 'F' fault, 'U' unknown
    DPhase   ph = DP_UNK;
    bool     glow = false;
    uint8_t  level = 0;
    float    chamberC = NAN;
    uint32_t litMs = 0;           // when it reached phase RUN this run (0 = not lit)
    uint32_t onSentMs = 0, offSentMs = 0;   // last time we sent it ON / OFF (0 = never)
};

enum Life : uint8_t {
    LF_ABSENT,      // never answered since boot (not plugged in)
    LF_SILENT,      // answered before, not answering now
    LF_UNREADABLE,  // answering, but nothing we can read (e.g. heater 2's display in temp mode)
    LF_OFF,
    LF_FAULT,
    LF_ONSENT,      // ON sent, not showing RUN yet
    LF_STARTING,    // running: fan spinning up
    LF_LIGHTING,    // glow plug on (preheat / ignition, or a re-light)
    LF_WARMING,     // burning, glow plug off, chamber not hot yet
    LF_READY,       // burning and hot: takes level changes, the other heater may fire
    LF_OFFSENT,     // OFF sent, still showing RUN
    LF_BURNOFF,     // stopping: burning off the fuel in the chamber
    LF_CLEARING,    // stopping: glow plug clearing the chamber
    LF_COOLING      // stopping: fan cooling it down
};

static inline Life lifeOf(const DView &v, uint32_t now) {
    if (!v.seen) return LF_ABSENT;
    // commands in flight first (the heater hasn't caught up yet)
    if (v.onSentMs && now - v.onSentMs < LF_CMD_MS && (v.st == 'O' || v.st == 'F') && v.live) return LF_ONSENT;
    if (v.offSentMs && now - v.offSentMs < LF_CMD_MS && v.st == 'R' && v.live) return LF_OFFSENT;
    if (!v.live) return LF_SILENT;
    switch (v.st) {
        case 'O': return LF_OFF;
        case 'F': return LF_FAULT;
        case 'R':
            if (v.glow || v.ph == DP_PREHEAT || v.ph == DP_IGNITION) return LF_LIGHTING;
            if (v.ph == DP_RUN) {
                uint32_t lit = v.litMs ? now - v.litMs : 0;
                if (v.litMs && lit >= LF_HOT_MAX_MS) return LF_READY;
                if (!isnan(v.chamberC)) return v.chamberC >= LF_HOT_C ? LF_READY : LF_WARMING;
                return v.litMs && lit >= LF_HOT_NOCH_MS ? LF_READY : LF_WARMING;
            }
            return LF_STARTING;           // START / FAN (or a phase we don't know: treat as on its way)
        case 'C':
            if (v.ph == DP_SHUTDOWN) return LF_BURNOFF;
            if (v.glow || v.ph == DP_CLEARING) return LF_CLEARING;
            return LF_COOLING;
        default: return LF_UNREADABLE;
    }
}

// Running or cooling down (it isn't "off", whatever the thermostat does next)
static inline bool lifeActive(Life l) { return l >= LF_STARTING; }
// Asked to start, or already going and not on its way down: a level for it still means something
static inline bool lifeGoing(Life l) { return l >= LF_ONSENT && l <= LF_READY; }
// Burning (glow plug off): the thermostat's "lit"
static inline bool lifeLit(Life l) { return l == LF_WARMING || l == LF_READY; }
// Glow plug on, or about to be, or only just lit: the OTHER heater must wait (the glow plug gate)
static inline bool lifeBusy(Life l) {
    switch (l) {
        case LF_UNREADABLE: case LF_ONSENT: case LF_STARTING: case LF_LIGHTING: case LF_WARMING:
        case LF_OFFSENT: case LF_BURNOFF: case LF_CLEARING: return true;
        default: return false;
    }
}
// What it's busy with, for the page ("starts when heater 1 is done ...")
static inline const char *lifeWhy(Life l) {
    switch (l) {
        case LF_ONSENT: case LF_STARTING: return "starting";
        case LF_LIGHTING: return "lighting (glow plug)";
        case LF_WARMING: return "warming its chamber to 100\xC2\xB0" "C";
        case LF_OFFSENT: return "shutting down";
        case LF_BURNOFF: return "burning off fuel";
        case LF_CLEARING: return "clearing (glow plug)";
        case LF_SILENT: return "answering again (it went quiet while busy)";
        default: return "busy";
    }
}
// For the status JSON / logs
static inline const char *lifeName(Life l) {
    static const char *N[] = { "absent", "silent", "unreadable", "off", "fault", "on-sent", "starting", "lighting",
                               "warming", "ready", "off-sent", "burn-off", "clearing", "cooling" };
    return l <= LF_COOLING ? N[l] : "?";
}
