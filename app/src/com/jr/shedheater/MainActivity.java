package com.jr.shedheater;

import android.Manifest;
import android.app.Activity;
import android.app.AlertDialog;
import android.content.ActivityNotFoundException;
import android.content.DialogInterface;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.PackageManager;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;
import android.text.InputType;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.webkit.JavascriptInterface;
import android.webkit.WebChromeClient;
import android.webkit.WebResourceError;
import android.webkit.WebResourceRequest;
import android.webkit.WebResourceResponse;
import android.webkit.WebSettings;
import android.webkit.WebView;
import android.webkit.WebViewClient;
import android.widget.Button;
import android.widget.EditText;
import android.widget.FrameLayout;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.TextView;

import java.io.IOException;
import java.io.InputStream;
import java.util.HashMap;
import java.util.Map;

/**
 * SHED HEATER app v2.1 (Nov 18 2026) - the heater controller, full screen, with its own icon.
 *
 *  v2.1: THE APP'S OWN SCREENS. Dashboard (the "Commander" cards with the animated heater cutaway),
 *    History (hour / 24 h / week / month / year graphs), Settings (every controller setting, checked
 *    against each other) and Diagnostics (live log, heater links, controller health, black box), with
 *    tabs along the bottom. They live in the APK (assets/web) and are served under
 *    http://<controller>/__shedapp/ by shouldInterceptRequest, so the page and the controller share an
 *    address and every /api/ call is same-origin - the ESP32 serves nothing new (it's 98% full). The
 *    controller's own page is still there for the PC, and from Diagnostics > "Open the controller's own
 *    page"; Back returns to the app. Works with controller v2.0.x; picking the lead heater needs v2.1.
 *
 *  v2.0: TWO HEATERS. Made for controller firmware v2.0 (the twin page: both heaters side by side,
 *    each with its own animated cutaway and START / STOP / level). Notifications now come per heater
 *    ("Heater 2 starting", "Heater 1 fault E-08") plus the shared ones (temperature reached, keep
 *    running?, master shut-off); the sticky note shows both heaters. Turn off on a notification turns
 *    BOTH heaters off (the controller staggers the stops so the glow plugs never overlap).
 *    The v1.3 3D model is gone (it only knew one heater; the twin page has its own 2D cutaways).
 *    Still works with controller v1.9.x (one heater) the same as v1.3 did, minus the 3D.
 *
 *  v1.3: 3D HEATER. On the controller's main page (any style) the app adds a 3D model of the heater
 *    (assets/web/heater3d.js + three.js, served from inside the app under /__shedapp/). It reads the
 *    page's own live status every frame (window.H), so the controller does no extra work and needs
 *    no firmware change. Burner style: replaces the flat cutaway. "2D" on the card switches back.
 *
 *  v1.2: notifications ONLY WHILE THE HEATER'S ON. The page already asks the controller for status
 *    every 2 s while it's open; the app listens in on those answers, and when the heater is
 *    running (or you press START) it starts WatchService, which keeps a sticky "Heater on" note up
 *    and stops once the heater's off. Nothing runs in the background while the heater's off.
 *
 *  v1.1: NOTIFICATIONS. A bell next to "Shed Heater" at the top of the page opens the
 *    Notifications page (NotifyActivity); WatchService keeps checking the heater in the background
 *    and pops up starts, stops, temp reached, keep running?, master shut-off, faults ... On first
 *    open it asks Android for permission to post notifications.
 *
 *  v2.5.0 (Nov 27 2026): HOME STYLES - Settings > Home style: Classic (the cards, still the default), Ember, Big Dial,
 *  Tiles, Midnight (faces.js). With anything but Classic the Home tab is the face and the cards move to a Heaters tab.
 *  ON = thermostat at the setpoint, OFF = Manual + both off. History: chambers / power level / room / battery on every
 *  range; run time per hour, starts, light-up time, charge % and the charging split are gone. ShedlYnk 1.5.0
 *  low-battery state (11.8 V amber, 11.5 V no new starts) on the readouts and as lines on the battery charts.
 *  v2.4.0 (Nov 25 2026): battery history reworked - every range is one voltage line like the HOUR chart, a
 *  charging / draining bar under it (from the voltage: 13.1 V+ = charging, a heater running under that = draining),
 *  hours charging / draining / resting per day, the dashboard says which way the power is going; Settings > Two
 *  heaters: "Heater 1 is on Nano D3" (ShedlYnk 1.4.0 swap).
 *  v2.3.0 (Nov 24 2026): battery history on every History range (ShedlYnk 1.3.4): the last hour and 24 h
 *    with the heaters' run bars under it, every hour for the week, low-to-high per day / month, an estimated
 *    charge level from resting readings (lead-acid curve) and time on charge.
 *
 *  v2.2.0 (Nov 24 2026): made for ShedlYnk (the S3 screen, 192.168.1.236). The dashboard shows ONE battery
 *    reading, ShedlYnk's calibrated one to the hundredth, in the room card; the per-heater battery rows are gone.
 *    The version line says "ShedlYnk 1.3.3" instead of "controller 2.2.1". Settings are ShedlYnk's own, so the
 *    app and the screen edit the same copy and can't disagree.
 *
 *  - Opens http://192.168.1.236/ (change it from the "can't reach" screen if the controller ever
 *    moves). Every page of the controller (/history, /diag ...) stays inside the app; links to
 *    anywhere else open in the browser.
 *  - If the controller doesn't answer: a "can't reach" screen that retries every 5 s by itself,
 *    with Try now / Change address buttons, instead of a browser error page.
 *  - Stops polling the controller while the app is in the background; reloads the page if it's
 *    been away for 30 min, so a firmware update's new page script gets picked up.
 *  - Targets Android 14 (SDK 34) on purpose: apps targeting 36 or lower get local-network access
 *    with plain INTERNET, so no "Nearby devices" permission is needed.
 */
public class MainActivity extends Activity {
    static final String DEFAULT_URL = "http://192.168.1.236/";        // v2.2.0: ShedlYnk
    static final String APP_PATH = "/__shedapp/";           // the app's own screens (assets/web), on the controller's address
    static final String APP_VER = "2.5.0";
    static final long RETRY_MS = 5000, SLOW_MS = 1500, RELOAD_AFTER_MS = 30 * 60 * 1000L;
    static final int BG = 0xff0d1117, FG = 0xffe6edf3, DIM = 0xff8b949e, FLAME = 0xffff8c32, CARD = 0xff1b222c;

    WebView web;
    View cover;                  // "connecting" / "can't reach" screen over the page
    TextView coverTitle, coverText, coverDetail;
    LinearLayout coverButtons;
    SharedPreferences prefs;
    String home;
    final Handler h = new Handler(Looper.getMainLooper());
    String failedUrl = null;     // set when the controller page failed to load (kept until a new try - WebView's
                                 // callback order around errors isn't fixed, so don't rely on onPageStarted)
    boolean pageShown = false;
    int tries = 0;
    long pausedAt = 0;
    static volatile boolean visible = false;   // on screen: run/temperature notifications come in quietly

    /** Bell button added next to the page's "Shed Heater" title (every page style has .c-top h1). */
    static final String BELL_JS = "(function(){if(window.__shedBell)return;window.__shedBell=1;"
        + "function svg(on){return '<svg viewBox=\"0 0 24 24\" width=\"18\" height=\"18\" fill=\"none\" stroke=\"currentColor\" stroke-width=\"2\" stroke-linecap=\"round\" stroke-linejoin=\"round\">"
        + "<path d=\"M6 8a6 6 0 0 1 12 0c0 7 3 9 3 9H3s3-2 3-9\"/><path d=\"M10.3 21a1.94 1.94 0 0 0 3.4 0\"/>'+(on?'':'<path d=\"M3 3l18 18\"/>')+'</svg>'}"
        + "function paint(b,on){b.style.color=on?'var(--acc,#ff8c32)':'#8b96a3';b.innerHTML=svg(on)}"
        + "window.__shedBellSet=function(on){var b=document.getElementById('appBell');if(b)paint(b,on)};"
        + "function add(){var h=document.querySelector('.c-top h1');if(!h||document.getElementById('appBell'))return;"
        + "var b=document.createElement('button');b.id='appBell';b.type='button';b.setAttribute('aria-label','Notifications');"
        + "b.style.cssText='margin-left:10px;width:32px;height:32px;border-radius:9px;border:1px solid #2a323d;background:#161c24;"
        + "display:inline-flex;align-items:center;justify-content:center;padding:0;flex:none;cursor:pointer';"
        + "paint(b,ShedApp.notifyOn());b.onclick=function(e){e.preventDefault();ShedApp.openNotifications()};"
        + "h.style.display='flex';h.style.alignItems='center';h.appendChild(b)}"
        + "add();new MutationObserver(add).observe(document.documentElement,{childList:true,subtree:true})})();";

    /** Listen in on the page's own status checks (no extra requests) and on START presses. */
    static final String HOOK_JS = "(function(){if(window.__shedHook)return;window.__shedHook=1;var f=window.fetch;"
        + "window.fetch=function(u){var p=f.apply(this,arguments);try{var s=String(u&&u.url||u);"
        + "if(s.indexOf('/api/status')>=0)p.then(function(r){return r.clone().json()}).then(function(j){"
        + "var st=String(j.state);if(j.heaters){var a=j.heaters.map(function(h){return h.state});"
        + "st=a.indexOf('RUN')>=0?'RUN':a.indexOf('COOL')>=0?'COOL':a.indexOf('FAULT')>=0?'FAULT':st}"
        + "ShedApp.seen(st,!!(j.safe&&j.safe.ask))}).catch(function(){});"
        + "else if(s.indexOf('/api/cmd')>=0&&/[?&]c=on(&|$)/.test(s))ShedApp.startPressed()}catch(e){}return p}})();";


    class Bridge {
        @JavascriptInterface public void openNotifications() {
            runOnUiThread(new Runnable() { public void run() { openNotify(); } });
        }
        @JavascriptInterface public boolean notifyOn() { return Prefs.enabled(MainActivity.this) && WatchService.canNotify(MainActivity.this); }
        @JavascriptInterface public void seen(final String state, final boolean ask) {
            runOnUiThread(new Runnable() { public void run() { heaterSeen(state, ask); } });
        }
        @JavascriptInterface public void changeAddress() {
            runOnUiThread(new Runnable() { public void run() { askAddress(); } });
        }
        @JavascriptInterface public String version() { return APP_VER; }
        @JavascriptInterface public void startPressed() {
            runOnUiThread(new Runnable() { public void run() {
                WatchService.muted = false;
                if (visible) WatchService.watch(MainActivity.this, 90_000, true);   // watch through the start-up
            } });
        }
    }

    /** The page just heard from the heater: if it's on and nobody's watching, start watching. */
    void heaterSeen(String state, boolean ask) {
        boolean on = Detector.active(state) || ask;
        if (!on) { if ("OFF".equals(state)) WatchService.muted = false; return; }
        if (visible && WatchService.me == null) WatchService.watch(this, 0);
    }

    void openNotify() { startActivity(new Intent(this, NotifyActivity.class)); }

    final Runnable retry = new Runnable() { public void run() { tryAgain(); } };
    final Runnable slow = new Runnable() { public void run() { if (!pageShown) showConnecting(); } };

    @Override
    protected void onCreate(Bundle saved) {
        super.onCreate(saved);
        prefs = getSharedPreferences("shedheater", MODE_PRIVATE);
        home = prefs.getString("url", DEFAULT_URL);

        FrameLayout root = new FrameLayout(this);
        root.setBackgroundColor(BG);
        web = new WebView(this);
        web.setBackgroundColor(BG);
        WebSettings s = web.getSettings();
        s.setJavaScriptEnabled(true);
        s.setDomStorageEnabled(true);
        s.setUserAgentString(s.getUserAgentString() + " ShedHeaterApp/" + APP_VER);
        web.addJavascriptInterface(new Bridge(), "ShedApp");
        web.setWebViewClient(new Client());
        web.setWebChromeClient(new WebChromeClient());       // without one, any alert()/confirm() on a page is silently skipped
        root.addView(web, new FrameLayout.LayoutParams(-1, -1));
        cover = buildCover();
        cover.setVisibility(View.GONE);
        root.addView(cover, new FrameLayout.LayoutParams(-1, -1));
        setContentView(root);

        if (saved == null || web.restoreState(saved) == null) load(appUrl());

        WatchService.channels(this);
        if (Prefs.enabled(this) && Build.VERSION.SDK_INT >= 33 && !prefs.getBoolean(Prefs.ASKED, false)
                && checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS) != PackageManager.PERMISSION_GRANTED) {
            prefs.edit().putBoolean(Prefs.ASKED, true).apply();                 // ask once; after that it's on the Notifications page
            requestPermissions(new String[]{Manifest.permission.POST_NOTIFICATIONS}, 7);
        }
    }

    @Override
    public void onRequestPermissionsResult(int code, String[] perms, int[] res) {
        paintBell();                             // watching starts the next time the page sees the heater on
    }

    void paintBell() {
        boolean on = Prefs.enabled(this) && WatchService.canNotify(this);
        web.evaluateJavascript("window.__shedBellSet&&window.__shedBellSet(" + on + ")", null);
    }

    @Override protected void onSaveInstanceState(Bundle out) { super.onSaveInstanceState(out); web.saveState(out); }

    @Override
    protected void onPause() {
        super.onPause();
        visible = false;
        pausedAt = SystemClock.elapsedRealtime();
        h.removeCallbacks(retry);
        web.onPause();
        web.pauseTimers();           // page stops asking the controller for status while we're not looking
    }

    @Override
    protected void onResume() {
        super.onResume();
        visible = true;
        web.onResume();
        web.resumeTimers();
        paintBell();
        if (cover.getVisibility() == View.VISIBLE && failedUrl != null) tryAgain();          // was on "can't reach": try right away
        else if (pausedAt != 0 && SystemClock.elapsedRealtime() - pausedAt > RELOAD_AFTER_MS) web.reload();
    }

    @Override
    protected void onDestroy() {
        h.removeCallbacksAndMessages(null);
        web.destroy();
        super.onDestroy();
    }

    @SuppressWarnings("deprecation")
    @Override
    public void onBackPressed() {
        if (cover.getVisibility() != View.VISIBLE && web.canGoBack()) { failedUrl = null; web.goBack(); }   // controller page -> the app
        else if (cover.getVisibility() == View.VISIBLE && web.getUrl() != null && !isApp(Uri.parse(web.getUrl()))) { cover.setVisibility(View.GONE); load(appUrl()); }
        else super.onBackPressed();
    }

    // ---------------- loading ----------------
    String appUrl() { return home.replaceAll("/+$", "") + APP_PATH + "index.html"; }
    static boolean isApp(Uri u) { String p = u.getPath(); return p != null && p.startsWith(APP_PATH); }

    void load(String url) {
        tries = 0;
        failedUrl = null;
        web.loadUrl(url);
    }

    void tryAgain() {
        h.removeCallbacks(retry);
        tries++;
        failedUrl = null;
        String cur = web.getUrl();
        if (cur != null && sameController(Uri.parse(cur))) web.reload(); else web.loadUrl(appUrl());
    }

    boolean sameController(Uri u) {
        Uri c = Uri.parse(home);
        return u.getHost() != null && u.getHost().equalsIgnoreCase(c.getHost()) && u.getPort() == c.getPort()
                && ("http".equals(u.getScheme()) || "https".equals(u.getScheme()));
    }

    class Client extends WebViewClient {
        /** The app's screens come out of the APK; everything else on the controller goes to the controller. */
        @Override
        public WebResourceResponse shouldInterceptRequest(WebView v, WebResourceRequest req) {
            Uri u = req.getUrl();
            if (!isApp(u) || !sameController(u)) return null;
            String name = u.getPath().substring(APP_PATH.length());
            if (name.isEmpty()) name = "index.html";
            if (name.contains("..")) return null;
            try {
                InputStream in = getAssets().open("web/" + name);
                String mime = name.endsWith(".html") ? "text/html" : name.endsWith(".js") ? "application/javascript"
                        : name.endsWith(".css") ? "text/css" : name.endsWith(".woff2") ? "font/woff2" : name.endsWith(".svg") ? "image/svg+xml" : "text/plain";
                WebResourceResponse r = new WebResourceResponse(mime, "utf-8", in);
                Map<String, String> hd = new HashMap<>();
                hd.put("Cache-Control", "no-store");
                r.setResponseHeaders(hd);
                return r;
            } catch (IOException e) {
                return new WebResourceResponse("text/plain", "utf-8", 404, "Not Found", new HashMap<String, String>(), new java.io.ByteArrayInputStream(new byte[0]));
            }
        }

        @Override
        public boolean shouldOverrideUrlLoading(WebView v, WebResourceRequest req) {
            Uri u = req.getUrl();
            if (sameController(u)) { failedUrl = null; return false; }                  // controller pages stay in the app
            try { startActivity(new Intent(Intent.ACTION_VIEW, u)); } catch (ActivityNotFoundException e) { /* nothing to open it */ }
            return true;
        }

        @Override
        public void onPageStarted(WebView v, String url, android.graphics.Bitmap icon) {
            pageShown = false;
            h.removeCallbacks(slow);
            if (cover.getVisibility() != View.VISIBLE) h.postDelayed(slow, SLOW_MS);       // only say "connecting" if it's slow
        }

        @Override
        public void onReceivedError(WebView v, WebResourceRequest req, WebResourceError err) {
            if (!req.isForMainFrame()) return;
            failedUrl = req.getUrl().toString();
            showCantReach(String.valueOf(err.getDescription()));
        }

        @Override
        public void onPageFinished(WebView v, String url) {
            h.removeCallbacks(slow);
            if (failedUrl != null && failedUrl.equals(url)) return;
            failedUrl = null;
            pageShown = true;
            tries = 0;
            h.removeCallbacks(retry);
            cover.setVisibility(View.GONE);
            if (sameController(Uri.parse(url)) && !isApp(Uri.parse(url))) {     // the controller's own page (Diagnostics link)
                v.evaluateJavascript(BELL_JS, null);
                v.evaluateJavascript(HOOK_JS, null);
            }
        }

    }

    // ---------------- the cover screen ----------------
    int dp(float v) { return (int) TypedValue.applyDimension(TypedValue.COMPLEX_UNIT_DIP, v, getResources().getDisplayMetrics()); }

    View buildCover() {
        LinearLayout c = new LinearLayout(this);
        c.setOrientation(LinearLayout.VERTICAL);
        c.setGravity(Gravity.CENTER);
        c.setBackgroundColor(BG);
        c.setPadding(dp(28), dp(28), dp(28), dp(28));
        c.setClickable(true);                                                          // don't let taps reach the page under it

        ImageView icon = new ImageView(this);
        icon.setImageResource(R.mipmap.ic_launcher);
        c.addView(icon, new LinearLayout.LayoutParams(dp(96), dp(96)));

        coverTitle = text(22, FG, true);
        coverTitle.setPadding(0, dp(18), 0, dp(8));
        c.addView(coverTitle);
        coverText = text(16, FG, false);
        c.addView(coverText);
        coverDetail = text(13, DIM, false);
        coverDetail.setPadding(0, dp(10), 0, 0);
        c.addView(coverDetail);

        coverButtons = new LinearLayout(this);
        coverButtons.setOrientation(LinearLayout.HORIZONTAL);
        coverButtons.setGravity(Gravity.CENTER);
        coverButtons.setPadding(0, dp(24), 0, 0);
        coverButtons.addView(button("Try now", true, new View.OnClickListener() { public void onClick(View b) { tryAgain(); } }));
        View gap = new View(this);
        coverButtons.addView(gap, new LinearLayout.LayoutParams(dp(12), 1));
        coverButtons.addView(button("Change address", false, new View.OnClickListener() { public void onClick(View b) { askAddress(); } }));
        c.addView(coverButtons);

        TextView notify = text(15, FLAME, false);
        notify.setText("Notifications");
        notify.setPadding(0, dp(22), 0, dp(6));
        notify.setOnClickListener(new View.OnClickListener() { public void onClick(View b) { openNotify(); } });
        c.addView(notify);
        return c;
    }

    TextView text(float sp, int color, boolean bold) {
        TextView t = new TextView(this);
        t.setTextSize(TypedValue.COMPLEX_UNIT_SP, sp);
        t.setTextColor(color);
        t.setGravity(Gravity.CENTER);
        if (bold) t.setTypeface(Typeface.DEFAULT_BOLD);
        t.setLayoutParams(new LinearLayout.LayoutParams(-1, ViewGroup.LayoutParams.WRAP_CONTENT));
        return t;
    }

    Button button(String label, boolean primary, View.OnClickListener l) {
        Button b = new Button(this);
        b.setText(label);
        b.setAllCaps(false);
        b.setTextSize(TypedValue.COMPLEX_UNIT_SP, 15);
        b.setTextColor(primary ? BG : FG);
        GradientDrawable g = new GradientDrawable();
        g.setCornerRadius(dp(22));
        g.setColor(primary ? FLAME : CARD);
        b.setBackground(g);
        b.setPadding(dp(20), 0, dp(20), 0);
        b.setStateListAnimator(null);
        b.setOnClickListener(l);
        b.setLayoutParams(new LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, dp(44)));
        return b;
    }

    void showConnecting() {
        coverTitle.setText("Connecting to the heater");
        coverText.setText(Uri.parse(home).getHost());
        coverDetail.setText("");
        coverButtons.setVisibility(View.GONE);
        cover.setVisibility(View.VISIBLE);
    }

    void showCantReach(String why) {
        h.removeCallbacks(slow);
        h.removeCallbacks(retry);
        coverTitle.setText("Can't reach the heater");
        coverText.setText(Uri.parse(home).getHost() + " isn't answering.\nIs the phone on the home WiFi?");
        coverDetail.setText("Trying again every 5 seconds" + (tries > 0 ? " (tried " + tries + ")" : "")
                + "\n" + why.replace("net::", ""));
        coverButtons.setVisibility(View.VISIBLE);
        cover.setVisibility(View.VISIBLE);
        h.postDelayed(retry, RETRY_MS);
    }

    void askAddress() {
        h.removeCallbacks(retry);
        final EditText in = new EditText(this);
        in.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_VARIATION_URI);
        in.setText(Uri.parse(home).getHost() + (Uri.parse(home).getPort() > 0 ? ":" + Uri.parse(home).getPort() : ""));
        in.setSelectAllOnFocus(true);
        FrameLayout pad = new FrameLayout(this);
        pad.setPadding(dp(20), dp(8), dp(20), 0);
        pad.addView(in);
        new AlertDialog.Builder(this, android.R.style.Theme_DeviceDefault_Dialog_Alert)
                .setTitle("Controller address")
                .setMessage("Normally 192.168.1.236 (ShedlYnk)")
                .setView(pad)
                .setPositiveButton("Save", new DialogInterface.OnClickListener() {
                    public void onClick(DialogInterface d, int w) { setHome(in.getText().toString()); }
                })
                .setNeutralButton("Default", new DialogInterface.OnClickListener() {
                    public void onClick(DialogInterface d, int w) { setHome(DEFAULT_URL); }
                })
                .setNegativeButton("Cancel", new DialogInterface.OnClickListener() {
                    public void onClick(DialogInterface d, int w) { h.postDelayed(retry, RETRY_MS); }
                })
                .setOnCancelListener(new DialogInterface.OnCancelListener() {
                    public void onCancel(DialogInterface d) { h.postDelayed(retry, RETRY_MS); }
                })
                .show();
    }

    static String normalize(String a) {
        a = a.trim();
        if (a.isEmpty()) return DEFAULT_URL;
        if (!a.startsWith("http://") && !a.startsWith("https://")) a = "http://" + a;
        Uri u = Uri.parse(a);
        if (u.getHost() == null || u.getHost().isEmpty()) return DEFAULT_URL;
        int port = u.getPort();
        if (("http".equals(u.getScheme()) && port == 80) || ("https".equals(u.getScheme()) && port == 443)) port = -1;
        return u.getScheme() + "://" + u.getHost() + (port > 0 ? ":" + port : "") + "/";
    }

    void setHome(String a) {
        home = normalize(a);
        prefs.edit().putString("url", home).apply();
        web.clearHistory();
        load(appUrl());
    }
}
