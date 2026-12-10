#pragma once
#include <Arduino.h>
enum HState : uint8_t { ST_UNK, ST_OFF, ST_RUN, ST_COOL, ST_FAULT };

// v2.0: the per-bus types live here (not in the .ino) because the Arduino IDE writes declarations for
// the sketch's functions near the top of the .ino - functions that take these types only compile if
// the types come from a tab.
#define NGAP 8                      // display gaps remembered per bus (slot window)
#define MAX_W 40                    // a 16-bit frame is 32 widths
struct Rx {
    uint16_t cap[MAX_W]; uint8_t capN;
    uint16_t capIdleMs;             // how long the wire sat idle (HIGH) before this frame
    uint16_t rdy[MAX_W]; uint8_t rdyN;
    uint16_t rdyIdleMs;
    bool     rdyFull;
    unsigned long lastEdgeUs, rdyEndUs;
    uint8_t  overruns;
    uint8_t  capGl, rdyGl;          // v2.0.1: edges closer than 1 ms (spikes) seen inside this frame
    unsigned long prevEdgeUs;       // v2.1: the edge before the last one (a spike undoes back to it)
    bool     lastAdded;             // v2.1: the last edge put a width into cap[]
};

enum Phase : uint8_t { P_UNK, P_IDLE, P_START, P_FAN, P_PREHEAT, P_IGNITION, P_RUN, P_SHUTDOWN, P_CLEARING, P_PURGE, P_COOL, P_FAULT };

struct Bus {
    HState   state = ST_UNK;
    uint8_t  level = 0;
    bool     run = false, pump = false, glow = false;
    uint16_t word = 0;
    int      chamberRaw = -1;
    unsigned long chamberMs = 0, lastReplyMs = 0;
    uint8_t  volts = 0; unsigned long voltsMs = 0;
    int8_t   ecode = -1;
    // FAULT / UNK need two in a row
    HState   oddState = ST_OFF; uint8_t oddCount = 0;
    // v2.1: status words with a low byte we have no name for (start-up / shut-down codes)
    uint16_t oddWord = 0; uint8_t oddWordN = 0;
    uint16_t seenOdd[6]; uint8_t seenOddN = 0;
    // bus mode
    bool     piggyback = false;
    unsigned long lastLcdMs = 0;
    bool     everReplied = false;
    // commands
    uint8_t  cmdMask = 0; unsigned long cmdQueuedMs = 0;
    int8_t   targetLevel = -1; uint8_t levelSteps = 0;
    unsigned long powerSentMs = 0;      // last POWER frame we sent
    bool     powerFromOff = false;      // ...and it was a start
    // chamber poll / standalone
    unsigned long lastChamberReqMs = 0, lastHbMs = 0;
    bool     nextIsChamber = false;
    // tx
    unsigned long lastTxMs = 0;
    bool     ownReplyPending = false;
    bool     injected = false;          // we put a frame into this display cycle (its gap isn't a clean measurement)
    bool     afterReply = false;        // the last frame on this wire was the heater answering its display
    // slot window
    uint16_t gaps[NGAP]; uint8_t gapN = 0, gapI = 0;
    uint16_t missed = 0;
    // misc
    unsigned long lastStatusMs = 0;
    uint8_t  seenReq[32];
    int16_t  reqToReport = -1;
    // v2.0.1 diagnostics
    uint16_t pageWord = 0;              // last 0x5xxx answer (the display's 0x54 page) - not a status
    uint16_t txDelayMs = 0;             // TXDELAY: wait this long after the heater's reply before sending (0 = asap)
    bool     slotPend = false;          // a delayed slot is waiting
    unsigned long slotPendUs = 0;       // ...counted from this reply end
    int16_t  lastLateMs = -1;           // how late (ms after the reply) our last frame started
    // v2.0.2 overlay: when the display leaves no room for a frame of our own, we add our
    // command's bits to the display's own request while it goes out (low wins on this wire)
    uint8_t  ovlMode = 0;               // 0 auto, 1 always, 2 never
    uint16_t ig[NGAP];                  // quiet time after each heater reply, short ones too (0 = chained)
    uint8_t  igN = 0, igI = 0;
    uint16_t ovlSent = 0, ovlSkip = 0, ovlBad = 0;
    uint8_t  lastKind = 0;              // last frame on this wire: 1 display (or our overlay), 2 heater
};
