/*
 * PanchangKit - timekeeping: Unix UTC -> JD -> JDE -> Julian centuries.
 * SPDX-License-Identifier: MIT
 */
#include <math.h>

#include "pk_internal.h"

double pk_norm360(double deg)
{
    double r = fmod(deg, 360.0);
    if (r < 0.0) {
        r += 360.0;
    }
    return r;
}

double pk_norm180(double deg)
{
    double r = pk_norm360(deg);
    if (r > 180.0) {
        r -= 360.0;
    }
    return r;
}

/* Unix epoch 1970-01-01T00:00:00Z is JD 2440587.5. */
double pk_jd(double t)
{
    return t / 86400.0 + 2440587.5;
}

/*
 * Delta T = TT - UT in seconds.
 *
 * 2000-2050 (the range this engine is specified for): cubic least-squares fit
 * to the IERS-observed values through 2025 and the Swiss Ephemeris 2.10
 * extrapolation beyond; residual < 1 s across the range. The widely used
 * Espenak & Meeus 2005-2050 parabola now runs ~5 s high (2025) and ~15 s high
 * by 2045, which would bias the Moon by 3-8 arcseconds, so it is not used.
 * Outside 2000-2050 the Espenak & Meeus expressions apply; the post-2050
 * branch is offset to join the cubic without a step.
 */
double panchang_delta_t_seconds(double jd)
{
    double y = 2000.0 + (jd - 2451544.5) / 365.25;
    double t;
    if (y >= 2000.0 && y < 2050.0) {
        t = y - 2000.0;
        return 63.11396 + t * (0.44507382 + t * (-0.012227509 + t * 0.00016053396));
    }
    if (y >= 1986.0 && y < 2000.0) {
        t = y - 2000.0;
        return 63.86 +
               t * (0.3345 + t * (-0.060374 + t * (0.0017275 + t * (0.000651814 + t * 0.00002373599))));
    }
    if (y >= 2050.0 && y < 2150.0) {
        t = (y - 1820.0) / 100.0;
        return -20.0 + 32.0 * t * t - 0.5628 * (2150.0 - y) - 18.13;
    }
    if (y >= 1961.0 && y < 1986.0) {
        t = y - 1975.0;
        return 45.45 + 1.067 * t - t * t / 260.0 - t * t * t / 718.0;
    }
    t = (y - 1820.0) / 100.0;
    return -20.0 + 32.0 * t * t;
}

double pk_jde(double t)
{
    double jd = pk_jd(t);
    return jd + panchang_delta_t_seconds(jd) / 86400.0;
}

double pk_T(double t)
{
    return (pk_jde(t) - PK_J2000) / 36525.0;
}

int64_t pk_floor_div(int64_t a, int64_t b)
{
    int64_t q = a / b;
    if ((a % b != 0) && ((a < 0) != (b < 0))) {
        q -= 1;
    }
    return q;
}

int64_t pk_round_ts(double t)
{
    return (int64_t)floor(t + 0.5);
}

/* Proleptic Gregorian <-> day number (days since 1970-01-01). */
int64_t pk_days_from_civil(int32_t y, uint32_t m, uint32_t d)
{
    int64_t yy = (int64_t)y - (m <= 2u ? 1 : 0);
    int64_t era = pk_floor_div(yy, 400);
    int64_t yoe = yy - era * 400;
    int64_t mp = ((int64_t)m + 9) % 12;
    int64_t doy = (153 * mp + 2) / 5 + (int64_t)d - 1;
    int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

void pk_civil_from_days(int64_t z, int32_t *y, uint8_t *m, uint8_t *d)
{
    int64_t era, doe, yoe, doy, mp, yy;
    z += 719468;
    era = pk_floor_div(z, 146097);
    doe = z - era * 146097;
    yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    yy = yoe + era * 400;
    doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    mp = (5 * doy + 2) / 153;
    *d = (uint8_t)(doy - (153 * mp + 2) / 5 + 1);
    *m = (uint8_t)(mp < 10 ? mp + 3 : mp - 9);
    *y = (int32_t)(yy + (*m <= 2 ? 1 : 0));
}

/* ------------------------------------------------------------ public API */

double panchang_unix_to_jd(int64_t ts)
{
    return pk_jd((double)ts);
}

double panchang_unix_to_jde(int64_t ts)
{
    return pk_jde((double)ts);
}

double panchang_julian_centuries(double jde)
{
    return (jde - PK_J2000) / 36525.0;
}
