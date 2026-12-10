package com.jr.shedheater;

import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.os.SystemClock;

/**
 * The buttons on the notifications: Keep running, Turn off, Stop watching.
 * Not reachable from other apps - only our own notifications can send these.
 */
public class ActionReceiver extends BroadcastReceiver {
    static final String KEEP = "com.jr.shedheater.KEEP", OFF = "com.jr.shedheater.OFF", STOPW = "com.jr.shedheater.STOPW";

    @Override
    public void onReceive(final Context ctx, Intent intent) {
        final String what = intent.getAction();
        if (STOPW.equals(what)) {                     // until the heater's been off; START in the app clears it too
            WatchService.muted = true;
            WatchService.stop(ctx);
            return;
        }
        if (!KEEP.equals(what) && !OFF.equals(what)) return;
        final int slot = intent.getIntExtra("slot", Detector.N_KEEP);
        final Context app = ctx.getApplicationContext();
        final PendingResult done = goAsync();
        new Thread(new Runnable() {
            public void run() {
                try { press(app, KEEP.equals(what), slot); }
                finally { WatchService.pokeNow(); done.finish(); }
            }
        }).start();
    }

    static void press(Context c, boolean keep, int slot) {
        Status last = WatchService.lastStatus;
        boolean fromSticky = slot == WatchService.ID_ON;            // the sticky note updates itself
        if (fromSticky) slot = Detector.N_RUN;
        Detector.Event e = new Detector.Event(slot);
        e.silent = true;
        try {
            if (keep) {
                WatchService.get(null, Prefs.url(c) + "api/keep", 8000);
                WatchService.appKeepAt = SystemClock.elapsedRealtime();
                int min = last != null ? last.mtMin : 180;
                e.title = "Kept running";
                e.text = "It'll ask again in " + hours(min) + ".";
                e.timeoutMs = 10 * 60_000L;
            } else {
                WatchService.get(null, Prefs.url(c) + "api/cmd?c=off&h=all", 8000);    // v2.0: both (controller 1.9.x ignores h)
                WatchService.appOffAt = SystemClock.elapsedRealtime();
                boolean two = WatchService.lastHeatersCount() > 1;
                e.title = two ? "Turning the heaters off" : "Turning the heater off";
                e.text = (two ? "One after the other (glow plugs never together), each cools down a few minutes, then shuts off."
                              : "It cools down for a few minutes, then shuts off.")
                        + (last != null && !"manual".equals(last.mode) ? " The controller's in Manual now, same as STOP on the page." : "");
                e.timeoutMs = 15 * 60_000L;
                if (slot != Detector.N_KEEP) WatchService.post(c, cancel(Detector.N_KEEP));
                if (fromSticky) return;
            }
        } catch (WatchService.HttpError err) {
            if (keep && err.code == 409) { e.title = "Nothing to keep"; e.text = "That run already ended."; e.timeoutMs = 5 * 60_000L; }
            else { e.title = "The heater said no"; e.text = err.body; e.timeoutMs = 10 * 60_000L; }
        } catch (Exception err) {
            e.silent = false;
            e.title = "Couldn't reach the heater";
            e.text = "Is the phone on the home WiFi? Try again, or open the app.";
            e.actKeep = keep; e.actOff = true;
        }
        WatchService.post(c, e);
    }

    static Detector.Event cancel(int slot) { Detector.Event e = new Detector.Event(slot); e.cancel = true; return e; }

    static String hours(int min) {
        int h = min / 60, m = min % 60;
        if (h == 0) return m + " min";
        return (h == 1 ? "1 hour" : h + " hours") + (m > 0 ? " " + m + " min" : "");
    }
}
