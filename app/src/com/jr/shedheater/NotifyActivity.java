package com.jr.shedheater;

import android.Manifest;
import android.app.Activity;
import android.app.Notification;
import android.app.NotificationManager;
import android.content.ActivityNotFoundException;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.PackageManager;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.os.PowerManager;
import android.os.SystemClock;
import android.provider.Settings;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.Switch;
import android.widget.TextView;
import android.widget.Toast;

import java.util.ArrayList;
import java.util.List;
import java.util.Locale;

/** The Notifications page: master switch, one switch per kind of alert, and a test button. */
public class NotifyActivity extends Activity {
    static final int BG = 0xff0d1117, FG = 0xffe6edf3, DIM = 0xff8b949e, FLAME = 0xffff8c32, CARD = 0xff161c24,
            LINE = 0xff2a323d, WARN = 0xffe3b341;
    static final int REQ_NOTIFY = 7;

    SharedPreferences prefs;
    final Handler h = new Handler(Looper.getMainLooper());
    Switch master;
    TextView statusLine, mTargetVal, askVal, askSub;
    View permRow, battRow;
    Button askMinus, askPlus;
    final List<View> dependents = new ArrayList<>();      // dimmed while the master switch is off
    int mtMin = -1;
    boolean mtOn = true, sending = false;

    final Runnable refresher = new Runnable() { public void run() { refresh(); h.postDelayed(this, 2000); } };

    @Override
    protected void onCreate(Bundle saved) {
        super.onCreate(saved);
        prefs = Prefs.p(this);
        WatchService.channels(this);

        ScrollView scroll = new ScrollView(this);
        scroll.setBackgroundColor(BG);
        scroll.setFillViewport(true);
        LinearLayout col = new LinearLayout(this);
        col.setOrientation(LinearLayout.VERTICAL);
        col.setPadding(dp(16), dp(8), dp(16), dp(28));
        scroll.addView(col);

        // ---- top bar ----
        LinearLayout top = new LinearLayout(this);
        top.setGravity(Gravity.CENTER_VERTICAL);
        TextView back = text(30, FG, false);
        back.setText("‹");
        back.setPadding(dp(4), 0, dp(14), dp(4));
        back.setOnClickListener(v -> goBack());
        top.addView(back);
        TextView title = text(22, FG, true);
        title.setText("Notifications");
        top.addView(title);
        col.addView(top, new LinearLayout.LayoutParams(-1, dp(56)));

        // ---- master ----
        LinearLayout c0 = card(col);
        master = new Switch(this);
        master.setChecked(Prefs.enabled(this));
        master.setOnCheckedChangeListener((b, on) -> {
            prefs.edit().putBoolean(Prefs.ON, on).apply();
            if (on && needsPermission()) askPermission();
            if (on) WatchService.watch(this, 0);      // one check: stays only if the heater's on
            else WatchService.stop(this);
            h.postDelayed(this::refresh, 300);
        });
        addRow(c0, "Notifications while the heater's on",
                "A sticky note with the run time while it's on, plus the alerts below. Nothing runs while it's off.", master, false);
        statusLine = text(13, DIM, false);
        statusLine.setPadding(dp(14), 0, dp(14), dp(12));
        c0.addView(statusLine);
        permRow = fixRow(c0, "Android is blocking this app's notifications", "Allow", v -> askPermission());
        battRow = fixRow(c0, "Let it check with the screen off, so alerts aren't late. Android will ask.", "Allow", v -> askBattery());

        // ---- heater runs ----
        section(col, "Heater runs");
        LinearLayout c1 = card(col);
        toggleRow(c1, Prefs.COOL, true, "Shutting down, cooling down", "How long it ran, and why it stopped", false);
        toggleRow(c1, Prefs.OFF, true, "Cooldown finished", "The heater's all the way off", true);

        // ---- temperature ----
        section(col, "Temperature");
        LinearLayout c2 = card(col);
        toggleRow(c2, Prefs.TEMP, true, "Temp reached", "Thermostat hits the setpoint, or Frost guard hits its stop temperature. Once per run.", false);
        toggleRow(c2, Prefs.MTEMP, false, "Temp reached in Manual", "Once per run, with a Turn off button", true);
        mTargetVal = text(17, FG, true);
        addRow(c2, "Tell me at", "Room temperature, Manual mode", stepper(mTargetVal, v -> stepTarget(-1), v -> stepTarget(1), null), false);

        // ---- keep running ----
        section(col, "Keep running?");
        LinearLayout c3 = card(col);
        toggleRow(c3, Prefs.KEEP, true, "Ask me on my phone",
                "Keep running and Turn off buttons right on it. No answer in 15 min and the heater turns itself off.", false);
        askVal = text(17, FG, true);
        Button[] ab = new Button[2];
        LinearLayout askStep = stepper(askVal, v -> stepAsk(-30), v -> stepAsk(30), ab);
        askMinus = ab[0]; askPlus = ab[1];
        askSub = addRow(c3, "Controller asks after", "Manual runs only. Saved on the controller.", askStep, true);

        // ---- safety ----
        section(col, "Safety");
        LinearLayout c4 = card(col);
        toggleRow(c4, Prefs.HI, true, "75°F master shut-off", "When it turns the heater off, and when it's cool enough to start again", false);
        toggleRow(c4, Prefs.FAULT, true, "Fault, flame-out, won't light", "With the error code when the heater sends one", true);

        // ---- other ----
        section(col, "Other");
        LinearLayout c5 = card(col);
        toggleRow(c5, Prefs.WARN, true, "Other warnings", "Cold chamber, room sensor", false);
        toggleRow(c5, Prefs.LINK, true, "Lost contact", "Can't reach the controller for 2 min while the heater's running", true);

        // ---- buttons ----
        LinearLayout btns = new LinearLayout(this);
        btns.setGravity(Gravity.CENTER);
        btns.setPadding(0, dp(22), 0, dp(8));
        btns.addView(button("Send a test", true, v -> sendTest()));
        View gap = new View(this);
        btns.addView(gap, new LinearLayout.LayoutParams(dp(12), 1));
        btns.addView(button("Sounds", false, v -> openAndroidSettings()));
        col.addView(btns);

        TextView foot = text(13, DIM, false);
        foot.setGravity(Gravity.START);
        foot.setPadding(dp(4), dp(10), dp(4), 0);
        foot.setText("Watching starts when the app sees the heater on: you press START in the app, or open the app while it's running. "
                + "It stops by itself once the heater's off. A start at the heater's own display, or by Thermostat or Frost guard, "
                + "while the app is closed isn't noticed until you open the app.\n\n"
                + "While it's on, it checks every 10 seconds and keeps the phone awake to do it. Home WiFi only: if you leave, "
                + "the sticky note says the heater was on when you left.\n\n"
                + "Stop watching on the sticky note turns it off until the next run. Sounds sets the sound and vibration for each kind "
                + "of notification in Android's settings.");
        col.addView(foot);

        setContentView(scroll);
        showTarget();
        showAsk();
    }

    @Override
    protected void onResume() {
        super.onResume();
        h.post(refresher);
        loadAsk();
    }

    @Override
    protected void onPause() {
        super.onPause();
        h.removeCallbacks(refresher);
    }

    @SuppressWarnings("deprecation")
    @Override
    public void onBackPressed() { goBack(); }

    void goBack() {
        if (isTaskRoot()) startActivity(new Intent(this, MainActivity.class));    // opened from the shortcut or the notification
        finish();
    }

    // ---------------- live bits ----------------
    void refresh() {
        boolean on = Prefs.enabled(this), allowed = WatchService.canNotify(this);
        if (master.isChecked() != on) master.setChecked(on);
        permRow.setVisibility(on && !allowed ? View.VISIBLE : View.GONE);
        PowerManager pm = (PowerManager) getSystemService(POWER_SERVICE);
        battRow.setVisibility(on && allowed && !pm.isIgnoringBatteryOptimizations(getPackageName()) ? View.VISIBLE : View.GONE);
        String s;
        if (!on) s = "Off. Nothing will pop up.";
        else if (!allowed) s = "Turned on here, but Android is blocking them.";
        else if (WatchService.me == null) s = "Not watching: the heater's off" + (WatchService.muted ? " (or you tapped Stop watching)" : "") + ".";
        else {
            s = "Watching: " + WatchService.line;
            if (WatchService.lastOkAt > 0) {
                long ago = (SystemClock.elapsedRealtime() - WatchService.lastOkAt) / 1000;
                if (ago < 120) s += "\nLast heard from it " + ago + " s ago";
            }
        }
        statusLine.setText(s);
        for (View v : dependents) v.setAlpha(on ? 1f : 0.45f);
        Status st = WatchService.lastStatus;
        if (st != null && mtMin < 0) { mtMin = st.mtMin; mtOn = st.mtOn; showAsk(); }
    }

    // ---------------- Manual target ----------------
    boolean unitC() { return "C".equals(Prefs.unit(this)); }

    void showTarget() {
        float c = prefs.getFloat(Prefs.MTARGET, 18.33f);
        mTargetVal.setText(Detector.fmtT(c, unitC() ? "C" : "F"));
    }

    void stepTarget(int dir) {
        float c = prefs.getFloat(Prefs.MTARGET, 18.33f);
        if (unitC()) c = (float) Math.max(4.5, Math.min(23.0, Math.round(c * 2) / 2.0 + dir * 0.5));
        else {
            long f = Math.max(40, Math.min(74, Math.round(c * 9 / 5 + 32) + dir));
            c = (float) ((f - 32) * 5 / 9.0);
        }
        prefs.edit().putFloat(Prefs.MTARGET, c).apply();
        showTarget();
    }

    // ---------------- keep-running timer on the controller ----------------
    void showAsk() {
        askVal.setText(mtMin < 0 ? "--" : shortHours(mtMin));
        boolean can = mtMin >= 0 && !sending;
        askMinus.setEnabled(can && mtMin > 60);
        askPlus.setEnabled(can && mtMin < 720);
        askMinus.setAlpha(askMinus.isEnabled() ? 1f : 0.4f);
        askPlus.setAlpha(askPlus.isEnabled() ? 1f : 0.4f);
        if (mtMin >= 0 && !mtOn) askSub.setText("The keep-running check is switched off on the controller page, so it won't ask.");
        else askSub.setText("Manual runs only. Saved on the controller.");
    }

    static String shortHours(int min) {
        int hh = min / 60, m = min % 60;
        return m == 0 ? hh + " h" : String.format(Locale.US, "%d h %02d", hh, m);
    }

    void loadAsk() {
        final String url = Prefs.url(this) + "api/status";
        new Thread(() -> {
            try {
                final Status s = WatchService.parse(WatchService.get(null, url, 6000));
                runOnUiThread(() -> { mtMin = s.mtMin; mtOn = s.mtOn; showAsk(); });
            } catch (Exception e) {
                runOnUiThread(() -> { if (mtMin < 0) askSub.setText("Can't reach the controller to read this. Is the phone on the home WiFi?"); });
            }
        }).start();
    }

    void stepAsk(int d) {
        if (mtMin < 0 || sending) return;
        final int want = Math.max(60, Math.min(720, mtMin + d));
        if (want == mtMin) return;
        sending = true; showAsk();
        final String url = Prefs.url(this) + "api/auto?mtMin=" + want;
        new Thread(() -> {
            String err = null;
            try { WatchService.get(null, url, 6000); }
            catch (WatchService.HttpError e) { err = e.body; }
            catch (Exception e) { err = "Couldn't reach the controller"; }
            final String fe = err;
            runOnUiThread(() -> {
                sending = false;
                if (fe == null) mtMin = want; else Toast.makeText(this, fe, Toast.LENGTH_LONG).show();
                showAsk();
            });
        }).start();
    }

    // ---------------- permissions ----------------
    boolean needsPermission() {
        return Build.VERSION.SDK_INT >= 33 && checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS) != PackageManager.PERMISSION_GRANTED;
    }

    void askPermission() {
        if (needsPermission() && !prefs.getBoolean("n_denied", false)) {
            requestPermissions(new String[]{Manifest.permission.POST_NOTIFICATIONS}, REQ_NOTIFY);
        } else openAndroidSettings();
    }

    @Override
    public void onRequestPermissionsResult(int code, String[] perms, int[] res) {
        if (code != REQ_NOTIFY) return;
        boolean ok = res.length > 0 && res[0] == PackageManager.PERMISSION_GRANTED;
        if (!ok && !shouldShowRequestPermissionRationale(Manifest.permission.POST_NOTIFICATIONS))
            prefs.edit().putBoolean("n_denied", true).apply();            // Android won't ask again: go to settings next time
        if (ok) WatchService.watch(this, 0);
        refresh();
    }

    void askBattery() {
        try {
            startActivity(new Intent(Settings.ACTION_REQUEST_IGNORE_BATTERY_OPTIMIZATIONS, Uri.parse("package:" + getPackageName())));
        } catch (ActivityNotFoundException e) {
            try { startActivity(new Intent(Settings.ACTION_IGNORE_BATTERY_OPTIMIZATION_SETTINGS)); } catch (ActivityNotFoundException e2) { /* none */ }
        }
    }

    void openAndroidSettings() {
        try {
            startActivity(new Intent(Settings.ACTION_APP_NOTIFICATION_SETTINGS).putExtra(Settings.EXTRA_APP_PACKAGE, getPackageName()));
        } catch (ActivityNotFoundException e) { /* none */ }
    }

    void sendTest() {
        if (!WatchService.canNotify(this)) { askPermission(); return; }
        Notification n = new Notification.Builder(this, WatchService.CH_RUN)
                .setSmallIcon(R.drawable.ic_stat_flame)
                .setColor(WatchService.FLAME)
                .setContentTitle("Test from Shed Heater")
                .setContentText("This is what a heater notification looks like.")
                .setContentIntent(WatchService.openApp(this))
                .setAutoCancel(true)
                .setTimeoutAfter(5 * 60_000L)
                .build();
        ((NotificationManager) getSystemService(NOTIFICATION_SERVICE)).notify(WatchService.ID_TEST, n);
    }

    // ---------------- building blocks ----------------
    int dp(float v) { return (int) TypedValue.applyDimension(TypedValue.COMPLEX_UNIT_DIP, v, getResources().getDisplayMetrics()); }

    TextView text(float sp, int color, boolean bold) {
        TextView t = new TextView(this);
        t.setTextSize(TypedValue.COMPLEX_UNIT_SP, sp);
        t.setTextColor(color);
        if (bold) t.setTypeface(Typeface.DEFAULT_BOLD);
        return t;
    }

    void section(LinearLayout col, String name) {
        TextView t = text(13, DIM, true);
        t.setText(name.toUpperCase(Locale.US));
        t.setLetterSpacing(0.08f);
        t.setPadding(dp(4), dp(20), 0, dp(8));
        col.addView(t);
        dependents.add(t);
    }

    LinearLayout card(LinearLayout col) {
        LinearLayout c = new LinearLayout(this);
        c.setOrientation(LinearLayout.VERTICAL);
        GradientDrawable g = new GradientDrawable();
        g.setColor(CARD);
        g.setCornerRadius(dp(14));
        g.setStroke(1, LINE);
        c.setBackground(g);
        col.addView(c, new LinearLayout.LayoutParams(-1, ViewGroup.LayoutParams.WRAP_CONTENT));
        if (col.getChildCount() > 2) dependents.add(c);            // everything but the top bar and the master card
        return c;
    }

    void divider(LinearLayout card) {
        View d = new View(this);
        d.setBackgroundColor(LINE);
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(-1, 1);
        lp.setMargins(dp(14), 0, 0, 0);
        card.addView(d, lp);
    }

    /** A row: title + small text on the left, a control on the right. Returns the small text. */
    TextView addRow(LinearLayout card, String title, String sub, View right, boolean line) {
        if (line || card.getChildCount() > 0) divider(card);
        LinearLayout r = new LinearLayout(this);
        r.setGravity(Gravity.CENTER_VERTICAL);
        r.setPadding(dp(14), dp(12), dp(10), dp(12));
        LinearLayout texts = new LinearLayout(this);
        texts.setOrientation(LinearLayout.VERTICAL);
        TextView t = text(16, FG, false);
        t.setText(title);
        texts.addView(t);
        TextView s = text(13, DIM, false);
        s.setText(sub);
        s.setPadding(0, dp(2), dp(8), 0);
        texts.addView(s);
        r.addView(texts, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f));
        if (right != null) r.addView(right);
        if (right instanceof Switch) { final Switch sw = (Switch) right; r.setOnClickListener(v -> sw.toggle()); }
        card.addView(r);
        return s;
    }

    void toggleRow(LinearLayout card, final String key, boolean def, String title, String sub, boolean line) {
        Switch sw = new Switch(this);
        sw.setChecked(prefs.getBoolean(key, def));
        sw.setOnCheckedChangeListener((b, on) -> prefs.edit().putBoolean(key, on).apply());
        addRow(card, title, sub, sw, line);
    }

    View fixRow(LinearLayout card, String msg, String label, View.OnClickListener l) {
        LinearLayout r = new LinearLayout(this);
        r.setGravity(Gravity.CENTER_VERTICAL);
        r.setPadding(dp(14), dp(4), dp(10), dp(12));
        TextView t = text(14, WARN, false);
        t.setText(msg);
        t.setPadding(0, 0, dp(10), 0);
        r.addView(t, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f));
        r.addView(button(label, true, l));
        card.addView(r);
        return r;
    }

    LinearLayout stepper(TextView val, View.OnClickListener minus, View.OnClickListener plus, Button[] out) {
        LinearLayout s = new LinearLayout(this);
        s.setGravity(Gravity.CENTER_VERTICAL);
        Button m = round("−", minus), p = round("+", plus);
        s.addView(m);
        val.setGravity(Gravity.CENTER);
        val.setMinWidth(dp(64));
        s.addView(val);
        s.addView(p);
        if (out != null) { out[0] = m; out[1] = p; }
        return s;
    }

    Button round(String label, View.OnClickListener l) {
        Button b = new Button(this);
        b.setText(label);
        b.setTextSize(TypedValue.COMPLEX_UNIT_SP, 20);
        b.setTextColor(FG);
        b.setPadding(0, 0, 0, 0);
        b.setMinWidth(0); b.setMinimumWidth(0); b.setMinHeight(0); b.setMinimumHeight(0);
        GradientDrawable g = new GradientDrawable();
        g.setShape(GradientDrawable.OVAL);
        g.setColor(0xff222a35);
        b.setBackground(g);
        b.setStateListAnimator(null);
        b.setOnClickListener(l);
        b.setLayoutParams(new LinearLayout.LayoutParams(dp(38), dp(38)));
        return b;
    }

    Button button(String label, boolean primary, View.OnClickListener l) {
        Button b = new Button(this);
        b.setText(label);
        b.setAllCaps(false);
        b.setTextSize(TypedValue.COMPLEX_UNIT_SP, 15);
        b.setTextColor(primary ? BG : FG);
        GradientDrawable g = new GradientDrawable();
        g.setCornerRadius(dp(22));
        g.setColor(primary ? FLAME : 0xff222a35);
        b.setBackground(g);
        b.setPadding(dp(20), 0, dp(20), 0);
        b.setMinWidth(0); b.setMinimumWidth(0);
        b.setStateListAnimator(null);
        b.setOnClickListener(l);
        b.setLayoutParams(new LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, dp(42)));
        return b;
    }
}
