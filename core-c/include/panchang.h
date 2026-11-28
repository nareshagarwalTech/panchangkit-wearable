/*
 * PanchangKit - zero-server Hindu Panchang engine
 * Copyright (c) 2026 Naresh Kumar Agarwal (nareshagarwalTech)
 * SPDX-License-Identifier: MIT
 *
 * Public C99 API. No heap, no stdio, no global mutable state: every function
 * is re-entrant and only depends on <math.h>.
 *
 * Conventions
 *   - All instants are Unix UTC seconds (int64_t).
 *   - Longitudes are degrees, east positive. Latitudes north positive.
 *   - Astronomical convention: Drik (observational) with Lahiri / Chitrapaksha
 *     ayanamsa.
 *   - "Day" means the local civil date selected by (ts + utc_offset_sec); the
 *     panchang of the day is the one prevailing at local sunrise (udaya tithi).
 */
#ifndef PANCHANG_H
#define PANCHANG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PANCHANG_VERSION_MAJOR 1
#define PANCHANG_VERSION_MINOR 0
#define PANCHANG_VERSION_PATCH 0

/* ------------------------------------------------------------------ enums */

typedef enum {
    PANCHANG_OK = 0,
    PANCHANG_ERR_ARG = -1,    /* NULL pointer or out-of-range argument      */
    PANCHANG_ERR_POLAR = -2,  /* no sunrise/sunset on that date (|lat| high) */
    PANCHANG_ERR_BUFFER = -3, /* output buffer too small                     */
    PANCHANG_ERR_FORMAT = -4  /* malformed / corrupt BLE payload             */
} panchang_status_t;

typedef enum {
    PANCHANG_AMANTA = 0,    /* month ends at new moon  (S + W India)  */
    PANCHANG_PURNIMANTA = 1 /* month ends at full moon (N India)      */
} panchang_tradition_t;

typedef enum {
    PANCHANG_SHUKLA_PAKSHA = 0, /* waxing, tithi 1..15  */
    PANCHANG_KRISHNA_PAKSHA = 1 /* waning, tithi 16..30 */
} panchang_paksha_t;

typedef enum {
    PANCHANG_LANG_EN = 0,
    PANCHANG_LANG_HI,
    PANCHANG_LANG_GU,
    PANCHANG_LANG_MR,
    PANCHANG_LANG_TE,
    PANCHANG_LANG_TA,
    PANCHANG_LANG_KN,
    PANCHANG_LANG_COUNT
} panchang_lang_t;

/* Moon phase as eight 45-degree octants of the Moon-Sun elongation. */
typedef enum {
    PANCHANG_MOON_NEW = 0,
    PANCHANG_MOON_WAXING_CRESCENT,
    PANCHANG_MOON_FIRST_QUARTER,
    PANCHANG_MOON_WAXING_GIBBOUS,
    PANCHANG_MOON_FULL,
    PANCHANG_MOON_WANING_GIBBOUS,
    PANCHANG_MOON_LAST_QUARTER,
    PANCHANG_MOON_WANING_CRESCENT,
    PANCHANG_MOON_PHASE_COUNT
} panchang_moon_phase_t;

/* Day flags (panchang_day_t.flags and BLE record byte 3). */
#define PANCHANG_FLAG_EKADASHI  0x01u /* tithi 11/26 at sunrise              */
#define PANCHANG_FLAG_PRADOSH   0x02u /* tithi 13/28 at sunset               */
#define PANCHANG_FLAG_SANKASHTI 0x04u /* tithi 19 at moonrise                */
#define PANCHANG_FLAG_PURNIMA   0x08u /* tithi 15 at sunrise                 */
#define PANCHANG_FLAG_AMAVASYA  0x10u /* tithi 30 at sunrise                 */
#define PANCHANG_FLAG_KSHAYA    0x20u /* a tithi starts+ends inside this day */
#define PANCHANG_FLAG_VRIDDHI   0x40u /* sunrise tithi spans two sunrises    */
#define PANCHANG_FLAG_ADHIKA    0x80u /* intercalary (leap) lunar month      */

/* ---------------------------------------------------------------- structs */

typedef struct {
    double latitude_deg;            /* -66 .. +66 for guaranteed sunrise */
    double longitude_deg;           /* east positive                     */
    int32_t utc_offset_sec;         /* civil offset in force on the date */
    panchang_tradition_t tradition; /* masa naming mode                  */
} panchang_config_t;

typedef struct {
    /* Local civil date this record describes, in the Gregorian (solar)
     * calendar: year is the full year, e.g. 2025. */
    int32_t year;
    uint8_t month;   /* 1..12 */
    uint8_t day;     /* 1..31 */
    uint8_t weekday; /* 0 = Sunday .. 6 = Saturday */
    int64_t local_midnight_ts;

    /* Rise / set. moonrise_ts is 0 when the Moon does not rise on this date. */
    int64_t sunrise_ts;
    int64_t sunset_ts;
    int64_t next_sunrise_ts;
    int64_t moonrise_ts;

    /* Tithi prevailing at sunrise. */
    uint8_t tithi_index;     /* 1..30 (15 = Purnima, 30 = Amavasya) */
    uint8_t paksha;          /* panchang_paksha_t                   */
    uint8_t tithi_in_paksha; /* 1..15                               */
    int64_t tithi_ends_at;   /* exact end of tithi_index            */

    /* The tithi that follows, and its end. */
    uint8_t next_tithi_index;
    int64_t next_tithi_ends_at;

    /* Kshaya: next_tithi starts and ends before next_sunrise_ts, so it never
     * owns a sunrise. Vriddhi: tithi_index also prevails at the previous or
     * the next sunrise. */
    bool is_kshaya_tithi;
    bool is_vriddhi_tithi;
    uint8_t kshaya_tithi_index; /* 0 when is_kshaya_tithi is false */

    /* Nakshatra (lunar mansion) prevailing at sunrise, and the one after it.
     * Like a kshaya tithi, the following nakshatra can also end before the
     * next sunrise (next_nakshatra_ends_at < next_sunrise_ts). */
    uint8_t nakshatra_index; /* 1..27 */
    int64_t nakshatra_ends_at;
    uint8_t next_nakshatra_index;
    int64_t next_nakshatra_ends_at;

    /* Lunar month at sunrise. */
    uint8_t masa_index;        /* 0 = Chaitra .. 11 = Phalguna, per tradition */
    uint8_t amanta_masa_index; /* same month in Amanta reckoning              */
    uint8_t solar_rashi;       /* sidereal Sun sign at sunrise, 0 = Mesha      */
    bool is_adhika_masa;
    int64_t masa_start_new_moon_ts; /* new moon opening the Amanta month */
    int64_t masa_end_new_moon_ts;   /* new moon closing it               */

    /* Moon phase at sunrise. */
    uint8_t moon_phase;            /* panchang_moon_phase_t          */
    uint8_t moon_illumination_pct; /* illuminated part of the disc, 0..100 */

    /* Hindu era years at sunrise. All three turn over on a Shukla Pratipada:
     *   shaka_samvat             at Chaitra S1 (Gudi Padwa / Ugadi) = Gregorian - 78
     *   vikram_samvat            at Chaitra S1 (Chaitradi, North India) = Shaka + 135
     *   vikram_samvat_kartikadi  at Kartika S1 (Gujarat, the day after Diwali) */
    int32_t shaka_samvat;
    int32_t vikram_samvat;
    int32_t vikram_samvat_kartikadi;

    /* Rahu Kalam for the weekday. */
    int64_t rahu_start_ts;
    int64_t rahu_end_ts;

    uint16_t flags; /* PANCHANG_FLAG_* */

    /* Diagnostics at sunrise (degrees). Longitudes are apparent tropical. */
    double sun_longitude_deg;
    double moon_longitude_deg;
    double ayanamsa_deg; /* true (nutation-included) Lahiri ayanamsa */
} panchang_day_t;

/* Decoded BLE day record (see docs/OEM_BLE_SPEC.md). Minutes count from the
 * record's local midnight and may exceed 1440 when the event is next-day. */
typedef struct {
    uint8_t tithi_index;     /* 1..30 */
    uint8_t nakshatra_index; /* 1..27 */
    uint8_t masa_index;      /* 0..11 */
    uint8_t weekday;         /* 0..6  */
    uint8_t flags;           /* PANCHANG_FLAG_* (low 8 bits) */
    uint16_t sunrise_min;
    uint16_t sunset_min;
    uint16_t tithi_end_min;
    uint16_t tithi2_end_min;     /* end of the kshaya tithi, 0 if none */
    uint16_t nakshatra_end_min;
    uint16_t nakshatra2_end_min; /* second nakshatra end before next sunrise, 0 if none */
} panchang_ble_day_t;

typedef struct {
    uint8_t version;
    uint8_t day_count;
    uint8_t record_size;
    uint8_t tradition;       /* panchang_tradition_t */
    uint32_t start_day;      /* days since 1970-01-01 (local civil date) */
    int16_t utc_offset_min;
    int16_t latitude_cdeg;   /* degrees * 100 */
    int16_t longitude_cdeg;  /* degrees * 100 */
} panchang_ble_header_t;

#define PANCHANG_BLE_MAGIC0 0x50u /* 'P' */
#define PANCHANG_BLE_MAGIC1 0x4Bu /* 'K' */
#define PANCHANG_BLE_VERSION 1u
#define PANCHANG_BLE_HEADER_SIZE 16u
#define PANCHANG_BLE_RECORD_SIZE 16u
#define PANCHANG_BLE_TRAILER_SIZE 2u
#define PANCHANG_BLE_MAX_DAYS 60u
/* Bytes needed for an n-day payload. 30 days = 498 bytes. */
#define PANCHANG_BLE_PAYLOAD_SIZE(n) \
    (PANCHANG_BLE_HEADER_SIZE + (size_t)(n) * PANCHANG_BLE_RECORD_SIZE + PANCHANG_BLE_TRAILER_SIZE)

/* ------------------------------------------------------------- day engine */

/* Full panchang for the local civil date containing `ts`. */
int panchang_compute_day(const panchang_config_t *cfg, int64_t ts, panchang_day_t *out);

/* Tithi / nakshatra prevailing at an arbitrary instant, with the exact end
 * timestamp. This is what a complication timeline steps through. `ends_at`
 * may be NULL. Returns the index (1..30 / 1..27). */
uint8_t panchang_tithi_at(int64_t ts, int64_t *ends_at);
uint8_t panchang_nakshatra_at(int64_t ts, int64_t *ends_at);

/* Illuminated fraction of the Moon's disc, 0.0 (new) .. 1.0 (full). */
double panchang_moon_illumination(int64_t ts);
/* Phase octant (panchang_moon_phase_t) at an instant, from the elongation. */
uint8_t panchang_moon_phase_at(int64_t ts);
/* Phase octant at the middle of a tithi (1..30). Constant across the tithi,
 * so a timeline entry built per tithi can carry one icon. Purnima -> FULL,
 * Amavasya -> NEW, both Ashtamis -> the quarters. Out of range -> NEW. */
uint8_t panchang_moon_phase_for_tithi(uint8_t tithi_index);

/* Era years for a Gregorian year/month and the AMANTA lunar month in force.
 * Pure calendar arithmetic, exposed so firmware and bindings share one rule.
 * Any output pointer may be NULL. */
void panchang_samvat_years(int32_t gregorian_year, uint8_t gregorian_month, uint8_t amanta_masa_index,
                           int32_t *shaka, int32_t *vikram_chaitradi, int32_t *vikram_kartikadi);

/* ------------------------------------------------------------ serializers */

/* Compact JSON schedule for `days` consecutive local dates starting at the
 * date containing start_ts. NUL-terminated; *out_len excludes the NUL. */
int panchang_generate_schedule_json(const panchang_config_t *cfg, int64_t start_ts, uint8_t days,
                                    char *buf, size_t cap, size_t *out_len);

/* Binary schedule for RTOS watches: 16-byte header, 16 bytes/day, CRC-16. */
int panchang_pack_ble_binary(const panchang_config_t *cfg, int64_t start_ts, uint8_t days,
                             uint8_t *buf, size_t cap, size_t *out_len);

/* Reference decoder (the same ~40 lines an OEM firmware needs). */
int panchang_ble_unpack_header(const uint8_t *buf, size_t len, panchang_ble_header_t *out);
int panchang_ble_unpack_day(const uint8_t *buf, size_t len, uint8_t index, panchang_ble_day_t *out);
uint16_t panchang_crc16_ccitt(const uint8_t *data, size_t len);

/* ------------------------------------------------- astronomical primitives */

double panchang_unix_to_jd(int64_t ts);         /* Julian Day (UT)          */
double panchang_delta_t_seconds(double jd);     /* TT - UT                  */
double panchang_unix_to_jde(int64_t ts);        /* Julian Ephemeris Day     */
double panchang_julian_centuries(double jde);   /* T from J2000.0           */
double panchang_sun_longitude(int64_t ts);      /* apparent tropical, deg   */
double panchang_moon_longitude(int64_t ts);     /* apparent tropical, deg   */
double panchang_moon_latitude(int64_t ts);      /* ecliptic latitude, deg   */
double panchang_lahiri_ayanamsa(int64_t ts);    /* true ayanamsa, deg       */
double panchang_elongation(int64_t ts);         /* Moon - Sun, 0..360 deg   */

/* Sunrise / sunset (zenith 90.833 deg) for the local civil date containing ts. */
int panchang_sunrise_sunset(const panchang_config_t *cfg, int64_t ts, int64_t *sunrise_ts,
                            int64_t *sunset_ts);
/* First moonrise inside the local civil date; *moonrise_ts = 0 if none. */
int panchang_moonrise(const panchang_config_t *cfg, int64_t ts, int64_t *moonrise_ts);

/* ------------------------------------------------------------------- i18n */

/* Static UTF-8 strings; never NULL (out-of-range arguments return ""). */
const char *panchang_lang_code(panchang_lang_t lang);                         /* "en", "hi" .. */
const char *panchang_masa_name(panchang_lang_t lang, uint8_t masa_index);     /* 0..11 */
const char *panchang_paksha_name(panchang_lang_t lang, uint8_t paksha);       /* 0..1  */
const char *panchang_tithi_name(panchang_lang_t lang, uint8_t tithi_index);   /* 1..30 */
const char *panchang_nakshatra_name(panchang_lang_t lang, uint8_t nakshatra); /* 1..27 */
const char *panchang_moon_phase_name(uint8_t phase); /* English: "Waxing Gibbous" */

#ifdef __cplusplus
}
#endif

#endif /* PANCHANG_H */
