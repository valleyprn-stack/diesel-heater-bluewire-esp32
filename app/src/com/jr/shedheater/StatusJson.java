package com.jr.shedheater;

import org.json.JSONArray;
import org.json.JSONObject;

/**
 * Reads the controller's /api/status JSON. Only org.json, so it's tested on a PC.
 * v2.0: firmware 2.0 sends "heaters":[{...},{...}] - parseSet() gives one Status per heater plus a
 * "system" one (the controller's top-level fields: room, mode, safety, the banner alert). Firmware
 * 1.9.x has no list: that's one heater, and it's both.
 */
final class StatusJson {
    static double num(JSONObject o, String k) {
        if (o == null || o.isNull(k)) return Double.NaN;
        return o.optDouble(k, Double.NaN);
    }

    static final class Set {
        Status sys;                  // shared things (temperature reached, keep running?, master shut-off, warnings)
        Status[] heaters;            // one per heater that's plugged in (heater 2 not seen: just heater 1)
        boolean v2;                  // controller 2.0 (two heaters possible)
    }

    /** Top-level fields only - firmware 1.9.x, or the "system" view of 2.0. */
    static Status parse(String json) throws Exception { return parse(new JSONObject(json)); }

    static Status parse(JSONObject j) {
        Status s = new Status();
        heater(j, s);
        shared(j, s);
        s.alert = j.optString("alert", "");
        s.alertLvl = j.optString("alertLvl", "");
        JSONObject st = j.optJSONObject("stats");
        if (st != null) s.runFor = st.optLong("runFor", -1);
        return s;
    }

    static void heater(JSONObject h, Status s) {
        s.state = h.optString("state", "UNK");
        s.phase = h.optString("phase", "");
        s.level = h.optInt("level", 0);
        s.ecode = h.optInt("ecode", -1);
        s.stale = h.optBoolean("stale", false);
        s.chamberC = num(h, "chamberC");
    }

    static void shared(JSONObject j, Status s) {
        s.unit = "C".equals(j.optString("unit", "F")) ? "C" : "F";
        JSONObject room = j.optJSONObject("room");
        s.roomC = num(room, "t");
        JSONObject au = j.optJSONObject("auto");
        if (au != null) {
            s.mode = au.optString("mode", "manual");
            s.sp = num(au, "sp");
            s.frostOff = num(au, "frostOff");
        }
        JSONObject sf = j.optJSONObject("safe");
        if (sf != null) {
            s.hi = sf.optBoolean("hi", false);
            s.trips = sf.optInt("trips", 0);
            double lim = num(sf, "limit"), clr = num(sf, "clear");
            if (!Double.isNaN(lim)) s.hiLimit = lim;
            if (!Double.isNaN(clr)) s.hiClear = clr;
            s.ask = sf.optBoolean("ask", false);
            s.left = sf.optLong("left", -1);
            s.mtOn = sf.optBoolean("mtOn", true);
            s.mtMin = sf.optInt("mtMin", 180);
        }
    }

    static Set parseSet(String json) throws Exception {
        JSONObject j = new JSONObject(json);
        Set out = new Set();
        out.sys = parse(j);
        JSONArray hs = j.optJSONArray("heaters");
        if (hs == null) {                                        // controller 1.9.x: one heater
            out.sys.n = 1;
            out.heaters = new Status[] { out.sys };
            return out;
        }
        out.v2 = true;
        out.sys.n = 0;
        java.util.List<Status> list = new java.util.ArrayList<>();
        for (int i = 0; i < hs.length(); i++) {
            JSONObject h = hs.getJSONObject(i);
            Status s = new Status();
            s.n = h.optInt("n", i + 1);
            s.seen = h.optBoolean("seen", true);
            if (!s.seen && s.n > 1) continue;                    // heater 2 not plugged in
            heater(h, s);
            shared(j, s);
            s.role = h.optString("role", "");
            s.alert = h.optString("alert", "");
            s.alertLvl = h.optString("alertLvl", "");
            JSONObject st = h.optJSONObject("stats");
            if (st != null) s.runFor = st.optLong("runFor", -1);
            list.add(s);
        }
        out.heaters = list.toArray(new Status[0]);
        return out;
    }
}
