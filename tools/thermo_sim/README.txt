THERMOSTAT SIM (Nov 5 2026) - how the v1.9.5 smooth hold was tuned
  fit.py / fit2.py  fit a two-part shed model (air + walls/floor) to the real hour in
                    captures\thermo_2026-11-05\history_1h.json (warm-up at level 6, idle,
                    climb back). Matches the real readings within ~0.1 F. fits.json = results
                    for outside temps of 4-12 C.
  sim.cpp           the controller's own thermostat.h (old way and smooth hold) against those
                    models: tonight, a cold night, door open, setpoint changes, mild weather.
                    Copy thermostat.h from the sketch folder next to it, then:
                      g++ -O2 -std=c++17 -o sim sim.cpp && ./sim          (the table)
                      ./sim replay   (tonight's hour, writes out/replay_*.csv)   ./sim edge
  sweep.sh          tries tuning values (SM_KP, SM_KI, ...) across every model and scenario.
Result: average miss 1.0 F -> 0.35 F, swing 3.5 F -> 1.7 F, about the same number of level
changes (~3 an hour), almost no time at idle.
