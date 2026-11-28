/*
 * PanchangKit - lunar ephemeris, Lahiri ayanamsa, moonrise.
 * SPDX-License-Identifier: MIT
 *
 * Lunar theory: truncated ELP-2000/82 as tabulated by J. Meeus, "Astronomical
 * Algorithms" 2nd ed., ch. 47 (60 longitude/distance terms, 60 latitude
 * terms). Stated accuracy ~10" in longitude and ~4" in latitude.
 */
#include <math.h>

#include "pk_internal.h"

typedef struct {
    int8_t d, m, mp, f;
    int32_t sl; /* longitude coefficient, 1e-6 deg */
    int32_t sr; /* distance coefficient, 1e-3 km   */
} pk_lr_term_t;

typedef struct {
    int8_t d, m, mp, f;
    int32_t sb; /* latitude coefficient, 1e-6 deg */
} pk_b_term_t;

/* Meeus Table 47.A */
static const pk_lr_term_t PK_LR[60] = {
    {0, 0, 1, 0, 6288774, -20905355}, {2, 0, -1, 0, 1274027, -3699111},
    {2, 0, 0, 0, 658314, -2955968},   {0, 0, 2, 0, 213618, -569925},
    {0, 1, 0, 0, -185116, 48888},     {0, 0, 0, 2, -114332, -3149},
    {2, 0, -2, 0, 58793, 246158},     {2, -1, -1, 0, 57066, -152138},
    {2, 0, 1, 0, 53322, -170733},     {2, -1, 0, 0, 45758, -204586},
    {0, 1, -1, 0, -40923, -129620},   {1, 0, 0, 0, -34720, 108743},
    {0, 1, 1, 0, -30383, 104755},     {2, 0, 0, -2, 15327, 10321},
    {0, 0, 1, 2, -12528, 0},          {0, 0, 1, -2, 10980, 79661},
    {4, 0, -1, 0, 10675, -34782},     {0, 0, 3, 0, 10034, -23210},
    {4, 0, -2, 0, 8548, -21636},      {2, 1, -1, 0, -7888, 24208},
    {2, 1, 0, 0, -6766, 30824},       {1, 0, -1, 0, -5163, -8379},
    {1, 1, 0, 0, 4987, -16675},       {2, -1, 1, 0, 4036, -12831},
    {2, 0, 2, 0, 3994, -10445},       {4, 0, 0, 0, 3861, -11650},
    {2, 0, -3, 0, 3665, 14403},       {0, 1, -2, 0, -2689, -7003},
    {2, 0, -1, 2, -2602, 0},          {2, -1, -2, 0, 2390, 10056},
    {1, 0, 1, 0, -2348, 6322},        {2, -2, 0, 0, 2236, -9884},
    {0, 1, 2, 0, -2120, 5751},        {0, 2, 0, 0, -2069, 0},
    {2, -2, -1, 0, 2048, -4950},      {2, 0, 1, -2, -1773, 4130},
    {2, 0, 0, 2, -1595, 0},           {4, -1, -1, 0, 1215, -3958},
    {0, 0, 2, 2, -1110, 0},           {3, 0, -1, 0, -892, 3258},
    {2, 1, 1, 0, -810, 2616},         {4, -1, -2, 0, 759, -1897},
    {0, 2, -1, 0, -713, -2117},       {2, 2, -1, 0, -700, 2354},
    {2, 1, -2, 0, 691, 0},            {2, -1, 0, -2, 596, 0},
    {4, 0, 1, 0, 549, -1423},         {0, 0, 4, 0, 537, -1117},
    {4, -1, 0, 0, 520, -1571},        {1, 0, -2, 0, -487, -1739},
    {2, 1, 0, -2, -399, 0},           {0, 0, 2, -2, -381, -4421},
    {1, 1, 1, 0, 351, 0},             {3, 0, -2, 0, -340, 0},
    {4, 0, -3, 0, 330, 0},            {2, -1, 2, 0, 327, 0},
    {0, 2, 1, 0, -323, 1165},         {1, 1, -1, 0, 299, 0},
    {2, 0, 3, 0, 294, 0},             {2, 0, -1, -2, 0, 8752}};

/* Meeus Table 47.B */
static const pk_b_term_t PK_B[60] = {
    {0, 0, 0, 1, 5128122}, {0, 0, 1, 1, 280602},   {0, 0, 1, -1, 277693}, {2, 0, 0, -1, 173237},
    {2, 0, -1, 1, 55413},  {2, 0, -1, -1, 46271},  {2, 0, 0, 1, 32573},   {0, 0, 2, 1, 17198},
    {2, 0, 1, -1, 9266},   {0, 0, 2, -1, 8822},    {2, -1, 0, -1, 8216},  {2, 0, -2, -1, 4324},
    {2, 0, 1, 1, 4200},    {2, 1, 0, -1, -3359},   {2, -1, -1, 1, 2463},  {2, -1, 0, 1, 2211},
    {2, -1, -1, -1, 2065}, {0, 1, -1, -1, -1870},  {4, 0, -1, -1, 1828},  {0, 1, 0, 1, -1794},
    {0, 0, 0, 3, -1749},   {0, 1, -1, 1, -1565},   {1, 0, 0, 1, -1491},   {0, 1, 1, 1, -1475},
    {0, 1, 1, -1, -1410},  {0, 1, 0, -1, -1344},   {1, 0, 0, -1, -1335},  {0, 0, 3, 1, 1107},
    {4, 0, 0, -1, 1021},   {4, 0, -1, 1, 833},     {0, 0, 1, -3, 777},    {4, 0, -2, 1, 671},
    {2, 0, 0, -3, 607},    {2, 0, 2, -1, 596},     {2, -1, 1, -1, 491},   {2, 0, -2, 1, -451},
    {0, 0, 3, -1, 439},    {2, 0, 2, 1, 422},      {2, 0, -3, -1, 421},   {2, 1, -1, 1, -366},
    {2, 1, 0, 1, -351},    {4, 0, 0, 1, 331},      {2, -1, 1, 1, 315},    {2, -2, 0, -1, 302},
    {0, 0, 1, 3, -283},    {2, 1, 1, -1, -229},    {1, 1, 0, -1, 223},    {1, 1, 0, 1, 223},
    {0, 1, -2, -1, -220},  {2, 1, -1, -1, -220},   {1, 0, 1, 1, -185},    {2, -1, -2, -1, 181},
    {0, 1, 2, 1, -177},    {4, 0, -2, -1, 176},    {4, -1, -1, -1, 166},  {1, 0, 1, -1, -164},
    {4, 0, 1, -1, 132},    {1, 0, -1, -1, -119},   {4, -1, 0, -1, 115},   {2, -2, 0, 1, 107}};

typedef struct {
    double lp, d, m, mp, f; /* fundamental arguments, radians */
    double a1, a2, a3;      /* additive arguments, radians    */
    double e;               /* eccentricity factor            */
} pk_moon_args_t;

static void moon_args(double T, pk_moon_args_t *a)
{
    double T2 = T * T, T3 = T2 * T, T4 = T3 * T;
    a->lp = pk_norm360(218.3164477 + 481267.88123421 * T - 0.0015786 * T2 + T3 / 538841.0 -
                       T4 / 65194000.0) * PK_DEG2RAD;
    a->d = pk_norm360(297.8501921 + 445267.1114034 * T - 0.0018819 * T2 + T3 / 545868.0 -
                      T4 / 113065000.0) * PK_DEG2RAD;
    a->m = pk_norm360(357.5291092 + 35999.0502909 * T - 0.0001536 * T2 + T3 / 24490000.0) *
           PK_DEG2RAD;
    a->mp = pk_norm360(134.9633964 + 477198.8675055 * T + 0.0087414 * T2 + T3 / 69699.0 -
                       T4 / 14712000.0) * PK_DEG2RAD;
    a->f = pk_norm360(93.2720950 + 483202.0175233 * T - 0.0036539 * T2 - T3 / 3526000.0 +
                      T4 / 863310000.0) * PK_DEG2RAD;
    a->a1 = pk_norm360(119.75 + 131.849 * T) * PK_DEG2RAD;
    a->a2 = pk_norm360(53.09 + 479264.290 * T) * PK_DEG2RAD;
    a->a3 = pk_norm360(313.45 + 481266.484 * T) * PK_DEG2RAD;
    a->e = 1.0 - 0.002516 * T - 0.0000074 * T2;
}

static double ecc_factor(const pk_moon_args_t *a, int m)
{
    if (m == 1 || m == -1) {
        return a->e;
    }
    if (m == 2 || m == -2) {
        return a->e * a->e;
    }
    return 1.0;
}

static void moon_sum_lr(const pk_moon_args_t *a, double *sl, double *sr)
{
    double l = 0.0, r = 0.0;
    int i;
    for (i = 0; i < 60; i++) {
        const pk_lr_term_t *t = &PK_LR[i];
        double arg = t->d * a->d + t->m * a->m + t->mp * a->mp + t->f * a->f;
        double k = ecc_factor(a, t->m);
        l += k * (double)t->sl * sin(arg);
        if (sr != NULL) {
            r += k * (double)t->sr * cos(arg);
        }
    }
    l += 3958.0 * sin(a->a1) + 1962.0 * sin(a->lp - a->f) + 318.0 * sin(a->a2);
    *sl = l;
    if (sr != NULL) {
        *sr = r;
    }
}

/* Geometric longitude on the mean equinox of date, degrees. Hot path of the
 * tithi / nakshatra root-finders: longitude series only. */
double pk_moon_longitude_mean_equinox(double T)
{
    pk_moon_args_t a;
    double sl;
    moon_args(T, &a);
    moon_sum_lr(&a, &sl, NULL);
    return pk_norm360(a.lp * PK_RAD2DEG + sl * 1e-6);
}

void pk_moon_position(double T, double *lon_deg, double *lat_deg, double *dist_km)
{
    pk_moon_args_t a;
    double sl, sr, sb = 0.0;
    int i;
    moon_args(T, &a);
    moon_sum_lr(&a, &sl, &sr);
    for (i = 0; i < 60; i++) {
        const pk_b_term_t *t = &PK_B[i];
        double arg = t->d * a.d + t->m * a.m + t->mp * a.mp + t->f * a.f;
        sb += ecc_factor(&a, t->m) * (double)t->sb * sin(arg);
    }
    sb += -2235.0 * sin(a.lp) + 382.0 * sin(a.a3) + 175.0 * sin(a.a1 - a.f) +
          175.0 * sin(a.a1 + a.f) + 127.0 * sin(a.lp - a.mp) - 115.0 * sin(a.lp + a.mp);
    *lon_deg = pk_norm360(a.lp * PK_RAD2DEG + sl * 1e-6);
    *lat_deg = sb * 1e-6;
    *dist_km = 385000.56 + sr * 1e-3;
}

/*
 * Lahiri (Chitrapaksha) ayanamsa on the MEAN equinox of date, degrees.
 *
 * Anchor: the true (nutation-included) ayanamsa is 23 deg 51' 11.76" at
 * J2000.0. Nutation in longitude at J2000.0 is -13.77", so the mean value at
 * the same instant is 23 deg 51' 25.53" = 23.857092 deg. It then grows with
 * the IAU 1976 general precession in longitude.
 *
 * Sidereal (nirayana) longitude = apparent tropical - (mean + dpsi)
 *                               = mean-equinox tropical - mean ayanamsa.
 */
double pk_lahiri_mean(double T)
{
    return 23.857092 + T * (5028.796195 + 1.1054348 * T) / 3600.0;
}

/*
 * Geocentric altitude of the Moon's centre minus the rise/set altitude
 * h0 = 0.7275 * parallax - 34' (Meeus ch. 15), degrees. Positive = risen.
 */
double pk_moon_altitude_excess(const panchang_config_t *cfg, double t)
{
    double T = pk_T(t);
    double lon, lat, dist, dpsi, deps, eps, ra, dec, lst, h, sin_alt, par;
    pk_moon_position(T, &lon, &lat, &dist);
    pk_nutation(T, &dpsi, &deps);
    eps = (pk_mean_obliquity(T) + deps) * PK_DEG2RAD;
    lon = (lon + dpsi) * PK_DEG2RAD;
    lat *= PK_DEG2RAD;
    ra = atan2(sin(lon) * cos(eps) - tan(lat) * sin(eps), cos(lon));
    dec = asin(sin(lat) * cos(eps) + cos(lat) * sin(eps) * sin(lon));
    lst = (pk_gmst_deg(pk_jd(t)) + dpsi * cos(eps) + cfg->longitude_deg) * PK_DEG2RAD;
    h = lst - ra;
    sin_alt = sin(cfg->latitude_deg * PK_DEG2RAD) * sin(dec) +
              cos(cfg->latitude_deg * PK_DEG2RAD) * cos(dec) * cos(h);
    par = asin(6378.14 / dist) * PK_RAD2DEG;
    return asin(sin_alt) * PK_RAD2DEG - (0.7275 * par - 0.5667);
}

/*
 * Illuminated fraction of the Moon's disc (Meeus ch. 48).
 *   psi = geocentric elongation, cos(psi) = cos(beta) cos(lambda - lambda_sun)
 *   i   = phase angle, tan(i) = R sin(psi) / (Delta - R cos(psi))
 *   k   = (1 + cos i) / 2
 * Nutation is common to both longitudes and drops out of the difference.
 */
double pk_moon_illumination(double t)
{
    double T = pk_T(t);
    double lon, lat, dist, psi, i, r_km;
    pk_sun_t sun;
    pk_moon_position(T, &lon, &lat, &dist);
    pk_sun(T, &sun);
    psi = acos(cos(lat * PK_DEG2RAD) * cos((lon - sun.true_longitude) * PK_DEG2RAD));
    r_km = sun.radius_au * 149597870.7;
    i = atan2(r_km * sin(psi), dist - r_km * cos(psi));
    return 0.5 * (1.0 + cos(i));
}

/* First moonrise in the local civil day, or 0 if the Moon does not rise. */
double pk_moonrise(const panchang_config_t *cfg, int64_t local_day)
{
    const double step = 1200.0; /* 20 min: far below the Moon's ~12h up-time */
    double t0 = (double)local_day * 86400.0 - (double)cfg->utc_offset_sec;
    double prev = pk_moon_altitude_excess(cfg, t0);
    int i;
    for (i = 1; i <= 72; i++) {
        double t1 = t0 + step * (double)i;
        double cur = pk_moon_altitude_excess(cfg, t1);
        if (prev < 0.0 && cur >= 0.0) {
            double lo = t1 - step, hi = t1;
            int k;
            for (k = 0; k < 14; k++) {
                double mid = 0.5 * (lo + hi);
                if (pk_moon_altitude_excess(cfg, mid) < 0.0) {
                    lo = mid;
                } else {
                    hi = mid;
                }
            }
            return 0.5 * (lo + hi);
        }
        prev = cur;
    }
    return 0.0;
}
