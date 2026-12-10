/*
 * ============================================================================
 *  SHEDLYNK NANO v1.1  =  HEATER BUS BRIDGE v2.1.1   (Nov 25 2026)
 *  Runs on BOTH units: the old WROOM controller and the ShedlYnk S3 screen.
 * ============================================================================
 *  Why: with both OEM displays unplugged the Nano talks to both heaters itself
 *  (standalone on both wires). That was never tested with two heaters, and it
 *  threw garbled words (first byte chopped, second byte fine: 6C42 / 8942 / 9142),
 *  unknown-state blips, and once a false "both glow plugs" alarm.
 *  v2.1.1 (Nov 25):
 *   - GUARD BYTES. With the heaters off (displays asleep, Nano polling them itself) the
 *     start of each line to ShedlYnk got stepped on: the S3 missed the first 1-3 bits
 *     and read the first ~6 characters as junk (63,000 junk lines one night). After
 *     "GUARD 1" every line starts with two 0xFF bytes - only their start bit is low,
 *     so a hit there is absorbed and the real line starts on a clean edge. ShedlYnk
 *     1.3.8+ asks for it and drops them; it is OFF at power-up so the old unit (which
 *     would read 0xFF as junk) is unaffected. Replies "ACK GUARD 1" / "ACK GUARD 0".
 *   - Status lines say bridge 21 (was 20).
 *  v2.1.0:
 *   - TAKE TURNS. Standalone on both wires: never start a frame on one wire while
 *     the other wire is mid-frame or its heater is about to answer us. The two
 *     conversations now interleave instead of overlapping.
 *   - SPIKE FILTER. An edge pair closer than 1 ms is thrown away as a whole and the
 *     pulse it landed in keeps its real length. (v2.0.2 dropped the second edge but
 *     kept the first, so one spike cut a pulse in two and scrambled the byte.)
 *   - START-UP CODES. Status words 9xxx whose low byte has no name (seen: 955D,
 *     9142, 9242, 9281, 9282 starting, 9600 shutting down) no longer read as UNK.
 *     The heater keeps its RUN / COOL state and level; once the same word comes
 *     twice in a row its fan / pump / glow bits are used. Each new one is reported
 *     once as "EVT CODE 9282" so we can learn them.
 *   - Banner "HEATER BRIDGE v2.1.0 ..." (both controllers read the bridge version
 *     from it); the status line still says bridge 20.
 *  Flash: board "Arduino Nano", processor "ATmega328P" (or "Old Bootloader").
 *  ShedlYnk unit: flash ShedlYnk 1.3.8 FIRST (it understands the guard), then this.
 *  Old unit: pull the RX jumper from the ESP32 while flashing. S3 unit: pull the
 *  UART plug off the S3 while flashing.
 * ============================================================================
 */
/*
 * ============================================================================
 *  SHED MASTER - NANO BUS BRIDGE v1.0  (Nov 22 2026)  for the ESP32-S3 LCD unit
 * ============================================================================
 *  This is heater bridge v2.0.2 (the one running both heaters on the old unit).
 *  NOTHING in the blue-wire code changed - same timing, same overlay, same
 *  status lines, and the status line still says bridge "20" so the controller
 *  code reads it the same way.
 *  The only changes, all on the serial side:
 *   - The S3 prints boot text out of its TXD pin on every reset. A line that is
 *     too long for a command is now thrown away whole (v2.0.2 kept its first 27
 *     characters), and bytes that aren't plain text are dropped.
 *   - Boot banner says SHED MASTER NANO v1.0.
 *  Wiring on this unit: Nano TX1 -> divider -> S3 RXD (IO44), Nano RX0 <- S3 TXD
 *  (IO43), 5V pin + GND from the buck. Heater 1 blue -> D2, heater 2 blue -> D3,
 *  both blacks -> GND. Pull the UART plug off the S3 while flashing the Nano.
 *  Board "Arduino Nano", Processor "ATmega328P" (try "Old Bootloader" if it
 *  says "not in sync").
 *  Everything below this box is the v2.0.2 header, kept for the protocol notes.
 * ============================================================================
 */
/*
 * ============================================================================
 *  HEATER BUS BRIDGE  -  Arduino Nano / Uno  -  v2.0.2  (Nov 18 2026)  TWO HEATERS
 * ============================================================================
 *  v2.0.2  OVERLAY - for a display that leaves no room on the wire
 *   Heater 2's display (the one with the clock) never goes quiet: switched off it asks
 *   for the chamber temperature (0x50) back to back, running it sends 0x59 and then
 *   right away 0x50 / 0x54, then only ~300 ms of quiet. Our frame plus the heater's
 *   answer needs ~380 ms, so every injected command collided.
 *   Low wins on this wire, and our commands are the display's own requests plus bits:
 *       POWER 0x5D covers 0x50, 0x54 and 0x59      UP 0x5C covers 0x50 and 0x54
 *       DOWN 0x5B covers 0x50 and 0x59
 *   So the Nano follows the display's frame pulse by pulse and pulls the extra bits
 *   low - the heater reads our command, no extra frame, no collision. It reads each
 *   display bit before it adds one, and it only changes a frame when every display
 *   byte still possible fits inside the command (an UP can never come out as POWER);
 *   otherwise it leaves that frame alone and tries the next one.
 *   AUTO (default): used on a heater whose display left less than 420 ms quiet after
 *   a reply in any of the last 8 cycles. Heater 1's display (654 ms) keeps the v2.0
 *   piggyback slot. OVL ON | OFF | AUTO (with H2 prefix) forces it, GAPS shows it.
 *   While overlay is in use we don't inject chamber requests on that heater (that
 *   display asks for the chamber temperature itself).
 * ----------------------------------------------------------------------------
 *  v2.0.1  (diagnostics build for the heater 2 capture - everything else = v2.0)
 *   - RAW ON lines now carry timing: R2,LCD,59,t=<ms>,i=<idle ms before it>,g=<spikes>
 *     and R2,HTR,93BD,t=<ms>,g=<spikes>. g = edges under 1 ms inside the frame.
 *   - RAW ON also prints frames that didn't decode: R2,JUNK,n=..,t=..,i=..,g=..,w=<widths 0.1 ms>
 *     and every frame we send: R2,TX,5D,t=<ms>,late=<ms after the heater's reply>.
 *   - 0x5xxx answers (the display's 0x54 page) are no longer read as a status word
 *     (that was the RUN->UNK flapping on heater 2).
 *   - TXDELAY n (H2 TXDELAY n): wait n ms after the heater's reply before sending (0-300,
 *     default 0 = as soon as the reply is done, like v2.0). Experiment knob, not saved.
 *   - GAPS: prints the measured display gaps per heater (R,GAPS1 ... / R,GAPS2 ...).
 *   (all the new lines start with R, / R2, so an ESP32 on v2.0 just ignores them)
 *  The Nano sits on the blue wire of up to two heaters and does the timing-
 *  critical bus work for both. The ESP32 (or a PC / Serial Monitor) talks to
 *  it in plain text at 115200.
 *
 *    heater 1 blue wire -> D2      heater 2 blue wire -> D3
 *    (D2 and D3 are the Nano's only two hardware-interrupt pins)
 *
 *  v2.0
 *   - L LED (D13): a dim, slow breathing pulse instead of a flash on every reply.
 *     Breathes every 4 s with both heaters off, every 2 s with either one running
 *     or cooling, a short brighter blip when a command goes out, and a faint tick
 *     every 2 s if neither heater is answering. L_LED_MAX sets how bright (0 = off).
 *     Timer2 does the dimming (~244 Hz, its pins stay untouched - D3 is heater 2).
 *   - TWO BUSES. Each heater gets its own decoder, its own piggyback / standalone
 *     detection, its own command queue and chamber poll. Heater 2 not plugged in
 *     yet? Bus 2 just reports "no reply" and drops to a slow probe.
 *   - NO ERRORS ON EITHER OEM DISPLAY. A command (or chamber poll) for a heater
 *     is only ever sent in that heater's own quiet gap, right after it answers
 *     its display - same rule as v1.2. Two displays run on their own clocks, so
 *     now and then both gaps open at once; the Nano can only send on one wire at
 *     a time, so the other one waits for its next gap (about a second later).
 *     The Nano measures each display's gap and never starts a frame so late that
 *     it could still be on the wire when that display's next heartbeat comes.
 *   - Frames are double-buffered in the interrupt, so while the Nano is sending
 *     on one wire it still catches everything on the other.
 *   - GLOW PLUG INTERLOCK (backup - the ESP32 does the real staging): ON for one
 *     heater is refused while the other one has its glow plug on or is starting
 *     up / shutting down ("ERR2 ON held - heater 1 glow plug busy"). OFF is never
 *     blocked here.
 *   - Heater 1 talks exactly like v1.2 ("S,...", "EVT ...", "ACK ...") so an ESP32
 *     still on v1.9.5 keeps working with heater 1. Heater 2 lines carry a 2:
 *     "S2,...", "EVT2 ...", "ACK2 ...", "ERR2 ...", "MODE2 ...", "REQ2 ...".
 *   - Status lines have 4 more fields on the end (old ESP32s ignore them):
 *     bridge version (20), slot window ms, missed slots, frame overruns.
 *
 *  v1.2 / v1.1 notes (still true for each bus)
 *   - Status low byte: 0x3F cooling, 0xBA..0xBF running (level = 0xC0 - low),
 *     0xE0+ standby with low = 0xFF - supply volts. Phases from fan/pump/glow:
 *     running START FAN PREHEAT IGNITION RUN, cooling SHUTDOWN CLEARING PURGE COOL.
 *   - FAULT for 0x7xxx words (2 in a row), tentative E-code ((~low)&0x3F)-1.
 *   - ON works from OFF and FAULT (clears the fault), OFF only from RUN.
 *   - Chamber poll: in piggyback the Nano asks for page 0x50 every CHAMBER_POLL_S
 *     while RUN/COOL, in the same quiet gap. A command that can't find a gap in
 *     15 s is dropped ("ERR command expired").
 *   - Listens 2.5 s after power-up before deciding standalone.
 *
 *  PROTOCOL (bench-proven Oct 23 2026)
 *    frame: 30 ms LOW start, then bits of HIGH gap + LOW pulse = 12.05 ms,
 *           LOW 8 ms = 1, LOW 4 ms = 0. Open drain only (pull low or let go).
 *    display -> heater 8 bits, heater -> display 16 bits, about once a second.
 *    0x59 heartbeat, 0x50 chamber page. POWER 0x5D  DOWN 0x5B  UP 0x5C.
 *    status word 9 | flags (active LOW: bit3 fan, bit2 pump, bit0 glow) | low byte
 *    chamber word 0xB + 12-bit raw count.  fault words 7 | flags | low byte.
 *
 *  WIRING  heater 1 plug BLUE -> D2, BLACK -> GND.   heater 2 plug BLUE -> D3, BLACK -> GND.
 *          RED (heater 5 V/12 V) on either plug: leave alone, never to the Nano.
 *          Nano 5V/GND from the ESP32 board. Nano TX -> divider -> ESP32 GPIO4,
 *          Nano RX <- ESP32 GPIO17. Pull the RX jumper while flashing the Nano.
 *
 *  SERIAL (115200, newline terminated, any case)
 *    in:  [H1 |H2 ]ON | OFF | UP | DOWN | LEVEL n      (no prefix = heater 1)
 *         CHAMBER n (both) | STATUS | PING | RAW ON|OFF
 *    out: S,<state>,<level>,<run>,<pump>,<glow>,<word>,<mode>,<chamber_raw>,<age_s>,<poll_s>,
 *           <volts>,<volts_age_s>,<phase>,<ecode>,<bridge 20>,<slot_ms>,<missed>,<overruns>
 *         (heater 2: S2,...)   state = OFF|RUN|COOL|FAULT|UNK   mode = PB | SA
 *         ACK[2] ... | ERR[2] ... | EVT[2] old->new | REQ[2] xx -> yyyy | MODE[2] PB|SA | PONG
 *         R,LCD,xx / R,HTR,yyyy (R2,...) when RAW ON
 * ============================================================================
 */

#include "bridge_types.h"

// ---------------- CONFIG ----------------
#define CHAMBER_POLL_S   5     // piggyback: ask for chamber every N s while RUN/COOL (0 = never)
#define L_LED_MAX       20     // the "L" LED (D13): brightness cap 0-255 (0 = off). ~20 = a dim glow.
                               // (the red ON LED is wired straight to 5V - no code can dim it; tape it)
// ----------------------------------------

#define NBUS       2
const uint8_t BUS_PIN[NBUS] = { 2, 3 };
#define LED_PIN    13

// ---- RX timing (what we accept) ----
#define BIT_0_MIN   2500
#define BIT_0_MAX   5500
#define BIT_1_MIN   6500
#define BIT_1_MAX   9500
#define FRAME_GAP   12000UL

// ---- TX timing ----
#define RF_START_LOW_US   30000UL
#define RF_BIT_PERIOD_US  12050UL
#define RF_LONG_US         8000UL
#define RF_SHORT_US        4000UL

// ---- bytes ----
#define B_HEARTBEAT 0x59
#define B_CHAMBER   0x50
#define M_POWER     0x04   // 0x5D
#define M_DOWN      0x02   // 0x5B
#define M_UP        0x05   // 0x5C

// ---- v2.0.2 overlay timing (inside one display bit, from its rising edge) ----
#define OVL_NEED_MS      420U    // quiet time a full frame + answer needs; less than this -> overlay
#define OVL_SENSE1_US   4600UL   // a display '1' pulls low at ~4.05 ms - decide after this (our 1 = 7.4 ms low)
#define OVL_SENSE0_US   8400UL   // a display '0' pulls low at ~8.05 ms
#define OVL_REL_US     11800UL   // we let go just before the display's bit ends (~12.05 ms)
#define OVL_BITEND_US  13600UL   // the bit has to be over by now

// ---- timing ----
#define BOOT_LISTEN_MS     2500UL   // listen for an OEM display before heartbeating
#define LCD_TIMEOUT_MS     3000UL   // no display frame this long -> standalone
#define OWN_REPLY_MS        600UL   // stop waiting for the reply to our frame
#define CHAMBER_STALE_MS  15000UL
#define STATUS_MIN_MS       900UL
#define STATUS_MAX_MS      1500UL
#define MAX_LEVEL_STEPS       8
#define CMD_EXPIRE_MS     15000UL   // drop a command that never found a slot (v1.2: 8 s - two buses share the Nano now)
#define LIVE_MS            5000UL   // a heater that answered this recently is "there"
#define START_BUSY_MS     20000UL   // after we send POWER to a heater that's OFF, treat it as starting this long
#define PROBE_MS          10000UL   // standalone bus that has never answered: heartbeat this often
#define SA_MAX_MS          1300UL   // standalone heartbeat: never later than this (normally every 1000 ms)

// ---- piggyback slot window ----
// After a heater answers its display the wire is quiet for ~650 ms. One injected
// frame (~130 ms) plus the heater's answer (~225 ms) needs ~360 ms of it, so the
// frame has to START within (gap - 360 - margin) of the reply ending.
#define SLOT_USE_MS         360UL
#define SLOT_MARGIN_MS      110UL
#define SLOT_DEFAULT_MS     150UL   // until the gap has been measured
#define SLOT_MIN_MS          40UL
#define SLOT_MAX_MS         260UL

// v2.1.1: every line to the controller goes out through Out. With guardOn, each line starts with
// two 0xFF bytes (start bit low, everything else high) that soak up a hit on the line's first edge.
bool guardOn = false;
class GuardOut : public Print {
    bool bol = true;                // at the beginning of a line
public:
    size_t write(uint8_t c) override {
        if (bol && guardOn && c != '\r' && c != '\n') { Serial.write((uint8_t)0xFF); Serial.write((uint8_t)0xFF); }
        bol = c == '\n';
        return Serial.write(c);
    }
};
GuardOut Out;

// ============================================================================
// RX capture: one pin-change ISR per bus records edge-to-edge widths. A finished
// frame is copied to a "ready" buffer so the next one can be caught while the
// main loop is busy (sending on the other wire, for instance).
// ============================================================================
volatile Rx rx[NBUS];

static inline void pushFrame(uint8_t b, unsigned long endUs) {   // interrupts off
    volatile Rx &r = rx[b];
    if (!r.rdyFull) {
        for (uint8_t i = 0; i < r.capN; i++) r.rdy[i] = r.cap[i];
        r.rdyN = r.capN; r.rdyEndUs = endUs; r.rdyIdleMs = r.capIdleMs; r.rdyGl = r.capGl; r.rdyFull = true;
    } else if (r.overruns < 255) r.overruns++;
    r.capN = 0; r.capIdleMs = 0; r.capGl = 0;
}

static inline void rxEdge(uint8_t b, bool nowLow) {
    volatile Rx &r = rx[b];
    unsigned long now = micros();
    unsigned long prev = r.lastEdgeUs;
    unsigned long w = now - prev;
    if (w < 1000) {                                   // v2.1: a spike - this edge and the one before it cancel out
        if (r.capGl < 255) r.capGl++;
        if (r.lastAdded && r.capN > 0) r.capN--;      // take back the width the spike's first edge cut off
        r.lastEdgeUs = r.prevEdgeUs;                  // ...and carry on as if neither edge happened
        r.lastAdded = false;
        return;
    }
    r.prevEdgeUs = prev; r.lastEdgeUs = now; r.lastAdded = false;
    if (w > FRAME_GAP) {
        if (r.capN > 0) pushFrame(b, prev);
        if (nowLow) r.capIdleMs = w > 65000000UL ? 65000 : (uint16_t)(w / 1000);   // idle HIGH just ended: a frame starts
        return;
    }
    if (r.capN < MAX_W) { r.cap[r.capN++] = (uint16_t)w; r.lastAdded = true; }
}
void isr0() { rxEdge(0, !(PIND & _BV(PD2))); }
void isr1() { rxEdge(1, !(PIND & _BV(PD3))); }

void enableRX(uint8_t b) {
    pinMode(BUS_PIN[b], INPUT_PULLUP);
    delayMicroseconds(100);
    noInterrupts();
    rx[b].capN = 0; rx[b].capIdleMs = 0; rx[b].capGl = 0;
    rx[b].lastEdgeUs = micros(); rx[b].prevEdgeUs = rx[b].lastEdgeUs; rx[b].lastAdded = false;
    interrupts();
    attachInterrupt(digitalPinToInterrupt(BUS_PIN[b]), b ? isr1 : isr0, CHANGE);
}
void disableRX(uint8_t b) { detachInterrupt(digitalPinToInterrupt(BUS_PIN[b])); }

// ============================================================================
// Per-heater state
// ============================================================================

Bus B[NBUS];

uint8_t chamberPollS = CHAMBER_POLL_S;
volatile uint8_t ledDuty = 0;       // L LED (see ledTick)
unsigned long cmdFlashMs = 0;       // last command frame sent (L LED blip)
bool    rawEcho = false;
uint8_t rawGl = 0; unsigned long rawEndUs = 0; uint16_t rawIdle = 0; uint16_t rawLat10 = 0;   // v2.0.1: the frame being handled
int16_t txLate = -1;                // v2.0.1: lateness of the frame about to be sent (-1 = standalone)

void printRawMeta(bool lcd) {       // v2.0.1: ",t=..,i=..,g=.." after a RAW line
    Out.print(F(",t=")); Out.print(rawEndUs / 1000UL);
    if (lcd) { Out.print(F(",i=")); Out.print(rawIdle); if (rawLat10) { Out.print(F(",r=")); Out.print(rawLat10); } }
    Out.print(F(",g=")); Out.println(rawGl);
}

// ---- output helpers: heater 1 prints exactly like v1.2, heater 2 adds a "2" ----
void tag(uint8_t b, const __FlashStringHelper *w) { Out.print(w); if (b) Out.print('2'); Out.print(' '); }
void printHex2(uint8_t x) { if (x < 0x10) Out.print('0'); Out.print(x, HEX); }

const char *stateName(HState s) {
    switch (s) {
        case ST_OFF:   return "OFF";
        case ST_RUN:   return "RUN";
        case ST_COOL:  return "COOL";
        case ST_FAULT: return "FAULT";
        default:       return "UNK";
    }
}

Phase phaseOf(const Bus &h) {
    bool f = h.run, p = h.pump, g = h.glow;
    switch (h.state) {
        case ST_OFF:   return P_IDLE;
        case ST_FAULT: return P_FAULT;
        case ST_RUN:
            if (!f && !p && !g) return P_START;
            if ( f && !p && !g) return P_FAN;
            if ( f && !p &&  g) return P_PREHEAT;
            if ( p &&  g)       return P_IGNITION;
            return P_RUN;
        case ST_COOL:
            if (p) return P_SHUTDOWN;
            if (g) return P_CLEARING;
            if (f) return P_PURGE;
            return P_COOL;
        default:       return P_UNK;
    }
}
const __FlashStringHelper *phaseName(Phase p) {
    switch (p) {
        case P_IDLE: return F("IDLE");         case P_START: return F("START");
        case P_FAN: return F("FAN");           case P_PREHEAT: return F("PREHEAT");
        case P_IGNITION: return F("IGNITION"); case P_RUN: return F("RUN");
        case P_SHUTDOWN: return F("SHUTDOWN"); case P_CLEARING: return F("CLEARING");
        case P_PURGE: return F("PURGE");       case P_COOL: return F("COOL");
        case P_FAULT: return F("FAULT");       default: return F("UNK");
    }
}

bool live(const Bus &h) { return h.lastReplyMs && millis() - h.lastReplyMs < LIVE_MS; }

// The other heater's glow plug is on, or it's about to be: starting up (start, fan,
// preheat, ignition), shutting down (fuel burn-off, then the glow plug clears the
// chamber), or we just sent it a start it hasn't shown yet.
bool glowBusy(uint8_t b) {
    const Bus &h = B[b];
    if (h.cmdMask == M_POWER && (h.state == ST_OFF || h.state == ST_FAULT)) return true;   // start queued here
    if (h.powerFromOff && millis() - h.powerSentMs < START_BUSY_MS && (h.state == ST_OFF || h.state == ST_FAULT)) return true;
    if (!live(h)) return false;                          // not plugged in / not answering: no glow plug to worry about
    if (h.glow) return true;
    Phase p = phaseOf(h);
    return p == P_START || p == P_FAN || p == P_PREHEAT || p == P_IGNITION || p == P_SHUTDOWN || p == P_CLEARING;
}

void queueCmd(uint8_t b, uint8_t m) { B[b].cmdMask = m; B[b].cmdQueuedMs = millis(); }

// Pulses arrive as (HIGH gap, LOW pulse) pairs; the real bit is the LOW pulse
// (odd index). Returns 8 or 16 for a good frame, 0 for junk.
uint8_t decodeFrame(const uint16_t *w, uint8_t cnt, uint16_t &word) {
    uint8_t bits[MAX_W]; uint8_t n = 0;
    for (uint8_t i = 0; i < cnt && n < MAX_W; i++) {
        uint16_t x = w[i];
        if      (x >= BIT_0_MIN && x <= BIT_0_MAX) bits[n++] = 0;
        else if (x >= BIT_1_MIN && x <= BIT_1_MAX) bits[n++] = 1;
    }
    uint8_t real = n / 2;
    if (real != 8 && real != 16) return 0;
    word = 0;
    for (uint8_t i = 0; i < real; i++) word = (word << 1) | bits[2 * i + 1];
    return real;
}

bool setState(uint8_t b, HState ns, uint16_t w) {
    Bus &h = B[b];
    if (ns == ST_FAULT || ns == ST_UNK) {
        if (h.oddState != ns) { h.oddState = ns; h.oddCount = 0; }
        if (++h.oddCount < 2) return false;
    } else { h.oddState = ST_OFF; h.oddCount = 0; }
    if (ns != h.state) {
        tag(b, F("EVT")); Out.print(stateName(h.state));
        Out.print(F("->")); Out.print(stateName(ns));
        if (ns == ST_FAULT || ns == ST_UNK) { Out.print(F(" word ")); Out.print(w, HEX); }
        Out.println();
        h.state = ns;
    }
    return true;
}

void handleHeaterWord(uint8_t b, uint16_t w) {
    Bus &h = B[b];
    h.lastReplyMs = millis(); h.everReplied = true;
    uint8_t top = w >> 12;
    if (top == 0xB) { h.chamberRaw = w & 0x0FFF; h.chamberMs = millis(); return; }
    if (top == 0x5) { h.pageWord = w; return; }        // v2.0.1: answer to the display's 0x54 page, not a status

    uint8_t flags = (w >> 8) & 0x0F;
    uint8_t lo    =  w       & 0xFF;
    HState ns = ST_UNK;
    if (top == 0x9) {
        if      (lo >= 0xE0)               ns = ST_OFF;
        else if (lo >= 0xBA && lo <= 0xBF) ns = ST_RUN;
        else if ((lo & 0xF0) == 0x30)      ns = ST_COOL;
    } else if (top == 0x7) ns = ST_FAULT;

    // v2.1: a status word with a low byte we have no name for, while it's running or cooling down:
    // a start-up / shut-down code, not a reason to call the heater unreadable. Keep the state and the
    // level; use its fan / pump / glow bits only once the same word has come twice in a row.
    if (top == 0x9 && ns == ST_UNK && (h.state == ST_RUN || h.state == ST_COOL)) {
        h.oddState = ST_OFF; h.oddCount = 0;
        if (w == h.oddWord) { if (h.oddWordN < 255) h.oddWordN++; } else { h.oddWord = w; h.oddWordN = 1; }
        bool seen = false;
        for (uint8_t i = 0; i < h.seenOddN; i++) if (h.seenOdd[i] == w) seen = true;
        if (!seen && h.seenOddN < 6) { h.seenOdd[h.seenOddN++] = w; tag(b, F("EVT")); Out.print(F("CODE ")); Out.println(w, HEX); }
        if (h.oddWordN >= 2) {
            h.word = w;
            h.run  = !(flags & 0x08);
            h.pump = !(flags & 0x04);
            h.glow = !(flags & 0x01);
        }
        return;
    }
    h.oddWordN = 0;

    if (!setState(b, ns, w)) return;
    h.word = w;
    h.run   = !(flags & 0x08);
    h.pump  = !(flags & 0x04);
    h.glow  = !(flags & 0x01);
    h.level = (ns == ST_RUN) ? (0xC0 - lo) : 0;
    if (ns == ST_OFF) { h.volts = 0xFF - lo; h.voltsMs = millis(); }
    if (ns == ST_FAULT) h.ecode = (int8_t)(((uint8_t)~lo) & 0x3F) - 1;
    else                h.ecode = -1;
    if (ns == ST_UNK) h.run = h.pump = h.glow = false;
    if (ns != ST_OFF && ns != ST_FAULT) h.powerFromOff = false;     // the start has taken
}

// How late (ms after the heater's reply ended) a piggyback frame may still start.
uint16_t slotWindowMs(const Bus &h) {
    if (!h.gapN) return SLOT_DEFAULT_MS;
    uint16_t mn = 65535;
    for (uint8_t i = 0; i < h.gapN; i++) if (h.gaps[i] < mn) mn = h.gaps[i];
    long w = (long)mn - (long)SLOT_USE_MS - (long)SLOT_MARGIN_MS;
    if (w < (long)SLOT_MIN_MS) w = SLOT_MIN_MS;
    if (w > (long)SLOT_MAX_MS) w = SLOT_MAX_MS;
    return (uint16_t)w;
}

void printStatus(uint8_t b) {
    Bus &h = B[b];
    int cr = (h.chamberMs && millis() - h.chamberMs < CHAMBER_STALE_MS) ? h.chamberRaw : -1;
    uint8_t ov; noInterrupts(); ov = rx[b].overruns; interrupts();
    Out.print(b ? F("S2,") : F("S,")); Out.print(stateName(h.state));
    Out.print(','); Out.print(h.level);
    Out.print(','); Out.print(h.run  ? 1 : 0);
    Out.print(','); Out.print(h.pump ? 1 : 0);
    Out.print(','); Out.print(h.glow ? 1 : 0);
    Out.print(','); Out.print(h.word, HEX);
    Out.print(','); Out.print(h.piggyback ? F("PB") : F("SA"));
    Out.print(','); Out.print(cr);
    Out.print(','); Out.print(h.lastReplyMs ? (millis() - h.lastReplyMs) / 1000 : 999);
    Out.print(','); Out.print(chamberPollS);
    Out.print(','); Out.print(h.volts);
    Out.print(','); Out.print(h.voltsMs ? (millis() - h.voltsMs) / 1000 : 999);
    Out.print(','); Out.print(phaseName(phaseOf(h)));
    Out.print(','); Out.print(h.ecode);
    Out.print(F(",21,")); Out.print(h.piggyback ? (int)slotWindowMs(h) : -1);
    Out.print(','); Out.print(h.missed);
    Out.print(','); Out.println(ov);
    h.lastStatusMs = millis();
}

// ============================================================================
// Scheduling
// ============================================================================
bool chamberDue(const Bus &h) {
    if (chamberPollS == 0) return false;
    if (h.state != ST_RUN && h.state != ST_COOL) return false;
    unsigned long iv = (unsigned long)chamberPollS * 1000UL;
    if (h.chamberMs && millis() - h.chamberMs < iv) return false;          // fresh (display may be on its chamber page)
    if (h.lastChamberReqMs && millis() - h.lastChamberReqMs < iv) return false;
    return true;
}

// A start (POWER while OFF / FAULT) for heater b may only go out while the other
// heater's glow plug is quiet. Checked when it's asked for AND again right before
// it's sent (the other one may have been started at its own display in between).
bool startBlocked(uint8_t b) {
    if (B[b].cmdMask != M_POWER) return false;
    if (B[b].state != ST_OFF && B[b].state != ST_FAULT) return false;      // POWER = stop: never blocked
    return glowBusy(b ^ 1);
}

void sendFrame(uint8_t b, uint8_t byte);

// v2.0.2: does this heater's display leave room for a frame of ours?
bool lcdBusy(const Bus &h) {
    if (h.igN < 4) return false;
    for (uint8_t i = 0; i < h.igN; i++) if (h.ig[i] < OVL_NEED_MS) return true;
    return false;
}
bool ovlActive(const Bus &h) { return h.ovlMode == 1 || (h.ovlMode == 0 && lcdBusy(h)); }

// Send whatever this bus has waiting, as one frame. Returns true if it sent.
bool sendPending(uint8_t b, bool pb) {
    Bus &h = B[b];
    if (h.cmdMask) {
        if (startBlocked(b)) {
            h.cmdMask = 0; h.targetLevel = -1;
            tag(b, F("ERR")); Out.print(F("ON dropped - heater ")); Out.print(b ? 1 : 2); Out.println(F(" glow plug busy"));
            return false;
        }
        uint8_t m = h.cmdMask; h.cmdMask = 0;
        if (m == M_POWER) { h.powerSentMs = millis(); h.powerFromOff = (h.state == ST_OFF || h.state == ST_FAULT); }
        cmdFlashMs = millis(); if (!cmdFlashMs) cmdFlashMs = 1;
        sendFrame(b, B_HEARTBEAT ^ m);
        if (!pb) h.nextIsChamber = false;
        return true;
    }
    if (pb && chamberDue(h)) { h.lastChamberReqMs = millis(); sendFrame(b, B_CHAMBER); return true; }
    return false;
}

// Piggyback: called right after the heater answers its DISPLAY. The wire is quiet
// for ~650 ms before the display's next heartbeat; one frame fits - if we start soon enough.
void piggybackSlot(uint8_t b, unsigned long replyEndUs) {
    Bus &h = B[b];
    if (!h.cmdMask && !chamberDue(h)) return;
    if (h.igN < 4) return;                        // v2.0.2: learn how much room this display leaves first
    if (ovlActive(h)) return;                     // v2.0.2: no room - commands ride on the display's frames
    if (h.txDelayMs) { h.slotPend = true; h.slotPendUs = replyEndUs; return; }   // v2.0.1: TXDELAY - serviceBus sends it
    unsigned long lateMs = (micros() - replyEndUs) / 1000UL;
    if (lateMs > slotWindowMs(h)) { if (h.missed < 60000) h.missed++; return; }   // too late this cycle - next gap
    txLate = (int16_t)lateMs;
    if (sendPending(b, true)) h.injected = true;
}

// v2.0.1: TXDELAY experiment - the slot opens txDelayMs after the reply, if the wire is still quiet.
void delayedSlot(uint8_t b) {
    Bus &h = B[b];
    if (!h.slotPend) return;
    unsigned long lateMs = (micros() - h.slotPendUs) / 1000UL;
    if (lateMs < h.txDelayMs) return;
    h.slotPend = false;
    bool busy; noInterrupts(); busy = rx[b].capN > 0 || rx[b].rdyFull; interrupts();
    if (busy || lateMs > (unsigned long)h.txDelayMs + 60UL) { if (h.missed < 60000) h.missed++; return; }
    txLate = (int16_t)lateMs;
    if (sendPending(b, true)) h.injected = true;
}

// Standalone: we are the display. Heartbeat once a second, alternating with the
// chamber request; a pending command replaces one heartbeat. A bus that has never
// answered (heater 2 not plugged in) only gets probed every 10 s.
void standaloneTick(uint8_t b) {
    Bus &h = B[b];
    if (millis() < BOOT_LISTEN_MS) return;
    if (h.ownReplyPending) return;
    unsigned long iv = (!h.everReplied && millis() > 15000UL) ? PROBE_MS : 1000UL;
    unsigned long since = millis() - h.lastHbMs;
    if (since < iv) return;
    // v2.1: take turns with the other wire. Never start while it's mid-frame (its display or its heater
    // talking), and - standalone on both - never while its heater is about to answer the frame we just sent
    // it. Holds at most until SA_MAX_MS + 400 ms, then sends anyway so a heater never misses its heartbeat.
    const Bus &o = B[b ^ 1];
    if (since < SA_MAX_MS + 400UL) {
        bool busy; noInterrupts(); busy = rx[b ^ 1].capN > 0 || rx[b ^ 1].rdyFull; interrupts();
        if (busy) return;
        if (!o.piggyback && o.ownReplyPending) return;
    }
    h.lastHbMs = millis();
    if (sendPending(b, false)) return;
    uint8_t x = h.nextIsChamber ? B_CHAMBER : B_HEARTBEAT;
    h.nextIsChamber = !h.nextIsChamber;
    sendFrame(b, x);
}

// LEVEL n: one step per display cycle, and only after the reply to the last
// step has shown the new level.
void stepTowardTarget(uint8_t b) {
    Bus &h = B[b];
    if (h.targetLevel < 0 || h.cmdMask || h.ownReplyPending) return;
    if (h.state != ST_RUN) { h.targetLevel = -1; tag(b, F("ERR")); Out.println(F("LEVEL stopped, not running")); return; }
    if (h.level == h.targetLevel) {
        h.targetLevel = -1; tag(b, F("ACK")); Out.print(F("LEVEL done ")); Out.println(h.level); return;
    }
    if (++h.levelSteps > MAX_LEVEL_STEPS) { h.targetLevel = -1; tag(b, F("ERR")); Out.println(F("LEVEL gave up")); return; }
    queueCmd(b, (h.level < h.targetLevel) ? M_UP : M_DOWN);
}

void onLcdFrame(uint8_t b, uint8_t x, uint16_t idleMs) {
    Bus &h = B[b];
    h.lastLcdMs = millis();
    // the quiet gap before this heartbeat = how long the wire is free after a reply
    if (h.afterReply && !h.injected && idleMs >= 200 && idleMs <= 2000) {
        h.gaps[h.gapI] = idleMs; h.gapI = (h.gapI + 1) % NGAP; if (h.gapN < NGAP) h.gapN++;
    }
    if (h.afterReply && !h.injected && idleMs <= 2000) {          // v2.0.2: short ones too (0 = chained)
        h.ig[h.igI] = idleMs; h.igI = (h.igI + 1) % NGAP; if (h.igN < NGAP) h.igN++;
    }
    h.injected = false; h.afterReply = false;
    if (rawEcho) { Out.print(b ? F("R2,LCD,") : F("R,LCD,")); printHex2(x); printRawMeta(true); }
    h.slotPend = false;                          // v2.0.1: the display spoke - a delayed slot is gone
    if (!(h.seenReq[x >> 3] & (1 << (x & 7)))) {
        h.seenReq[x >> 3] |= (1 << (x & 7));
        h.reqToReport = x;                       // reported with the heater's answer
    }
}

void onHeaterFrame(uint8_t b, uint16_t w, unsigned long endUs) {
    Bus &h = B[b];
    bool ours = h.ownReplyPending;
    h.ownReplyPending = false;
    handleHeaterWord(b, w);
    h.afterReply = !ours;
    if (h.piggyback && !ours) piggybackSlot(b, endUs);     // first: the gap is ticking
    if (rawEcho) { Out.print(b ? (ours ? F("R2,HTR*,") : F("R2,HTR,")) : (ours ? F("R,HTR*,") : F("R,HTR,"))); Out.print(w, HEX); printRawMeta(false); }
    if (h.reqToReport >= 0 && !ours) {
        tag(b, F("REQ")); printHex2((uint8_t)h.reqToReport);
        Out.print(F(" -> ")); Out.println(w, HEX);
        h.reqToReport = -1;
    }
    if (millis() - h.lastStatusMs >= STATUS_MIN_MS) printStatus(b);
}

// ============================================================================
// TX: open drain. Write LOW first, then make it an output, so the pin never
// drives the bus HIGH. Only this bus's interrupt is detached; the other heater's
// wire keeps being captured the whole time.
// ============================================================================
static inline void busLow(uint8_t pin)     { digitalWrite(pin, LOW); pinMode(pin, OUTPUT); }
static inline void busRelease(uint8_t pin) { pinMode(pin, INPUT_PULLUP); }
static void longDelay(unsigned long us) { while (us > 10000) { delayMicroseconds(10000); us -= 10000; } delayMicroseconds(us); }

void sendFrame(uint8_t b, uint8_t x) {
    uint8_t pin = BUS_PIN[b];
    disableRX(b);
    busRelease(pin); delayMicroseconds(2000);
    busLow(pin);     longDelay(RF_START_LOW_US);
    for (int8_t i = 7; i >= 0; i--) {
        unsigned long lowUs = ((x >> i) & 1) ? RF_LONG_US : RF_SHORT_US;
        busRelease(pin); delayMicroseconds(RF_BIT_PERIOD_US - lowUs);
        busLow(pin);     delayMicroseconds(lowUs);
    }
    busRelease(pin);
    B[b].lastTxMs = millis();
    B[b].ownReplyPending = true;
    B[b].lastLateMs = txLate;
    enableRX(b);
    if (rawEcho) {                                        // v2.0.1: our own frame
        Out.print(b ? F("R2,TX,") : F("R,TX,")); printHex2(x);
        Out.print(F(",t=")); Out.print(millis()); Out.print(F(",late=")); Out.println(txLate);
    }
    txLate = -1;
}

// ============================================================================
// v2.0.2 OVERLAY: ride the display's own frame. Called inside the display's start
// pulse (30 ms low). Follows its bits off the wire and pulls low only where the
// command T has a 1 the display isn't sending.
// Returns 0 = left alone (nothing changed), 1 = T went out, 2 = garbled (changed,
// then the display sent a bit T can't cover), 3 = lost the timing (nothing changed).
// ============================================================================
static inline bool lineLow(uint8_t b) { return !(PIND & (b ? _BV(PD3) : _BV(PD2))); }
static const uint8_t OVL_KNOWN[3] = { 0x50, 0x54, 0x59 };    // what displays send between key presses

// every known display byte that matches the bits seen so far fits inside T?
static bool ovlSafe(uint8_t T, uint8_t seen, int8_t k) {   // seen = display bits 7..k (bit k included)
    bool any = false;
    for (uint8_t i = 0; i < 3; i++) {
        uint8_t x = OVL_KNOWN[i];
        if ((x >> k) != seen) continue;
        any = true;
        if (x & ~T) return false;
    }
    return any;
}

static bool waitLevel(uint8_t b, bool low, unsigned long tb, unsigned long untilUs) {
    while (lineLow(b) != low) { if (micros() - tb > untilUs) return false; delayMicroseconds(2); }
    return true;
}

uint8_t overlayFrame(uint8_t b, uint8_t T, unsigned long fallUs, uint8_t &lcdOut, uint8_t &wireOut) {
    uint8_t pin = BUS_PIN[b];
    disableRX(b);
    // the start pulse: has to end 27-34 ms after it began
    while (lineLow(b)) { if (micros() - fallUs > 34000UL) { enableRX(b); return 3; } delayMicroseconds(2); }
    unsigned long tb = micros();
    if (tb - fallUs < 27000UL) { enableRX(b); return 3; }
    uint8_t seen = 0, wire = 0; bool changed = false, touch = true, bad = false;
    for (int8_t k = 7; k >= 0; k--) {
        uint8_t want = (T >> k) & 1;
        bool d1 = waitLevel(b, true, tb, OVL_SENSE1_US);       // display pulls by ~4.05 ms = it's sending a 1
        bool pulled = false, alone = false;
        if (!d1) {
            if (want && touch) {
                if (ovlSafe(T, (uint8_t)(seen << 1), k)) { busLow(pin); pulled = true; changed = true; }
                else touch = false;                             // not safe on this frame: leave it alone
            }
            if (!pulled) {                                      // display's 0: it pulls at ~8.05 ms
                if (!waitLevel(b, true, tb, OVL_SENSE0_US + 300UL)) {
                    if (changed) { busLow(pin); pulled = true; alone = true; }   // display stopped? finish the frame ourselves
                    else { enableRX(b); return 3; }
                } else if (micros() - tb < 6000UL) d1 = true;   // a slow '1' after all
            }
        }
        if (d1 && !want) {
            if (changed) bad = true;                           // a 1 we can't take back
            touch = false;
        }
        seen = (uint8_t)((seen << 1) | (d1 ? 1 : 0));
        wire = (uint8_t)((wire << 1) | ((d1 || (pulled && want)) ? 1 : 0));
        if (pulled) {
            unsigned long rel = alone ? RF_BIT_PERIOD_US : OVL_REL_US;
            while (micros() - tb < rel) delayMicroseconds(2);
            busRelease(pin);
        }
        if (!waitLevel(b, false, tb, OVL_BITEND_US)) { busRelease(pin); enableRX(b); lcdOut = seen; wireOut = wire; return changed ? 2 : 3; }
        tb = micros();                                          // the next bit starts on this rising edge
    }
    busRelease(pin);
    enableRX(b);
    lcdOut = seen; wireOut = wire;
    if (!changed) return 0;
    return (bad || wire != T) ? 2 : 1;
}

// Inside the display's start pulse with a command waiting? (called every loop pass)
void overlayService(uint8_t b) {
    Bus &h = B[b];
    if (!h.piggyback || !h.cmdMask || h.ownReplyPending || !ovlActive(h)) return;
    if (!lineLow(b)) return;
    unsigned long fall; uint8_t n;
    noInterrupts(); fall = rx[b].lastEdgeUs; n = rx[b].capN; interrupts();
    unsigned long lowFor = micros() - fall;
    if (lowFor < 12000UL || lowFor > 25000UL) return;      // not a start pulse, or too far into it
    // whose start pulse is this? the display's comes after a heater answer: either that answer is still
    // in the capture (chained, 32+ widths) or it was already read. Anything else is a heater answering.
    if (!(n >= 28 || (n == 0 && h.lastKind == 2))) return;
    if (startBlocked(b)) {
        h.cmdMask = 0; h.targetLevel = -1;
        tag(b, F("ERR")); Out.print(F("ON dropped - heater ")); Out.print(b ? 1 : 2); Out.println(F(" glow plug busy"));
        return;
    }
    uint8_t m = h.cmdMask, T = B_HEARTBEAT ^ m, lcd = 0, wire = 0;
    uint8_t r = overlayFrame(b, T, fall, lcd, wire);
    h.lastKind = 1;                                         // a display frame just went out (ours or not): the heater answers next
    if (r != 3) h.lastLcdMs = millis();                     // we just followed the display's frame: it's there (don't drop to standalone)
    if (r == 1 || r == 2) {                                 // the heater's answer is to what we put on the wire
        h.lastTxMs = millis(); h.ownReplyPending = true; h.injected = true;
        cmdFlashMs = millis(); if (!cmdFlashMs) cmdFlashMs = 1;
    }
    if (r == 1) {
        h.cmdMask = 0;
        if (m == M_POWER) { h.powerSentMs = millis(); h.powerFromOff = (h.state == ST_OFF || h.state == ST_FAULT); }
        if (h.ovlSent < 60000) h.ovlSent++;
    } else if (r == 2) {
        if (h.ovlBad < 60000) h.ovlBad++;
        tag(b, F("ERR")); Out.print(F("overlay garbled ")); printHex2(lcd); Out.print(F(" -> ")); printHex2(wire); Out.println();
    } else if (h.ovlSkip < 60000) h.ovlSkip++;
    if (rawEcho) {
        Out.print(b ? F("R2,OVL,") : F("R,OVL,")); printHex2(lcd); Out.print('>'); printHex2(wire);
        Out.print(F(",want=")); printHex2(T); Out.print(F(",r=")); Out.print(r);
        Out.print(F(",t=")); Out.println(millis());
    }
}

// ============================================================================
// L LED: Timer2 overflow turns it on, compare-match A turns it off -> duty = OCR2A / 256.
// Normal mode, no output-compare pins (D3 / D11 untouched). ~2 tiny interrupts per 4 ms.
// ============================================================================
ISR(TIMER2_OVF_vect)   { if (ledDuty) PORTB |= _BV(PB5); }
ISR(TIMER2_COMPA_vect) { PORTB &= ~_BV(PB5); }
void ledBegin() {
    pinMode(LED_PIN, OUTPUT); digitalWrite(LED_PIN, LOW);
    noInterrupts();
    TCCR2A = 0; TCCR2B = _BV(CS22) | _BV(CS21);     // normal mode, clk/256 -> overflow every 4.1 ms
    OCR2A = 0; TIMSK2 = _BV(TOIE2) | _BV(OCIE2A);
    interrupts();
}
void ledTick() {
    static unsigned long last = 0;
    if (millis() - last < 20) return;
    last = millis();
    uint8_t d = 0;
    if (L_LED_MAX) {
        unsigned long t = millis();
        bool anyLive = live(B[0]) || live(B[1]);
        bool active = false;
        for (uint8_t b = 0; b < NBUS; b++) if (live(B[b]) && (B[b].state == ST_RUN || B[b].state == ST_COOL)) active = true;
        if (cmdFlashMs && t - cmdFlashMs < 90) d = L_LED_MAX < 128 ? L_LED_MAX * 2 : 255;   // command sent: a short blip
        else if (!anyLive && t > 5000) d = (t % 2000) < 60 ? L_LED_MAX : 0;                // nothing heard: faint tick
        else {
            uint16_t per = active ? 2000 : 4000;
            uint32_t x = t % per;                                                          // triangle 0..1..0, squared
            uint32_t tri = x < per / 2 ? x * 512UL / per : (per - x) * 512UL / per;     // 0..256
            d = (uint8_t)((uint32_t)L_LED_MAX * tri * tri / 65536UL);
        }
    }
    noInterrupts(); ledDuty = d; OCR2A = d; interrupts();
}

// ============================================================================
// Commands from the ESP32 / Serial Monitor
// ============================================================================
void handleCommand(char *c) {
    for (char *p = c; *p; p++) *p = toupper(*p);
    uint8_t b = 0;
    if (c[0] == 'H' && (c[1] == '1' || c[1] == '2') && c[2] == ' ') { b = c[1] - '1'; c += 3; }
    else if ((c[0] == '1' || c[0] == '2') && c[1] == ' ')            { b = c[0] - '1'; c += 2; }
    Bus &h = B[b];

    if (!strcmp(c, "PING"))         { Out.println(F("PONG")); }
    else if (!strcmp(c, "GUARD 1")) { guardOn = true;  Out.println(F("ACK GUARD 1")); }   // v2.1.1
    else if (!strcmp(c, "GUARD 0")) { guardOn = false; Out.println(F("ACK GUARD 0")); }
    else if (!strcmp(c, "STATUS"))  { printStatus(0); printStatus(1); }
    else if (!strcmp(c, "RAW ON"))  { rawEcho = true;  Out.println(F("ACK RAW ON")); }
    else if (!strcmp(c, "RAW OFF")) { rawEcho = false; Out.println(F("ACK RAW OFF")); }
    else if (!strncmp(c, "TXDELAY ", 8)) {                 // v2.0.1 experiment
        int n = atoi(c + 8);
        if (n < 0 || n > 300) { tag(b, F("ERR")); Out.println(F("txdelay 0-300")); }
        else { h.txDelayMs = n; h.slotPend = false; tag(b, F("ACK")); Out.print(F("TXDELAY ")); Out.println(n); }
    }
    else if (!strcmp(c, "OVL ON") || !strcmp(c, "OVL OFF") || !strcmp(c, "OVL AUTO")) {   // v2.0.2
        h.ovlMode = c[5] == 'N' ? 1 : c[5] == 'F' ? 2 : 0;
        tag(b, F("ACK")); Out.println(c);
    }
    else if (!strcmp(c, "GAPS")) {                         // v2.0.1
        for (uint8_t k = 0; k < NBUS; k++) {
            Out.print(F("R,GAPS")); Out.print(k + 1); Out.print(F(" window=")); Out.print(slotWindowMs(B[k]));
            Out.print(F(" txdelay=")); Out.print(B[k].txDelayMs); Out.print(F(" late=")); Out.print(B[k].lastLateMs);
            Out.print(F(" page54=")); Out.print(B[k].pageWord, HEX); Out.print(F(" gaps:"));
            for (uint8_t i = 0; i < B[k].gapN; i++) { Out.print(' '); Out.print(B[k].gaps[i]); }
            Out.print(F(" quiet:"));
            for (uint8_t i = 0; i < B[k].igN; i++) { Out.print(' '); Out.print(B[k].ig[i]); }
            Out.print(F(" ovl=")); Out.print(B[k].ovlMode == 1 ? F("on") : B[k].ovlMode == 2 ? F("off") : F("auto"));
            Out.print(ovlActive(B[k]) ? F("(in use)") : F("(idle)"));
            Out.print(F(" sent=")); Out.print(B[k].ovlSent); Out.print(F(" skipped=")); Out.print(B[k].ovlSkip);
            Out.print(F(" garbled=")); Out.println(B[k].ovlBad);
        }
    }
    else if (!strcmp(c, "ON")) {
        if (h.state != ST_OFF && h.state != ST_FAULT) { tag(b, F("ERR")); Out.print(F("ON refused, heater is ")); Out.println(stateName(h.state)); }
        else if (glowBusy(b ^ 1)) { tag(b, F("ERR")); Out.print(F("ON held - heater ")); Out.print(b ? 1 : 2); Out.println(F(" glow plug busy")); }
        else {
            h.targetLevel = -1; queueCmd(b, M_POWER);
            tag(b, F("ACK")); Out.println(h.state == ST_FAULT ? F("ON (clear fault)") : F("ON"));
        }
    }
    else if (!strcmp(c, "OFF")) {
        if (h.state != ST_RUN) { tag(b, F("ERR")); Out.print(F("OFF refused, heater is ")); Out.println(stateName(h.state)); }
        else { h.targetLevel = -1; queueCmd(b, M_POWER); tag(b, F("ACK")); Out.println(F("OFF")); }   // OFF beats any pending step
    }
    else if (!strcmp(c, "UP") || !strcmp(c, "DOWN")) {
        bool up = (c[0] == 'U');
        if (h.state != ST_RUN)              { tag(b, F("ERR")); Out.println(F("not running")); }
        else if (h.cmdMask == M_POWER)      { tag(b, F("ERR")); Out.println(F("busy")); }
        else if (up && h.level >= 6)        { tag(b, F("ERR")); Out.println(F("already level 6")); }
        else if (!up && h.level <= 1)       { tag(b, F("ERR")); Out.println(F("already level 1")); }
        else { h.targetLevel = -1; queueCmd(b, up ? M_UP : M_DOWN); tag(b, F("ACK")); Out.println(up ? F("UP") : F("DOWN")); }
    }
    else if (!strncmp(c, "LEVEL ", 6)) {
        int n = atoi(c + 6);
        if (n < 1 || n > 6)                 { tag(b, F("ERR")); Out.println(F("level 1-6")); }
        else if (h.state != ST_RUN)         { tag(b, F("ERR")); Out.println(F("not running")); }
        else if (h.cmdMask == M_POWER)      { tag(b, F("ERR")); Out.println(F("busy")); }
        else { h.targetLevel = n; h.levelSteps = 0; tag(b, F("ACK")); Out.print(F("LEVEL ")); Out.println(n); }
    }
    else if (!strncmp(c, "CHAMBER ", 8)) {
        int n = atoi(c + 8);
        if (n < 0 || n > 60) Out.println(F("ERR chamber 0-60"));
        else { chamberPollS = n; Out.print(F("ACK CHAMBER ")); Out.println(n); }
    }
    else { tag(b, F("ERR")); Out.println(F("unknown")); }
}

char cmdBuf[28]; uint8_t cmdLen = 0;
bool cmdOver = false;               // shed master v1.0: this line ran past the buffer - not a command, drop it

void pollSerial() {
    while (Serial.available()) {
        char ch = Serial.read();
        if (ch == '\n' || ch == '\r') {
            if (cmdLen && !cmdOver) { cmdBuf[cmdLen] = 0; handleCommand(cmdBuf); }
            cmdLen = 0; cmdOver = false;
        }
        else if (ch < 0x20 || ch > 0x7E) { }                       // boot noise: not text
        else if (cmdLen < sizeof(cmdBuf) - 1) cmdBuf[cmdLen++] = ch;
        else cmdOver = true;
    }
}

// ============================================================================
void serviceBus(uint8_t b) {
    Bus &h = B[b];
    // A lone reply has no trailing edge: call the frame done after 24 ms of quiet.
    noInterrupts();
    if (rx[b].capN > 0 && micros() - rx[b].lastEdgeUs > FRAME_GAP * 2) pushFrame(b, rx[b].lastEdgeUs);
    interrupts();

    bool have = false; uint16_t w[MAX_W]; uint8_t cnt = 0; uint16_t idleMs = 0; unsigned long endUs = 0; uint8_t gl = 0;
    noInterrupts();
    if (rx[b].rdyFull) {
        cnt = rx[b].rdyN;
        for (uint8_t i = 0; i < cnt; i++) w[i] = rx[b].rdy[i];
        idleMs = rx[b].rdyIdleMs; endUs = rx[b].rdyEndUs; gl = rx[b].rdyGl;
        rx[b].rdyFull = false; have = true;
    }
    interrupts();
    if (have) {
        uint16_t word;
        uint8_t nb = decodeFrame(w, cnt, word);
        rawGl = gl; rawEndUs = endUs; rawIdle = idleMs;
        rawLat10 = (cnt && w[cnt - 1] < 2500) ? (w[cnt - 1] + 50) / 100 : 0;   // short last width = the gap before the reply's start
        if (nb == 8)       { h.lastKind = 1; onLcdFrame(b, (uint8_t)word, idleMs); }
        else if (nb == 16) { h.lastKind = 2; onHeaterFrame(b, word, endUs); }
        else if (rawEcho && (cnt >= 4 || gl)) {           // v2.0.1: show what didn't decode
            Out.print(b ? F("R2,JUNK,n=") : F("R,JUNK,n=")); Out.print(cnt);
            Out.print(F(",t=")); Out.print(endUs / 1000UL);
            Out.print(F(",i=")); Out.print(idleMs);
            Out.print(F(",g=")); Out.print(gl);
            Out.print(F(",w="));
            for (uint8_t i = 0; i < cnt; i++) { if (i) Out.print('/'); Out.print((w[i] + 50) / 100); }
            Out.println();
        }
    }
    delayedSlot(b);
    overlayService(b);                                    // v2.0.2

    if (h.ownReplyPending && millis() - h.lastTxMs > OWN_REPLY_MS) h.ownReplyPending = false;
    if (h.cmdMask && millis() - h.cmdQueuedMs > CMD_EXPIRE_MS) {
        h.cmdMask = 0; h.targetLevel = -1;
        tag(b, F("ERR")); Out.println(F("command expired"));
    }

    bool pbNow = h.lastLcdMs && (millis() - h.lastLcdMs < LCD_TIMEOUT_MS);
    if (pbNow != h.piggyback) {
        h.piggyback = pbNow; h.gapN = 0; h.injected = false;
        tag(b, F("MODE")); Out.println(h.piggyback ? F("PB") : F("SA"));
    }

    if (!h.piggyback) standaloneTick(b);
    stepTowardTarget(b);
    if (millis() - h.lastStatusMs >= STATUS_MAX_MS) printStatus(b);   // heater silent: keep the link alive
}

void setup() {
    ledBegin();
    Serial.begin(115200);
    for (uint8_t b = 0; b < NBUS; b++) {
        memset(B[b].seenReq, 0, sizeof(B[b].seenReq));
        B[b].seenReq[B_HEARTBEAT >> 3] |= 1 << (B_HEARTBEAT & 7);   // known, don't report
        B[b].seenReq[B_CHAMBER >> 3]   |= 1 << (B_CHAMBER & 7);
        enableRX(b);
    }
    B[1].lastHbMs = 500;                 // standalone on both: keep the two heartbeats apart
    B[1].lastStatusMs = 500;
    Out.println(F("HEATER BRIDGE v2.1.1 ready (2 heaters: D2, D3) ShedlYnk Nano 1.1"));
}

void loop() {
    serviceBus(0);
    serviceBus(1);
    pollSerial();
    ledTick();
}
