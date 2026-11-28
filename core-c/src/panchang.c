/*
 * PanchangKit - panchang derivation: tithi, paksha, nakshatra, masa, vrat
 * tags, Rahu Kalam, and the transition root-finders.
 * SPDX-License-Identifier: MIT
 */
#include <math.h>

#include "pk_internal.h"

#define PK_TITHI_ARC 12.0
#define PK_NAKSHATRA_ARC (360.0 / 27.0)
#define PK_MEAN_ELONGATION_RATE 12.190749 /* deg / day */
#define PK_SYNODIC_MONTH_S (29.530588853 * 86400.0)
#define PK_BISECT_ITERS 14
#define PK_BISECT_SPAN_S (30.0 * 3600.0)

/* ------------------------------------------------------------ primitives */

double pk_elongation(double t)
{
    double T = pk_T(t);
    /* Nutation shifts both bodies equally, so it is left out here. */
    return pk_norm360(pk_moon_longitude_mean_equinox(T) - pk_sun_longitude_mean_equinox(T));
}

double pk_moon_sidereal(double t)
{
    double T = pk_T(t);
    return pk_norm360(pk_moon_longitude_mean_equinox(T) - pk_lahiri_mean(T));
}

double pk_sun_sidereal(double t)
{
    double T = pk_T(t);
    return pk_norm360(pk_sun_longitude_mean_equinox(T) - pk_lahiri_mean(T));
}

uint8_t pk_tithi_index(double t)
{
    int idx = (int)floor(pk_elongation(t) / PK_TITHI_ARC) + 1;
    if (idx < 1) {
        idx = 1;
    }
    if (idx > 30) {
        idx = 30;
    }
    return (uint8_t)idx;
}

uint8_t pk_nakshatra_index(double t)
{
    int idx = (int)floor(pk_moon_sidereal(t) / PK_NAKSHATRA_ARC) + 1;
    if (idx < 1) {
        idx = 1;
    }
    if (idx > 27) {
        idx = 27;
    }
    return (uint8_t)idx;
}

/*
 * Instant at which angle(t) crosses `target` going upward.
 * Precondition: angle(t0) is at most one arc below target. 14 bisections of
 * [t0, t0 + 30h] leave a 6.6 s bracket; one closing secant step inside that
 * bracket brings the result to well under a second.
 */
static double solve_crossing(double (*angle)(double), double t0, double target)
{
    double lo = t0;
    double hi = t0 + PK_BISECT_SPAN_S;
    double dlo, dhi;
    int i;

    /* Slowest possible Moon still covers one arc in < 30h, but stay safe. */
    for (i = 0; i < 4 && pk_norm180(angle(hi) - target) < 0.0; i++) {
        hi += 6.0 * 3600.0;
    }
    for (i = 0; i < PK_BISECT_ITERS; i++) {
        double mid = 0.5 * (lo + hi);
        if (pk_norm180(angle(mid) - target) < 0.0) {
            lo = mid;
        } else {
            hi = mid;
        }
    }
    dlo = pk_norm180(angle(lo) - target);
    dhi = pk_norm180(angle(hi) - target);
    if (dhi - dlo > 1e-12 && dlo <= 0.0 && dhi >= 0.0) {
        return lo + (hi - lo) * (-dlo) / (dhi - dlo);
    }
    return 0.5 * (lo + hi);
}

double pk_tithi_end(double t, uint8_t tithi_index)
{
    return solve_crossing(pk_elongation, t, pk_norm360(PK_TITHI_ARC * (double)tithi_index));
}

double pk_nakshatra_end(double t, uint8_t nakshatra_index)
{
    return solve_crossing(pk_moon_sidereal, t,
                          pk_norm360(PK_NAKSHATRA_ARC * (double)nakshatra_index));
}

/* New moon (elongation = 0) nearest to an estimate, bisection on +-2 days. */
static double solve_new_moon(double t_est)
{
    double lo = t_est - 2.0 * 86400.0;
    double hi = t_est + 2.0 * 86400.0;
    int i;
    for (i = 0; i < 26; i++) {
        double mid = 0.5 * (lo + hi);
        if (pk_norm180(pk_elongation(mid)) < 0.0) {
            lo = mid;
        } else {
            hi = mid;
        }
    }
    return 0.5 * (lo + hi);
}

double pk_new_moon_before(double t)
{
    double e = pk_elongation(t);
    double r = solve_new_moon(t - e / PK_MEAN_ELONGATION_RATE * 86400.0);
    if (r > t) {
        r = solve_new_moon(r - PK_SYNODIC_MONTH_S);
    }
    return r;
}

double pk_new_moon_after(double t)
{
    double e = pk_elongation(t);
    double r = solve_new_moon(t + (360.0 - e) / PK_MEAN_ELONGATION_RATE * 86400.0);
    if (r <= t) {
        r = solve_new_moon(r + PK_SYNODIC_MONTH_S);
    }
    return r;
}

int pk_check_config(const panchang_config_t *cfg)
{
    if (cfg == NULL) {
        return PANCHANG_ERR_ARG;
    }
    if (!(cfg->latitude_deg >= -90.0 && cfg->latitude_deg <= 90.0) ||
        !(cfg->longitude_deg >= -180.0 && cfg->longitude_deg <= 180.0) ||
        cfg->utc_offset_sec < -14 * 3600 || cfg->utc_offset_sec > 14 * 3600 ||
        (cfg->tradition != PANCHANG_AMANTA && cfg->tradition != PANCHANG_PURNIMANTA)) {
        return PANCHANG_ERR_ARG;
    }
    return PANCHANG_OK;
}

int64_t pk_local_day(const panchang_config_t *cfg, int64_t ts)
{
    return pk_floor_div(ts + (int64_t)cfg->utc_offset_sec, 86400);
}

/* Eight 45-degree octants centred on new, first quarter, full, last quarter. */
static uint8_t phase_from_elongation(double elongation_deg)
{
    return (uint8_t)((int)floor((pk_norm360(elongation_deg) + 22.5) / 45.0) % 8);
}

uint8_t panchang_moon_phase_at(int64_t ts)
{
    return phase_from_elongation(pk_elongation((double)ts));
}

uint8_t panchang_moon_phase_for_tithi(uint8_t tithi_index)
{
    if (tithi_index < 1 || tithi_index > 30) {
        return PANCHANG_MOON_NEW;
    }
    return phase_from_elongation(((double)tithi_index - 0.5) * PK_TITHI_ARC);
}

double panchang_moon_illumination(int64_t ts)
{
    return pk_moon_illumination((double)ts);
}

/*
 * The lunar year opens with the new moon that starts Chaitra, which always
 * falls between mid-March and mid-April. So outside March and April the
 * Gregorian month alone says whether that has happened yet; inside them the
 * lunar month does (Chaitra or Vaishakha = yes, Magha or Phalguna = no).
 * An adhika Chaitra is counted as part of the new year.
 */
void panchang_samvat_years(int32_t gregorian_year, uint8_t gregorian_month, uint8_t amanta_masa_index,
                           int32_t *shaka, int32_t *vikram_chaitradi, int32_t *vikram_kartikadi)
{
    bool new_year_begun;
    int32_t s;
    if (gregorian_month >= 5) {
        new_year_begun = true;
    } else if (gregorian_month <= 2) {
        new_year_begun = false;
    } else {
        new_year_begun = amanta_masa_index <= 5;
    }
    s = gregorian_year - (new_year_begun ? 78 : 79);
    if (shaka != NULL) {
        *shaka = s;
    }
    if (vikram_chaitradi != NULL) {
        *vikram_chaitradi = s + 135;
    }
    if (vikram_kartikadi != NULL) {
        /* Kartika (index 7) to Phalguna: the Kartikadi year has caught up. */
        *vikram_kartikadi = s + (amanta_masa_index >= 7 ? 135 : 134);
    }
}

/* --------------------------------------------------------------- day API */

/* Rahu Kalam: which eighth of the daytime (0-based) for Sunday..Saturday. */
static const uint8_t PK_RAHU_SEGMENT[7] = {7, 1, 6, 4, 5, 3, 2};

int panchang_compute_day(const panchang_config_t *cfg, int64_t ts, panchang_day_t *out)
{
    static const panchang_day_t zero = {0};
    double rise, set, rise_next, rise_prev, unused;
    double tithi_end, next_end, nak_end, nm1, nm2, moonrise, seg, T, dpsi;
    uint8_t t0, t_next_rise, t_prev_rise, t_set, r1, r2;
    int64_t ld;
    int rc;
    pk_sun_t sun;

    if (out == NULL) {
        return PANCHANG_ERR_ARG;
    }
    rc = pk_check_config(cfg);
    if (rc != PANCHANG_OK) {
        return rc;
    }
    *out = zero;

    ld = pk_local_day(cfg, ts);
    rc = pk_sun_rise_set(cfg, ld, &rise, &set);
    if (rc == PANCHANG_OK) {
        rc = pk_sun_rise_set(cfg, ld + 1, &rise_next, &unused);
    }
    if (rc == PANCHANG_OK) {
        rc = pk_sun_rise_set(cfg, ld - 1, &rise_prev, &unused);
    }
    if (rc != PANCHANG_OK) {
        return rc;
    }

    pk_civil_from_days(ld, &out->year, &out->month, &out->day);
    out->weekday = (uint8_t)(((ld % 7) + 11) % 7); /* 1970-01-01 was a Thursday */
    out->local_midnight_ts = ld * 86400 - (int64_t)cfg->utc_offset_sec;
    out->sunrise_ts = pk_round_ts(rise);
    out->sunset_ts = pk_round_ts(set);
    out->next_sunrise_ts = pk_round_ts(rise_next);

    /* Tithi at sunrise, its end, and the tithi after it. */
    t0 = pk_tithi_index(rise);
    t_next_rise = pk_tithi_index(rise_next);
    t_prev_rise = pk_tithi_index(rise_prev);
    tithi_end = pk_tithi_end(rise, t0);
    out->tithi_index = t0;
    out->paksha = (uint8_t)(t0 <= 15 ? PANCHANG_SHUKLA_PAKSHA : PANCHANG_KRISHNA_PAKSHA);
    out->tithi_in_paksha = (uint8_t)(t0 <= 15 ? t0 : t0 - 15);
    out->tithi_ends_at = pk_round_ts(tithi_end);
    out->next_tithi_index = (uint8_t)(t0 % 30 + 1);
    next_end = pk_tithi_end(tithi_end + 1.0, out->next_tithi_index);
    out->next_tithi_ends_at = pk_round_ts(next_end);

    /* Kshaya: two tithi endings inside one sunrise-to-sunrise day, so the
     * middle tithi never sees a sunrise. Vriddhi: one tithi, two sunrises. */
    out->is_kshaya_tithi = (tithi_end < rise_next) && (next_end < rise_next);
    out->kshaya_tithi_index = out->is_kshaya_tithi ? out->next_tithi_index : 0;
    out->is_vriddhi_tithi = (t_next_rise == t0) || (t_prev_rise == t0);

    /* Nakshatra at sunrise. */
    out->nakshatra_index = pk_nakshatra_index(rise);
    nak_end = pk_nakshatra_end(rise, out->nakshatra_index);
    out->nakshatra_ends_at = pk_round_ts(nak_end);
    out->next_nakshatra_index = (uint8_t)(out->nakshatra_index % 27 + 1);
    out->next_nakshatra_ends_at =
        pk_round_ts(pk_nakshatra_end(nak_end + 1.0, out->next_nakshatra_index));

    /* Lunar month: bracket sunrise between two new moons and compare the
     * sidereal solar rashi at each. No sankranti in between => adhika. */
    nm1 = pk_new_moon_before(rise);
    nm2 = pk_new_moon_after(rise);
    r1 = (uint8_t)((int)floor(pk_sun_sidereal(nm1) / 30.0) % 12);
    r2 = (uint8_t)((int)floor(pk_sun_sidereal(nm2) / 30.0) % 12);
    out->masa_start_new_moon_ts = pk_round_ts(nm1);
    out->masa_end_new_moon_ts = pk_round_ts(nm2);
    out->is_adhika_masa = (r1 == r2);
    out->amanta_masa_index = (uint8_t)((r1 + 1) % 12);
    out->masa_index = out->amanta_masa_index;
    /* Purnimanta names the dark fortnight after the following month. An
     * adhika month is the exception: it sits intact between the two halves
     * of its nija namesake, so its dark fortnight keeps the same name. */
    if (cfg->tradition == PANCHANG_PURNIMANTA && out->paksha == PANCHANG_KRISHNA_PAKSHA &&
        !out->is_adhika_masa) {
        out->masa_index = (uint8_t)((out->amanta_masa_index + 1) % 12);
    }
    out->solar_rashi = (uint8_t)((int)floor(pk_sun_sidereal(rise) / 30.0) % 12);

    panchang_samvat_years(out->year, out->month, out->amanta_masa_index, &out->shaka_samvat,
                          &out->vikram_samvat, &out->vikram_samvat_kartikadi);

    /* Moon phase at sunrise. */
    out->moon_phase = phase_from_elongation(pk_elongation(rise));
    out->moon_illumination_pct = (uint8_t)floor(pk_moon_illumination(rise) * 100.0 + 0.5);

    /* Rahu Kalam: daytime split into 8 equal parts, one picked by weekday. */
    seg = (set - rise) / 8.0;
    out->rahu_start_ts = pk_round_ts(rise + seg * (double)PK_RAHU_SEGMENT[out->weekday]);
    out->rahu_end_ts = pk_round_ts(rise + seg * (double)(PK_RAHU_SEGMENT[out->weekday] + 1));

    /* Vrat tags. A kshaya tithi has no sunrise of its own, so sunrise-based
     * tags fall on the day that contains it. */
    if (t0 == 11 || t0 == 26 || out->kshaya_tithi_index == 11 || out->kshaya_tithi_index == 26) {
        out->flags |= PANCHANG_FLAG_EKADASHI;
    }
    if (t0 == 15 || out->kshaya_tithi_index == 15) {
        out->flags |= PANCHANG_FLAG_PURNIMA;
    }
    if (t0 == 30 || out->kshaya_tithi_index == 30) {
        out->flags |= PANCHANG_FLAG_AMAVASYA;
    }
    t_set = pk_tithi_index(set);
    if (t_set == 13 || t_set == 28) {
        out->flags |= PANCHANG_FLAG_PRADOSH;
    }
    moonrise = pk_moonrise(cfg, ld);
    if (moonrise > 0.0) {
        out->moonrise_ts = pk_round_ts(moonrise);
        if (pk_tithi_index(moonrise) == 19) {
            out->flags |= PANCHANG_FLAG_SANKASHTI;
        }
    }
    if (out->is_kshaya_tithi) {
        out->flags |= PANCHANG_FLAG_KSHAYA;
    }
    if (out->is_vriddhi_tithi) {
        out->flags |= PANCHANG_FLAG_VRIDDHI;
    }
    if (out->is_adhika_masa) {
        out->flags |= PANCHANG_FLAG_ADHIKA;
    }

    /* Diagnostics. */
    T = pk_T(rise);
    pk_sun(T, &sun);
    dpsi = sun.dpsi;
    out->sun_longitude_deg = sun.apparent_longitude;
    out->moon_longitude_deg = pk_norm360(pk_moon_longitude_mean_equinox(T) + dpsi);
    out->ayanamsa_deg = pk_lahiri_mean(T) + dpsi;
    return PANCHANG_OK;
}

uint8_t panchang_tithi_at(int64_t ts, int64_t *ends_at)
{
    uint8_t idx = pk_tithi_index((double)ts);
    if (ends_at != NULL) {
        *ends_at = pk_round_ts(pk_tithi_end((double)ts, idx));
    }
    return idx;
}

uint8_t panchang_nakshatra_at(int64_t ts, int64_t *ends_at)
{
    uint8_t idx = pk_nakshatra_index((double)ts);
    if (ends_at != NULL) {
        *ends_at = pk_round_ts(pk_nakshatra_end((double)ts, idx));
    }
    return idx;
}

/* ---------------------------------------------------- public primitives */

double panchang_sun_longitude(int64_t ts)
{
    pk_sun_t s;
    pk_sun(pk_T((double)ts), &s);
    return s.apparent_longitude;
}

double panchang_moon_longitude(int64_t ts)
{
    double T = pk_T((double)ts);
    double dpsi;
    pk_nutation(T, &dpsi, NULL);
    return pk_norm360(pk_moon_longitude_mean_equinox(T) + dpsi);
}

double panchang_moon_latitude(int64_t ts)
{
    double lon, lat, dist;
    pk_moon_position(pk_T((double)ts), &lon, &lat, &dist);
    return lat;
}

double panchang_lahiri_ayanamsa(int64_t ts)
{
    double T = pk_T((double)ts);
    double dpsi;
    pk_nutation(T, &dpsi, NULL);
    return pk_lahiri_mean(T) + dpsi;
}

double panchang_elongation(int64_t ts)
{
    return pk_elongation((double)ts);
}

int panchang_sunrise_sunset(const panchang_config_t *cfg, int64_t ts, int64_t *sunrise_ts,
                            int64_t *sunset_ts)
{
    double rise, set;
    int rc = pk_check_config(cfg);
    if (rc != PANCHANG_OK) {
        return rc;
    }
    rc = pk_sun_rise_set(cfg, pk_local_day(cfg, ts), &rise, &set);
    if (rc != PANCHANG_OK) {
        return rc;
    }
    if (sunrise_ts != NULL) {
        *sunrise_ts = pk_round_ts(rise);
    }
    if (sunset_ts != NULL) {
        *sunset_ts = pk_round_ts(set);
    }
    return PANCHANG_OK;
}

int panchang_moonrise(const panchang_config_t *cfg, int64_t ts, int64_t *moonrise_ts)
{
    double r;
    int rc = pk_check_config(cfg);
    if (rc != PANCHANG_OK || moonrise_ts == NULL) {
        return rc != PANCHANG_OK ? rc : PANCHANG_ERR_ARG;
    }
    r = pk_moonrise(cfg, pk_local_day(cfg, ts));
    *moonrise_ts = r > 0.0 ? pk_round_ts(r) : 0;
    return PANCHANG_OK;
}
