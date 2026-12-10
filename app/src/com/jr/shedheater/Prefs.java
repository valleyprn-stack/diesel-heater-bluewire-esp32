package com.jr.shedheater;

import android.content.Context;
import android.content.SharedPreferences;

/** Saved app settings: controller address, notifications on/off and each toggle. */
final class Prefs {
    static final String ON = "n_on", START = "n_start", COOL = "n_cool", OFF = "n_off", TEMP = "n_temp",
            MTEMP = "n_mtemp", MTARGET = "n_mtarget", KEEP = "n_keep", HI = "n_hi", FAULT = "n_fault",
            WARN = "n_warn", LINK = "n_link", ASKED = "n_asked", UNIT = "unit";

    static SharedPreferences p(Context c) { return c.getSharedPreferences("shedheater", Context.MODE_PRIVATE); }

    static String url(Context c) { return p(c).getString("url", MainActivity.DEFAULT_URL); }

    static boolean enabled(Context c) { return p(c).getBoolean(ON, true); }

    static String unit(Context c) { return p(c).getString(UNIT, "F"); }

    static Settings settings(Context c) {
        SharedPreferences p = p(c);
        Settings s = new Settings();
        s.start = false;                    // v1.2: the sticky "Heater on" note covers starting / lit
        s.cool = p.getBoolean(COOL, true);
        s.off = p.getBoolean(OFF, true);
        s.temp = p.getBoolean(TEMP, true);
        s.manualTemp = p.getBoolean(MTEMP, false);
        s.manualTargetC = p.getFloat(MTARGET, 18.33f);
        s.keep = p.getBoolean(KEEP, true);
        s.hi = p.getBoolean(HI, true);
        s.fault = p.getBoolean(FAULT, true);
        s.warn = p.getBoolean(WARN, true);
        s.link = p.getBoolean(LINK, true);
        return s;
    }
}
