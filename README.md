# Diesel heater blue-wire controller (ESP32 + Nano)

Touchscreen, phone and web control for cheap Chinese diesel air heaters - the kind with the simple LCD controller on a red / blue / black cable. It talks the heater's own single-wire protocol, runs **one or two heaters**, and works **alongside the original displays or without them**.

![ShedlYnk home screen](docs/images/shedlynk_home.png)

The protocol itself is written up in **[docs/PROTOCOL.md](docs/PROTOCOL.md)** - frame timing, commands, the status word, phases, supply voltage, chamber temperature, fault codes, and how to talk on the wire without upsetting the OEM display.

## What's in here

| Piece | Folder | Version |
|-------|--------|---------|
| **ShedlYnk** - ESP32-S3 4" touchscreen controller | `firmware/shedlynk_s3` | 1.5.0 |
| **Headless controller** - plain ESP32 (WROOM), web page only, same heater logic | `firmware/heater_web_esp32` | 2.2.2 |
| **Nano bus bridge** - does the 5 V bus timing for either controller | `firmware/heater_bridge_nano` | 2.1.1 |
| **Android app** - Shed Heater | `app` | 2.5.0 |

Pick one controller. Both need the Nano bridge.

The earlier single-heater release (three page styles, chamber guard, Nano bridge v1.2) is commit [`4270e60`](https://github.com/valleyprn-stack/diesel-heater-bluewire-esp32/tree/4270e60c970272c7709458f5b9b8cf74da88f95e), tagged `v1.9.5`.

## What it does

- **Start, stop, and set the level 1-6** from the screen, a phone, or a browser.
- **Live status decoded from each heater**: fan, glow plug, fuel pump, the phase it's in (fan up, preheat, ignition, running, shutdown, clearing, purge), level, chamber temperature, fault codes.
- **Two heaters off one Nano**, one blue wire each.
  - **Glow plug gate**: the two never light at the same time. One starts, the other waits for its glow plug to go off.
  - **Lead and helper**: in Thermostat both fire only when the room is far under the setpoint. The helper shuts off once the room is up and the lead holds it. They take turns leading, or you pick the lead.
- **Thermostat** ("smooth hold": finds the level that holds the room instead of cycling), **Frost guard**, and **Manual**. Guard rails on everything: minimum run and rest times, max starts per hour, no starts without a room reading.
- **Master shut-off** when the room gets too hot, in every mode. A long Manual run gets asked "keep it running?" and stops if nobody answers.
- **Low battery** (ShedlYnk): amber warning under 11.8 V, no new starts under 11.5 V, clears above 12.0 V. A heater that is already running keeps running.
- **History**: chambers, power level, room and battery for the last hour, 24 h, week, month and year. Kept in flash through power cuts.
- **Black box** (`/diag`): why it last restarted, uptime, memory, WiFi, the Nano link's health, every odd status word. A controller restart never touches the heaters.
- **Over-the-air updates**, mDNS, and a fallback WiFi hotspot.

No internet and no cloud. Everything is served from the controller.

### ShedlYnk extras

<img src="docs/images/shedlynk_setup.png" alt="ShedlYnk setup screen" width="480">

- Touch UI: room dial and setpoint, a card per heater, separate ON and OFF, mode picker, setup, diagnostics, a message history.
- Screen savers that follow what the heaters are doing, then the screen sleeps. WiFi stays up.
- Optional SD card with animation packs in several art styles ([docs/SD_CARD.txt](docs/SD_CARD.txt)). The card art is not in this repo; without a card the screen uses its built-in drawing. `tools/shedlynk_art` has the scripts that made it.
- Battery voltage from a 0-25 V module, calibrated on the screen.

![Screen savers](docs/images/shedlynk_savers.gif)

`logo_jrs.h` is JR's own shop logo for the logo screen savers. Swap in your own or pick a different saver.

## How it works

```
screen / phone / browser --WiFi--> ESP32 (pages, thermostat, history) --serial--> Arduino Nano --blue wires--> heaters
                                                                                       ^
                                                              original displays can stay on the same wires
```

The **Nano** does the timing-critical bus work at the heaters' native 5 V. With a display on the wire it listens and slips one command frame into the quiet gap after the heater answers. With no display it is the master itself and keeps the heartbeat going. The **ESP32** does WiFi, the screen, the pages, history and alerts, and talks to the Nano in plain text lines.

## Parts

**ShedlYnk**: LCDwiki ES3C40P (ESP32-S3, 4.0" touch LCD, 16 MB flash, OPI PSRAM), Arduino Nano (ATmega328P), DHT22, 0-25 V voltage module, 12 V to 5 V buck converter, a 10 kΩ and a 20 kΩ resistor, 3 A fuse.

**Headless**: ESP32 dev board (WROOM), Arduino Nano, a 10 kΩ and a 20 kΩ resistor, DHT22 (needed for the auto modes), a 5 V supply.

## Wiring

- ShedlYnk: **[docs/WIRING_SHEDLYNK.md](docs/WIRING_SHEDLYNK.md)**
- Headless ESP32: below. It is the same as the single-heater build with a second blue wire.

![Wiring](docs/images/wiring.png)

Printable sheets: [serial divider](docs/images/wiring_divider.png) · [DHT22](docs/images/wiring_dht22.png)

| From | To |
|------|----|
| ESP32 **5V** | Nano **5V** pin (a Nano that's short on power sends garbled serial - check this first if the page shows junk) |
| ESP32 **GND** | Nano **GND** |
| ESP32 **GPIO17** (TX2) | Nano **RX** (D0) |
| Nano **TX** (D1) → **10 kΩ** → ESP32 **GPIO4** (RX2), with **20 kΩ** from GPIO4 to GND | about 3.3 V at the ESP32 pin |
| Nano **D2** | heater 1 **blue** wire |
| Nano **D3** | heater 2 **blue** wire |
| Nano **GND** | both heaters' **black** wires |
| heater **red** | not connected |
| DHT22 **+** → ESP32 **3.3V**, **−** → **GND**, **data** → **GPIO32** | 3.3 V, not 5 V. A bare 4-pin sensor needs 10 kΩ from data to 3.3 V. |

ESP32 pins are not 5 V tolerant, hence the divider on the Nano's TX.

Both heaters have to share a ground with the Nano. Ours run off the same 12 V battery.

## Setup

1. **Nano**: open `firmware/heater_bridge_nano`, board *Arduino Nano*, processor *ATmega328P* (or *Old Bootloader* if it says "not in sync"). **Unplug the wire on the Nano's RX pin while uploading**, then put it back. Serial Monitor at 115200 should say `HEATER BRIDGE v2.1.1 ready (2 heaters: D2, D3)`.
2. **Controller**, one of:
   - **ShedlYnk**: open `firmware/shedlynk_s3`, put your WiFi in `secrets.h`. Library Manager: *LovyanGFX*, *DHT sensor library*, *Adafruit Unified Sensor*. Board *ESP32S3 Dev Module*, USB CDC On Boot *Enabled*, Flash Size *16MB*, Partition Scheme *16M Flash (3MB APP/9.9MB FATFS)*, PSRAM *OPI PSRAM*. After the first USB upload it updates over WiFi (port `shedlynk`).
   - **Headless**: open `firmware/heater_web_esp32`, put your WiFi in `WIFI_SSID` / `WIFI_PASS`, board *ESP32 Dev Module*, default partition scheme. Libraries: the Adafruit DHT pair. After the first upload: port `heater`.
3. **Phone or browser**: open the IP it shows, or `http://shedlynk.local` / `http://heater.local`. If WiFi fails, the controller makes its own hotspot (password `heater123`) at `http://192.168.4.1`. **Change that hotspot password in the sketch if anyone else is in range.**

The sketches refuse to compile until the WiFi password is filled in, so an OTA upload can't strand the board.

On Windows, set the WiFi network to Private and allow `espota.exe` through the firewall, or an OTA upload sits at "No response from device".

Only one bridge on a blue wire at a time. Two talk over each other.

## Android app

`app/` is the Shed Heater app: dashboard, history, diagnostics and settings on top of the controller's JSON API, with notifications only while a heater is running. It builds with a shell script and the Android build tools, no Gradle (`app/build.sh`). You sign it with your own key; no APK or key is in this repo. The controller address is a setting in the app.

## API

| Endpoint | |
|----------|-|
| `GET /api/status` | everything: both heaters' state, phase, level, flags, chamber, faults, room, battery, mode, alerts, log |
| `GET /api/history` | last hour, one point per 15 s. `?span=day` for 24 h at one a minute |
| `GET /api/hist?...` | the longer history behind `/history` |
| `GET /api/cmd?c=on\|off&h=1\|2\|all` | start / stop a heater |
| `GET /api/cmd?c=level&n=1..6` | level target (held through the start, sent once the heater is hot) |
| `GET /api/auto?mode=manual\|thermo\|frost` | pick the mode; add settings to change them |
| `GET /api/keep?...` | answer the "keep it running?" prompt |
| `GET /api/words` | every status word both heaters sent, unfiltered |
| `GET /diag`, `/diag.txt` | the black box |
| `GET /shot.bmp` (ShedlYnk) | what's on the screen right now |

## Tests and tools

```
tests/esp32_host/   the real ShedlYnk sketch built for a PC, run against two simulated heaters (./run_sm.sh all)
tests/dual_sim/     two-heater shed model for the lead / helper logic (./run.sh)
tools/thermo_sim/   single-heater shed model the smooth-hold thermostat was tuned on
tools/bus_sim/      PC simulation of the blue wire (display + heater + bridge) for timing changes
tools/logofire_test/, tools/shedlynk_art/   screen saver test and the art pipeline
web_src/            page sources - edit these, then run build_pages.py to regenerate web_*.h
```

Both test suites need only `g++`.

## The chamber temperature

The heater reports a raw count, not degrees. `CAL[]` in the controller sketch maps it to °C using readings taken off the OEM display's own chamber screen. If your heater's numbers differ, swap in your own pairs.

## Light show

<img src="docs/images/led_show.png" alt="LED colours for every state" width="700">

## Safety

This is a fuel-burning appliance. This project only sends the same button presses the original display sends - the heater's own controller still runs the burn, the safety shutdowns and the fault logic - but you are still remotely starting a combustion heater. Keep it installed properly with outside combustion air and exhaust, keep a CO alarm in the space, and don't run it unattended where that isn't safe. Use at your own risk.

## Still to do

- Try display byte `0x54` and see what the heater's answer means (see PROTOCOL.md).
- A proper driver transistor on the Nano's RX0 so the controller never fights the Nano's USB chip.
- Run it with a single heater on the two-heater bridge and write up what it shows for the empty wire.
- In progress, not in the repo yet: a waste-oil injector box that reads the heater's state from ShedlYnk.

## Credits

- [kellerman/vevor_pwm](https://github.com/kellerman/vevor_pwm) - an ESPHome take on the same pulse protocol; our bit values match theirs.
- [sashko2000/diesel-heater-esphome](https://github.com/sashko2000/diesel-heater-esphome) - a third independent decode of this bus, with a closed-form thermistor curve that agrees with our calibration table (details in PROTOCOL.md).
- [alxkalb/vevor-8kw-diesel-heater-esphome](https://github.com/alxkalb/vevor-8kw-diesel-heater-esphome) - their notes pointed us to the standby voltage, the phase flags and the fault words (they read the bits inverted).
- [zatakon/vevor_heater_control issue #7](https://github.com/zatakon/vevor_heater_control/issues/7) - the useful heads-up that the blue-LCD 3-wire controllers are not the 4800-baud UART kind.
- Fonts: Chakra Petch, Outfit and Space Grotesk (SIL Open Font License). 3D art rendered with three.js (MIT).

Built by JR ([valleyprn-stack](https://github.com/valleyprn-stack)) with Claude. MIT license.
