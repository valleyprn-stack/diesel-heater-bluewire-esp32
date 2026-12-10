package com.jr.shedheater;

import org.json.JSONArray;
import org.json.JSONObject;

import java.nio.file.Files;
import java.nio.file.Paths;
import java.util.ArrayList;
import java.util.List;

/**
 * v2.0: a controller 2.0 /api/status (made by the firmware itself in the host harness, both heaters
 * off) edited through a two-heater evening, through parseSet + the per-heater and shared Detectors,
 * the way WatchService runs them.
 */
public class DualTest {
    static int fails = 0;
    static void expect(String what, boolean ok) { System.out.println((ok ? "   ok   " : "   FAIL ") + what); if (!ok) fails++; }
    static Detector sys = new Detector(0, true, false);
    static Detector[] hd = { new Detector(0, false, true), new Detector(1, false, true) };
    static Settings cfg = new Settings();
    static long now = 0;
    static List<Detector.Event> got = new ArrayList<>();

    static List<Detector.Event> feed(JSONObject j) throws Exception {
        StatusJson.Set set = StatusJson.parseSet(j.toString());
        List<Detector.Event> ev = new ArrayList<>(sys.onStatus(set.sys, now += 10000, cfg));
        boolean two = set.heaters.length > 1;
        sys.name = two ? "Heaters" : "Heater";
        for (Status h : set.heaters) { Detector d = hd[h.n == 2 ? 1 : 0]; d.name = two ? "Heater " + h.n : "Heater"; ev.addAll(d.onStatus(h, now, cfg)); }
        for (Detector.Event e : ev) System.out.println("      " + e);
        got.addAll(ev);
        return ev;
    }
    static JSONObject h(JSONObject j, int n) { return j.getJSONArray("heaters").getJSONObject(n - 1); }
    static void set(JSONObject j, int n, String state, String phase, int level) {
        h(j, n).put("state", state).put("phase", phase).put("level", level);
    }
    static boolean has(List<Detector.Event> ev, int slot, String title) {
        for (Detector.Event e : ev) if (e.slot == slot && e.title.equals(title)) return true;
        return false;
    }

    public static void main(String[] a) throws Exception {
        JSONObject j = new JSONObject(new String(Files.readAllBytes(Paths.get(a[0])), "UTF-8"));
        StatusJson.Set s0 = StatusJson.parseSet(j.toString());
        expect("v2 status, two heaters", s0.v2 && s0.heaters.length == 2 && s0.heaters[1].n == 2);
        feed(j); feed(j);
        expect("seeding says nothing", got.isEmpty());

        System.out.println("  heater 1 starts, then heater 2 (helper)");
        set(j, 1, "RUN", "PREHEAT", 6); h(j, 1).put("role", "lead");
        List<Detector.Event> ev = feed(j);
        expect("Heater 1 starting in slot 10", has(ev, 10, "Heater 1 starting"));
        set(j, 1, "RUN", "RUN", 6); feed(j);
        set(j, 2, "RUN", "START", 6); h(j, 2).put("role", "helper");
        ev = feed(j);
        expect("Heater 2 starting in slot 20 (its own)", has(ev, 20, "Heater 2 starting"));

        System.out.println("  helper done: heater 2 shuts down, heater 1 keeps going");
        set(j, 2, "COOL", "SHUTDOWN", 0); h(j, 2).put("role", "");
        ev = feed(j);
        boolean ok = false; for (Detector.Event e : ev) if (e.slot == 20 && e.title.equals("Heater 2 shutting down") && e.text.contains("helping")) ok = true;
        expect("Heater 2 shutting down, says it was helping", ok);
        expect("nothing for heater 1", !has(ev, 10, "Heater 1 shutting down"));
        set(j, 2, "OFF", "IDLE", 0); ev = feed(j);
        expect("Heater 2 off", has(ev, 20, "Heater 2 off"));

        System.out.println("  heater 2 faults later, battery warning on the banner, master shut-off");
        set(j, 2, "FAULT", "FAULT", 0); h(j, 2).put("ecode", 8).put("alert", "Stopped on a fault E-08 (tentative).");
        ev = feed(j);
        expect("Heater 2 fault E-08 in slot 24", has(ev, 24, "Heater 2 fault E-08"));
        j.put("alert", "Heater 2: Supply is 10 V at idle - the battery is getting low.").put("alertLvl", "bad");
        ev = feed(j);
        expect("shared warning names the heater", has(ev, 15, "Heater 2: Battery getting low"));
        j.put("alert", "");
        j.getJSONObject("safe").put("hi", true).put("trips", 1);
        ev = feed(j);
        ok = false; for (Detector.Event e : ev) if (e.slot == 13 && e.text.contains("the heaters were turned off")) ok = true;
        expect("master shut-off once, plural", ok && ev.size() == 1);

        System.out.println("  heater 2 unplugged (not seen): only heater 1 left, names drop the number");
        j.getJSONObject("safe").put("hi", false).put("trips", 0);
        h(j, 2).put("seen", false);
        StatusJson.Set s1 = StatusJson.parseSet(j.toString());
        expect("one heater listed", s1.heaters.length == 1 && s1.heaters[0].n == 1);
        set(j, 1, "COOL", "SHUTDOWN", 0);
        ev = feed(j);
        expect("plain 'Heater shutting down' with one heater", has(ev, 10, "Heater shutting down"));

        System.out.println("  old controller (1.9.x JSON, no heater list)");
        JSONObject old = new JSONObject(j.toString()); old.remove("heaters");
        StatusJson.Set s2 = StatusJson.parseSet(old.toString());
        expect("v1 = one heater, same object as the system status", !s2.v2 && s2.heaters.length == 1 && s2.heaters[0] == s2.sys);

        System.out.println(fails == 0 ? "ALL PASSED" : fails + " FAILED");
        System.exit(fails == 0 ? 0 : 1);
    }
}
