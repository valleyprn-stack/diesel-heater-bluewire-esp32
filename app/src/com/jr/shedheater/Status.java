package com.jr.shedheater;

/**
 * One reading of the controller's /api/status, just the parts the notifications use.
 * Plain Java (no Android classes) so the alert logic can be tested on a PC.
 * Temperatures are in C, like the controller sends them; "unit" is the page's display unit.
 */
final class Status {
    int n = 0;                   // v2.0: heater number (1 / 2); 0 = the controller as a whole (system notifications)
    boolean seen = true;         // v2.0: that heater has answered since the controller started (it's plugged in)
    String role = "";            // v2.0: "lead" / "helper" in Thermostat
    String state = "UNK";        // OFF, RUN (start-up included), COOL, FAULT, UNK
    String phase = "";           // START, FAN, PREHEAT, IGNITION, RUN, SHUTDOWN ... (RUN = lit)
    int level = 0;
    int ecode = -1;
    boolean stale = false;       // controller has lost touch with the heater (Nano link down)
    double chamberC = Double.NaN;
    String unit = "F";
    String alert = "";           // the banner text on the page ("" = none)
    String alertLvl = "";        // "", "warn", "bad"
    long runFor = -1;            // seconds into this run (-1 = not running / unknown)
    double roomC = Double.NaN;
    String mode = "manual";      // manual, thermo, frost
    double sp = Double.NaN;      // thermostat setpoint
    double frostOff = Double.NaN;// frost guard stop temperature
    boolean hi = false;          // master shut-off holding (room over 75 F, or not back under 70 F yet)
    int trips = 0;               // runs the master shut-off has stopped in this stretch
    double hiLimit = 23.9, hiClear = 21.1;
    boolean ask = false;         // "keep it running?" is up
    long left = -1;              // seconds until it asks / (while asking) until it shuts off
    boolean mtOn = true;         // keep-running check switched on at the controller
    int mtMin = 180;             // ...and asks after this many minutes of a Manual run

    boolean known() {
        return !stale && ("OFF".equals(state) || "RUN".equals(state) || "COOL".equals(state) || "FAULT".equals(state));
    }
}
