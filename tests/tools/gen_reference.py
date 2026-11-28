#!/usr/bin/env python3
"""
Regenerates tests/reference_data.h from Swiss Ephemeris.

    pip install pyswisseph
    python3 tests/tools/gen_reference.py > tests/reference_data.h
    python3 tests/tools/gen_reference.py --scan 2025 2026   # list kshaya/vriddhi days

Why Swiss Ephemeris: Drik Panchang publishes times computed with the same
library, so it is the closest machine-readable stand-in. This script shares no
code with core-c: positions come from swe.calc_ut (Moshier analytical mode),
rise/set from swe.rise_trans, and the panchang rules are re-derived here from
the definitions. The header it writes is committed so CI needs no Python.
"""
import datetime as dt
import sys

import swisseph as swe

FL = swe.FLG_MOSEPH
swe.set_sid_mode(swe.SIDM_LAHIRI)

CITIES = {
    "New Delhi": (28.6139, 77.2090),
    "Mumbai": (19.0760, 72.8777),
    "Chennai": (13.0827, 80.2707),
    "Houston": (29.7604, -95.3698),
}
IST, CST, CDT = 19800, -21600, -18000

# (city, date, utc offset in force, why it is in the set)
BENCHMARKS = [
    ("New Delhi", "2025-01-01", IST, "plain winter day"),
    ("New Delhi", "2025-03-14", IST, "Holi - Phalguna Purnima"),
    ("New Delhi", "2025-10-21", IST, "Diwali - Amavasya"),
    ("New Delhi", "2023-08-10", IST, "Adhika Shravana, dark fortnight"),
    ("New Delhi", "2026-05-20", IST, "Adhika Jyeshtha"),
    ("New Delhi", "2025-03-17", IST, "Sankashti Chaturthi"),
    ("Mumbai", "2025-07-06", IST, "Ashadhi Ekadashi"),
    ("Mumbai", "2025-08-27", IST, "Ganesh Chaturthi"),
    ("Mumbai", "2025-06-21", IST, "Kshaya Ekadashi (tithi 26 never sees a sunrise)"),
    ("Mumbai", "2025-04-10", IST, "Pradosh"),
    ("Mumbai", "2030-06-15", IST, "far-future drift check"),
    ("Chennai", "2025-04-14", IST, "Mesha Sankranti, Vriddhi tithi"),
    ("Chennai", "2025-11-05", IST, "Kartika Purnima"),
    ("Chennai", "2025-06-08", IST, "Vriddhi Dwadashi + Pradosh"),
    ("Chennai", "2024-06-21", IST, "solstice, short-night sunrise"),
    ("Chennai", "2040-01-15", IST, "far-future drift check"),
    ("Houston", "2025-02-26", CST, "Maha Shivaratri (CST)"),
    ("Houston", "2025-05-24", CDT, "Kshaya tithi + Pradosh (CDT)"),
    ("Houston", "2025-12-21", CST, "solstice (CST)"),
    ("Houston", "2026-06-01", CDT, "Adhika Jyeshtha, western longitude"),
]

F_EKADASHI, F_PRADOSH, F_SANKASHTI, F_PURNIMA = 0x01, 0x02, 0x04, 0x08
F_AMAVASYA, F_KSHAYA, F_VRIDDHI, F_ADHIKA = 0x10, 0x20, 0x40, 0x80


def jd_of(ts):
    return ts / 86400.0 + 2440587.5


def ts_of(jd):
    return (jd - 2440587.5) * 86400.0


def sun(ts):
    return swe.calc_ut(jd_of(ts), swe.SUN, FL)[0][0]


def moon(ts):
    return swe.calc_ut(jd_of(ts), swe.MOON, FL)[0][0]


def elong(ts):
    return (moon(ts) - sun(ts)) % 360.0


def ayan(ts):
    return swe.get_ayanamsa_ex_ut(jd_of(ts), FL)[1]


def moon_sid(ts):
    return (moon(ts) - ayan(ts)) % 360.0


def sun_sid(ts):
    return (sun(ts) - ayan(ts)) % 360.0


def d180(a):
    return (a + 180.0) % 360.0 - 180.0


def crossing(fn, t0, target, span=40 * 3600.0):
    lo, hi = t0, t0 + span
    for _ in range(50):
        mid = 0.5 * (lo + hi)
        if d180(fn(mid) - target) < 0:
            lo = mid
        else:
            hi = mid
    return 0.5 * (lo + hi)


def tithi(ts):
    return int(elong(ts) // 12.0) + 1


def nakshatra(ts):
    return int(moon_sid(ts) // (360.0 / 27.0)) + 1


def new_moon_near(t_est):
    lo, hi = t_est - 2.5 * 86400, t_est + 2.5 * 86400
    for _ in range(50):
        mid = 0.5 * (lo + hi)
        if d180(elong(mid)) < 0:
            lo = mid
        else:
            hi = mid
    return 0.5 * (lo + hi)


def rise(body, ts_from, lat, lon, which):
    res, tret = swe.rise_trans(jd_of(ts_from), body, which, (lon, lat, 0.0), 1013.25, 15.0, FL)
    return None if res != 0 else ts_of(tret[0])


def compute(city, date, tz, tradition):
    lat, lon = CITIES[city]
    d = dt.date.fromisoformat(date)
    midnight = (d - dt.date(1970, 1, 1)).days * 86400 - tz
    sr = rise(swe.SUN, midnight, lat, lon, swe.CALC_RISE)
    ss = rise(swe.SUN, sr, lat, lon, swe.CALC_SET)
    sr_next = rise(swe.SUN, midnight + 86400, lat, lon, swe.CALC_RISE)
    sr_prev = rise(swe.SUN, midnight - 86400, lat, lon, swe.CALC_RISE)
    mr = rise(swe.MOON, midnight, lat, lon, swe.CALC_RISE)
    if mr is not None and mr >= midnight + 86400:
        mr = None

    t0 = tithi(sr)
    t_end = crossing(elong, sr, (12.0 * t0) % 360.0)
    t_next = t0 % 30 + 1
    t2_end = crossing(elong, t_end + 1.0, (12.0 * t_next) % 360.0)
    kshaya = t2_end < sr_next
    vriddhi = tithi(sr_next) == t0 or tithi(sr_prev) == t0
    n0 = nakshatra(sr)
    n_end = crossing(moon_sid, sr, (n0 * 360.0 / 27.0) % 360.0)

    e = elong(sr)
    nm1 = new_moon_near(sr - e / 12.190749 * 86400)
    nm2 = new_moon_near(sr + (360.0 - e) / 12.190749 * 86400)
    r1, r2 = int(sun_sid(nm1) // 30), int(sun_sid(nm2) // 30)
    adhika = r1 == r2
    amanta = (r1 + 1) % 12
    masa = amanta
    if tradition == 1 and t0 > 15 and not adhika:
        masa = (amanta + 1) % 12

    flags = 0
    kt = t_next if kshaya else 0
    if t0 in (11, 26) or kt in (11, 26):
        flags |= F_EKADASHI
    if t0 == 15 or kt == 15:
        flags |= F_PURNIMA
    if t0 == 30 or kt == 30:
        flags |= F_AMAVASYA
    if tithi(ss) in (13, 28):
        flags |= F_PRADOSH
    if mr is not None and tithi(mr) == 19:
        flags |= F_SANKASHTI
    if kshaya:
        flags |= F_KSHAYA
    if vriddhi:
        flags |= F_VRIDDHI
    if adhika:
        flags |= F_ADHIKA

    seg = (ss - sr) / 8.0
    weekday = (d.weekday() + 1) % 7
    rahu_seg = [7, 1, 6, 4, 5, 3, 2][weekday]
    return dict(
        city=city, date=date, tz=tz, lat=lat, lon=lon, midnight=midnight, weekday=weekday,
        sunrise=sr, sunset=ss, moonrise=mr or 0, tithi=t0, tithi_end=t_end, tithi2_end=t2_end,
        nakshatra=n0, nakshatra_end=n_end, amanta=amanta, masa=masa, adhika=adhika, flags=flags,
        nm1=nm1, nm2=nm2, rahu_start=sr + seg * rahu_seg, rahu_end=sr + seg * (rahu_seg + 1),
    )


def scan(y0, y1):
    for city, tz in (("New Delhi", IST), ("Mumbai", IST), ("Chennai", IST), ("Houston", CST)):
        d = dt.date(y0, 1, 1)
        while d.year <= y1:
            r = compute(city, d.isoformat(), tz, 0)
            tags = [n for b, n in ((F_KSHAYA, "kshaya"), (F_VRIDDHI, "vriddhi"),
                                   (F_SANKASHTI, "sankashti"), (F_PRADOSH, "pradosh"),
                                   (F_EKADASHI, "ekadashi")) if r["flags"] & b]
            if tags:
                print(city, d, "tithi", r["tithi"], ",".join(tags))
            d += dt.timedelta(days=1)


def emit():
    print("/* GENERATED by tests/tools/gen_reference.py - do not edit by hand.")
    print(" * Source: Swiss Ephemeris %s (Moshier mode), Lahiri ayanamsa." % swe.version)
    print(" * Instants are Unix UTC seconds, rounded to the nearest second. */")
    print("#ifndef PK_REFERENCE_DATA_H\n#define PK_REFERENCE_DATA_H\n")
    print("#include <stdint.h>\n")
    print("typedef struct {")
    print("    const char *city, *date, *note;")
    print("    double lat, lon;")
    print("    int32_t tz;")
    print("    int64_t midnight, sunrise, sunset, moonrise;")
    print("    uint8_t weekday, tithi, nakshatra, amanta_masa, purnimanta_masa, adhika, flags;")
    print("    int64_t tithi_end, tithi2_end, nakshatra_end, nm_before, nm_after;")
    print("    int64_t rahu_start, rahu_end;")
    print("} pk_ref_t;\n")
    print("static const pk_ref_t PK_REF[] = {")
    for city, date, tz, note in BENCHMARKS:
        a = compute(city, date, tz, 0)
        p = compute(city, date, tz, 1)
        print('    {"%s", "%s", "%s", %.4f, %.4f, %d,' % (city, date, note, a["lat"], a["lon"], tz))
        print("     %d, %d, %d, %d," % (a["midnight"], round(a["sunrise"]), round(a["sunset"]),
                                       round(a["moonrise"])))
        print("     %d, %d, %d, %d, %d, %d, 0x%02X," % (a["weekday"], a["tithi"], a["nakshatra"],
                                                       a["amanta"], p["masa"], a["adhika"],
                                                       a["flags"]))
        print("     %d, %d, %d, %d, %d," % (round(a["tithi_end"]), round(a["tithi2_end"]),
                                           round(a["nakshatra_end"]), round(a["nm1"]),
                                           round(a["nm2"])))
        print("     %d, %d}," % (round(a["rahu_start"]), round(a["rahu_end"])))
    print("};\n")
    print("#define PK_REF_COUNT (sizeof(PK_REF) / sizeof(PK_REF[0]))\n")
    print("#endif /* PK_REFERENCE_DATA_H */")


if __name__ == "__main__":
    if len(sys.argv) >= 4 and sys.argv[1] == "--scan":
        scan(int(sys.argv[2]), int(sys.argv[3]))
    else:
        emit()
