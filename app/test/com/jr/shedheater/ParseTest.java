package com.jr.shedheater;

import org.json.JSONObject;

import java.nio.file.Files;
import java.nio.file.Paths;
import java.util.List;

/** The real /api/status from the shed (Nov 4 2026, heater off) through the parser and the Detector. */
public class ParseTest {
    static int fails = 0;
    static void expect(String what, boolean ok) { System.out.println((ok ? "   ok   " : "   FAIL ") + what); if (!ok) fails++; }

    public static void main(String[] a) throws Exception {
        String live = new String(Files.readAllBytes(Paths.get(a[0])), "UTF-8");
        Status s = StatusJson.parse(live);
        expect("state OFF", "OFF".equals(s.state));
        expect("room 12.0 C (54 F)", Math.abs(s.roomC - 12.0) < 1e-9 && "54°F".equals(Detector.fmtT(s.roomC, s.unit)));
        expect("chamber null -> NaN", Double.isNaN(s.chamberC));
        expect("mode manual, sp 20 (68 F)", "manual".equals(s.mode) && "68°F".equals(Detector.fmtT(s.sp, "F")));
        expect("keep-running: on, 180 min, not asking", s.mtOn && s.mtMin == 180 && !s.ask && s.left == -1);
        expect("limits 75 / 70 F", "75°F".equals(Detector.fmtT(s.hiLimit, "F")) && "70°F".equals(Detector.fmtT(s.hiClear, "F")));
        expect("runFor -1, unit F, not stale", s.runFor == -1 && "F".equals(s.unit) && !s.stale && s.known());

        // the same reading, edited into a run that gets asked "keep running?"
        Detector d = new Detector(); Settings cfg = new Settings(); long now = 0;
        d.onStatus(s, now += 10000, cfg);
        JSONObject j = new JSONObject(live);
        j.put("state", "RUN").put("phase", "RUN").put("level", 4).put("chamberC", 180.5);
        j.getJSONObject("stats").put("runFor", 10800);
        j.getJSONObject("room").put("t", JSONObject.NULL);
        Status r = StatusJson.parse(j.toString());
        expect("room null -> NaN", Double.isNaN(r.roomC));
        List<Detector.Event> ev = d.onStatus(r, now += 10000, cfg);
        System.out.println("   " + ev);
        expect("start seen", ev.size() == 1 && ev.get(0).title.equals("Heater starting") && ev.get(0).text.equals("Lit, level 4 · Manual"));
        j.getJSONObject("safe").put("ask", true).put("left", 899);
        j.put("alert", "Running 3h 00m in Manual. Still need it? It shuts off in 15 min unless you tap Keep running.").put("alertLvl", "warn");
        ev = d.onStatus(StatusJson.parse(j.toString()), now += 10000, cfg);
        System.out.println("   " + ev);
        expect("keep asked with countdown", ev.size() == 1 && ev.get(0).slot == Detector.N_KEEP && ev.get(0).countdownS == 899);
        System.out.println(fails == 0 ? "ALL PASSED" : fails + " FAILED");
        System.exit(fails == 0 ? 0 : 1);
    }
}
