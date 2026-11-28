/*
 * PanchangKit accuracy + size test suite.
 * SPDX-License-Identifier: MIT
 *
 * Sections
 *   1. Textbook known answers (Meeus worked examples, epoch identities)
 *   2. Syzygies with published instants (eclipse new/full moons)
 *   3. 20 benchmark days x 4 cities against Swiss Ephemeris (+-2 min)
 *   4. Calendar facts asserted by hand (festivals, adhika masa)
 *   5. Structural invariants over 800 consecutive days
 *   6. BLE binary + JSON size budgets and round-trip
 *   7. Firmware-side decoder (ble-spec/) against the engine, minute by minute
 *   8. i18n tables
 *   9. Error handling
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "panchang.h"
#include "pk_internal.h"
#include "reference_data.h"

#define PKBLE_IMPLEMENTATION
#include "panchang_ble_decoder.h"

#define TOL_S 120 /* the +-2 minute acceptance window */

static int g_checks = 0;
static int g_failures = 0;

#define CHECK(cond, ...)                                  \
    do {                                                  \
        g_checks++;                                       \
        if (!(cond)) {                                    \
            g_failures++;                                 \
            printf("  FAIL %s:%d  ", __FILE__, __LINE__); \
            printf(__VA_ARGS__);                          \
            printf("\n");                                 \
        }                                                 \
    } while (0)

static int64_t utc(int y, int mo, int d, int h, int mi, int s)
{
    return pk_days_from_civil(y, (uint32_t)mo, (uint32_t)d) * 86400 + h * 3600 + mi * 60 + s;
}

static int64_t iabs64(int64_t v)
{
    return v < 0 ? -v : v;
}

static const char *hhmm(int64_t ts, int32_t tz, char *buf)
{
    int64_t local = ts + tz;
    int64_t sod = local - pk_floor_div(local, 86400) * 86400;
    sprintf(buf, "%02d:%02d:%02d", (int)(sod / 3600), (int)(sod / 60 % 60), (int)(sod % 60));
    return buf;
}

static bool utf8_valid(const char *s)
{
    const unsigned char *p = (const unsigned char *)s;
    while (*p) {
        int n = (*p < 0x80) ? 0 : ((*p >> 5) == 0x6) ? 1 : ((*p >> 4) == 0xE) ? 2 : ((*p >> 3) == 0x1E) ? 3 : -1;
        if (n < 0) {
            return false;
        }
        p++;
        while (n-- > 0) {
            if ((*p & 0xC0) != 0x80) {
                return false;
            }
            p++;
        }
    }
    return true;
}

/* ------------------------------------------------------------ 1. textbook */

static void test_textbook(void)
{
    double T, lon, lat, dist, dpsi, deps;
    pk_sun_t sun;

    printf("[1] Textbook known answers\n");

    CHECK(fabs(panchang_unix_to_jd(0) - 2440587.5) < 1e-9, "Unix epoch JD");
    CHECK(fabs(panchang_unix_to_jd(946728000) - 2451545.0) < 1e-9, "J2000 JD");
    CHECK(fabs(panchang_julian_centuries(2451545.0 + 36525.0) - 1.0) < 1e-12, "T at J2100");
    CHECK(fabs(panchang_delta_t_seconds(panchang_unix_to_jd(utc(2025, 1, 1, 0, 0, 0))) - 69.1) < 1.0,
          "Delta T 2025 ~ 69 s, got %.2f",
          panchang_delta_t_seconds(panchang_unix_to_jd(utc(2025, 1, 1, 0, 0, 0))));
    CHECK(fabs(panchang_delta_t_seconds(panchang_unix_to_jd(utc(2010, 1, 1, 0, 0, 0))) - 66.07) < 1.0,
          "Delta T 2010 ~ 66 s");

    /* Meeus example 47.a: Moon, 1992 April 12, 0h TD. */
    T = (2448724.5 - 2451545.0) / 36525.0;
    pk_moon_position(T, &lon, &lat, &dist);
    CHECK(fabs(lon - 133.162655) < 0.00002, "Meeus 47.a lambda, got %.6f", lon);
    CHECK(fabs(lat - (-3.229126)) < 0.00002, "Meeus 47.a beta, got %.6f", lat);
    CHECK(fabs(dist - 368409.7) < 0.5, "Meeus 47.a distance, got %.1f", dist);

    /* Meeus example 25.b: Sun, 1992 October 13, 0h TD (full VSOP87 answer). */
    T = (2448908.5 - 2451545.0) / 36525.0;
    pk_sun(T, &sun);
    CHECK(fabs(sun.true_longitude - 199.907347) < 0.0006, "Meeus 25.b true longitude, got %.6f",
          sun.true_longitude);
    CHECK(fabs(sun.apparent_longitude - 199.906061) < 0.0007,
          "Meeus 25.b apparent longitude, got %.6f", sun.apparent_longitude);
    /* R and declination come from the two-body route: example 25.a values. */
    CHECK(fabs(sun.radius_au - 0.99766) < 0.00002, "Meeus 25.a radius, got %.8f", sun.radius_au);
    CHECK(fabs(sun.declination - (-7.78507)) < 0.002, "Meeus 25.a declination, got %.5f",
          sun.declination);

    /* Meeus example 22.a: nutation, 1987 April 10, 0h TD. */
    T = (2446895.5 - 2451545.0) / 36525.0;
    pk_nutation(T, &dpsi, &deps);
    CHECK(fabs(dpsi * 3600.0 - (-3.788)) < 0.5, "Meeus 22.a dpsi, got %.3f\"", dpsi * 3600.0);
    CHECK(fabs(deps * 3600.0 - 9.443) < 0.5, "Meeus 22.a deps, got %.3f\"", deps * 3600.0);
    CHECK(fabs(pk_mean_obliquity(T) - (23.0 + 26.0 / 60.0 + 27.407 / 3600.0)) < 1e-6,
          "Meeus 22.a mean obliquity");

    /* Meeus example 48.a: illuminated fraction, 1992 April 12, 0h TD
     * (JDE 2448724.5; Delta T was 58.3 s then). k = 0.6786. */
    {
        int64_t ts = (int64_t)((2448724.5 - 2440587.5) * 86400.0) - 58;
        CHECK(fabs(panchang_moon_illumination(ts) - 0.6786) < 0.0005, "Meeus 48.a illumination, got %.4f",
              panchang_moon_illumination(ts));
        /* Elongation is 110.8 deg there: still inside the first-quarter octant (67.5..112.5). */
        CHECK(panchang_moon_phase_at(ts) == PANCHANG_MOON_FIRST_QUARTER, "Meeus 48.a phase, got %d",
              panchang_moon_phase_at(ts));
    }

    /* Lahiri anchor: true ayanamsa 23d51'11.76" at J2000.0 (spec). */
    CHECK(fabs(panchang_lahiri_ayanamsa(946728000) - (23.0 + 51.0 / 60.0 + 11.76 / 3600.0)) * 3600.0 < 1.0,
          "Lahiri true ayanamsa at J2000, got %.6f", panchang_lahiri_ayanamsa(946728000));
}

/* ----------------------------------------------------------- 2. syzygies */

static void test_syzygies(void)
{
    /* Instants published for the eclipses on those dates (NASA / USNO). */
    int64_t nm = utc(2024, 4, 8, 18, 20, 47); /* total solar eclipse new moon  */
    int64_t fm = utc(2025, 3, 14, 6, 54, 39); /* total lunar eclipse full moon */
    int64_t got_nm = pk_round_ts(pk_new_moon_before((double)nm + 86400.0));
    int64_t fm_end = 0;
    uint8_t t;

    printf("[2] Syzygies\n");
    CHECK(iabs64(got_nm - nm) <= 60, "new moon 2024-04-08: off by %lld s", (long long)(got_nm - nm));
    t = panchang_tithi_at(fm - 3600, &fm_end);
    CHECK(t == 15, "tithi before 2025-03-14 full moon is Purnima, got %d", t);
    CHECK(iabs64(fm_end - fm) <= 60, "full moon 2025-03-14: off by %lld s", (long long)(fm_end - fm));
    /* Phase and illumination at those two syzygies and at the quarters between. */
    CHECK(panchang_moon_illumination(nm) < 0.002 && panchang_moon_phase_at(nm) == PANCHANG_MOON_NEW,
          "new moon is dark: %.4f", panchang_moon_illumination(nm));
    CHECK(panchang_moon_illumination(fm) > 0.998 && panchang_moon_phase_at(fm) == PANCHANG_MOON_FULL,
          "full moon is lit: %.4f", panchang_moon_illumination(fm));
    {
        int64_t fq = utc(2025, 3, 6, 16, 32, 0);  /* first quarter (USNO) */
        int64_t lq = utc(2025, 3, 22, 11, 29, 0); /* last quarter (USNO)  */
        CHECK(fabs(panchang_moon_illumination(fq) - 0.5) < 0.01 &&
                  panchang_moon_phase_at(fq) == PANCHANG_MOON_FIRST_QUARTER,
              "first quarter 2025-03-06: %.4f phase %d", panchang_moon_illumination(fq),
              panchang_moon_phase_at(fq));
        CHECK(fabs(panchang_moon_illumination(lq) - 0.5) < 0.01 &&
                  panchang_moon_phase_at(lq) == PANCHANG_MOON_LAST_QUARTER,
              "last quarter 2025-03-22: %.4f phase %d", panchang_moon_illumination(lq),
              panchang_moon_phase_at(lq));
    }
    printf("    new moon 2024-04-08 %+lld s, full moon 2025-03-14 %+lld s\n",
           (long long)(got_nm - nm), (long long)(fm_end - fm));
}

/* --------------------------------------------------------- 3. benchmarks */

static void test_benchmarks(void)
{
    int64_t max_sr = 0, max_ss = 0, max_te = 0, max_ne = 0, max_nm = 0, max_mr = 0;
    int kshaya = 0, vriddhi = 0, adhika = 0;
    size_t i;

    printf("[3] %d benchmark days vs Swiss Ephemeris (tolerance +-%d s)\n", (int)PK_REF_COUNT, TOL_S);
    printf("    %-10s %-10s  %-8s %5s  %-8s %5s  %2s %-8s %5s  %2s %-8s %5s  flags\n", "city", "date",
           "sunrise", "d(s)", "sunset", "d(s)", "ti", "ends", "d(s)", "nk", "ends", "d(s)");
    CHECK(PK_REF_COUNT == 20, "expected 20 benchmark rows");

    for (i = 0; i < PK_REF_COUNT; i++) {
        const pk_ref_t *r = &PK_REF[i];
        panchang_config_t cfg;
        panchang_day_t a, p;
        char b1[16], b2[16], b3[16], b4[16];
        int rc;

        cfg.latitude_deg = r->lat;
        cfg.longitude_deg = r->lon;
        cfg.utc_offset_sec = r->tz;
        cfg.tradition = PANCHANG_AMANTA;
        rc = panchang_compute_day(&cfg, r->midnight + 43200, &a);
        CHECK(rc == PANCHANG_OK, "%s %s compute rc=%d", r->city, r->date, rc);
        cfg.tradition = PANCHANG_PURNIMANTA;
        rc = panchang_compute_day(&cfg, r->midnight + 43200, &p);
        CHECK(rc == PANCHANG_OK, "%s %s compute (purnimanta) rc=%d", r->city, r->date, rc);

#define DT(field, ref) (a.field - (ref))
#define NEAR(field, ref, what)                                                                  \
    CHECK(iabs64(DT(field, ref)) <= TOL_S, "%s %s %s off by %lld s", r->city, r->date, what, \
          (long long)DT(field, ref))
        NEAR(sunrise_ts, r->sunrise, "sunrise");
        NEAR(sunset_ts, r->sunset, "sunset");
        NEAR(tithi_ends_at, r->tithi_end, "tithi end");
        NEAR(next_tithi_ends_at, r->tithi2_end, "next tithi end");
        NEAR(nakshatra_ends_at, r->nakshatra_end, "nakshatra end");
        NEAR(masa_start_new_moon_ts, r->nm_before, "preceding new moon");
        NEAR(masa_end_new_moon_ts, r->nm_after, "following new moon");
        NEAR(rahu_start_ts, r->rahu_start, "rahu start");
        NEAR(rahu_end_ts, r->rahu_end, "rahu end");
        if (r->moonrise != 0) {
            NEAR(moonrise_ts, r->moonrise, "moonrise");
            if (iabs64(DT(moonrise_ts, r->moonrise)) > max_mr) {
                max_mr = iabs64(DT(moonrise_ts, r->moonrise));
            }
        } else {
            CHECK(a.moonrise_ts == 0, "%s %s expected no moonrise", r->city, r->date);
        }
        CHECK(a.local_midnight_ts == r->midnight, "%s %s midnight", r->city, r->date);
        CHECK(a.weekday == r->weekday, "%s %s weekday %d != %d", r->city, r->date, a.weekday, r->weekday);
        CHECK(a.tithi_index == r->tithi, "%s %s tithi %d != %d", r->city, r->date, a.tithi_index, r->tithi);
        CHECK(a.nakshatra_index == r->nakshatra, "%s %s nakshatra %d != %d", r->city, r->date,
              a.nakshatra_index, r->nakshatra);
        CHECK(a.masa_index == r->amanta_masa, "%s %s amanta masa %d != %d", r->city, r->date,
              a.masa_index, r->amanta_masa);
        CHECK(p.masa_index == r->purnimanta_masa, "%s %s purnimanta masa %d != %d", r->city, r->date,
              p.masa_index, r->purnimanta_masa);
        CHECK(p.amanta_masa_index == r->amanta_masa, "%s %s amanta index in purnimanta mode", r->city,
              r->date);
        CHECK((int)a.is_adhika_masa == (int)r->adhika, "%s %s adhika %d != %d", r->city, r->date,
              a.is_adhika_masa, r->adhika);
        CHECK((a.flags & 0xFF) == r->flags, "%s %s flags 0x%02X != 0x%02X", r->city, r->date,
              a.flags & 0xFF, r->flags);

        if (iabs64(DT(sunrise_ts, r->sunrise)) > max_sr) max_sr = iabs64(DT(sunrise_ts, r->sunrise));
        if (iabs64(DT(sunset_ts, r->sunset)) > max_ss) max_ss = iabs64(DT(sunset_ts, r->sunset));
        if (iabs64(DT(tithi_ends_at, r->tithi_end)) > max_te) max_te = iabs64(DT(tithi_ends_at, r->tithi_end));
        if (iabs64(DT(next_tithi_ends_at, r->tithi2_end)) > max_te) max_te = iabs64(DT(next_tithi_ends_at, r->tithi2_end));
        if (iabs64(DT(nakshatra_ends_at, r->nakshatra_end)) > max_ne) max_ne = iabs64(DT(nakshatra_ends_at, r->nakshatra_end));
        if (iabs64(DT(masa_start_new_moon_ts, r->nm_before)) > max_nm) max_nm = iabs64(DT(masa_start_new_moon_ts, r->nm_before));
        if (iabs64(DT(masa_end_new_moon_ts, r->nm_after)) > max_nm) max_nm = iabs64(DT(masa_end_new_moon_ts, r->nm_after));
        kshaya += a.is_kshaya_tithi ? 1 : 0;
        vriddhi += a.is_vriddhi_tithi ? 1 : 0;
        adhika += a.is_adhika_masa ? 1 : 0;

        printf("    %-10s %-10s  %-8s %+5lld  %-8s %+5lld  %2d %-8s %+5lld  %2d %-8s %+5lld  0x%02X\n",
               r->city, r->date, hhmm(a.sunrise_ts, r->tz, b1), (long long)DT(sunrise_ts, r->sunrise),
               hhmm(a.sunset_ts, r->tz, b2), (long long)DT(sunset_ts, r->sunset), a.tithi_index,
               hhmm(a.tithi_ends_at, r->tz, b3), (long long)DT(tithi_ends_at, r->tithi_end),
               a.nakshatra_index, hhmm(a.nakshatra_ends_at, r->tz, b4),
               (long long)DT(nakshatra_ends_at, r->nakshatra_end), a.flags & 0xFF);
#undef NEAR
#undef DT
    }
    printf("    max |error|: sunrise %lld s, sunset %lld s, tithi end %lld s, nakshatra end %lld s,\n"
           "                 new moon %lld s, moonrise %lld s\n",
           (long long)max_sr, (long long)max_ss, (long long)max_te, (long long)max_ne,
           (long long)max_nm, (long long)max_mr);
    CHECK(kshaya >= 2, "benchmark set must exercise kshaya tithi (%d)", kshaya);
    CHECK(vriddhi >= 2, "benchmark set must exercise vriddhi tithi (%d)", vriddhi);
    CHECK(adhika >= 3, "benchmark set must exercise adhika masa (%d)", adhika);
}

/* ------------------------------------------------------ 4. calendar facts */

static panchang_day_t day_at(double lat, double lon, int32_t tz, panchang_tradition_t trad, int y,
                             int mo, int d)
{
    panchang_config_t cfg;
    panchang_day_t out;
    cfg.latitude_deg = lat;
    cfg.longitude_deg = lon;
    cfg.utc_offset_sec = tz;
    cfg.tradition = trad;
    if (panchang_compute_day(&cfg, utc(y, mo, d, 12, 0, 0) - tz, &out) != PANCHANG_OK) {
        memset(&out, 0, sizeof out);
    }
    return out;
}

#define DELHI 28.6139, 77.2090, 19800
#define MUMBAI 19.0760, 72.8777, 19800

static void test_calendar_facts(void)
{
    panchang_day_t d;
    printf("[4] Calendar facts (independent of the reference table)\n");

    /* Holi 2025: Phalguna Purnima at sunrise on 14 March. */
    d = day_at(DELHI, PANCHANG_PURNIMANTA, 2025, 3, 14);
    CHECK(d.tithi_index == 15 && d.masa_index == 11 && (d.flags & PANCHANG_FLAG_PURNIMA),
          "Holi 2025: tithi %d masa %d", d.tithi_index, d.masa_index);
    CHECK(d.weekday == 5, "2025-03-14 is a Friday");

    /* Diwali 2025: Amavasya on 21 Oct; Ashwin (Amanta) = Kartika (Purnimanta). */
    d = day_at(DELHI, PANCHANG_AMANTA, 2025, 10, 21);
    CHECK(d.tithi_index == 30 && d.masa_index == 6 && (d.flags & PANCHANG_FLAG_AMAVASYA),
          "Diwali 2025 amanta: tithi %d masa %d", d.tithi_index, d.masa_index);
    d = day_at(DELHI, PANCHANG_PURNIMANTA, 2025, 10, 21);
    CHECK(d.masa_index == 7, "Diwali 2025 purnimanta masa %d", d.masa_index);

    /* Ganesh Chaturthi 2025: Bhadrapada Shukla Chaturthi, 27 Aug. */
    d = day_at(MUMBAI, PANCHANG_AMANTA, 2025, 8, 27);
    CHECK(d.tithi_index == 4 && d.masa_index == 5 && d.paksha == PANCHANG_SHUKLA_PAKSHA,
          "Ganesh Chaturthi 2025: tithi %d masa %d", d.tithi_index, d.masa_index);

    /* Ashadhi (Devshayani) Ekadashi 2025: 6 July. */
    d = day_at(MUMBAI, PANCHANG_AMANTA, 2025, 7, 6);
    CHECK(d.tithi_index == 11 && d.masa_index == 3 && (d.flags & PANCHANG_FLAG_EKADASHI),
          "Ashadhi Ekadashi 2025: tithi %d masa %d flags 0x%02X", d.tithi_index, d.masa_index, d.flags);

    /* Ram Navami 2025: Chaitra Shukla Navami, 6 April. */
    d = day_at(DELHI, PANCHANG_AMANTA, 2025, 4, 6);
    CHECK(d.tithi_index == 9 && d.masa_index == 0, "Ram Navami 2025: tithi %d masa %d", d.tithi_index,
          d.masa_index);

    /* Adhika Shravana 2023 ran 18 Jul - 16 Aug (Amanta). */
    d = day_at(DELHI, PANCHANG_AMANTA, 2023, 7, 10);
    CHECK(!d.is_adhika_masa && d.masa_index == 3, "2023-07-10 is nija Ashadha, got %d adhika %d",
          d.masa_index, d.is_adhika_masa);
    d = day_at(DELHI, PANCHANG_PURNIMANTA, 2023, 7, 10);
    CHECK(!d.is_adhika_masa && d.masa_index == 4, "2023-07-10 purnimanta is Shravana, got %d",
          d.masa_index);
    d = day_at(DELHI, PANCHANG_AMANTA, 2023, 7, 25);
    CHECK(d.is_adhika_masa && d.masa_index == 4 && (d.flags & PANCHANG_FLAG_ADHIKA),
          "2023-07-25 is Adhika Shravana, got %d adhika %d", d.masa_index, d.is_adhika_masa);
    d = day_at(DELHI, PANCHANG_PURNIMANTA, 2023, 8, 10);
    CHECK(d.is_adhika_masa && d.masa_index == 4 && d.paksha == PANCHANG_KRISHNA_PAKSHA,
          "2023-08-10 purnimanta stays Adhika Shravana, got %d", d.masa_index);
    d = day_at(DELHI, PANCHANG_AMANTA, 2023, 8, 25);
    CHECK(!d.is_adhika_masa && d.masa_index == 4, "2023-08-25 is nija Shravana, got %d adhika %d",
          d.masa_index, d.is_adhika_masa);

    /* Adhika Jyeshtha 2026 runs 17 May - 15 Jun. */
    d = day_at(DELHI, PANCHANG_AMANTA, 2026, 5, 25);
    CHECK(d.is_adhika_masa && d.masa_index == 2, "2026-05-25 is Adhika Jyeshtha, got %d adhika %d",
          d.masa_index, d.is_adhika_masa);
    d = day_at(DELHI, PANCHANG_AMANTA, 2026, 6, 25);
    CHECK(!d.is_adhika_masa && d.masa_index == 2, "2026-06-25 is nija Jyeshtha, got %d adhika %d",
          d.masa_index, d.is_adhika_masa);

    /* Era years. Gudi Padwa 2025 was 30 March: Shaka 1947 and Vikram 2082 begin. */
    d = day_at(DELHI, PANCHANG_AMANTA, 2025, 3, 29);
    CHECK(d.shaka_samvat == 1946 && d.vikram_samvat == 2081 && d.vikram_samvat_kartikadi == 2081,
          "2025-03-29 (Phalguna Amavasya): %d / %d / %d", d.shaka_samvat, d.vikram_samvat, d.vikram_samvat_kartikadi);
    d = day_at(DELHI, PANCHANG_AMANTA, 2025, 3, 30);
    CHECK(d.tithi_index == 1 && d.masa_index == 0 && d.shaka_samvat == 1947 && d.vikram_samvat == 2082 &&
              d.vikram_samvat_kartikadi == 2081,
          "2025-03-30 (Chaitra S1): tithi %d, %d / %d / %d", d.tithi_index, d.shaka_samvat, d.vikram_samvat,
          d.vikram_samvat_kartikadi);
    d = day_at(DELHI, PANCHANG_PURNIMANTA, 2025, 3, 20); /* Chaitra Krishna in Purnimanta: still the old year */
    CHECK(d.masa_index == 0 && d.shaka_samvat == 1946 && d.vikram_samvat == 2081,
          "2025-03-20 purnimanta: masa %d, %d / %d", d.masa_index, d.shaka_samvat, d.vikram_samvat);
    /* Gujarati new year 2082 was 22 October 2025, the day after Diwali. */
    d = day_at(DELHI, PANCHANG_AMANTA, 2025, 10, 21);
    CHECK(d.shaka_samvat == 1947 && d.vikram_samvat == 2082 && d.vikram_samvat_kartikadi == 2081,
          "Diwali 2025: %d / %d / %d", d.shaka_samvat, d.vikram_samvat, d.vikram_samvat_kartikadi);
    d = day_at(DELHI, PANCHANG_AMANTA, 2025, 10, 22);
    CHECK(d.tithi_index == 1 && d.masa_index == 7 && d.vikram_samvat_kartikadi == 2082 && d.vikram_samvat == 2082,
          "2025-10-22 (Kartika S1): tithi %d masa %d kartikadi %d", d.tithi_index, d.masa_index,
          d.vikram_samvat_kartikadi);
    d = day_at(DELHI, PANCHANG_AMANTA, 2026, 1, 15);
    CHECK(d.shaka_samvat == 1947 && d.vikram_samvat == 2082 && d.vikram_samvat_kartikadi == 2082,
          "2026-01-15: %d / %d / %d", d.shaka_samvat, d.vikram_samvat, d.vikram_samvat_kartikadi);
    d = day_at(DELHI, PANCHANG_AMANTA, 2026, 3, 20); /* Gudi Padwa 2026 was 19 March */
    CHECK(d.shaka_samvat == 1948 && d.vikram_samvat == 2083, "2026-03-20: %d / %d", d.shaka_samvat, d.vikram_samvat);
    d = day_at(DELHI, PANCHANG_AMANTA, 2026, 3, 18);
    CHECK(d.shaka_samvat == 1947 && d.vikram_samvat == 2082, "2026-03-18: %d / %d", d.shaka_samvat, d.vikram_samvat);

    /* Moon phase: the tithi fixes the octant. */
    CHECK(panchang_moon_phase_for_tithi(15) == PANCHANG_MOON_FULL &&
              panchang_moon_phase_for_tithi(30) == PANCHANG_MOON_NEW &&
              panchang_moon_phase_for_tithi(1) == PANCHANG_MOON_NEW &&
              panchang_moon_phase_for_tithi(8) == PANCHANG_MOON_FIRST_QUARTER &&
              panchang_moon_phase_for_tithi(23) == PANCHANG_MOON_LAST_QUARTER &&
              panchang_moon_phase_for_tithi(4) == PANCHANG_MOON_WAXING_CRESCENT &&
              panchang_moon_phase_for_tithi(11) == PANCHANG_MOON_WAXING_GIBBOUS &&
              panchang_moon_phase_for_tithi(19) == PANCHANG_MOON_WANING_GIBBOUS &&
              panchang_moon_phase_for_tithi(27) == PANCHANG_MOON_WANING_CRESCENT &&
              panchang_moon_phase_for_tithi(0) == PANCHANG_MOON_NEW && panchang_moon_phase_for_tithi(31) == PANCHANG_MOON_NEW,
          "tithi -> phase octant mapping");
    d = day_at(DELHI, PANCHANG_AMANTA, 2025, 3, 14);
    CHECK(d.year == 2025 && d.moon_phase == PANCHANG_MOON_FULL && d.moon_illumination_pct >= 99,
          "Holi 2025: Gregorian year %d, phase %d, %d%% lit", d.year, d.moon_phase, d.moon_illumination_pct);
    d = day_at(DELHI, PANCHANG_AMANTA, 2025, 10, 21);
    CHECK(d.moon_phase == PANCHANG_MOON_NEW && d.moon_illumination_pct <= 1,
          "Diwali 2025: phase %d, %d%% lit", d.moon_phase, d.moon_illumination_pct);
    d = day_at(MUMBAI, PANCHANG_AMANTA, 2025, 7, 6);
    CHECK(d.moon_phase == PANCHANG_MOON_WAXING_GIBBOUS && d.moon_illumination_pct > 70 && d.moon_illumination_pct < 90,
          "Ashadhi Ekadashi 2025: phase %d, %d%% lit", d.moon_phase, d.moon_illumination_pct);
    /* The civil year rolls over at local midnight, not UTC midnight. */
    d = day_at(DELHI, PANCHANG_AMANTA, 2026, 1, 1);
    CHECK(d.year == 2026 && d.month == 1 && d.day == 1, "2026-01-01 local date, got %d-%d-%d", d.year, d.month, d.day);
    {
        panchang_config_t ist = {28.6139, 77.2090, 19800, PANCHANG_AMANTA};
        panchang_day_t e;
        /* 2025-12-31 20:00 UTC is already 01:30 on 1 January in India. */
        CHECK(panchang_compute_day(&ist, utc(2025, 12, 31, 20, 0, 0), &e) == PANCHANG_OK && e.year == 2026 &&
                  e.month == 1 && e.day == 1,
              "year follows the local date across New Year, got %d-%d-%d", e.year, e.month, e.day);
    }

    /* Rahu Kalam: Monday is the 2nd eighth of the day, Sunday the last. */
    d = day_at(DELHI, PANCHANG_AMANTA, 2025, 3, 17); /* Monday */
    CHECK(d.weekday == 1, "2025-03-17 is a Monday");
    CHECK(iabs64(d.rahu_start_ts - (d.sunrise_ts + (d.sunset_ts - d.sunrise_ts) / 8)) <= 1,
          "Monday Rahu Kalam starts at sunrise + 1/8 day");
    CHECK(iabs64((d.rahu_end_ts - d.rahu_start_ts) - (d.sunset_ts - d.sunrise_ts) / 8) <= 1,
          "Rahu Kalam lasts 1/8 of the daytime");
    d = day_at(DELHI, PANCHANG_AMANTA, 2025, 3, 16); /* Sunday */
    CHECK(iabs64(d.rahu_end_ts - d.sunset_ts) <= 1, "Sunday Rahu Kalam ends at sunset");
}

/* ---------------------------------------------------------- 5. invariants */

static void test_invariants(void)
{
    panchang_config_t cfg = {28.6139, 77.2090, 19800, PANCHANG_AMANTA};
    int64_t start = utc(2025, 1, 1, 0, 0, 0) - 19800;
    panchang_day_t prev, cur;
    int i, n_kshaya = 0, n_vriddhi = 0, n_adhika_days = 0, n_ekadashi = 0, n_shaka_steps = 0, n_kartikadi_steps = 0;

    printf("[5] Invariants over 800 consecutive days (New Delhi)\n");
    panchang_compute_day(&cfg, start, &prev);
    for (i = 1; i < 800; i++) {
        int step;
        int64_t e2;
        CHECK(panchang_compute_day(&cfg, start + (int64_t)i * 86400, &cur) == PANCHANG_OK, "day %d", i);
        step = (cur.tithi_index - prev.tithi_index + 30) % 30;
        CHECK(step <= 2, "day %d: tithi jumped by %d", i, step);
        CHECK((step == 2) == prev.is_kshaya_tithi, "day %d: kshaya flag vs tithi step %d", i, step);
        CHECK(step != 0 || (prev.is_vriddhi_tithi && cur.is_vriddhi_tithi), "day %d: vriddhi flags", i);
        CHECK(prev.next_sunrise_ts == cur.sunrise_ts, "day %d: sunrise chaining", i);
        CHECK(cur.tithi_ends_at > cur.sunrise_ts && cur.tithi_ends_at - cur.sunrise_ts < 27 * 3600,
              "day %d: tithi end window", i);
        CHECK(cur.nakshatra_ends_at > cur.sunrise_ts && cur.nakshatra_ends_at - cur.sunrise_ts < 28 * 3600,
              "day %d: nakshatra end window", i);
        CHECK(cur.next_tithi_ends_at - cur.tithi_ends_at > 19 * 3600 &&
                  cur.next_tithi_ends_at - cur.tithi_ends_at < 27 * 3600,
              "day %d: tithi length %lld s", i, (long long)(cur.next_tithi_ends_at - cur.tithi_ends_at));
        CHECK(cur.masa_start_new_moon_ts <= cur.sunrise_ts && cur.sunrise_ts < cur.masa_end_new_moon_ts,
              "day %d: new moon bracket", i);
        /* Era years: Shaka steps by exactly one, on Chaitra S1 only; Kartikadi on Kartika S1 only. */
        CHECK(cur.vikram_samvat == cur.shaka_samvat + 135, "day %d: vikram = shaka + 135", i);
        if (cur.shaka_samvat != prev.shaka_samvat) {
            CHECK(cur.shaka_samvat == prev.shaka_samvat + 1 && cur.amanta_masa_index == 0 && cur.tithi_index <= 2 &&
                      (cur.month == 3 || cur.month == 4),
                  "day %d: Shaka changed %d -> %d in masa %d tithi %d", i, prev.shaka_samvat, cur.shaka_samvat,
                  cur.amanta_masa_index, cur.tithi_index);
            n_shaka_steps++;
        }
        if (cur.vikram_samvat_kartikadi != prev.vikram_samvat_kartikadi) {
            CHECK(cur.vikram_samvat_kartikadi == prev.vikram_samvat_kartikadi + 1 && cur.amanta_masa_index == 7 &&
                      cur.tithi_index <= 2,
                  "day %d: Kartikadi changed in masa %d tithi %d", i, cur.amanta_masa_index, cur.tithi_index);
            n_kartikadi_steps++;
        }
        /* Phase octant never jumps, and brightness rises through Shukla and falls through Krishna. */
        CHECK(((cur.moon_phase - prev.moon_phase + 8) % 8) <= 1, "day %d: moon phase %d -> %d", i,
              prev.moon_phase, cur.moon_phase);
        CHECK(cur.moon_illumination_pct <= 100, "day %d: illumination %d", i, cur.moon_illumination_pct);
        if (prev.tithi_index >= 2 && cur.tithi_index <= 14 && cur.tithi_index > prev.tithi_index) {
            CHECK(cur.moon_illumination_pct >= prev.moon_illumination_pct, "day %d: waxing but dimmer", i);
        }
        if (prev.tithi_index >= 17 && cur.tithi_index <= 29 && cur.tithi_index > prev.tithi_index) {
            CHECK(cur.moon_illumination_pct <= prev.moon_illumination_pct, "day %d: waning but brighter", i);
        }
        CHECK(cur.sunset_ts > cur.sunrise_ts && cur.rahu_start_ts >= cur.sunrise_ts &&
                  cur.rahu_end_ts <= cur.sunset_ts + 1,
              "day %d: rahu inside daytime", i);
        /* The instant API must agree with the day API. */
        CHECK(panchang_tithi_at(cur.sunrise_ts + 5, &e2) == cur.tithi_index &&
                  iabs64(e2 - cur.tithi_ends_at) <= 1,
              "day %d: panchang_tithi_at disagrees", i);
        n_kshaya += cur.is_kshaya_tithi;
        n_vriddhi += cur.is_vriddhi_tithi;
        n_adhika_days += cur.is_adhika_masa;
        n_ekadashi += (cur.flags & PANCHANG_FLAG_EKADASHI) ? 1 : 0;
        prev = cur;
    }
    printf("    kshaya days %d, vriddhi days %d, adhika days %d, ekadashi days %d\n", n_kshaya,
           n_vriddhi, n_adhika_days, n_ekadashi);
    CHECK(n_shaka_steps == 2 && n_kartikadi_steps == 2, "two new years of each kind in 800 days (%d, %d)",
          n_shaka_steps, n_kartikadi_steps);
    CHECK(n_kshaya > 15 && n_kshaya < 45, "kshaya frequency plausible (%d)", n_kshaya);
    CHECK(n_adhika_days >= 29 && n_adhika_days <= 31, "exactly one adhika month in 2025-26 (%d days)",
          n_adhika_days);
    CHECK(n_ekadashi >= 54 && n_ekadashi <= 62, "about two ekadashis per lunar month (%d)", n_ekadashi);
}

/* --------------------------------------------------------- 6. serializers */

static void test_serializers(void)
{
    panchang_config_t cfg = {19.0760, 72.8777, 19800, PANCHANG_PURNIMANTA};
    int64_t start = utc(2025, 6, 1, 0, 0, 0) - 19800; /* window contains a kshaya day */
    uint8_t ble[2048];
    char json[2048];
    size_t ble_len = 0, json_len = 0, i;
    panchang_ble_header_t h;
    int rc, depth = 0, rows = 0, saw_kshaya = 0;

    printf("[6] Serializers\n");

    rc = panchang_pack_ble_binary(&cfg, start, 30, ble, sizeof ble, &ble_len);
    CHECK(rc == PANCHANG_OK, "pack rc=%d", rc);
    CHECK(ble_len < 2048, "30-day BLE payload must be < 2048 bytes, got %u", (unsigned)ble_len);
    CHECK(ble_len == PANCHANG_BLE_PAYLOAD_SIZE(30) && ble_len == 498, "30-day payload is 498 bytes");
    CHECK(panchang_ble_unpack_header(ble, ble_len, &h) == PANCHANG_OK, "header parses");
    CHECK(h.day_count == 30 && h.record_size == 16 && h.tradition == 1 && h.utc_offset_min == 330 &&
              h.latitude_cdeg == 1908 && h.longitude_cdeg == 7288 &&
              h.start_day == (uint32_t)pk_days_from_civil(2025, 6, 1),
          "header fields");
    for (i = 0; i < 30; i++) {
        panchang_ble_day_t b;
        panchang_day_t d;
        CHECK(panchang_ble_unpack_day(ble, ble_len, (uint8_t)i, &b) == PANCHANG_OK, "unpack %u", (unsigned)i);
        panchang_compute_day(&cfg, start + (int64_t)i * 86400, &d);
        CHECK(b.tithi_index == d.tithi_index && b.nakshatra_index == d.nakshatra_index &&
                  b.masa_index == d.masa_index && b.weekday == d.weekday && b.flags == (d.flags & 0xFF),
              "record %u identity fields", (unsigned)i);
        CHECK(b.sunrise_min == (uint16_t)((d.sunrise_ts - d.local_midnight_ts + 30) / 60) &&
                  b.sunset_min == (uint16_t)((d.sunset_ts - d.local_midnight_ts + 30) / 60) &&
                  b.tithi_end_min == (uint16_t)((d.tithi_ends_at - d.local_midnight_ts + 30) / 60) &&
                  b.nakshatra_end_min == (uint16_t)((d.nakshatra_ends_at - d.local_midnight_ts + 30) / 60),
              "record %u minute fields", (unsigned)i);
        CHECK((b.tithi2_end_min != 0) == d.is_kshaya_tithi, "record %u kshaya end", (unsigned)i);
        CHECK((b.nakshatra2_end_min != 0) == (d.next_nakshatra_ends_at < d.next_sunrise_ts),
              "record %u second nakshatra end", (unsigned)i);
        saw_kshaya += d.is_kshaya_tithi;
    }
    CHECK(saw_kshaya >= 1, "window should include a kshaya day");
    ble[40] ^= 0x01;
    CHECK(panchang_ble_unpack_header(ble, ble_len, &h) == PANCHANG_ERR_FORMAT, "CRC catches bit flip");
    ble[40] ^= 0x01;
    CHECK(panchang_ble_unpack_header(ble, ble_len - 1, &h) == PANCHANG_ERR_FORMAT, "truncation detected");
    CHECK(panchang_pack_ble_binary(&cfg, start, 30, ble, 497, &ble_len) == PANCHANG_ERR_BUFFER,
          "short buffer rejected");
    CHECK(panchang_pack_ble_binary(&cfg, start, 0, ble, sizeof ble, &ble_len) == PANCHANG_ERR_ARG,
          "zero days rejected");
    CHECK(panchang_crc16_ccitt((const uint8_t *)"123456789", 9) == 0x29B1, "CRC-16/CCITT-FALSE check value");

    rc = panchang_generate_schedule_json(&cfg, start, 30, json, sizeof json, &json_len);
    CHECK(rc == PANCHANG_OK, "json rc=%d", rc);
    CHECK(json_len < 2048, "30-day JSON must be < 2048 bytes, got %u", (unsigned)json_len);
    CHECK(json_len == strlen(json), "json length matches NUL");
    CHECK(json[0] == '{' && json[json_len - 1] == '}', "json object delimiters");
    CHECK(strstr(json, "\"start\":\"2025-06-01\"") != NULL, "json start date");
    CHECK(strstr(json, "\"lat\":19.0760") != NULL && strstr(json, "\"lon\":72.8777") != NULL, "json lat/lon");
    for (i = 0; i < json_len; i++) {
        if (json[i] == '[') {
            depth++;
            rows += (depth == 2);
        } else if (json[i] == ']') {
            depth--;
        }
    }
    CHECK(depth == 0 && rows == 30, "json has 30 day rows (got %d)", rows);
    CHECK(panchang_generate_schedule_json(&cfg, start, 30, json, 200, &json_len) == PANCHANG_ERR_BUFFER,
          "json short buffer rejected");

    panchang_pack_ble_binary(&cfg, start, 30, ble, sizeof ble, &ble_len);
    panchang_generate_schedule_json(&cfg, start, 30, json, sizeof json, &json_len);
    printf("    30-day BLE binary: %u bytes   30-day JSON: %u bytes   (budget 2048)\n", (unsigned)ble_len,
           (unsigned)json_len);
    printf("    sizeof(panchang_day_t) = %u, sizeof(panchang_ble_day_t) = %u\n",
           (unsigned)sizeof(panchang_day_t), (unsigned)sizeof(panchang_ble_day_t));
    /* OEM RAM budget (docs/OEM_BLE_SPEC.md): payload + one decoded record. */
    CHECK(ble_len + sizeof(panchang_ble_day_t) + sizeof(panchang_ble_header_t) < 4096, "fits 4 KB RAM budget");
}

/* ------------------------------------------------- 7. firmware decoder */

/*
 * The decoder in ble-spec/ is what an OEM watch runs: integers only, no
 * ephemeris. Walk a 30-day payload in 7-minute steps and require that it
 * names the same tithi and nakshatra the full engine computes for that
 * instant. Payload times are rounded to the minute, so an instant within one
 * minute of a transition may legitimately show either neighbour.
 */
static void test_firmware_decoder(void)
{
    static const panchang_config_t cfgs[2] = {{19.0760, 72.8777, 19800, PANCHANG_PURNIMANTA},
                                              {29.7604, -95.3698, -18000, PANCHANG_AMANTA}};
    int c, samples = 0, two_nak_days = 0, kshaya_days = 0, max_lit_err = 0;

    printf("[7] Firmware decoder vs engine\n");
    for (c = 0; c < 2; c++) {
        const panchang_config_t *cfg = &cfgs[c];
        int64_t start = utc(2025, 6, 1, 0, 0, 0) - cfg->utc_offset_sec;
        uint32_t day0 = (uint32_t)pk_days_from_civil(2025, 6, 1);
        uint8_t ble[PANCHANG_BLE_PAYLOAD_SIZE(30)];
        size_t len = 0;
        pkble_day_t first;
        pkble_now_t now;
        uint32_t m;
        uint8_t i;

        CHECK(panchang_pack_ble_binary(cfg, start, 30, ble, sizeof ble, &len) == PANCHANG_OK, "pack");
        CHECK(pkble_validate(ble, len) == PKBLE_OK, "decoder accepts engine payload");
        CHECK(pkble_day_count(ble) == 30 && pkble_start_day(ble) == day0 &&
                  pkble_utc_offset_min(ble) == cfg->utc_offset_sec / 60,
              "decoder header accessors");
        CHECK(pkble_crc16((const uint8_t *)"123456789", 9) == 0x29B1, "decoder CRC check value");
        pkble_day(ble, 0, &first);
        for (i = 0; i < 30; i++) {
            pkble_day_t d;
            pkble_day(ble, i, &d);
            two_nak_days += d.nakshatra2_end_min != 0;
            kshaya_days += d.tithi2_end_min != 0;
        }

        for (m = first.sunrise_min; m < 30u * 1440u; m += 7u) {
            int64_t ts = start + (int64_t)m * 60;
            uint8_t t_lo = pk_tithi_index((double)ts - 61.0), t_hi = pk_tithi_index((double)ts + 61.0);
            uint8_t n_lo = pk_nakshatra_index((double)ts - 61.0), n_hi = pk_nakshatra_index((double)ts + 61.0);
            panchang_day_t eng;
            int rc = pkble_now(ble, day0 + m / 1440u, (uint16_t)(m % 1440u), &now);
            CHECK(rc == PKBLE_OK, "pkble_now rc=%d at minute %u", rc, (unsigned)m);
            CHECK(now.tithi == t_lo || now.tithi == t_hi, "cfg %d minute %u: decoder tithi %d, engine %d/%d",
                  c, (unsigned)m, now.tithi, t_lo, t_hi);
            CHECK(now.nakshatra == n_lo || now.nakshatra == n_hi,
                  "cfg %d minute %u: decoder nakshatra %d, engine %d/%d", c, (unsigned)m, now.nakshatra,
                  n_lo, n_hi);
            CHECK(now.paksha == (now.tithi > 15) && now.tithi_in_paksha == (now.tithi > 15 ? now.tithi - 15 : now.tithi),
                  "paksha split");
            /* The decoder derives the moon from the tithi alone. */
            CHECK(now.moon_phase == panchang_moon_phase_for_tithi(now.tithi), "cfg %d minute %u: decoder moon phase %d",
                  c, (unsigned)m, now.moon_phase);
            {
                int lit = (int)(panchang_moon_illumination(ts) * 100.0 + 0.5);
                int err = abs((int)now.moon_illum_pct - lit);
                if (err > max_lit_err) {
                    max_lit_err = err;
                }
                CHECK(err <= 7, "cfg %d minute %u: decoder says %d%% lit, engine %d%%", c, (unsigned)m,
                      now.moon_illum_pct, lit);
            }
            if (now.tithi_ends_in_min != 0xFFFFu && now.tithi == t_lo && now.tithi == t_hi) {
                int64_t ends = 0;
                panchang_tithi_at(ts, &ends);
                CHECK(iabs64((ts + (int64_t)now.tithi_ends_in_min * 60) - ends) <= 60,
                      "cfg %d minute %u: countdown off by %lld s", c, (unsigned)m,
                      (long long)((ts + (int64_t)now.tithi_ends_in_min * 60) - ends));
            }
            /* Rahu Kalam and masa, once per day at local noon (inside the panchang day). */
            if (m % 1440u >= 720u && m % 1440u < 727u) {
                panchang_compute_day(cfg, ts, &eng);
                CHECK(now.masa == eng.masa_index && now.weekday == eng.weekday && now.flags == (eng.flags & 0xFF),
                      "cfg %d day %u: masa / weekday / flags", c, (unsigned)(m / 1440u));
                CHECK(now.shaka_samvat == eng.shaka_samvat && now.vikram_samvat == eng.vikram_samvat &&
                          now.vikram_samvat_kartikadi == eng.vikram_samvat_kartikadi,
                      "cfg %d day %u: decoder era years %d/%d/%d", c, (unsigned)(m / 1440u), now.shaka_samvat,
                      now.vikram_samvat, now.vikram_samvat_kartikadi);
                CHECK(iabs64((eng.local_midnight_ts + (int64_t)now.rahu_start_min * 60) - eng.rahu_start_ts) <= 90 &&
                          iabs64((eng.local_midnight_ts + (int64_t)now.rahu_end_min * 60) - eng.rahu_end_ts) <= 90,
                      "cfg %d day %u: rahu kalam", c, (unsigned)(m / 1440u));
                /* Skip the minute either side of the edges, where rounding decides. */
                if (iabs64(ts - eng.rahu_start_ts) > 90 && iabs64(ts - eng.rahu_end_ts) > 90) {
                    CHECK(now.in_rahu_kalam == (ts >= eng.rahu_start_ts && ts < eng.rahu_end_ts),
                          "cfg %d day %u: in_rahu_kalam", c, (unsigned)(m / 1440u));
                }
            }
            samples++;
        }
        CHECK(pkble_now(ble, day0, (uint16_t)(first.sunrise_min - 1u), &now) == PKBLE_ERR_RANGE,
              "before first sunrise is out of range");
        CHECK(pkble_now(ble, day0 + 30u, 0, &now) == PKBLE_ERR_RANGE, "past the last record is out of range");
        CHECK(pkble_now(ble, day0 - 1u, 720, &now) == PKBLE_ERR_RANGE, "before the table is out of range");
        ble[100] ^= 0x40;
        CHECK(pkble_validate(ble, len) == PKBLE_ERR_FORMAT, "decoder CRC rejects corruption");
    }
    printf("    %d instants checked; windows contained %d kshaya-tithi days and %d two-nakshatra days\n",
           samples, kshaya_days, two_nak_days);
    printf("    decoder moon illumination vs engine: worst difference %d percentage points\n", max_lit_err);
    CHECK(kshaya_days >= 1 && two_nak_days >= 1, "windows must exercise both double-ending cases");
}

/* ---------------------------------------------------------------- 8. i18n */

static void test_i18n(void)
{
    int lang, i;
    size_t longest = 0;
    printf("[8] i18n tables\n");
    for (lang = 0; lang < PANCHANG_LANG_COUNT; lang++) {
        panchang_lang_t l = (panchang_lang_t)lang;
        CHECK(strlen(panchang_lang_code(l)) == 2, "lang code %d", lang);
        for (i = 0; i < 12; i++) {
            const char *s = panchang_masa_name(l, (uint8_t)i);
            CHECK(s[0] != '\0' && utf8_valid(s), "masa %d lang %d", i, lang);
            if (strlen(s) > longest) longest = strlen(s);
        }
        for (i = 0; i < 2; i++) {
            const char *s = panchang_paksha_name(l, (uint8_t)i);
            CHECK(s[0] != '\0' && utf8_valid(s), "paksha %d lang %d", i, lang);
        }
        for (i = 1; i <= 30; i++) {
            const char *s = panchang_tithi_name(l, (uint8_t)i);
            CHECK(s[0] != '\0' && utf8_valid(s), "tithi %d lang %d", i, lang);
            if (i != 15 && i != 30 && i > 15) {
                CHECK(s == panchang_tithi_name(l, (uint8_t)(i - 15)), "tithi %d shares name with %d", i, i - 15);
            }
            if (strlen(s) > longest) longest = strlen(s);
        }
        CHECK(strcmp(panchang_tithi_name(l, 15), panchang_tithi_name(l, 30)) != 0,
              "Purnima and Amavasya differ, lang %d", lang);
        for (i = 1; i <= 27; i++) {
            const char *s = panchang_nakshatra_name(l, (uint8_t)i);
            CHECK(s[0] != '\0' && utf8_valid(s), "nakshatra %d lang %d", i, lang);
            if (strlen(s) > longest) longest = strlen(s);
        }
        /* Non-English tables must actually be in a non-Latin script. */
        if (lang != PANCHANG_LANG_EN) {
            CHECK((unsigned char)panchang_masa_name(l, 0)[0] >= 0x80, "lang %d masa is not ASCII", lang);
        }
    }
    CHECK(strcmp(panchang_tithi_name(PANCHANG_LANG_EN, 11), "Ekadashi") == 0, "EN tithi 11");
    CHECK(strcmp(panchang_tithi_name(PANCHANG_LANG_EN, 26), "Ekadashi") == 0, "EN tithi 26");
    CHECK(strcmp(panchang_tithi_name(PANCHANG_LANG_EN, 30), "Amavasya") == 0, "EN tithi 30");
    CHECK(strcmp(panchang_nakshatra_name(PANCHANG_LANG_EN, 27), "Revati") == 0, "EN nakshatra 27");
    CHECK(strcmp(panchang_moon_phase_name(PANCHANG_MOON_FULL), "Full Moon") == 0 &&
              strcmp(panchang_moon_phase_name(PANCHANG_MOON_WANING_CRESCENT), "Waning Crescent") == 0 &&
              panchang_moon_phase_name(8)[0] == '\0',
          "moon phase names");
    CHECK(strcmp(panchang_masa_name(PANCHANG_LANG_HI, 0), "\xE0\xA4\x9A\xE0\xA5\x88\xE0\xA4\xA4\xE0\xA5\x8D\xE0\xA4\xB0") == 0,
          "HI Chaitra bytes");
    CHECK(panchang_masa_name(PANCHANG_LANG_EN, 12)[0] == '\0' && panchang_tithi_name(PANCHANG_LANG_EN, 0)[0] == '\0' &&
              panchang_nakshatra_name(PANCHANG_LANG_EN, 28)[0] == '\0' &&
              panchang_masa_name((panchang_lang_t)99, 0)[0] == '\0',
          "out-of-range lookups return empty strings");
    printf("    7 languages x (12 masa + 2 paksha + 16 tithi + 27 nakshatra); longest string %u bytes\n",
           (unsigned)longest);
}

/* -------------------------------------------------------------- 8. errors */

static void test_errors(void)
{
    panchang_config_t ok = {28.6139, 77.2090, 19800, PANCHANG_AMANTA};
    panchang_config_t polar = {78.22, 15.65, 3600, PANCHANG_AMANTA}; /* Longyearbyen */
    panchang_config_t bad = {95.0, 0.0, 0, PANCHANG_AMANTA};
    panchang_day_t d;
    int64_t sr = 0, ss = 0;

    printf("[9] Error handling\n");
    CHECK(panchang_compute_day(NULL, 0, &d) == PANCHANG_ERR_ARG, "NULL config");
    CHECK(panchang_compute_day(&ok, 0, NULL) == PANCHANG_ERR_ARG, "NULL output");
    CHECK(panchang_compute_day(&bad, 0, &d) == PANCHANG_ERR_ARG, "latitude out of range");
    CHECK(panchang_compute_day(&polar, utc(2025, 6, 21, 12, 0, 0), &d) == PANCHANG_ERR_POLAR,
          "midnight sun reports POLAR");
    CHECK(panchang_sunrise_sunset(&ok, utc(2025, 1, 1, 6, 0, 0), &sr, &ss) == PANCHANG_OK && ss > sr,
          "sunrise_sunset basic");
}

int main(void)
{
    printf("PanchangKit %d.%d.%d test suite\n", PANCHANG_VERSION_MAJOR, PANCHANG_VERSION_MINOR,
           PANCHANG_VERSION_PATCH);
    test_textbook();
    test_syzygies();
    test_benchmarks();
    test_calendar_facts();
    test_invariants();
    test_serializers();
    test_firmware_decoder();
    test_i18n();
    test_errors();
    printf("\n%d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
