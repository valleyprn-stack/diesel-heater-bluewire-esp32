package com.jr.shedheater;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Service;
import android.content.Context;
import android.content.Intent;
import android.content.pm.ServiceInfo;
import android.graphics.drawable.Icon;
import android.net.ConnectivityManager;
import android.net.Network;
import android.net.NetworkCapabilities;
import android.net.Uri;
import android.os.Build;
import android.os.Handler;
import android.os.HandlerThread;
import android.os.IBinder;
import android.os.PowerManager;
import android.os.SystemClock;
import android.service.notification.StatusBarNotification;

import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.util.Collections;
import java.util.List;

/**
 * Watches the heater WHILE IT'S ON and posts the notifications (v1.2).
 *
 * v2.0: two heaters. Watches while EITHER is on; one Detector per heater + one for the shared
 * notifications (see Detector); the sticky note shows both ("Heaters on - H1 level 4 · H2 lighting").
 *
 *  - Starts when the app sees the heater running (the page's own status checks, or you pressing
 *    START in the app), shows a sticky "Heater on" notification with the run time for as long as
 *    it's on, and stops itself once the heater is off. Nothing runs and nothing asks the
 *    controller while the heater's off.
 *  - While it's on: asks /api/status every 10 s running or cooling (and keeps the phone awake for
 *    that), every 30 s faulted.
 *  - Off the home WiFi it can't check: the sticky note says the heater was on when you left, and
 *    it picks back up when the phone is home.
 *  - After a phone restart or an app update it checks once and only stays if the heater's on.
 *  - A heater started at its own display, or by the thermostat / frost guard, while the app is
 *    closed isn't noticed until you open the app.
 */
public class WatchService extends Service {
    static final String CH_ON = "running", CH_RUN = "runs", CH_TEMP = "temp", CH_KEEP = "keep",
            CH_SAFE = "safety", CH_WARN = "warn", CH_LINK = "link";
    static final String OLD_CH_WATCH = "watch";          // v1.1's always-there channel, removed
    static final int ID_ON = 1, ID_TEST = 99;
    static final int FLAME = 0xffff8c32;
    static final long FAST_MS = 10_000, SLOW_MS = 30_000, AWAY_MS = 60_000;

    static volatile WatchService me;
    static volatile String line = "Not watching";      // what it's doing, for the Notifications page
    static volatile Status lastStatus;
    static int lastHeatersCount() { WatchService w = me; return w == null ? 1 : w.lastHeaters.length; }
    static volatile long lastOkAt = 0;
    static volatile long appOffAt = -1_000_000_000L, appKeepAt = -1_000_000_000L;
    static volatile boolean muted = false;              // "Stop watching" tapped: not again until the heater's been seen off
    static volatile long graceUntil = 0;                // keep at it this long even if it can't check yet (set before the
                                                        // service starts, so its very first check already knows)
    static volatile boolean graceIsStart = false;       // ...and START was pressed: an "off" reading doesn't count yet either

    HandlerThread thread;
    Handler h;
    PowerManager.WakeLock wake;
    ConnectivityManager.NetworkCallback netCb;
    final Detector det = new Detector();                       // controller 1.9.x: one heater, does it all
    final Detector sysDet = new Detector(0, true, false);       // v2.0: shared notifications
    final Detector[] hDet = { new Detector(0, false, true), new Detector(1, false, true) };   // v2.0: each heater's own
    boolean v2 = false;
    Status[] lastHeaters = new Status[0];
    Detector[] dets() { return v2 ? new Detector[] { sysDet, hDet[0], hDet[1] } : new Detector[] { det }; }
    Detector main() { return v2 ? sysDet : det; }
    boolean hot() { for (Detector d : dets()) if (d.hot()) return true; return false; }
    void away() { for (Detector d : dets()) d.away(); }
    long lastNet = 0;
    boolean everOn = false;
    String stickyKey = "";
    long chronoBase = 0;
    Notification current;

    final Runnable tick = new Runnable() { public void run() { tick(); } };

    // ---------------- start / stop ----------------
    static boolean canNotify(Context c) {
        return ((NotificationManager) c.getSystemService(NOTIFICATION_SERVICE)).areNotificationsEnabled();
    }

    static boolean allowed(Context c) { return Prefs.enabled(c) && canNotify(c); }

    /** Watch the heater (or check right now if already watching). */
    static void watch(Context c, long graceMs) { watch(c, graceMs, false); }

    /**
     * graceMs: keep trying this long even if it can't reach the controller yet (phone just booted).
     * starting: START was just pressed, so an "off" reading inside the grace doesn't end it either.
     */
    static void watch(Context c, long graceMs, boolean starting) {
        if (!allowed(c) || muted) return;
        if (graceMs > 0) {
            long until = SystemClock.elapsedRealtime() + graceMs;
            if (until > graceUntil) { graceUntil = until; graceIsStart = starting; }
        }
        try { c.startForegroundService(new Intent(c, WatchService.class)); }
        catch (RuntimeException e) { line = "Android wouldn't let it start - open the app"; }
    }

    static void stop(Context c) { c.stopService(new Intent(c, WatchService.class)); }

    /** Check right now (after a notification button). */
    static void pokeNow() {
        WatchService s = me;
        if (s != null) { s.h.removeCallbacks(s.tick); s.h.post(s.tick); }
    }

    @Override
    public void onCreate() {
        super.onCreate();
        channels(this);
        current = sticky("Checking the heater", "", 0, false);
        goForeground();
        wake = ((PowerManager) getSystemService(POWER_SERVICE)).newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "ShedHeater:watch");
        wake.setReferenceCounted(false);
        thread = new HandlerThread("heater-watch");
        thread.start();
        h = new Handler(thread.getLooper());
        me = this;
        netCb = new ConnectivityManager.NetworkCallback() {               // back on WiFi: check right away
            @Override public void onAvailable(Network n) { pokeNow(); }
        };
        try { ((ConnectivityManager) getSystemService(CONNECTIVITY_SERVICE)).registerDefaultNetworkCallback(netCb); }
        catch (RuntimeException e) { netCb = null; }
        h.post(tick);
    }

    @Override
    public int onStartCommand(Intent intent, int flags, int startId) {
        goForeground();                                                   // every start needs it
        if (!allowed(this)) { stopSelf(); return START_NOT_STICKY; }
        pokeNow();
        return START_STICKY;                                              // killed mid-run: Android restarts it, it checks, it stays or goes
    }

    @Override
    public void onDestroy() {
        me = null;
        if (netCb != null) try { ((ConnectivityManager) getSystemService(CONNECTIVITY_SERVICE)).unregisterNetworkCallback(netCb); } catch (RuntimeException e) { /* gone */ }
        h.removeCallbacksAndMessages(null);
        thread.quitSafely();
        if (wake.isHeld()) wake.release();
        stopForeground(STOP_FOREGROUND_REMOVE);
        line = "Not watching";
        super.onDestroy();
    }

    @Override public IBinder onBind(Intent i) { return null; }

    // ---------------- the check ----------------
    void tick() {
        h.removeCallbacks(tick);
        try { check(); }
        catch (Throwable t) {                                     // never let one bad reading kill the watcher
            line = "Hiccup: " + t.getClass().getSimpleName();
            h.postDelayed(tick, SLOW_MS);
        }
    }

    void check() {
        long now = SystemClock.elapsedRealtime();
        Settings cfg = Prefs.settings(this);
        String home = Prefs.url(this);
        for (Detector d : new Detector[] { det, sysDet, hDet[0], hDet[1] }) {
            d.host = Uri.parse(home).getHost(); d.appOffAt = appOffAt; d.appKeepAt = appKeepAt;
        }
        boolean grace = now < graceUntil;

        ConnectivityManager cm = (ConnectivityManager) getSystemService(CONNECTIVITY_SERVICE);
        Network net = cm.getActiveNetwork();
        NetworkCapabilities nc = net == null ? null : cm.getNetworkCapabilities(net);
        boolean wifi = nc != null && (nc.hasTransport(NetworkCapabilities.TRANSPORT_WIFI)
                || nc.hasTransport(NetworkCapabilities.TRANSPORT_ETHERNET));
        List<Detector.Event> ev = Collections.emptyList();
        boolean done = false;
        long next;
        if (!wifi) {
            away();
            lastNet = 0;
            line = "The phone isn't on WiFi";
            if (!everOn && !grace) done = true;
            else if (everOn) show("Heater was on when you left", "The phone isn't on the home WiFi, so it can't check. Picks back up when you're home.", 0, false);
            else show("Checking the heater", "Waiting for WiFi", 0, false);
            next = AWAY_MS;
        } else {
            long handle = net.getNetworkHandle();
            try {
                StatusJson.Set set = StatusJson.parseSet(get(net, home + "api/status", 6000));
                if (set.v2 != v2) { v2 = set.v2; away(); }                 // controller changed firmware: start fresh
                if (lastNet != 0 && handle != lastNet) away();             // a different network than last time: start fresh
                lastNet = handle;
                Status s = set.sys;
                boolean on = s.ask, known = true;
                if (v2) {
                    boolean two = set.heaters.length > 1;
                    sysDet.name = two ? "Heaters" : "Heater";
                    ev = new java.util.ArrayList<>(sysDet.onStatus(s, now, cfg));
                    for (Status h : set.heaters) {
                        Detector d = hDet[h.n == 2 ? 1 : 0];
                        d.name = two ? "Heater " + h.n : "Heater";
                        ev.addAll(d.onStatus(h, now, cfg));
                        if (Detector.active(h.state)) on = true;
                        if (!h.known()) known = false;
                    }
                    lastHeaters = set.heaters;
                } else {
                    ev = det.onStatus(s, now, cfg);
                    on = on || Detector.active(s.state);
                    known = s.known();
                    lastHeaters = new Status[] { s };
                }
                lastStatus = s;
                lastOkAt = now;
                if (!s.unit.equals(Prefs.unit(this))) Prefs.p(this).edit().putString(Prefs.UNIT, s.unit).apply();
                if (on) { everOn = true; graceUntil = 0; grace = false; }
                if (!on && (known || !everOn) && !(grace && graceIsStart)) done = true;   // they're off: job done
                else if (v2) stickyFor2(s, set.heaters);
                else stickyFor(s);
                line = summary(s);
            } catch (Exception e) {
                if (handle != lastNet) away(); else ev = main().onFail(now, cfg);
                line = "Can't reach the heater at " + det.host;
                if (!everOn && !grace) done = true;
                else show("Can't reach the heater", everOn ? "Last seen: " + Detector.word(main().last, main().lastLevel) + ". Still trying." : "Still trying.", 0, false);
            }
            next = hot() || grace ? FAST_MS : SLOW_MS;
        }
        for (Detector.Event e : ev) post(this, e);
        if (done) {
            if (wake.isHeld()) wake.release();
            line = "Not watching: the heater's off";
            stopSelf();
            return;
        }
        if (wifi && (hot() || grace)) wake.acquire(5 * 60_000L);   // renewed every check while it's running
        else if (wake.isHeld()) wake.release();
        h.postDelayed(tick, next);
    }

    /** The sticky note for what the heater's doing now. */
    void stickyFor(Status s) {
        String mode = "thermo".equals(s.mode) ? "Thermostat" : "frost".equals(s.mode) ? "Frost guard" : "Manual";
        String room = Double.isNaN(s.roomC) ? "" : " · room " + Detector.fmtT(s.roomC, s.unit);
        if (!s.known()) {
            show("Controller lost the heater", "It isn't hearing from the heater right now. It was " + Detector.word(det.last, det.lastLevel) + ".", 0, false);
            return;
        }
        switch (s.state) {
            case "RUN": {
                boolean lit = "RUN".equals(s.phase);
                if (s.runFor >= 0) {
                    long base = System.currentTimeMillis() - s.runFor * 1000L;
                    if (Math.abs(base - chronoBase) > 10_000) chronoBase = base;   // keep the timer steady
                }
                String what = lit ? "Level " + s.level : phaseWord(s.phase);
                show(lit ? "Heater on" : "Heater starting", what + " · " + mode + room, s.runFor >= 0 ? chronoBase : 0, true);
                break;
            }
            case "COOL":
                show("Heater cooling down", (det.ranS > 0 ? "Ran " + Detector.dur(det.ranS) : "Shutting down") + room, 0, false);
                break;
            case "FAULT":
                show("Heater fault" + (s.ecode >= 0 ? String.format(java.util.Locale.US, " E-%02d", s.ecode) : ""),
                        "Clear it from the page or the heater's display.", 0, false);
                break;
            default:                                                       // OFF right after START was pressed
                show("Heater starting", "Waiting for the heater to pick it up" + room, 0, true);
        }
    }

    /** v2.0: the sticky note for both heaters. */
    void stickyFor2(Status sys, Status[] hs) {
        String mode = "thermo".equals(sys.mode) ? "Thermostat" : "frost".equals(sys.mode) ? "Frost guard" : "Manual";
        String room = Double.isNaN(sys.roomC) ? "" : " · room " + Detector.fmtT(sys.roomC, sys.unit);
        boolean two = hs.length > 1;
        java.util.List<String> parts = new java.util.ArrayList<>();
        int active = 0, running = 0; long longest = -1; Status only = null; boolean lost = false;
        for (Status h : hs) {
            String tag = two ? "H" + h.n + " " : "";
            if (!h.known()) { if (Detector.active(hDet[h.n == 2 ? 1 : 0].last)) { lost = true; parts.add(tag + "not answering"); active++; } continue; }
            switch (h.state) {
                case "RUN":
                    active++; running++; only = h;
                    parts.add(tag + ("RUN".equals(h.phase) ? "level " + h.level : phaseWord(h.phase).toLowerCase(java.util.Locale.US))
                            + ("helper".equals(h.role) ? " (helping)" : ""));
                    if (h.runFor > longest) longest = h.runFor;
                    break;
                case "COOL": active++; only = h; parts.add(tag + "cooling down"); break;
                case "FAULT": active++; only = h; parts.add(tag + "fault" + (h.ecode >= 0 ? String.format(java.util.Locale.US, " E-%02d", h.ecode) : "")); break;
                default: break;
            }
        }
        if (longest >= 0) {
            long base = System.currentTimeMillis() - longest * 1000L;
            if (Math.abs(base - chronoBase) > 10_000) chronoBase = base;
        }
        String title;
        if (active == 0) { show(two ? "Heaters starting" : "Heater starting", "Waiting for the heater to pick it up" + room, 0, true); return; }
        if (active == 1 && only != null) {
            String nm = two ? "Heater " + only.n : "Heater";
            title = "RUN".equals(only.state) ? ("RUN".equals(only.phase) ? nm + " on" : nm + " starting") : "COOL".equals(only.state) ? nm + " cooling down" : nm + " fault";
        } else title = lost ? "Heaters - one not answering" : running >= 2 ? "Both heaters on" : "Heaters on";
        StringBuilder t = new StringBuilder();
        for (String p : parts) { if (t.length() > 0) t.append(" · "); t.append(p); }
        t.append(" · ").append(mode).append(room);
        show(title, t.toString(), running > 0 && longest >= 0 ? chronoBase : 0, running > 0);
    }

    static String phaseWord(String p) {
        if ("PREHEAT".equals(p)) return "Glow plug heating";
        if ("IGNITION".equals(p)) return "Lighting";
        return "Starting up";
    }

    String summary(Status s) {
        StringBuilder b = new StringBuilder();
        String w = Detector.word(s.stale ? "UNK" : s.state, s.level);
        b.append(Character.toUpperCase(w.charAt(0))).append(w.substring(1));
        b.append(" · ").append("thermo".equals(s.mode) ? "Thermostat" : "frost".equals(s.mode) ? "Frost guard" : "Manual");
        if (!Double.isNaN(s.roomC)) b.append(" · room ").append(Detector.fmtT(s.roomC, s.unit));
        return b.toString();
    }

    void show(String title, String text, long chrono, boolean offButton) {
        String key = title + "|" + text + "|" + offButton + "|" + (chrono / 10_000);
        if (key.equals(stickyKey)) return;
        stickyKey = key;
        current = sticky(title, text, chrono, offButton);
        ((NotificationManager) getSystemService(NOTIFICATION_SERVICE)).notify(ID_ON, current);
    }

    void goForeground() {
        if (Build.VERSION.SDK_INT >= 34) startForeground(ID_ON, current, ServiceInfo.FOREGROUND_SERVICE_TYPE_SPECIAL_USE);
        else startForeground(ID_ON, current);
    }

    Notification sticky(String title, String text, long chrono, boolean offButton) {
        Notification.Builder b = new Notification.Builder(this, CH_ON)
                .setSmallIcon(R.drawable.ic_stat_flame)
                .setColor(FLAME)
                .setContentTitle(title)
                .setContentText(text)
                .setOngoing(true)
                .setOnlyAlertOnce(true)
                .setCategory(Notification.CATEGORY_STATUS)
                .setVisibility(Notification.VISIBILITY_PUBLIC)
                .setContentIntent(openApp(this));
        if (chrono > 0) b.setShowWhen(true).setUsesChronometer(true).setWhen(chrono);     // run time, ticking
        else b.setShowWhen(false);
        if (offButton) b.addAction(action(this, "Turn off", ActionReceiver.OFF, ID_ON));
        b.addAction(action(this, "Stop watching", ActionReceiver.STOPW, ID_ON));
        return b.build();
    }

    // ---------------- talking to the controller ----------------
    static String get(Network net, String url, int timeoutMs) throws IOException {
        URL u = new URL(url);
        HttpURLConnection c = (HttpURLConnection) (net != null ? net.openConnection(u) : u.openConnection());
        c.setConnectTimeout(timeoutMs);
        c.setReadTimeout(timeoutMs);
        c.setUseCaches(false);
        c.setRequestProperty("Cache-Control", "no-store");
        try {
            int code = c.getResponseCode();
            InputStream in = code >= 400 ? c.getErrorStream() : c.getInputStream();
            ByteArrayOutputStream out = new ByteArrayOutputStream();
            if (in != null) {
                byte[] buf = new byte[4096];
                for (int n; (n = in.read(buf)) > 0; ) out.write(buf, 0, n);
                in.close();
            }
            String body = out.toString("UTF-8");
            if (code >= 400) throw new HttpError(code, body);
            return body;
        } finally {
            c.disconnect();
        }
    }

    static final class HttpError extends IOException {
        final int code; final String body;
        HttpError(int code, String body) { super("HTTP " + code + ": " + body); this.code = code; this.body = body; }
    }

    static Status parse(String json) throws Exception { return StatusJson.parse(json); }

    // ---------------- notifications ----------------
    static void channels(Context c) {
        NotificationManager nm = (NotificationManager) c.getSystemService(NOTIFICATION_SERVICE);
        try { nm.deleteNotificationChannel(OLD_CH_WATCH); } catch (RuntimeException e) { /* still in use: leave it */ }
        NotificationChannel w = new NotificationChannel(CH_ON, "Heater on (sticky while it runs)", NotificationManager.IMPORTANCE_LOW);
        w.setDescription("Stays up while the heater's on, with the run time. Silent.");
        w.setShowBadge(false);
        nm.createNotificationChannel(w);
        ch(nm, CH_RUN, "Heater starts and stops", NotificationManager.IMPORTANCE_DEFAULT);
        ch(nm, CH_TEMP, "Temperature reached", NotificationManager.IMPORTANCE_DEFAULT);
        ch(nm, CH_KEEP, "Keep running?", NotificationManager.IMPORTANCE_HIGH);
        ch(nm, CH_SAFE, "Master shut-off and faults", NotificationManager.IMPORTANCE_HIGH);
        ch(nm, CH_WARN, "Other warnings", NotificationManager.IMPORTANCE_DEFAULT);
        ch(nm, CH_LINK, "Lost contact", NotificationManager.IMPORTANCE_DEFAULT);
    }

    static void ch(NotificationManager nm, String id, String name, int imp) {
        nm.createNotificationChannel(new NotificationChannel(id, name, imp));
    }

    static String channelFor(int slot) {
        switch (slot) {
            case Detector.N_TEMP: return CH_TEMP;
            case Detector.N_KEEP: return CH_KEEP;
            case Detector.N_SAFE: case Detector.N_FAULT: return CH_SAFE;
            case Detector.N_WARN: return CH_WARN;
            case Detector.N_LINK: return CH_LINK;
            default: return CH_RUN;
        }
    }

    static boolean showing(NotificationManager nm, int id) {
        try {
            for (StatusBarNotification sb : nm.getActiveNotifications()) if (sb.getId() == id) return true;
        } catch (RuntimeException e) { /* can't tell: assume not */ }
        return false;
    }

    static void post(Context c, Detector.Event e) {
        NotificationManager nm = (NotificationManager) c.getSystemService(NOTIFICATION_SERVICE);
        if (e.cancel) { nm.cancel(e.slot); return; }
        if (e.onlyIfShowing && !showing(nm, e.slot)) return;
        boolean quiet = e.silent || (MainActivity.visible && (e.slot == Detector.N_RUN || e.slot == Detector.N_TEMP));  // you're looking at it
        Notification.Builder b = new Notification.Builder(c, channelFor(e.slot))
                .setSmallIcon(R.drawable.ic_stat_flame)
                .setColor(FLAME)
                .setContentTitle(e.title)
                .setContentText(e.text)
                .setStyle(new Notification.BigTextStyle().bigText(e.text))
                .setContentIntent(openApp(c))
                .setAutoCancel(true)
                .setOnlyAlertOnce(quiet)
                .setShowWhen(true)
                .setWhen(System.currentTimeMillis());
        if (quiet) b.setGroup("quiet-" + e.slot).setGroupAlertBehavior(Notification.GROUP_ALERT_SUMMARY);   // no summary = no sound
        if (e.countdownS >= 0) {
            b.setUsesChronometer(true).setChronometerCountDown(true)
             .setWhen(System.currentTimeMillis() + e.countdownS * 1000L)
             .setTimeoutAfter(e.countdownS * 1000L + 120_000L);
        } else if (e.timeoutMs > 0) b.setTimeoutAfter(e.timeoutMs);
        if (e.slot == Detector.N_KEEP) b.setCategory(Notification.CATEGORY_REMINDER);
        else if (e.slot == Detector.N_SAFE || e.slot == Detector.N_FAULT) b.setCategory(Notification.CATEGORY_ERROR);
        else b.setCategory(Notification.CATEGORY_STATUS);
        if (e.actKeep) b.addAction(action(c, "Keep running", ActionReceiver.KEEP, e.slot));
        if (e.actOff) b.addAction(action(c, "Turn off", ActionReceiver.OFF, e.slot));
        nm.notify(e.slot, b.build());
    }

    static Notification.Action action(Context c, String label, String what, int slot) {
        Intent i = new Intent(c, ActionReceiver.class).setAction(what).putExtra("slot", slot);
        int code = slot * 10 + (ActionReceiver.KEEP.equals(what) ? 1 : ActionReceiver.OFF.equals(what) ? 2 : 3);
        PendingIntent pi = PendingIntent.getBroadcast(c, code, i,
                PendingIntent.FLAG_IMMUTABLE | PendingIntent.FLAG_UPDATE_CURRENT);
        return new Notification.Action.Builder(Icon.createWithResource(c, R.drawable.ic_stat_flame), label, pi).build();
    }

    static PendingIntent openApp(Context c) {
        Intent i = new Intent(c, MainActivity.class).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_SINGLE_TOP);
        return PendingIntent.getActivity(c, 2, i, PendingIntent.FLAG_IMMUTABLE | PendingIntent.FLAG_UPDATE_CURRENT);
    }

    static PendingIntent openPage(Context c) {
        Intent i = new Intent(c, NotifyActivity.class).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
        return PendingIntent.getActivity(c, 3, i, PendingIntent.FLAG_IMMUTABLE | PendingIntent.FLAG_UPDATE_CURRENT);
    }
}
