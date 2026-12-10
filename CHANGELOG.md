# Changelog

Newest first. From 2.0 on there are three version numbers: **ShedlYnk** (the ESP32-S3 touchscreen controller), the **headless ESP32** controller (the earlier WROOM unit, same heater logic), and the **Nano bridge**. The full blow-by-blow for the headless controller is in `firmware/heater_web_esp32/CHANGELOG.txt`; ShedlYnk's is in the header of its sketch.

## 2026-12-09 - ShedlYnk 1.5.0, Nano bridge 2.1.1, headless ESP32 2.2.2, Android app 2.5.0

First upload since v1.9.5. The project went from one heater and a web page to two heaters, a touchscreen controller and a phone app.

### Two heaters (headless 2.0 - 2.2.2, Nov 17 - 23)
- One Nano runs both heaters, one blue wire each (D2, D3). Works with the OEM displays plugged in or with none.
- **Glow plug gate**: the two heaters never light at the same time. One starts, the other waits for its glow plug to go off.
- **Lead and helper** in Thermostat: both fire only when the room is far under the setpoint, the helper shuts off once the room is up, the lead holds it. They take turns leading so wear stays even, or you pick the lead.
- Level changes are targets: held through the start, sent as single presses once the heater is hot, re-sent until the heater shows them.
- A burning heater only counts as stopped once its words read clean (garbled words no longer shut the other heater down).
- Chamber guard removed.
- `/api/words`: every status word both heaters sent, unfiltered.

### ShedlYnk - ESP32-S3 4" touchscreen controller (1.0 - 1.5.0, Nov 22 - 27)
- New unit on an LCDwiki ES3C40P: the same heater logic as the headless controller plus a touch UI - big room dial and setpoint, a card per heater, ON / OFF, mode picker, setup, diagnostics, messages.
- Screen savers (3D heater, big temp, logo fire styles), art styles loaded from an SD card, on-board LED show.
- Battery voltage from a 0 - 25 V module, calibrated on screen. Battery history per hour and per day.
- **Low battery**: amber under 11.8 V, no new starts under 11.5 V, both clear above 12.0 V. Running heaters keep running.
- The 1 h and 24 h history rings survive a restart or an OTA.
- Nano link hardened: listens at the Nano's real 117647 baud, guard bytes, link recorder in the black box, self-heal.
- Chamber reads over 260 C thrown out; flame-out check needs a confirmed peak and two low samples.
- Swap which Nano pin is heater 1 from the screen.
- Fix: BIG TEMP saver overflowed the loop stack (now 24 KB).
- Fix: helper heater waited out a 30 min minimum run after the room was up (now 10 min, and no step up while the room is over the setpoint and still climbing).

### Nano bridge 2.0 - 2.1.1
- Two heaters; takes turns on the two wires when it is the only master.
- Real spike filter (an edge pair under 1 ms is dropped whole).
- Start-up and shutdown status words no longer read as unknown.
- `GUARD 1`: two 0xFF bytes in front of every line, for a controller whose UART gets stepped on at line starts.

### Android app 2.5.0 (new in the repo)
- Dashboard, history, diagnostics and settings against the controller's JSON API. Five home styles. Notifications only while a heater is running. Builds without Gradle (`app/build.sh`).

### Repo
- `web_src/` now holds the current pages (the burner / LCD / gauge page styles are gone; they are in the history at v1.9.5).
- Host tests: the real sketch built for a PC and run against two simulated heaters (`tests/esp32_host`, 18 scenarios) and a two-heater shed model (`tests/dual_sim`).
- Protocol doc: later findings (settings byte, standalone on two wires, start-up words, pump rate, Nano baud).

The entries below are the single-heater ESP32 sketch. The Nano bridge was v1.2 throughout.

## v1.9.5 - 2026-11-05
- Thermostat **smooth hold**: eases down on the way up to the setpoint, then trims one level at a time and learns the level that holds the room. Tuned on a two-node shed model fitted to a real warm-up; switch under More settings > Thermostat.
- Protocol doc: cross-reference to sashko2000's independent decode, closed-form chamber thermistor curve, unknown display byte `0x54`.

## v1.9.4 - 2026-11-04
- Home-screen icon + web manifest.

## v1.9.3 - 2026-11-04
- WiFi power saving off (fixes phones that couldn't reach the controller after being idle). Page reports "can't reach the controller" instead of spinning.

## v1.9.2
- Fix: false "not warming" alert when the ESP32 restarted mid-run.

## v1.9.1 - black box
- `/diag`: restart reason, uptime, lowest free memory, WiFi, last request. Loop and web-server watchdogs with self-restart. Garbled single frames no longer count as a stop/start.

## v1.9 - history
- `/history`: 24 h / 7 d / 30 d / year on LittleFS, saved every 10 min.

## v1.8
- Master shut-off at 75 °F in every mode; "keep it running?" prompt on long Manual runs. Pages gzipped.

## v1.7
- Chamber guard: adds a level when the chamber sits under the floor while lit.

## v1.6
- DHT22 room sensor; Thermostat and Frost guard modes with guard rails.

## v1.5 - 2026-10-25
- First public release: Nano bridge v1.2, three page styles, stats, chamber graph, alerts, LED show, OTA.
