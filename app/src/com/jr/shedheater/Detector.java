package com.jr.shedheater;

import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Locale;
import java.util.Map;

/**
 * Turns a stream of controller readings into phone notifications.
 * Plain Java (no Android classes), so it's tested on a PC against made-up heater runs.
 *
 * The first reading after the app starts (or after the phone comes back to the home WiFi) only
 * learns where things stand: no "started" / "shutting down" for something that happened while
 * we weren't looking. It does raise what needs you right now: keep running?, a fault, a
 * master shut-off that's still holding.
 *
 * v2.0, two heaters: one Detector per heater does that heater's own notifications (starting, lit,
 * shutting down, off, fault, flame-out, controller lost it) under its own name ("Heater 2 ..."), and
 * heater 2's go in their own slots (+10) so the two never replace each other. One more Detector,
 * the "system" one, does the shared ones (temperature reached, keep running?, master shut-off,
 * other warnings, can't reach the controller). With one heater it's one Detector doing both, exactly
 * like v1.3.
 */
final class Detector {
    // one slot per kind of notification - also the Android notification id
    static final int N_RUN = 10, N_TEMP = 11, N_KEEP = 12, N_SAFE = 13, N_FAULT = 14, N_WARN = 15, N_LINK = 16, N_CTL = 17;

    final int idx;               // 0 = heater 1, 1 = heater 2
    final boolean sys, per;      // does the shared notifications / this heater's own ones
    String name = "Heater";      // "Heater", or "Heater 1" / "Heater 2" once there are two
    Detector() { this(0, true, true); }
    Detector(int idx, boolean sys, boolean per) { this.idx = idx; this.sys = sys; this.per = per; }
    /** A heater's own kinds of notification: heater 2's sit 10 above heater 1's. */
    int slot(int base) { return base + (per && !sys ? idx * 10 : 0); }
    String lname() { return name.toLowerCase(Locale.US); }

    static final long LOST_MS = 120_000L;          // no answer this long while it's running -> "can't reach"
    static final long STALE_MS = 60_000L;          // controller not hearing the heater this long -> say so
    static final long WARN_REPEAT_MS = 2 * 3600_000L;   // the same warning at most every 2 h
    static final long REASON_MS = 90_000L;         // how far back a button press / keep-running timeout explains a stop
    static final double HYST_C = 0.6;              // room has to be ~1 F under a target before it counts as "reached" again

    static final class Event {
        final int slot;
        String title = "", text = "";
        boolean silent;          // update without sound / buzz
        boolean onlyIfShowing;   // only update it if that notification is still up (don't bring back a swiped one)
        boolean cancel;          // take it down
        boolean actKeep, actOff; // buttons: Keep running, Turn off
        long countdownS = -1;    // show a countdown to this many seconds from now
        long timeoutMs = 0;      // take it down by itself after this long
        Event(int slot) { this.slot = slot; }
        @Override public String toString() {
            if (cancel) return "[" + slot + "] CANCEL";
            return "[" + slot + "]" + (silent ? " (quiet)" : "") + (onlyIfShowing ? " (if up)" : "") + " " + title + " | " + text
                    + (actKeep ? " {Keep}" : "") + (actOff ? " {Off}" : "") + (countdownS >= 0 ? " {" + countdownS + "s}" : "");
        }
    }

    // ---- what we remember between readings ----
    boolean seeded = false;
    String last = "UNK", lastPhase = "", lastMode = "manual", lastRole = "";
    int lastLevel = 0;
    boolean sawStart, litDone, flameDone, lightDone;
    long ranS = -1;
    boolean lastAsk; long lastLeft = -1, askEndedAt = 0;
    boolean lastHi; int lastTrips;
    boolean tempArmed, tempDone; String tempKey = "";
    String warnKey = ""; final Map<String, Long> warnAt = new HashMap<>();
    long failSince = 0; boolean lostShown = false;
    long staleSince = 0; boolean staleShown = false;
    String unit = "F";
    String host = "192.168.1.236";
    long appOffAt = -1_000_000_000L, appKeepAt = -1_000_000_000L;   // set when a notification button sent a command

    static boolean active(String st) { return "RUN".equals(st) || "COOL".equals(st) || "FAULT".equals(st); }

    /** Worth watching closely right now (the app polls faster and keeps the phone awake for it). */
    boolean isActive() {
        return seeded && (active(last) || lastAsk) || (failSince != 0 && active(last));
    }

    /** Running, cooling or asking: check every 10 s and keep the phone awake (not for a fault that just sits there). */
    boolean hot() {
        return seeded && ("RUN".equals(last) || "COOL".equals(last) || lastAsk) || (failSince != 0 && active(last));
    }

    /** Phone left the home WiFi or changed networks: start fresh when it's back. */
    void away() { seeded = false; failSince = 0; staleSince = 0; }

    // ======================================================================
    List<Event> onStatus(Status s, long now, Settings cfg) {
        List<Event> ev = new ArrayList<>();
        unit = s.unit == null ? "F" : s.unit;

        failSince = 0;
        if (lostShown) {
            lostShown = false;
            if (sys) {
                Event e = new Event(N_CTL); e.silent = true; e.onlyIfShowing = true; e.timeoutMs = 30 * 60_000L;
                e.title = per ? "Back in touch with the heater" : "Back in touch with the controller"; e.text = name + (per ? " is " : " are ") + word(s.state, s.level) + ".";
                ev.add(e);
            }
        }

        // controller has lost touch with the heater itself
        if (s.stale) {
            if (staleSince == 0) staleSince = now;
            if (!staleShown && seeded && active(last) && now - staleSince >= STALE_MS) {
                staleShown = true;
                if (cfg.link && per) {
                    Event e = new Event(slot(N_LINK));
                    e.title = "Controller lost touch with the " + lname();
                    e.text = "The controller isn't hearing from the " + lname() + ". It was " + word(last, lastLevel)
                            + ". Check the Nano and the blue-wire hookup.";
                    ev.add(e);
                }
            }
            return ev;
        }
        staleSince = 0;
        if (staleShown) {
            staleShown = false;
            if (per) {
                Event e = new Event(slot(N_LINK)); e.silent = true; e.onlyIfShowing = true; e.timeoutMs = 30 * 60_000L;
                e.title = "Controller's back in touch with the " + lname(); e.text = name + " is " + word(s.state, s.level) + ".";
                ev.add(e);
            }
        }
        if (!s.known()) return ev;                       // heater not answering: hold everything as it is

        final String st = s.state, prev = last;
        final boolean seeding = !seeded;

        if (seeding) {
            seeded = true;
            sawStart = false; litDone = "RUN".equals(s.phase); flameDone = false; lightDone = false; tempDone = false;
            ranS = s.runFor;
            if (sys && s.ask && "RUN".equals(st) && cfg.keep) ev.add(keep(s));
            if (per && "FAULT".equals(st) && cfg.fault) ev.add(fault(s));
            if (sys && s.hi && s.trips > 0 && cfg.hi) { Event e = shutoff(s, true); e.silent = true; ev.add(e); }
        } else if (per) {
            // ---- fault ----
            if ("FAULT".equals(st) && !"FAULT".equals(prev) && cfg.fault) ev.add(fault(s));
            if (!"FAULT".equals(st) && "FAULT".equals(prev)) {
                Event e = new Event(slot(N_FAULT)); e.silent = true; e.onlyIfShowing = true; e.timeoutMs = 30 * 60_000L;
                e.title = sys ? "Fault cleared" : name + " fault cleared"; e.text = name + " is " + word(st, s.level) + ".";
                ev.add(e);
            }

            // ---- starting / lit ----
            boolean started = "RUN".equals(st) && ("OFF".equals(prev) || "FAULT".equals(prev) || "COOL".equals(prev));
            if (started) {
                sawStart = true; flameDone = false; lightDone = false; tempDone = false; ranS = -1;
                litDone = "RUN".equals(s.phase);         // already lit by the time we looked
                if (cfg.start) {
                    Event e = new Event(slot(N_RUN)); e.actOff = true;
                    e.title = name + ("COOL".equals(prev) ? " restarting" : " starting");
                    e.text = litDone ? "Lit, level " + s.level + " · " + modeText(s) : modeText(s);
                    ev.add(e);
                }
            } else if ("RUN".equals(st) && "RUN".equals(s.phase) && !"RUN".equals(lastPhase) && sawStart && !litDone) {
                litDone = true;
                if (cfg.start) {
                    Event e = new Event(slot(N_RUN)); e.silent = true; e.onlyIfShowing = true; e.actOff = true;
                    e.title = name + " lit";
                    e.text = "Lit" + (s.runFor > 0 ? " after " + dur(s.runFor) : "") + ", level " + s.level + roomPart(s);
                    ev.add(e);
                }
            }
        }
        if ("RUN".equals(st) && s.runFor >= 0) ranS = s.runFor;

        // ---- keep running? ----
        if (sys && !seeding && s.ask && !lastAsk && "RUN".equals(st) && cfg.keep) ev.add(keep(s));
        if (sys && !s.ask && lastAsk) {
            askEndedAt = now;
            if (now - appKeepAt > REASON_MS) { Event c = new Event(N_KEEP); c.cancel = true; ev.add(c); }   // leave "Kept running" up
        }

        if (!seeding && per) {
            // ---- shutting down ----
            if ("RUN".equals(prev) && ("COOL".equals(st) || "OFF".equals(st))) {
                String why = stopReason(s, now);
                String ran = ranS > 0 ? " Ran " + dur(ranS) + "." : "";
                if ("COOL".equals(st)) {
                    if (cfg.cool) {
                        Event e = new Event(slot(N_RUN)); e.title = name + " shutting down";
                        e.text = "Cooling down" + why + "." + ran;
                        ev.add(e);
                    }
                } else if (cfg.off || cfg.cool) {                     // went straight to OFF between readings
                    Event e = new Event(slot(N_RUN)); e.title = name + " off";
                    e.text = "Stopped" + why + "." + ran;
                    ev.add(e);
                }
            }
            // ---- cooldown finished ----
            if ("COOL".equals(prev) && "OFF".equals(st)) {
                Event e = new Event(slot(N_RUN)); e.title = name + " off";
                e.text = "Cooldown finished." + (ranS > 0 ? " Ran " + dur(ranS) + "." : "");
                if (cfg.off) ev.add(e);
                else if (cfg.cool) { e.silent = true; e.onlyIfShowing = true; ev.add(e); }   // don't leave "cooling down" up forever
            }
        }
        if (!seeding && sys) {
            // ---- master shut-off ----
            if (s.hi && s.trips > lastTrips && cfg.hi) ev.add(shutoff(s, lastTrips == 0));
            if (!s.hi && lastHi && lastTrips > 0) {
                Event e = new Event(N_SAFE); e.silent = true; e.onlyIfShowing = true; e.timeoutMs = 2 * 3600_000L;
                e.title = "Room's back under " + t(s.hiClear); e.text = per ? "The heater can be started again." : "The heaters can be started again.";
                ev.add(e);
            }
        }

        // ---- flame-out / won't light (once per run) ----
        String a = s.alert == null ? "" : s.alert;
        if (per && "RUN".equals(st)) {
            if (!flameDone && a.contains("flame may have gone out")) {
                flameDone = true;
                if (cfg.fault) { Event e = new Event(slot(N_FAULT)); e.title = per && !sys ? name + ": flame-out?" : "Flame-out?"; e.text = a; ev.add(e); }
            }
            if (!lightDone && (a.contains("may not have lit") || a.startsWith("Still trying to light"))) {
                lightDone = true;
                if (cfg.fault) { Event e = new Event(slot(N_FAULT)); e.title = name + " may not have lit"; e.text = a; ev.add(e); }
            }
        }

        // ---- other warnings from the controller ----
        String cat = sys ? warnCat(a) : null;
        if (cat == null) warnKey = "";
        else if (!cat.equals(warnKey)) {
            warnKey = cat;
            Long at = warnAt.get(cat);
            if (at == null || now - at >= WARN_REPEAT_MS) {
                warnAt.put(cat, now);
                if (cfg.warn) { Event e = new Event(N_WARN); e.title = warnTitle(a); e.text = a; ev.add(e); }
            }
        }

        // ---- temperature reached ----
        if (sys) tempCheck(s, cfg, ev);

        last = st; lastPhase = s.phase == null ? "" : s.phase; lastMode = s.mode; lastLevel = s.level; lastRole = s.role == null ? "" : s.role;
        lastAsk = s.ask; lastLeft = s.left; lastHi = s.hi; lastTrips = s.trips;
        return ev;
    }

    /** No answer from the controller (the phone is still on the same WiFi it last reached it on). */
    List<Event> onFail(long now, Settings cfg) {
        List<Event> ev = new ArrayList<>();
        if (!seeded || !sys) return ev;
        if (failSince == 0) failSince = now;
        if (!lostShown && active(last) && now - failSince >= LOST_MS) {
            lostShown = true;
            if (cfg.link) {
                Event e = new Event(N_CTL);
                e.title = "Can't reach the heater controller";
                e.text = "No answer from " + host + " for " + dur((now - failSince) / 1000) + (per ? ". The heater was " : ". Last seen: ")
                        + word(last, lastLevel) + ".";
                ev.add(e);
            }
        }
        return ev;
    }

    // ======================================================================
    void tempCheck(Status s, Settings cfg, List<Event> ev) {
        double target; boolean on;
        if ("thermo".equals(s.mode)) { target = s.sp; on = cfg.temp; }
        else if ("frost".equals(s.mode)) { target = s.frostOff; on = cfg.temp; }
        else { target = cfg.manualTargetC; on = cfg.manualTemp; }
        String key = s.mode + ":" + Math.round(target * 10);
        if (!key.equals(tempKey)) { tempKey = key; tempArmed = false; tempDone = false; }
        if (!on || Double.isNaN(target) || Double.isNaN(s.roomC)) return;
        if (s.roomC < target - HYST_C) tempArmed = true;
        if (tempArmed && !tempDone && "RUN".equals(s.state) && s.roomC >= target - 0.05) {
            tempArmed = false; tempDone = true;                    // once per run
            Event e = new Event(N_TEMP);
            e.title = "Room's up to " + t(target);
            if ("thermo".equals(s.mode)) e.text = "Thermostat setpoint reached. It'll hold it there.";
            else if ("frost".equals(s.mode)) e.text = "Frost guard's stop temperature. It'll shut off, or idle if it's a cold night.";
            else { e.text = "Your Manual target. " + (per ? "The heater's still running at level " + s.level + "." : "The heaters are still running."); e.actOff = true; }
            ev.add(e);
        }
    }

    String stopReason(Status s, long now) {
        if (s.hi) return " (master shut-off: the room hit " + t(s.hiLimit) + ")";
        if (now - appOffAt <= REASON_MS) return " (turned off from your phone)";
        if ("helper".equals(s.role) || "helper".equals(lastRole)) return " (it was helping - the room's up to temperature)";
        if (askEndedAt != 0 && now - askEndedAt <= REASON_MS && now - appKeepAt > REASON_MS && lastLeft >= 0 && lastLeft <= 30)
            return " (nobody answered Keep running?)";
        if ("thermo".equals(s.mode)) return " (Thermostat mode)";
        if ("frost".equals(s.mode)) return " (Frost guard)";
        return "";
    }

    Event keep(Status s) {
        Event e = new Event(N_KEEP); e.actKeep = true; e.actOff = true;
        e.title = "Still need the heater?";
        e.text = s.alert != null && s.alert.startsWith("Running")
                ? s.alert : "Long run in Manual. It shuts off in about 15 min unless you tap Keep running.";
        if (s.left >= 0) e.countdownS = s.left;
        return e;
    }

    Event fault(Status s) {
        Event e = new Event(slot(N_FAULT));
        e.title = name + " fault" + (s.ecode >= 0 ? String.format(Locale.US, " E-%02d", s.ecode) : "");
        e.text = s.alert != null && !s.alert.isEmpty() ? s.alert : "The " + lname() + " stopped on a fault.";
        return e;
    }

    Event shutoff(Status s, boolean first) {
        Event e = new Event(N_SAFE);
        e.title = first ? "Master shut-off" : "Master shut-off again";
        e.text = first
                ? "The room hit " + t(s.hiLimit) + ", so " + (per ? "the heater was" : "the heaters were") + " turned off. No starts until it's under " + t(s.hiClear)
                  + (Double.isNaN(s.roomC) ? "." : " (room " + t(s.roomC) + " now).")
                : "Someone started it at the heater's display with the room still over " + t(s.hiLimit) + ". Turned off again.";
        return e;
    }

    /** "Heater 2: Supply is ..." -> "Supply is ..." (v2.0 banner alerts name the heater). */
    static String bare(String a) { return a != null && a.matches("^Heater [0-9]: .*") ? a.substring(10) : a; }

    static String warnCat(String a) {
        if (a == null || a.isEmpty()) return null;
        a = bare(a);
        if (a.startsWith("Master shut-off") || a.startsWith("Running ") || a.startsWith("Heater stopped on a fault")
                || a.startsWith("Stopped on a fault")
                || a.contains("flame may have gone out") || a.contains("may not have lit") || a.startsWith("Still trying to light")
                || a.startsWith("The glow plug came back on"))
            return null;                                   // covered by their own notifications
        String k = a.replaceAll("[0-9][0-9.,]*", "#");
        return k.length() > 32 ? k.substring(0, 32) : k;
    }

    static String warnTitle(String a) {
        String who = a != null && a.matches("^Heater [0-9]: .*") ? a.substring(0, 8) + ": " : "";
        String t = warnTitle0(bare(a));
        return who.isEmpty() || t.startsWith("Shed") || t.startsWith("Room") || t.startsWith("Auto") || t.startsWith("Both") ? t : who + t;
    }
    static String warnTitle0(String a) {
        String l = a.toLowerCase(Locale.US);
        if (l.contains("battery")) return "Battery getting low";
        if (l.contains("check the charger")) return "Supply voltage high";
        if (l.startsWith("the room is at")) return "Shed's near freezing";
        if (l.contains("room sensor") || l.contains("no room temperature")) return "Room sensor not reading";
        if (l.startsWith("chamber")) return "Chamber running cold";
        if (l.contains("auto paused")) return "Auto mode paused";
        if (l.startsWith("both glow plugs")) return "Both glow plugs on at once";
        return "Heater warning";
    }

    String modeText(Status s) {
        StringBuilder b = new StringBuilder();
        b.append("thermo".equals(s.mode) ? "Thermostat" : "frost".equals(s.mode) ? "Frost guard" : "Manual");
        if (!Double.isNaN(s.roomC)) b.append(" · room ").append(t(s.roomC));
        if ("thermo".equals(s.mode) && !Double.isNaN(s.sp)) b.append(" · set ").append(t(s.sp));
        if ("frost".equals(s.mode) && !Double.isNaN(s.frostOff)) b.append(" · stops at ").append(t(s.frostOff));
        return b.toString();
    }

    String roomPart(Status s) { return Double.isNaN(s.roomC) ? "" : " · room " + t(s.roomC); }

    static String word(String st, int level) {
        if ("RUN".equals(st)) return level > 0 ? "running (level " + level + ")" : "running";
        if ("COOL".equals(st)) return "cooling down";
        if ("FAULT".equals(st)) return "stopped on a fault";
        if ("OFF".equals(st)) return "off";
        return "not answering";
    }

    String t(double c) { return fmtT(c, unit); }

    static String fmtT(double c, String unit) {
        if (Double.isNaN(c)) return "--";
        if ("C".equals(unit)) return String.format(Locale.US, "%.1f°C", Math.round(c * 2) / 2.0);
        return Math.round(c * 9 / 5 + 32) + "°F";
    }

    static String dur(long s) {
        if (s < 0) s = 0;
        long h = s / 3600, m = (s % 3600) / 60, sec = s % 60;
        if (h > 0) return h + "h " + m + "m";
        if (m > 0 && m < 10 && sec > 0) return m + "m " + sec + "s";     // light-up times: 1m 35s
        if (m > 0) return m + " min";
        return s + " s";
    }
}
