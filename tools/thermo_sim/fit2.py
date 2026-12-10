import json, numpy as np
from scipy.optimize import least_squares
exec(open('fit.py').read().split("x0 = ")[0])
def run(tout_fixed):
    f = lambda y: sim([y[0], y[1], y[2], y[3], y[4], tout_fixed, y[5], y[6]]) - room
    y0 = [0.016, 0.01, 0.001, 20, 0.0003, 11, 200]
    lo = [1e-3, 1e-5, 1e-6, 1.5, 1e-7, 0, 20]; hi = [0.3, 0.2, 0.05, 2000, 1e-2, 18, 900]
    r = least_squares(f, y0, bounds=(lo, hi))
    y = r.x; e = sim([y[0], y[1], y[2], y[3], y[4], tout_fixed, y[5], y[6]]) - room
    Ca = 5000 / y[0]; hAM = y[1] * Ca; uaA = y[2] * Ca; Cm = y[3] * Ca; uaM = y[4] * Cm
    ss = 1 / (1 / hAM + 1 / uaM) + uaA
    print('tout %4.1f  rms %.3f  Ca %7.0f kJ/C  Cm %7.0f kJ/C  hAM %5.0f  uaA %4.0f  uaM %4.0f  tau %3.0f s  tm0 %.1f  L6 holds +%.1fC, hold level at 18.3C: %.1f' % (
        tout_fixed, np.sqrt(np.mean(e ** 2)), Ca / 1e3, Cm / 1e3, hAM, uaA, uaM, y[6], y[5], 5000 / ss,
        1 + 5 * ((18.33 - tout_fixed) * ss / 5000 - 0.3) / 0.7))
    return dict(Ca=Ca, Cm=Cm, hAM=hAM, uaA=uaA, uaM=uaM, tau=y[6], tout=tout_fixed, tm0=y[5], rms=float(np.sqrt(np.mean(e ** 2))))
fits = [run(t) for t in (4, 6, 8, 10, 12)]
json.dump(fits, open('fits.json', 'w'), indent=1)
