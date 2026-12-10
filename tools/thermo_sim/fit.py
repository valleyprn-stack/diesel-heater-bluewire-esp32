# Fit the two-node shed model to tonight's real hour (room every 15 s) with the levels the old thermostat used.
import json, numpy as np
from scipy.optimize import least_squares
h = json.load(open('../../captures/thermo_2026-11-05/history_1h.json'))
room = np.array(h['r'], float); N = len(room); t = np.arange(N) * 15.0
# levels: full power until 37.5 min (chamber starts falling), idle, then up one level every 2 min from 50.5 min
def level(ts):
    m = ts / 60
    if m < 37.5: return 6
    if m < 50.5: return 1
    return min(5, 2 + int((m - 50.5) // 2))
L = np.array([level(x) for x in np.arange(0, N * 15, 5.0)])
P = lambda l: 0.3 + 0.7 * (l - 1) / 5        # power as a fraction of level 6 (level 1 ~30%)

def sim(x, out=False):
    a6, hA, uA, ratio, uM, tout, tm0, tau = x
    Ta, Tm, q = room[0], tm0, 1.0
    res = []; dt = 5.0
    for i in range(N * 3):
        q += (P(L[i]) - q) * (1 - np.exp(-dt / tau))
        dTa = a6 * q - hA * (Ta - Tm) - uA * (Ta - tout)
        dTm = (hA * (Ta - Tm)) / ratio - uM * (Tm - tout)
        Ta += dTa * dt; Tm += dTm * dt
        if i % 3 == 2: res.append(Ta)
    res = np.array(res[:N])
    return res
x0 = [5000/150e3, 350/150e3, 70/150e3, 20, 90/3e6, 5, 9, 120]
lo = [1e-3, 1e-4, 1e-5, 2, 1e-6, -5, 0, 30]; hi = [0.2, 0.05, 0.02, 200, 1e-3, 12, 18, 400]
r = least_squares(lambda x: sim(x) - np.concatenate([[room[0]], room[1:]]), x0, bounds=(lo, hi))
x = r.x; fitc = sim(x)
print('rms error %.3f C, max %.3f C' % (np.sqrt(np.mean((fitc - room) ** 2)), np.max(np.abs(fitc - room))))
names = 'a6 hA uA ratio uM tout tm0 tau'.split()
for n, v in zip(names, x): print(n, v)
# convert to watts with level 6 = 5 kW
Ca = 5000 / x[0]; print('Ca J/C', Ca, 'hAM W/C', x[1] * Ca, 'uaA W/C', x[2] * Ca, 'Cm J/C', x[3] * Ca, 'uaM W/C', x[4] * x[3] * Ca)
ua_tot_ss = 1 / (1 / (x[1] * Ca) + 1 / (x[4] * x[3] * Ca)) + x[2] * Ca
print('steady-state loss W/C (air path + via mass)', ua_tot_ss)
for lv in range(1, 7): print('level', lv, 'holds room at about %.1f C over outside' % (5000 * P(lv) / ua_tot_ss))
json.dump({'x': list(x), 'Ca': Ca}, open('fit.json', 'w'))
for i in range(0, N, 12): print(i * 15 // 60, room[i], round(fitc[i], 2))
