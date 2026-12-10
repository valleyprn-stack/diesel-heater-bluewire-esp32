package com.jr.shedheater;

import java.util.ArrayList;
import java.util.List;

/** Runs made-up heater sessions through the Detector, every 10 s like the phone does, and checks what pops. */
public class DetectorTest {
    static int fails = 0;
    static long now = 0;
    static Detector d;
    static Settings cfg;
    static List<String> got = new ArrayList<>();

    static double F(double f) { return (f - 32) * 5 / 9; }

    static Status st(String state, String phase, int level, double roomF) {
        Status s = new Status();
        s.state = state; s.phase = phase; s.level = level; s.roomC = Double.isNaN(roomF) ? Double.NaN : F(roomF);
        s.mode = "manual"; s.sp = F(65); s.frostOff = F(50);
        return s;
    }

    static List<Detector.Event> feed(Status s) {
        now += 10_000;
        List<Detector.Event> ev = d.onStatus(s, now, cfg);
        for (Detector.Event e : ev) { got.add(e.toString()); System.out.println(String.format("  %6ds  %s", now / 1000, e)); }
        return ev;
    }

    static void fresh(String name) {
        System.out.println("\n== " + name);
        d = new Detector(); cfg = new Settings(); got.clear(); now = 0;
    }

    static void expect(String what, boolean ok) {
        System.out.println((ok ? "   ok   " : "   FAIL ") + what);
        if (!ok) fails++;
    }

    static int count(String needle) { int n = 0; for (String g : got) if (g.contains(needle)) n++; return n; }

    public static void main(String[] a) {
        // ---------------------------------------------------------------
        fresh("Thermostat night: seed off, auto start, lit, warms to 65, holds, stops, cools, off");
        Status s = st("OFF", "IDLE", 0, 58); s.mode = "thermo";
        feed(s);
        expect("first reading says nothing", got.isEmpty());
        for (int i = 0; i < 3; i++) feed(s);
        s = st("RUN", "START", 0, 57.5); s.mode = "thermo"; s.runFor = 5; feed(s);
        expect("starting pops once", count("Heater starting") == 1 && count("Thermostat · room 58°F · set 65°F") == 1);
        for (int t = 15; t < 90; t += 10) { s = st("RUN", "IGNITION", 0, 57.5); s.mode = "thermo"; s.runFor = t; feed(s); }
        s = st("RUN", "RUN", 6, 57.6); s.mode = "thermo"; s.runFor = 95; feed(s);
        expect("lit is a quiet update", count("(quiet) (if up) Heater lit | Lit after 1m 35s, level 6") == 1);
        double r = 57.6;
        for (int i = 0; i < 200; i++) { r = Math.min(r + 0.08, 65.4); s = st("RUN", "RUN", 6, r); s.mode = "thermo"; s.runFor = 100 + i * 10; feed(s); }
        expect("setpoint reached pops once", count("Room's up to 65°F") == 1);
        for (int i = 0; i < 100; i++) { s = st("RUN", "RUN", 1, 64.6 + (i % 2) * 0.6); s.mode = "thermo"; s.runFor = 3000 + i * 10; feed(s); }
        expect("hovering at the setpoint doesn't repeat it", count("Room's up to") == 1);
        s = st("COOL", "SHUTDOWN", 0, 66); s.mode = "thermo"; feed(s);
        expect("shutting down says Thermostat + run time", count("Heater shutting down | Cooling down (Thermostat mode). Ran 1h 6m.") == 1);
        for (int i = 0; i < 10; i++) { s = st("COOL", "COOL", 0, 66); s.mode = "thermo"; feed(s); }
        expect("cooling counts as hot (10 s checks, phone awake)", d.hot());
        s = st("OFF", "IDLE", 0, 66); s.mode = "thermo"; feed(s);
        expect("cooldown finished pops", count("Heater off | Cooldown finished. Ran 1h 6m.") == 1);
        expect("watching slows down once off", !d.isActive() && !d.hot());

        // ---------------------------------------------------------------
        fresh("Manual run, nobody answers keep-running");
        s = st("OFF", "IDLE", 0, 50); feed(s);
        s = st("RUN", "START", 0, 50); s.runFor = 3; feed(s);
        s = st("RUN", "RUN", 4, 52); s.runFor = 90; feed(s);
        expect("active while running", d.isActive());
        for (int i = 0; i < 5; i++) { s = st("RUN", "RUN", 4, 60); s.runFor = 7000 + i * 10; s.left = 200 - i * 10; feed(s); }
        s = st("RUN", "RUN", 4, 61); s.ask = true; s.left = 900; s.runFor = 7200;
        s.alert = "Running 2h 00m in Manual. Still need it? It shuts off in 15 min unless you tap Keep running."; s.alertLvl = "warn";
        feed(s);
        expect("keep running? pops with both buttons and a countdown", count("Still need the heater?") == 1 && count("{Keep} {Off} {900s}") == 1);
        expect("keep text isn't also a warning", count("[15]") == 0);
        for (int i = 1; i <= 89; i++) { s.left = 900 - i * 10; s.runFor = 7200 + i * 10; s.alert = "Running 2h in Manual. Still need it? It shuts off in " + (s.left / 60 + 1) + " min unless you tap Keep running."; feed(s); }
        expect("asked only once while it counts down", count("Still need the heater?") == 1);
        s = st("COOL", "SHUTDOWN", 0, 63); feed(s);
        expect("keep notification taken down", count("[12] CANCEL") == 1);
        expect("shutdown says nobody answered", count("Cooling down (nobody answered Keep running?). Ran 2h 14m.") == 1);

        // ---------------------------------------------------------------
        fresh("Manual run, tapped Turn off on the phone");
        s = st("OFF", "IDLE", 0, 50); feed(s);
        s = st("RUN", "RUN", 4, 50); s.runFor = 100; feed(s);
        expect("already-lit start says so", count("Heater starting | Lit, level 4 · Manual · room 50°F") == 1);
        d.appOffAt = now + 5_000;
        s = st("COOL", "SHUTDOWN", 0, 52); feed(s);
        expect("shutdown credits the phone", count("(turned off from your phone)") == 1);

        // ---------------------------------------------------------------
        fresh("Manual target 65 F switched on");
        cfg.manualTemp = true; cfg.manualTargetC = F(65);
        s = st("OFF", "IDLE", 0, 55); feed(s);
        s = st("RUN", "RUN", 5, 55); s.runFor = 60; feed(s);
        for (double rr = 55; rr <= 66; rr += 0.3) { s = st("RUN", "RUN", 5, rr); feed(s); }
        expect("manual target pops once with Turn off", count("Room's up to 65°F | Your Manual target. The heater's still running at level 5. {Off}") == 1);
        fresh("Manual target off (default)");
        s = st("OFF", "IDLE", 0, 55); feed(s);
        s = st("RUN", "RUN", 5, 55); feed(s);
        for (double rr = 55; rr <= 66; rr += 0.3) { s = st("RUN", "RUN", 5, rr); feed(s); }
        expect("no temp alert in Manual by default", count("Room's up to") == 0);

        // ---------------------------------------------------------------
        fresh("Master shut-off");
        s = st("OFF", "IDLE", 0, 70); feed(s);
        s = st("RUN", "RUN", 6, 72); s.runFor = 600; feed(s);
        s = st("RUN", "RUN", 6, 75.2); s.hi = true; s.trips = 1; s.runFor = 700;
        s.alert = "Master shut-off: the room hit 75°F so the heater was turned off. No starts until it's under 70°F (room 75°F now)."; feed(s);
        expect("shut-off pops", count("[13] Master shut-off | The room hit 75°F, so the heater was turned off. No starts until it's under 70°F (room 75°F now).") == 1);
        s = st("COOL", "SHUTDOWN", 0, 75); s.hi = true; s.trips = 1; s.alert = "Master shut-off: ..."; feed(s);
        expect("shutdown blames the shut-off", count("Cooling down (master shut-off: the room hit 75°F).") == 1);
        expect("shut-off text not repeated as a warning", count("[15]") == 0);
        s = st("OFF", "IDLE", 0, 74); s.hi = true; s.trips = 1; feed(s);
        s = st("RUN", "START", 0, 74); s.hi = true; s.trips = 1; feed(s);
        s = st("RUN", "START", 0, 74); s.hi = true; s.trips = 2; feed(s);
        expect("restart at the display stopped again", count("Master shut-off again") == 1);
        s = st("OFF", "IDLE", 0, 69.5); s.hi = false; s.trips = 0; feed(s);
        expect("all clear is a quiet update", count("(quiet) (if up) Room's back under 70°F") == 1);

        // ---------------------------------------------------------------
        fresh("Fault mid-run, then cleared");
        s = st("OFF", "IDLE", 0, 40); feed(s);
        s = st("RUN", "RUN", 3, 40); feed(s);
        s = st("FAULT", "FAULT", 0, 40); s.ecode = 5; s.alert = "Heater stopped on a fault E-05 (tentative). Tap START to clear it and restart."; feed(s);
        expect("fault pops with the code", count("[14] Heater fault E-05 | Heater stopped on a fault E-05") == 1);
        expect("no shutdown notification for a fault", count("shutting down") == 0);
        expect("a fault keeps watching, but not hot", d.isActive() && !d.hot());
        s = st("OFF", "IDLE", 0, 40); feed(s);
        expect("fault cleared quietly", count("(quiet) (if up) Fault cleared") == 1);

        // ---------------------------------------------------------------
        fresh("Flame-out alert while running, and low battery that keeps changing its number");
        s = st("OFF", "IDLE", 0, 40); feed(s);
        s = st("RUN", "RUN", 3, 40); feed(s);
        for (int i = 0; i < 20; i++) { s = st("RUN", "RUN", 3, 40); s.alert = "Chamber dropped " + (40 + i) + "°C in under 2 min while running - the flame may have gone out."; s.alertLvl = "bad"; feed(s); }
        expect("flame-out pops once", count("Flame-out?") == 1);
        s = st("COOL", "COOL", 0, 40); feed(s);
        s = st("OFF", "IDLE", 0, 40); feed(s);
        for (int i = 0; i < 30; i++) { s = st("OFF", "IDLE", 0, 40); s.alert = "Supply is " + (11 + i % 2) + " V at idle - the battery is getting low."; s.alertLvl = "warn"; feed(s); }
        expect("low battery pops once", count("Battery getting low") == 1);
        for (int i = 0; i < 5; i++) { s = st("OFF", "IDLE", 0, 40); feed(s); }
        for (int i = 0; i < 5; i++) { s = st("OFF", "IDLE", 0, 40); s.alert = "Supply is 11 V at idle - the battery is getting low."; feed(s); }
        expect("comes and goes inside 2 h: still once", count("Battery getting low") == 1);

        // ---------------------------------------------------------------
        fresh("Lost contact while running, back again");
        s = st("OFF", "IDLE", 0, 40); feed(s);
        s = st("RUN", "RUN", 3, 40); feed(s);
        for (int i = 0; i < 11; i++) { now += 10_000; for (Detector.Event e : d.onFail(now, cfg)) got.add(e.toString()); }
        expect("not yet at 110 s", count("Can't reach") == 0);
        for (int i = 0; i < 3; i++) { now += 10_000; for (Detector.Event e : d.onFail(now, cfg)) { got.add(e.toString()); System.out.println("  " + e); } }
        expect("can't reach pops after 2 min", count("Can't reach the heater controller | No answer from 192.168.1.229 for 2 min. The heater was running (level 3).") == 1);
        s = st("RUN", "RUN", 3, 41); feed(s);
        expect("back in touch quietly", count("(quiet) (if up) Back in touch with the heater") == 1);
        expect("no fake start after the gap", count("Heater starting") == 1);
        fresh("Lost contact while the heater is off: nothing");
        s = st("OFF", "IDLE", 0, 40); feed(s);
        for (int i = 0; i < 30; i++) { now += 10_000; for (Detector.Event e : d.onFail(now, cfg)) got.add(e.toString()); }
        expect("silent when off", got.isEmpty());

        // ---------------------------------------------------------------
        fresh("Controller loses the heater (stale) while running");
        s = st("OFF", "IDLE", 0, 40); feed(s);
        s = st("RUN", "RUN", 3, 40); feed(s);
        for (int i = 0; i < 8; i++) { s = st("RUN", "RUN", 3, 40); s.stale = true; feed(s); }
        expect("stale pops once after a minute", count("Controller lost touch with the heater") == 1);
        s = st("RUN", "RUN", 3, 40); feed(s);
        expect("stale recovered quietly", count("Controller's back in touch") == 1 && count("Heater starting") == 1);

        // ---------------------------------------------------------------
        fresh("Coming home mid-run with keep-running already asking");
        s = st("RUN", "RUN", 4, 60); s.ask = true; s.left = 400; s.alert = "Running 3h 05m in Manual. Still need it? It shuts off in 7 min unless you tap Keep running."; feed(s);
        expect("seed shows the keep question", count("Still need the heater?") == 1 && count("{400s}") == 1);
        expect("seed doesn't claim a start", count("Heater starting") == 0);
        s = st("RUN", "RUN", 4, 60); s.left = 7000; feed(s);
        expect("kept from the page: notification taken down", count("[12] CANCEL") == 1);

        fresh("Coming home to a fault");
        s = st("FAULT", "FAULT", 0, 40); s.ecode = 8; s.alert = "Heater stopped on a fault E-08 (tentative)."; feed(s);
        expect("seed shows the fault", count("Heater fault E-08") == 1);

        fresh("Away and back while off, then it starts");
        s = st("OFF", "IDLE", 0, 40); feed(s);
        d.away();
        s = st("RUN", "RUN", 2, 40); s.mode = "frost"; feed(s);
        expect("first reading after coming home is quiet", got.isEmpty());
        s = st("COOL", "COOL", 0, 51); s.mode = "frost"; feed(s);
        expect("but a stop after that is reported", count("Cooling down (Frost guard).") == 1);

        // ---------------------------------------------------------------
        fresh("Frost guard: 35 -> 50 F, stop temp reached");
        s = st("OFF", "IDLE", 0, 36); s.mode = "frost"; feed(s);
        s = st("OFF", "IDLE", 0, 35); s.mode = "frost"; feed(s);
        s = st("RUN", "START", 0, 35); s.mode = "frost"; feed(s);
        expect("frost start text", count("Heater starting | Frost guard · room 35°F · stops at 50°F") == 1);
        for (double rr = 35; rr <= 50.5; rr += 0.25) { s = st("RUN", "RUN", 2, rr); s.mode = "frost"; feed(s); }
        expect("frost stop temp reached once", count("Room's up to 50°F | Frost guard's stop temperature.") == 1);

        fresh("Everything switched off");
        cfg = new Settings();
        cfg.start = cfg.cool = cfg.off = cfg.temp = cfg.keep = cfg.hi = cfg.fault = cfg.warn = cfg.link = false;
        Settings off = cfg;
        s = st("OFF", "IDLE", 0, 58); s.mode = "thermo"; d.onStatus(s, now += 10_000, off);
        int n = 0;
        s = st("RUN", "RUN", 6, 58); s.mode = "thermo"; n += d.onStatus(s, now += 10_000, off).size();
        s = st("RUN", "RUN", 6, 66); s.mode = "thermo"; s.ask = true; s.hi = true; s.trips = 1; s.alert = "Supply is 11 V at idle - the battery is getting low."; n += d.onStatus(s, now += 10_000, off).size();
        s = st("COOL", "COOL", 0, 66); s.mode = "thermo"; n += d.onStatus(s, now += 10_000, off).size();
        s = st("FAULT", "FAULT", 0, 66); n += d.onStatus(s, now += 10_000, off).size();
        s = st("OFF", "IDLE", 0, 66); List<Detector.Event> last = d.onStatus(s, now += 10_000, off); n += last.size();
        expect("only quiet clean-ups/cancels when all off (got " + n + ")", n <= 3);

        System.out.println(fails == 0 ? "\nALL PASSED" : "\n" + fails + " FAILED");
        System.exit(fails == 0 ? 0 : 1);
    }
}
