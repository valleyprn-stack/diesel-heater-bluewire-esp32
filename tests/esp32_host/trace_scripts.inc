// Behaviour traces for the 2.2 clean-up: the same scripted nights run against two firmware versions,
// recording every command sent to the Nano, every log line and a status snapshot every 5 min.
// If 2.2 is only tidier inside, the traces come out the same.
//   ./run215.sh trace night > /tmp/a.txt      (scripts: night manual frost faults)
static FILE *TR = stdout;
static size_t trSent = 0;
static std::vector<std::string> trLogSeen;

static std::string jval(const std::string &j, size_t from, size_t to, const char *key) {
    std::string k = std::string("\"") + key + "\":";
    size_t p = j.find(k, from); if (p == std::string::npos || p >= to) return "-";
    p += k.size();
    if (j[p] == '"') { size_t q = p + 1; while (q < j.size() && !(j[q] == '"' && j[q - 1] != '\\')) q++; return j.substr(p + 1, q - p - 1); }
    size_t q = j.find_first_of(",}]", p); return j.substr(p, q - p);
}
static void trSnap() {
    std::string j = api("/api/status");
    size_t a = j.find("\"auto\":{"), h1 = j.find("{\"n\":1"), h2 = j.find("{\"n\":2");
    size_t ae = a == std::string::npos ? j.size() : j.find('}', a);
    fprintf(TR, "%7.0f = room %.1f F | mode %s | %s | %s | prim %s helper %s target %s\n", simT, shedTa * 1.8 + 32, jval(j, a, ae, "mode").c_str(), jval(j, a, ae, "msg").c_str(),
            jval(j, a, ae, "dMsg").c_str(), jval(j, a, ae, "prim").c_str(), jval(j, a, ae, "helper").c_str(), jval(j, a, ae, "target").c_str());
    size_t hs[2] = { h1, h2 };
    for (int i = 0; i < 2; i++) {
        size_t s = hs[i], e = i == 0 ? (h2 == std::string::npos ? j.size() : h2) : j.size();
        if (s == std::string::npos) continue;
        fprintf(TR, "%7.0f =   H%d %s %s L%s lvT %s role %s pend %s '%s' alert '%s'\n", simT, i + 1, jval(j, s, e, "state").c_str(), jval(j, s, e, "phase").c_str(),
                jval(j, s, e, "level").c_str(), jval(j, s, e, "lvT").c_str(), jval(j, s, e, "role").c_str(), jval(j, s, e, "pend").c_str(),
                jval(j, s, e, "pendMsg").c_str(), jval(j, s, e, "alert").c_str());
    }
}
static void trPoll() {
    for (; trSent < sent.size(); trSent++) fprintf(TR, "%7.0f > %s\n", simT, sent[trSent].c_str());
    std::string j = api("/api/status");
    size_t p = j.rfind("\"log\":\""); if (p == std::string::npos) return;
    std::string l = j.substr(p + 7); l = l.substr(0, l.rfind('"'));
    std::vector<std::string> lines; size_t k;
    while ((k = l.find("\\n")) != std::string::npos) { lines.push_back(l.substr(0, k)); l.erase(0, k + 2); }
    if (!l.empty()) lines.push_back(l);
    // newest first: print the ones above the newest line we've already seen
    size_t stop = lines.size();
    if (!trLogSeen.empty()) for (size_t i = 0; i < lines.size(); i++) if (lines[i] == trLogSeen[0]) { stop = i; break; }
    for (size_t i = stop; i-- > 0;) {
        std::string t = lines[i]; size_t sp = t.find(' ');
        fprintf(TR, "%7.0f # %s\n", simT, sp == std::string::npos ? t.c_str() : t.substr(sp + 1).c_str());
    }
    if (!lines.empty()) trLogSeen.assign(1, lines[0]);
}
// run `secs`, polling every 5 s, snapshot every 5 min; `each` runs once a simulated second
static void trRun(double secs, std::function<void()> each = nullptr) {
    double end = simT + secs;
    while (simT < end) {
        if (each) each();
        runFor(1);
        if ((long)simT % 5 == 0) trPoll();
        if ((long)simT % 300 == 0) trSnap();
    }
}
static void trGlitch2() {      // a garbled line on heater 2's wire every 47 s, and a one-line glow plug blip every 311 s
    long t = (long)simT;
    if (sim[1].present && t % 47 == 0) injLine[1] = setField(lineNow(1), 6, "AFFD");
    if (sim[1].present && sim[1].ph == 5 && t % 311 == 0) injLine[1] = setField(setField(lineNow(1), 5, "1"), 13, "PREHEAT");
}
static int runTrace(const char *name) {
    std::string n = name;
    auto fC = [](double f) { return std::to_string((f - 32) / 1.8); };
    trRun(10);
    if (n == "night") {                       // thermostat night: cold start, glitches, a drop-out, door open, setpoint change
        shedTa = shedTm = (40 - 32) / 1.8; outC = (38 - 32) / 1.8; trRun(30);
        api("/api/unit", { { "u", "F" } });
        api("/api/auto", { { "mode", "thermo" }, { "sp", fC(64) } });
        trRun(2 * 3600, [] { trGlitch2(); outC -= 0.0002; });
        sim[1].present = false; trRun(8); sim[1].present = true;
        trRun(3 * 3600, [] { trGlitch2(); });
        shedTa -= 6; trRun(2 * 3600, [] { trGlitch2(); });          // door open
        api("/api/auto", { { "sp", fC(60) } });
        trRun(2 * 3600, [] { trGlitch2(); outC += 0.0003; });
        api("/api/auto", { { "mode", "manual" } });
        api("/api/cmd", { { "c", "off" }, { "h", "all" } });
        trRun(1800);
    } else if (n == "manual") {               // page / app use: starts, level taps while lighting, stops, display stop, race
        shedTa = shedTm = (50 - 32) / 1.8; outC = (35 - 32) / 1.8; trRun(30);
        api("/api/cmd", { { "c", "on" }, { "h", "1" } }); trRun(3);
        api("/api/cmd", { { "c", "level" }, { "h", "1" }, { "n", "4" } });
        trRun(600);
        api("/api/cmd", { { "c", "on" }, { "h", "2" } }); trRun(20);
        for (int k = 0; k < 3; k++) { api("/api/cmd", { { "c", "up" }, { "h", "2" } }); trRun(1); }
        trRun(900);
        api("/api/cmd", { { "c", "level" }, { "h", "all" }, { "n", "2" } }); trRun(300);
        api("/api/cmd", { { "c", "down" }, { "h", "1" } }); trRun(600);
        api("/api/cmd", { { "c", "off" }, { "h", "all" } }); trRun(900);
        api("/api/cmd", { { "c", "on" }, { "h", "all" } }); trRun(20);
        api("/api/cmd", { { "c", "level" }, { "h", "all" }, { "n", "6" } }); trRun(1500);
        sim[1].power(simT); trRun(900);                                 // heater 2 stopped at its own display
        api("/api/cmd", { { "c", "off" }, { "h", "1" } }); trRun(900);
        shedTa = shedTm = (44 - 32) / 1.8;
        api("/api/auto", { { "mode", "thermo" }, { "sp", "21.11" } }); trRun(1);
        api("/api/auto", { { "sp", "21.11" } });                        // the Nov 20 tap
        trRun(3600, [] { trGlitch2(); });
        api("/api/cmd", { { "c", "level" }, { "h", "1" }, { "n", "3" } }); trRun(600);   // hand level in Thermostat -> Manual
        api("/api/cmd", { { "c", "off" }, { "h", "all" } }); trRun(1200);
        // can't read heater 2 while it's hot (display in temp mode): START refused, then back
        api("/api/cmd", { { "c", "on" }, { "h", "2" } }); trRun(400);
        for (int k = 0; k < 30; k++) { injLine[1] = setField(setField(lineNow(1), 1, "UNK"), 6, "93B9"); trRun(1); }
        fprintf(TR, "%7.0f ! start h2 -> %s\n", simT, api("/api/cmd", { { "c", "on" }, { "h", "2" } }).c_str());
        trRun(30);
        api("/api/cmd", { { "c", "off" }, { "h", "all" } }); trRun(900);
    } else if (n == "frost") {                // frost guard on a bitter night, then thermostat with the helper off
        shedTa = shedTm = (36 - 32) / 1.8; outC = (12 - 32) / 1.8; trRun(30);
        api("/api/unit", { { "u", "F" } });
        api("/api/auto", { { "mode", "frost" } });
        trRun(6 * 3600, [] { outC -= 0.0002; });
        api("/api/auto", { { "mode", "thermo" }, { "sp", fC(62) }, { "dual", "0" } });
        trRun(3 * 3600);
        api("/api/auto", { { "dual", "1" }, { "dAlt", "0" }, { "dFix", "1" } });
        shedTa = shedTm = (45 - 32) / 1.8; trRun(3 * 3600);
        api("/api/auto", { { "mode", "manual" } });
        api("/api/cmd", { { "c", "off" }, { "h", "all" } }); trRun(1800);
    } else if (n == "faults") {               // heater 2 unplugged on a cold start, plugged back, heater 1 faults
        sim[1].present = false;
        shedTa = shedTm = (40 - 32) / 1.8; outC = (25 - 32) / 1.8; trRun(30);
        api("/api/auto", { { "mode", "thermo" }, { "sp", "21.11" } });
        trRun(1800);
        sim[1].present = true; trRun(1800);
        sim[0].st = 'F'; sim[0].ph = 0; trRun(1800);
        sim[0].st = 'O'; api("/api/auto", { { "mode", "manual" } });
        api("/api/cmd", { { "c", "off" }, { "h", "all" } }); trRun(1800);
        shedTa = shedTm = (40 - 32) / 1.8;
        for (auto &s : sim) s.volts = 11;                              // tired battery
        api("/api/auto", { { "mode", "thermo" } }); trRun(3600);
    } else { fprintf(stderr, "scripts: night manual frost faults\n"); return 2; }
    trPoll(); trSnap();
    fprintf(TR, "glow overlap seconds: %d\n", glowOverlap);
    return 0;
}
