// ============================================================================
//  BATTERY LOG (ShedlYnk v1.3.4) - the battery, hour by hour for 7 days and day
//  by day for a year, from the calibrated voltage module on IO2.
//  Pure logic (no Arduino calls). The sketch feeds it once a second and saves
//  records to flash through the save callback, like histlog.h.
//
//  Per hour: low, high, average, and the last RESTING reading of the hour.
//  Per day:  low, high, average, lowest and highest resting reading, and the
//            seconds spent at 13.0 V or more (a charger or the sun on it).
//  Resting = both heaters off (not running, not cooling) for 30 min and no
//  charger lifting it - the only time the voltage says how full it is.
//  All volts in centivolts (1180 = 11.80 V); 0 = no reading.
// ============================================================================
#pragma once
#include <stdint.h>
#include <string.h>

#define BL_HOURS 168
#define BL_DAYS  366
#define BL_SAVE_MS 600000UL        // checkpoint the current hour + day every 10 min
#define BL_CHARGE_CV 1300          // 13.00 V and up = on charge

struct BattHour {
    uint32_t hr;                   // unix time / 3600 (0 = empty slot)
    uint32_t sum;                  // centivolts x readings
    uint16_t n, lo, hi, rest;      // readings, low, high, last resting reading
};

struct BattDay {
    uint32_t day;                  // local day number, same as histlog.h (0 = empty slot)
    uint32_t sum, n;               // centivolts x readings, readings
    uint16_t lo, hi, restLo, restHi;
    uint32_t chgS;                 // seconds at BL_CHARGE_CV or more
};

class BattLog {
public:
    BattHour hours[BL_HOURS];
    BattDay  days[BL_DAYS];
    void (*save)(bool, uint16_t, const void *, uint16_t) = nullptr;   // save(isDay, slot, rec, size)

    void clear() { memset(hours, 0, sizeof hours); memset(days, 0, sizeof days); _h = _d = -1; _last = 0; }

    // once a second. utc / day as histlog.h (0 = no clock); cv = battery (0 = no reading);
    // resting = heaters have been off long enough for a resting reading
    void tick(uint32_t utc, uint32_t day, uint16_t cv, bool resting, uint32_t ms) {
        if (utc < 1700000000UL || !day) return;
        roll(utc / 3600, day);
        if (cv) {
            BattHour &h = hours[_h]; BattDay &d = days[_d];
            if (h.n < 65000) { h.sum += cv; h.n++; }
            if (!h.lo || cv < h.lo) h.lo = cv;
            if (cv > h.hi) h.hi = cv;
            d.sum += cv; d.n++;
            if (!d.lo || cv < d.lo) d.lo = cv;
            if (cv > d.hi) d.hi = cv;
            if (cv >= BL_CHARGE_CV) d.chgS++;
            else if (resting) {
                h.rest = cv;
                if (!d.restLo || cv < d.restLo) d.restLo = cv;
                if (cv > d.restHi) d.restHi = cv;
            }
        }
        if (!_last) _last = ms ? ms : 1;
        if (ms - _last >= BL_SAVE_MS) { checkpoint(); _last = ms ? ms : 1; }
    }
    void checkpoint() {
        if (!save) return;
        if (_h >= 0) save(false, (uint16_t)_h, &hours[_h], sizeof(BattHour));
        if (_d >= 0) save(true, (uint16_t)_d, &days[_d], sizeof(BattDay));
    }
    uint32_t hourNow() const { return _h >= 0 ? hours[_h].hr : 0; }
    uint32_t dayNow() const { return _d >= 0 ? days[_d].day : 0; }

private:
    int _h = -1, _d = -1;
    uint32_t _last = 0;
    void roll(uint32_t hr, uint32_t day) {
        int hs = (int)(hr % BL_HOURS), ds = (int)(day % BL_DAYS);
        if (_h != hs || hours[hs].hr != hr) {
            if (_h >= 0 && save) save(false, (uint16_t)_h, &hours[_h], sizeof(BattHour));
            if (hours[hs].hr != hr) { memset(&hours[hs], 0, sizeof(BattHour)); hours[hs].hr = hr; }
            _h = hs;
        }
        if (_d != ds || days[ds].day != day) {
            if (_d >= 0 && save) save(true, (uint16_t)_d, &days[_d], sizeof(BattDay));
            if (days[ds].day != day) { memset(&days[ds], 0, sizeof(BattDay)); days[ds].day = day; }
            _d = ds;
        }
    }
};
