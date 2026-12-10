#!/bin/bash
# Builds the REAL shed master sketch for a PC (no screen code - that sits behind SM_DEVICE) and runs the
# heater-logic scenarios against two simulated heaters. Same harness as the old unit's run221.sh.
#   ./run_sm.sh            the default run        ./run_sm.sh all     all 15 scenarios
#   ./run_sm.sh levels     one scenario: life race autolevel levels relight glitch blip battery lead hist tempmode bogus junk guard swap
set -e
cd "$(dirname "$0")"
D=$(cd ../../firmware/shedlynk_s3 && pwd)
T=/tmp/host_sm_run; rm -rf $T; mkdir -p $T fixtures; cp "$D"/*.h "$D"/*.ino $T/
printf '#define SECRET_SSID "host"\n#define SECRET_PASS "host-test"\n' > $T/secrets.h
g++ -O1 -std=gnu++17 -w -I. -I$T -include Arduino.h -o $T/host host_sm.cpp
if [ "$1" = "all" ]; then for s in "" life race autolevel levels relight glitch blip battery lead hist tempmode bogus junk guard swap lowbatt ring; do echo "== ${s:-default}"; $T/host $s | tail -1; done; else $T/host "$@"; fi
