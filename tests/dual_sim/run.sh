#!/bin/bash
# Two-heater sim + the smooth-hold guard test, built against the REAL sketch headers (thermostat.h, dual.h,
# safety.h, heater_life.h). ShedlYnk 1.3.9. ./run.sh  or  ./run.sh -v (every event)
set -e
cd "$(dirname "$0")"
S=../../firmware/shedlynk_s3; O=/tmp/dual_sim_run; mkdir -p $O
g++ -O2 -std=c++17 -w -include cstdarg -I$S -o $O/sim sim.cpp
g++ -O2 -std=c++17 -w -I$S -o $O/guard_test guard_test.cpp
$O/sim "$@"; echo; $O/guard_test
