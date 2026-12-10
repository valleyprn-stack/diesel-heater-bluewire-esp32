package com.jr.shedheater;

/** Which notifications are switched on (the toggles on the Notifications page). Plain Java. */
final class Settings {
    boolean start = true;        // heater starting (and lit)
    boolean cool = true;         // shutting down / cooling down
    boolean off = true;          // cooldown finished, heater off
    boolean temp = true;         // thermostat setpoint / frost guard stop temp reached
    boolean manualTemp = false;  // in Manual, tell me when the room hits manualTargetC
    double manualTargetC = 18.33;// 65 F
    boolean keep = true;         // keep running?
    boolean hi = true;           // master shut-off
    boolean fault = true;        // fault, flame-out, won't light
    boolean warn = true;         // other warnings from the controller
    boolean link = true;         // lost contact while it's running
}
