// ============================================================================
//  PER-HEATER STATE (v2.0) - everything the sketch keeps for each heater, plus
//  the per-heater history record. Lives in its own tab because the Arduino IDE
//  writes declarations for the sketch's functions near the top of the .ino,
//  before anything defined in the .ino itself - functions that take or return
//  these types only compile if the types come from a tab.
// ============================================================================
#pragma once
#include <Arduino.h>

// ---- one heater ----
#define FO_N 12                   // 12 x 10 s = 2 min of chamber samples while burning
#define HIST_N 240                // chamber graph: 240 x 15 s = 1 hour
#define HIST_MS 15000UL
struct Htr {
    // last status line from the bridge
    String state = "UNK", word = "0000", mode = "--", phase = "UNK";
    int level = 0, run = 0, pump = 0, glow = 0, chamber = -1, age = 999, poll = -1;
    int volts = 0, vage = 999, ecode = -1, slot = -1, missed = 0, ovr = 0;
    unsigned long lastLineMs = 0, unkSinceMs = 0;
    int chPend = -1;              // v2.0.1: a chamber reading that jumped - waiting for a second, new reading to back it up
    String pendSt; int pendLv = -1;   // v2.0.1: a state / level change seen once - waiting for the next line
    String pendPh; int pendGl = -1;   // v2.1.2: ...and phase / glow plug flag the same way
    unsigned long relightMs = 0;      // v2.1.2: when a re-light (glow back on while burning) was first seen
    uint8_t lvT = 0;                  // v2.1.3: level asked for from the page / app (0 = none), held until it's ready
    int8_t  autoT = -1;               // v2.2.1: level the thermostat / helper wants (-1 = none)
    bool    stepPend = false;         // v2.2.1: one press out, waiting for the heater to show the new level
    int8_t  stepFrom = 0;             //         level when that press went out
    uint8_t stepMiss = 0;             //         presses in a row it didn't answer
    unsigned long stepMs = 0, stepNextMs = 0;
    unsigned long unreadMs = 0;       // v2.2.1: last unreadable status line (even one the 20 s ride-through hides)
    char    solid = 0;                //         last state that wasn't UNK ('O' 'R' 'C' 'F')
    bool    stopFromRun = false;      //         it's been stopping / stopped since it was last burning
    bool    offSkip = false;          //         its OFF came straight from burning (no purge in between)
    char    trusted = 0;              //         stChar() after the last status line
    bool seen = false;            // has answered since boot (it's plugged in)
    // stats (saved)
    uint32_t totRunS = 0, starts = 0, todayRunS = 0; int lastLightS = -1;
    bool statsDirty = false; unsigned long lastSaveMs = 0;
    unsigned long runStartMs = 0, offSinceMs = 0, lastOffCmdMs = 0, lastOnCmdMs = 0, litAtMs = 0;
    bool lightPending = false, runFromOff = false, stopByOther = false;
    // alert watchers
    unsigned long pumpSinceMs = 0, ignSinceMs = 0, lastLevelDownMs = 0, flameMs = 0, foLastMs = 0;
    float pumpStartC = NAN; String flameTxt;
    float foBuf[FO_N]; uint8_t foCount = 0, foHead = 0;
    String alertTxt, alertLvl, alertTag;
    String hideTag;                   // v1.3.6: alert tapped away on the screen (until it changes)
    // the thermostat's / helper's level sends (30 s apart), and "that level change was us" (no ACK in the log)
    unsigned long autoEchoUntil = 0;
    // chamber graph
    int16_t histC[HIST_N]; char histS[HIST_N];
    char histL[HIST_N];           // v2.1.1: power level ('0' = not lit), same 15 s steps
};

// v2.0: run time + starts per heater per day, next to the combined history
struct SplitRec { uint32_t day; uint32_t runS[2]; uint16_t starts[2]; };

// v2.1.1: chamber + level per heater per day (saved, /hist_c.bin), for the app's history graphs
#define CH_NONE_HI INT16_MIN      // cMax not set yet
#define CH_NONE_LO INT16_MAX      // cMin not set yet
struct ChamRec {
    uint32_t day;
    uint32_t litS[2];             // seconds lit (phase RUN) with a chamber reading
    uint32_t cSum[2];             // chamber C x seconds while lit -> average
    uint32_t lvlSum[2];           // level x seconds while lit -> average level
    int16_t  cMax[2], cMin[2];    // hottest / coolest while lit, C (coolest only once it's been lit 10 min)
};

// v2.1.1: the last 24 h, one sample a minute (RAM only - starts over after a restart)
#define DAY_N 1440
