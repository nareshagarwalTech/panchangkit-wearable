#!/usr/bin/env python3
"""
Wide statistical sweep of the C core against Swiss Ephemeris (not run in CI).

    make && cc -shared -fPIC -O2 -std=c99 -Icore-c/include -Icore-c/src \
        core-c/src/*.c -lm -o build/libpanchang.so
    pip install pyswisseph
    python3 tests/tools/validate_wide.py build/libpanchang.so

Samples random instants in 2000-2050 and reports the error distribution of
longitudes, tithi/nakshatra end times, sunrise/sunset and moonrise.
"""
import ctypes
import math
import random
import sys

import swisseph as swe

sys.path.insert(0, __file__.rsplit("/", 1)[0])
import gen_reference as ref  # noqa: E402

lib = ctypes.CDLL(sys.argv[1])
N = int(sys.argv[2]) if len(sys.argv) > 2 else 3000


class Cfg(ctypes.Structure):
    _fields_ = [("lat", ctypes.c_double), ("lon", ctypes.c_double),
                ("tz", ctypes.c_int32), ("trad", ctypes.c_int)]


for fn in ("panchang_sun_longitude", "panchang_moon_longitude", "panchang_moon_latitude",
           "panchang_lahiri_ayanamsa", "panchang_elongation"):
    getattr(lib, fn).restype = ctypes.c_double
    getattr(lib, fn).argtypes = [ctypes.c_int64]
lib.panchang_tithi_at.restype = ctypes.c_uint8
lib.panchang_tithi_at.argtypes = [ctypes.c_int64, ctypes.POINTER(ctypes.c_int64)]
lib.panchang_nakshatra_at.restype = ctypes.c_uint8
lib.panchang_nakshatra_at.argtypes = [ctypes.c_int64, ctypes.POINTER(ctypes.c_int64)]
lib.panchang_sunrise_sunset.argtypes = [ctypes.POINTER(Cfg), ctypes.c_int64,
                                        ctypes.POINTER(ctypes.c_int64), ctypes.POINTER(ctypes.c_int64)]
lib.panchang_moonrise.argtypes = [ctypes.POINTER(Cfg), ctypes.c_int64, ctypes.POINTER(ctypes.c_int64)]

T0, T1 = 946684800, 2524608000  # 2000-01-01 .. 2050-01-01
random.seed(20261128)
S = {k: [] for k in ("Sun longitude (arcsec)", "Moon longitude (arcsec)", "Moon latitude (arcsec)",
                     "Lahiri ayanamsa (arcsec)", "Tithi end (s)", "Nakshatra end (s)",
                     "Sunrise (s)", "Sunset (s)", "Moonrise (s)")}
mismatch = 0
for _ in range(N):
    ts = random.randint(T0, T1)
    j = ref.jd_of(ts)
    m = swe.calc_ut(j, swe.MOON, ref.FL)[0]
    S["Sun longitude (arcsec)"].append(ref.d180(lib.panchang_sun_longitude(ts) - ref.sun(ts)) * 3600)
    S["Moon longitude (arcsec)"].append(ref.d180(lib.panchang_moon_longitude(ts) - m[0]) * 3600)
    S["Moon latitude (arcsec)"].append((lib.panchang_moon_latitude(ts) - m[1]) * 3600)
    S["Lahiri ayanamsa (arcsec)"].append((lib.panchang_lahiri_ayanamsa(ts) - ref.ayan(ts)) * 3600)

    end = ctypes.c_int64()
    t = lib.panchang_tithi_at(ts, ctypes.byref(end))
    rt = ref.tithi(ts)
    if t != rt:
        mismatch += 1  # only possible within seconds of a boundary
    else:
        S["Tithi end (s)"].append(end.value - ref.crossing(ref.elong, ts, (12.0 * rt) % 360.0))
    n = lib.panchang_nakshatra_at(ts, ctypes.byref(end))
    rn = ref.nakshatra(ts)
    if n == rn:
        S["Nakshatra end (s)"].append(end.value - ref.crossing(ref.moon_sid, ts, (rn * 360.0 / 27.0) % 360.0))

for i in range(N // 4):
    city = random.choice(list(ref.CITIES))
    lat, lon = ref.CITIES[city]
    tz = ref.IST if city != "Houston" else ref.CST
    day = random.randint(T0 // 86400, T1 // 86400)
    midnight = day * 86400 - tz
    cfg = Cfg(lat, lon, tz, 0)
    sr, ss, mr = ctypes.c_int64(), ctypes.c_int64(), ctypes.c_int64()
    lib.panchang_sunrise_sunset(ctypes.byref(cfg), midnight + 43200, ctypes.byref(sr), ctypes.byref(ss))
    lib.panchang_moonrise(ctypes.byref(cfg), midnight + 43200, ctypes.byref(mr))
    rsr = ref.rise(swe.SUN, midnight, lat, lon, swe.CALC_RISE)
    S["Sunrise (s)"].append(sr.value - rsr)
    S["Sunset (s)"].append(ss.value - ref.rise(swe.SUN, rsr, lat, lon, swe.CALC_SET))
    rmr = ref.rise(swe.MOON, midnight, lat, lon, swe.CALC_RISE)
    if rmr is not None and rmr < midnight + 86400 and mr.value != 0:
        S["Moonrise (s)"].append(mr.value - rmr)

print("| Quantity | Samples | Mean | RMS | 99th pct | Max |")
print("| :--- | ---: | ---: | ---: | ---: | ---: |")
for k, v in S.items():
    a = sorted(abs(x) for x in v)
    rms = math.sqrt(sum(x * x for x in v) / len(v))
    print("| %s | %d | %+.2f | %.2f | %.2f | %.2f |" % (k, len(v), sum(v) / len(v), rms,
                                                      a[int(len(a) * 0.99)], a[-1]))
print("\ninstants where the tithi index itself differed (boundary within seconds):", mismatch)
