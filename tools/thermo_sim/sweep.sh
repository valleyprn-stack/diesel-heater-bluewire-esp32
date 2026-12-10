#!/bin/bash
# score = average error (F) + 0.1 x level changes per hour, summed over the believable models
for ki in 0.06 0.10 0.15; do for kp in 1.0 1.4 2.0; do for hy in 0.55 0.65; do for look in 4 6 8; do
  g++ -O2 -std=c++17 -w -DSM_KI=${ki}f -DSM_KP=${kp}f -DSM_HYST=${hy}f -DSM_LOOK_MIN=${look}.0f -o sim_s sim.cpp && \
  ./sim_s | grep smooth | grep -v nan | awk -v k="ki=$ki kp=$kp hy=$hy look=$look" -F'|' '{split($2,a," "); split($3,b," "); s+=a[1]+0.1*b[1]; pp+=a[4]; n++} END {printf "%-36s score %.2f  avgpp %.2f  n %d\n", k, s/n, pp/n, n}'
done; done; done; done | sort -k6 -n | head -15
