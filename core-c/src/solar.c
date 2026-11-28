/*
 * PanchangKit - solar ephemeris, nutation, sidereal time, sunrise / sunset.
 * SPDX-License-Identifier: MIT
 *
 * Solar pipeline (J. Meeus, "Astronomical Algorithms" 2nd ed., ch. 25, which
 * is also what the NOAA solar calculator implements):
 *   L0, M, e, C  - mean longitude, mean anomaly, eccentricity, equation of
 *                  center; these give the radius vector and equation of time.
 *   true longitude - Meeus' "higher accuracy" route: truncated VSOP87 Earth
 *                  series, because L0 + C alone is ~10-35" off in 2000-2050,
 *                  i.e. up to a minute of tithi time.
 *   apparent longitude = true + aberration (-20.4898"/R) + nutation.
 * Nutation: Meeus ch. 22 (IAU 1980, leading terms).
 */
#include <math.h>

#include "pk_internal.h"

#define PK_SOLAR_ZENITH_DEG 90.833 /* 50' = 34' refraction + 16' semi-diameter */

static double sind(double d)
{
    return sin(d * PK_DEG2RAD);
}

static double cosd(double d)
{
    return cos(d * PK_DEG2RAD);
}

/* Nutation in longitude and obliquity, degrees (accuracy ~0.5"). */
void pk_nutation(double T, double *dpsi_deg, double *deps_deg)
{
    double omega = 125.04452 - 1934.136261 * T + 0.0020708 * T * T + T * T * T / 450000.0;
    double ls = 280.4665 + 36000.7698 * T;  /* mean longitude of the Sun  */
    double lm = 218.3165 + 481267.8813 * T; /* mean longitude of the Moon */
    double dpsi = -17.20 * sind(omega) - 1.32 * sind(2.0 * ls) - 0.23 * sind(2.0 * lm) +
                  0.21 * sind(2.0 * omega);
    double deps = 9.20 * cosd(omega) + 0.57 * cosd(2.0 * ls) + 0.10 * cosd(2.0 * lm) -
                  0.09 * cosd(2.0 * omega);
    if (dpsi_deg != NULL) {
        *dpsi_deg = dpsi / 3600.0;
    }
    if (deps_deg != NULL) {
        *deps_deg = deps / 3600.0;
    }
}

/* Mean obliquity of the ecliptic (IAU 1980), degrees. */
double pk_mean_obliquity(double T)
{
    double sec = 21.448 - T * (46.8150 + T * (0.00059 - T * 0.001813));
    return 23.0 + 26.0 / 60.0 + sec / 3600.0;
}

/*
 * Heliocentric longitude of the Earth: VSOP87 series as abridged in Meeus
 * (Appendix III), truncated at amplitude 100e-8 rad. 45 terms; error against
 * the full theory stays below 2" for 2000-2050.
 */
typedef struct {
    double a; /* amplitude, 1e-8 rad      */
    double b; /* phase, rad               */
    double c; /* frequency, rad / millennium */
} pk_vsop_t;

static const pk_vsop_t PK_L0[] = {
    {175347046.0, 0.0, 0.0},        {3341656.0, 4.6692568, 6283.0758500},
    {34894.0, 4.62610, 12566.15170}, {3497.0, 2.7441, 5753.3849},
    {3418.0, 2.8289, 3.5231},       {3136.0, 3.6277, 77713.7715},
    {2676.0, 4.4181, 7860.4194},    {2343.0, 6.1352, 3930.2097},
    {1324.0, 0.7425, 11506.7698},   {1273.0, 2.0371, 529.6910},
    {1199.0, 1.1096, 1577.3435},    {990.0, 5.233, 5884.927},
    {902.0, 2.045, 26.298},         {857.0, 3.508, 398.149},
    {780.0, 1.179, 5223.694},       {753.0, 2.533, 5507.553},
    {505.0, 4.583, 18849.228},      {492.0, 4.205, 775.523},
    {357.0, 2.920, 0.067},          {317.0, 5.849, 11790.629},
    {284.0, 1.899, 796.298},        {271.0, 0.315, 10977.079},
    {243.0, 0.345, 5486.778},       {206.0, 4.806, 2544.314},
    {205.0, 1.869, 5573.143},       {202.0, 2.458, 6069.777},
    {156.0, 0.833, 213.299},        {132.0, 3.411, 2942.463},
    {126.0, 1.083, 20.775},         {115.0, 0.645, 0.980},
    {103.0, 0.636, 4694.003},       {102.0, 0.976, 15720.839},
    {102.0, 4.267, 7.114}};
static const pk_vsop_t PK_L1[] = {{628331966747.0, 0.0, 0.0}, {206059.0, 2.678235, 6283.075850},
                                  {4303.0, 2.6351, 12566.1517}, {425.0, 1.590, 3.523},
                                  {119.0, 5.796, 26.298},       {109.0, 2.966, 1577.344}};
static const pk_vsop_t PK_L2[] = {{52919.0, 0.0, 0.0}, {8720.0, 1.0721, 6283.0758},
                                  {309.0, 0.867, 12566.152}};
static const pk_vsop_t PK_L3[] = {{289.0, 5.844, 6283.076}, {35.0, 0.0, 0.0}};
static const pk_vsop_t PK_L4[] = {{114.0, 3.142, 0.0}};

static double vsop_sum(const pk_vsop_t *s, size_t n, double tau)
{
    double acc = 0.0;
    size_t i;
    for (i = 0; i < n; i++) {
        acc += s[i].a * cos(s[i].b + s[i].c * tau);
    }
    return acc;
}

#define PK_COUNT(x) (sizeof(x) / sizeof((x)[0]))

/* Geometric geocentric longitude of the Sun, FK5, mean equinox of date (deg). */
static double sun_geometric_longitude(double T)
{
    double tau = T / 10.0;
    double l = vsop_sum(PK_L0, PK_COUNT(PK_L0), tau) +
               tau * (vsop_sum(PK_L1, PK_COUNT(PK_L1), tau) +
                      tau * (vsop_sum(PK_L2, PK_COUNT(PK_L2), tau) +
                             tau * (vsop_sum(PK_L3, PK_COUNT(PK_L3), tau) +
                                    tau * vsop_sum(PK_L4, PK_COUNT(PK_L4), tau))));
    /* Earth -> Sun: +180 deg; VSOP dynamical frame -> FK5: -0.09033". */
    return l * 1e-8 * PK_RAD2DEG + 180.0 - 0.09033 / 3600.0;
}

void pk_sun(double T, pk_sun_t *out)
{
    double l0 = 280.46646 + T * (36000.76983 + T * 0.0003032);
    double m = 357.52911 + T * (35999.05029 - T * 0.0001537);
    double ecc = 0.016708634 - T * (0.000042037 + T * 0.0000001267);
    double c = (1.914602 - T * (0.004817 + T * 0.000014)) * sind(m) +
               (0.019993 - 0.000101 * T) * sind(2.0 * m) + 0.000289 * sind(3.0 * m);
    double true_lon = sun_geometric_longitude(T);
    double nu = m + c;
    double r = 1.000001018 * (1.0 - ecc * ecc) / (1.0 + ecc * cosd(nu));
    double aberr = -20.4898 / 3600.0 / r;
    double dpsi, deps, eps, lam;

    pk_nutation(T, &dpsi, &deps);
    eps = pk_mean_obliquity(T) + deps;
    lam = pk_norm360(true_lon + aberr + dpsi);

    out->mean_longitude = pk_norm360(l0);
    out->mean_anomaly = pk_norm360(m);
    out->equation_of_center = c;
    out->true_longitude = pk_norm360(true_lon);
    out->radius_au = r;
    out->aberration = aberr;
    out->dpsi = dpsi;
    out->obliquity = eps;
    out->apparent_longitude = lam;
    out->right_ascension = pk_norm360(atan2(cosd(eps) * sind(lam), cosd(lam)) * PK_RAD2DEG);
    out->declination = asin(sind(eps) * sind(lam)) * PK_RAD2DEG;
    /* Equation of time, Meeus eq. 28.1. */
    out->eq_time_min =
        4.0 * pk_norm180(out->mean_longitude - 0.0057183 - out->right_ascension + dpsi * cosd(eps));
}

double pk_sun_longitude_mean_equinox(double T)
{
    pk_sun_t s;
    pk_sun(T, &s);
    return pk_norm360(s.true_longitude + s.aberration);
}

/* Greenwich mean sidereal time, degrees (Meeus eq. 12.4). */
double pk_gmst_deg(double jd_ut)
{
    double d = jd_ut - PK_J2000;
    double T = d / 36525.0;
    return pk_norm360(280.46061837 + 360.98564736629 * d + T * T * (0.000387933 - T / 38710000.0));
}

/*
 * Sunrise and sunset for a local civil day (days since 1970-01-01 in the
 * configured UTC offset). Iterative hour-angle refinement: declination and
 * equation of time are re-evaluated at the event instant until it stops
 * moving (5 passes converge to well under a second).
 */
int pk_sun_rise_set(const panchang_config_t *cfg, int64_t local_day, double *rise, double *set)
{
    double base = (double)local_day * 86400.0 - (double)cfg->utc_offset_sec;
    /* Mean solar noon at this longitude, moved into [base, base + 24h). */
    double noon0 = (double)local_day * 86400.0 + 43200.0 - cfg->longitude_deg * 240.0;
    double sin_lat = sind(cfg->latitude_deg);
    double cos_lat = cosd(cfg->latitude_deg);
    double cos_z = cosd(PK_SOLAR_ZENITH_DEG);
    int which;

    while (noon0 < base) {
        noon0 += 86400.0;
    }
    while (noon0 >= base + 86400.0) {
        noon0 -= 86400.0;
    }

    for (which = 0; which < 2; which++) {
        double sign = (which == 0) ? -1.0 : 1.0;
        double t = noon0 + sign * 21600.0;
        int i;
        for (i = 0; i < 5; i++) {
            pk_sun_t s;
            double cos_h, h;
            pk_sun(pk_T(t), &s);
            cos_h = (cos_z - sin_lat * sind(s.declination)) / (cos_lat * cosd(s.declination));
            if (cos_h > 1.0 || cos_h < -1.0) {
                return PANCHANG_ERR_POLAR;
            }
            h = acos(cos_h) * PK_RAD2DEG;
            t = noon0 - s.eq_time_min * 60.0 + sign * h * 240.0;
        }
        if (which == 0) {
            *rise = t;
        } else {
            *set = t;
        }
    }
    return PANCHANG_OK;
}
