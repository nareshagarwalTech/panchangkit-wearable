/*
 * PanchangKit internal declarations (not part of the public ABI).
 * SPDX-License-Identifier: MIT
 */
#ifndef PK_INTERNAL_H
#define PK_INTERNAL_H

#include "panchang.h"

#define PK_PI 3.14159265358979323846
#define PK_DEG2RAD (PK_PI / 180.0)
#define PK_RAD2DEG (180.0 / PK_PI)
#define PK_J2000 2451545.0

/* Internal instants are double Unix seconds so root-finders can work below
 * one-second resolution. */

/* astro_time.c */
double pk_norm360(double deg);
double pk_norm180(double deg); /* (-180, 180] */
double pk_jd(double t);
double pk_jde(double t);
double pk_T(double t); /* Julian centuries (TT) from J2000 at Unix time t */
int64_t pk_days_from_civil(int32_t y, uint32_t m, uint32_t d);
void pk_civil_from_days(int64_t z, int32_t *y, uint8_t *m, uint8_t *d);
int64_t pk_floor_div(int64_t a, int64_t b);
int64_t pk_round_ts(double t);

/* solar.c */
typedef struct {
    double mean_longitude;     /* L0, deg                                */
    double mean_anomaly;       /* M, deg                                 */
    double equation_of_center; /* C, deg                                 */
    double true_longitude;     /* deg, mean equinox of date              */
    double radius_au;          /* R                                      */
    double aberration;         /* deg (negative)                         */
    double dpsi;               /* nutation in longitude, deg             */
    double obliquity;          /* true obliquity, deg                    */
    double apparent_longitude; /* true + aberration + nutation, deg      */
    double right_ascension;    /* deg                                    */
    double declination;        /* deg                                    */
    double eq_time_min;        /* equation of time, minutes              */
} pk_sun_t;

void pk_nutation(double T, double *dpsi_deg, double *deps_deg);
double pk_mean_obliquity(double T);
void pk_sun(double T, pk_sun_t *out);
/* Aberration-corrected longitude on the mean equinox of date (no nutation). */
double pk_sun_longitude_mean_equinox(double T);
double pk_gmst_deg(double jd_ut);
int pk_sun_rise_set(const panchang_config_t *cfg, int64_t local_day, double *rise, double *set);

/* lunar.c */
double pk_moon_longitude_mean_equinox(double T); /* geometric, no nutation */
void pk_moon_position(double T, double *lon_deg, double *lat_deg, double *dist_km);
double pk_lahiri_mean(double T);
double pk_moon_altitude_excess(const panchang_config_t *cfg, double t);
double pk_moonrise(const panchang_config_t *cfg, int64_t local_day); /* 0 if none */
double pk_moon_illumination(double t);                                /* 0..1 */

/* panchang.c */
double pk_elongation(double t);
double pk_moon_sidereal(double t);
double pk_sun_sidereal(double t);
uint8_t pk_tithi_index(double t);
uint8_t pk_nakshatra_index(double t);
double pk_tithi_end(double t, uint8_t tithi_index);
double pk_nakshatra_end(double t, uint8_t nakshatra_index);
double pk_new_moon_before(double t);
double pk_new_moon_after(double t);
int64_t pk_local_day(const panchang_config_t *cfg, int64_t ts);
int pk_check_config(const panchang_config_t *cfg);

#endif /* PK_INTERNAL_H */
