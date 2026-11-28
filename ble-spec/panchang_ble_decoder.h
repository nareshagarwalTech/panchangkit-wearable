/*
 * PanchangKit OEM BLE payload - firmware-side reference decoder.
 * Copyright (c) 2026 Naresh Kumar Agarwal (nareshagarwalTech)
 * SPDX-License-Identifier: MIT
 *
 * Single header, C89-compatible apart from <stdint.h>. Integer-only: no float,
 * no libm, no heap, no globals. Needs nothing from core-c. Drop it into an
 * RTOS watch firmware next to the BLE characteristic handler.
 *
 *   #define PKBLE_IMPLEMENTATION      (in exactly one .c file)
 *   #include "panchang_ble_decoder.h"
 *
 * Wire format: docs/OEM_BLE_SPEC.md. RAM: the payload itself (498 bytes for
 * 30 days, may stay in flash) plus two pkble_day_t (36 bytes) on the stack.
 */
#ifndef PANCHANG_BLE_DECODER_H
#define PANCHANG_BLE_DECODER_H

#include <stddef.h>
#include <stdint.h>

#define PKBLE_OK 0
#define PKBLE_ERR_FORMAT (-1) /* bad magic / version / length / CRC          */
#define PKBLE_ERR_RANGE (-2)  /* requested instant is outside the payload    */

#define PKBLE_HEADER_SIZE 16u
#define PKBLE_MIN_RECORD_SIZE 16u

/* Flag bits (record byte 3). */
#define PKBLE_FLAG_EKADASHI 0x01u
#define PKBLE_FLAG_PRADOSH 0x02u
#define PKBLE_FLAG_SANKASHTI 0x04u
#define PKBLE_FLAG_PURNIMA 0x08u
#define PKBLE_FLAG_AMAVASYA 0x10u
#define PKBLE_FLAG_KSHAYA 0x20u
#define PKBLE_FLAG_VRIDDHI 0x40u
#define PKBLE_FLAG_ADHIKA 0x80u

typedef struct {
    uint8_t tithi;          /* 1..30 at sunrise                       */
    uint8_t nakshatra;      /* 1..27 at sunrise                       */
    uint8_t masa;           /* 0 = Chaitra .. 11 = Phalguna           */
    uint8_t weekday;        /* 0 = Sunday                             */
    uint8_t flags;
    uint16_t sunrise_min;   /* minutes after this day's local midnight */
    uint16_t sunset_min;
    uint16_t tithi_end_min; /* may exceed 1440 (ends next day)         */
    uint16_t tithi2_end_min;/* end of a kshaya tithi, else 0           */
    uint16_t nakshatra_end_min;
    uint16_t nakshatra2_end_min; /* second nakshatra end, else 0       */
} pkble_day_t;

/* What to draw right now. */
typedef struct {
    uint8_t tithi;            /* 1..30 prevailing now                             */
    uint8_t paksha;           /* 0 = Shukla, 1 = Krishna                          */
    uint8_t tithi_in_paksha;  /* 1..15                                            */
    uint8_t nakshatra;        /* 1..27 prevailing now                             */
    uint8_t masa;             /* 0..11                                            */
    uint8_t flags;            /* of the panchang day (sunrise to sunrise)         */
    uint8_t weekday;          /* of the panchang day                              */
    uint8_t in_rahu_kalam;    /* 1 while Rahu Kalam is running                    */
    uint8_t moon_phase;       /* 0 new, 1 waxing crescent, 2 first quarter,
                                 3 waxing gibbous, 4 full, 5 waning gibbous,
                                 6 last quarter, 7 waning crescent                */
    uint8_t moon_illum_pct;   /* lit part of the disc, 0..100, within about 6     */
    uint16_t tithi_ends_in_min;  /* minutes until the current tithi ends; 0xFFFF
                                    if that lies beyond what the payload knows   */
    uint16_t sunrise_min;     /* today's (civil date) sunrise / sunset            */
    uint16_t sunset_min;
    uint16_t rahu_start_min;  /* minutes after local midnight of the panchang day */
    uint16_t rahu_end_min;
    uint16_t shaka_samvat;    /* Shaka era year, turns over at Chaitra Shukla 1   */
    uint16_t vikram_samvat;   /* Vikram era, Chaitradi (North India) = Shaka + 135 */
    uint16_t vikram_samvat_kartikadi; /* Vikram era, Kartikadi (Gujarat)          */
} pkble_now_t;

/* Validates magic, version, length and CRC. Call once when the payload arrives. */
int pkble_validate(const uint8_t *p, size_t len);
uint8_t pkble_day_count(const uint8_t *p);
uint32_t pkble_start_day(const uint8_t *p); /* days since 1970-01-01, local */
int16_t pkble_utc_offset_min(const uint8_t *p);
/* Decodes record `index` (0-based). The payload must have passed pkble_validate. */
int pkble_day(const uint8_t *p, uint8_t index, pkble_day_t *out);
/*
 * Resolves the panchang for a wall-clock instant.
 *   local_day     days since 1970-01-01 of the local civil date (RTC date)
 *   minute_of_day 0..1439 local time
 * Valid from sunrise of the first record until midnight ending the last
 * record's date. Returns PKBLE_ERR_RANGE outside that window: show "sync needed".
 */
int pkble_now(const uint8_t *p, uint32_t local_day, uint16_t minute_of_day, pkble_now_t *out);
uint16_t pkble_crc16(const uint8_t *data, size_t len);

#ifdef PKBLE_IMPLEMENTATION

static uint16_t pkble__u16(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | (uint16_t)((uint16_t)p[1] << 8));
}

uint16_t pkble_crc16(const uint8_t *data, size_t len)
{
    uint16_t crc = 0xFFFFu;
    size_t i;
    int b;
    for (i = 0; i < len; i++) {
        crc = (uint16_t)(crc ^ (uint16_t)((uint16_t)data[i] << 8));
        for (b = 0; b < 8; b++) {
            if (crc & 0x8000u) {
                crc = (uint16_t)((uint16_t)(crc << 1) ^ 0x1021u);
            } else {
                crc = (uint16_t)(crc << 1);
            }
        }
    }
    return crc;
}

int pkble_validate(const uint8_t *p, size_t len)
{
    size_t need;
    if (p == NULL || len < PKBLE_HEADER_SIZE + 2u) {
        return PKBLE_ERR_FORMAT;
    }
    if (p[0] != 0x50u || p[1] != 0x4Bu || p[2] != 1u || p[3] == 0u || p[15] < PKBLE_MIN_RECORD_SIZE) {
        return PKBLE_ERR_FORMAT;
    }
    need = PKBLE_HEADER_SIZE + (size_t)p[3] * p[15] + 2u;
    if (len < need || pkble__u16(p + need - 2u) != pkble_crc16(p, need - 2u)) {
        return PKBLE_ERR_FORMAT;
    }
    return PKBLE_OK;
}

uint8_t pkble_day_count(const uint8_t *p)
{
    return p[3];
}

uint32_t pkble_start_day(const uint8_t *p)
{
    return (uint32_t)p[4] | ((uint32_t)p[5] << 8) | ((uint32_t)p[6] << 16) | ((uint32_t)p[7] << 24);
}

int16_t pkble_utc_offset_min(const uint8_t *p)
{
    return (int16_t)pkble__u16(p + 8);
}

int pkble_day(const uint8_t *p, uint8_t index, pkble_day_t *out)
{
    const uint8_t *r;
    if (index >= p[3]) {
        return PKBLE_ERR_RANGE;
    }
    /* Stride comes from the header so a future, longer record still decodes. */
    r = p + PKBLE_HEADER_SIZE + (size_t)index * p[15];
    out->tithi = (uint8_t)((r[0] & 0x1Fu) + 1u);
    out->weekday = (uint8_t)(r[0] >> 5);
    out->nakshatra = (uint8_t)((r[1] & 0x1Fu) + 1u);
    out->masa = (uint8_t)(r[2] & 0x0Fu);
    out->flags = r[3];
    out->sunrise_min = pkble__u16(r + 4);
    out->sunset_min = pkble__u16(r + 6);
    out->tithi_end_min = pkble__u16(r + 8);
    out->tithi2_end_min = pkble__u16(r + 10);
    out->nakshatra_end_min = pkble__u16(r + 12);
    out->nakshatra2_end_min = pkble__u16(r + 14);
    return PKBLE_OK;
}

int pkble_now(const uint8_t *p, uint32_t local_day, uint16_t minute_of_day, pkble_now_t *out)
{
    uint32_t start = pkble_start_day(p);
    uint32_t idx, rel, span;
    pkble_day_t civil, d;
    uint8_t steps = 0;

    if (local_day < start || local_day - start >= p[3] || minute_of_day >= 1440u) {
        return PKBLE_ERR_RANGE;
    }
    idx = local_day - start;
    (void)pkble_day(p, (uint8_t)idx, &civil);

    /* The panchang day runs sunrise to sunrise: before today's sunrise the
     * previous record is still the one in force. */
    rel = minute_of_day;
    if (minute_of_day < civil.sunrise_min) {
        if (idx == 0u) {
            return PKBLE_ERR_RANGE; /* before the first sunrise in the table */
        }
        idx -= 1u;
        rel += 1440u;
    }
    (void)pkble_day(p, (uint8_t)idx, &d);

    /* Tithi: at most two endings fit between one sunrise and the next. */
    if (rel >= d.tithi_end_min) {
        steps = 1;
        if (d.tithi2_end_min != 0u && rel >= d.tithi2_end_min) {
            steps = 2;
        }
    }
    out->tithi = (uint8_t)((d.tithi - 1u + steps) % 30u + 1u);
    /* Moon phase needs no stored field: a tithi is 12 degrees of Moon-Sun
     * elongation, so the middle of tithi t sits at (t - 0.5) * 12 degrees. */
    {
        static const uint8_t lit[15] = {0, 2, 7, 13, 21, 30, 40, 50, 60, 70, 79, 87, 93, 98, 100};
        uint16_t mid_x2 = (uint16_t)((2u * out->tithi - 1u) * 12u); /* elongation * 2 */
        out->moon_phase = (uint8_t)(((mid_x2 + 45u) / 90u) % 8u);
        out->moon_illum_pct = lit[out->tithi <= 15u ? out->tithi - 1u : 30u - out->tithi];
    }
    out->paksha = (uint8_t)(out->tithi > 15u ? 1u : 0u);
    out->tithi_in_paksha = (uint8_t)(out->tithi > 15u ? out->tithi - 15u : out->tithi);
    if (steps == 0) {
        out->tithi_ends_in_min = (uint16_t)(d.tithi_end_min - rel);
    } else if (steps == 1 && d.tithi2_end_min != 0u) {
        out->tithi_ends_in_min = (uint16_t)(d.tithi2_end_min - rel);
    } else {
        out->tithi_ends_in_min = 0xFFFFu; /* ends after the next sunrise: next record has it */
    }

    steps = 0;
    if (rel >= d.nakshatra_end_min) {
        steps = 1;
        if (d.nakshatra2_end_min != 0u && rel >= d.nakshatra2_end_min) {
            steps = 2;
        }
    }
    out->nakshatra = (uint8_t)((d.nakshatra - 1u + steps) % 27u + 1u);
    out->masa = d.masa;

    /* Era years from the RTC date and the lunar month; nothing is stored for
     * them. The rule needs the Amanta month: a Purnimanta table names the
     * dark fortnight one month ahead, except in an adhika month. */
    {
        /* Gregorian year and month of the panchang day (days since 1970). */
        uint32_t z = start + idx + 719468u;
        uint32_t era = z / 146097u;
        uint32_t doe = z - era * 146097u;
        uint32_t yoe = (doe - doe / 1460u + doe / 36524u - doe / 146096u) / 365u;
        uint32_t doy = doe - (365u * yoe + yoe / 4u - yoe / 100u);
        uint32_t mp = (5u * doy + 2u) / 153u;
        uint32_t month = mp < 10u ? mp + 3u : mp - 9u;
        uint32_t year = yoe + era * 400u + (month <= 2u ? 1u : 0u);
        uint8_t amanta = d.masa;
        uint8_t begun;
        if ((p[14] & 0x01u) && d.tithi > 15u && !(d.flags & PKBLE_FLAG_ADHIKA)) {
            amanta = (uint8_t)((d.masa + 11u) % 12u);
        }
        begun = (uint8_t)(month >= 5u || (month >= 3u && amanta <= 5u));
        out->shaka_samvat = (uint16_t)(year - (begun ? 78u : 79u));
        out->vikram_samvat = (uint16_t)(out->shaka_samvat + 135u);
        out->vikram_samvat_kartikadi = (uint16_t)(out->shaka_samvat + (amanta >= 7u ? 135u : 134u));
    }
    out->flags = d.flags;
    out->weekday = d.weekday;
    out->sunrise_min = civil.sunrise_min;
    out->sunset_min = civil.sunset_min;

    /* Rahu Kalam: eighth of the daytime chosen by weekday (Sun..Sat). */
    {
        static const uint8_t seg[7] = {7, 1, 6, 4, 5, 3, 2};
        span = (uint32_t)(d.sunset_min - d.sunrise_min);
        out->rahu_start_min = (uint16_t)(d.sunrise_min + span * seg[d.weekday % 7u] / 8u);
        out->rahu_end_min = (uint16_t)(d.sunrise_min + span * (seg[d.weekday % 7u] + 1u) / 8u);
        out->in_rahu_kalam = (uint8_t)((rel >= out->rahu_start_min && rel < out->rahu_end_min) ? 1u : 0u);
    }
    return PKBLE_OK;
}

#endif /* PKBLE_IMPLEMENTATION */
#endif /* PANCHANG_BLE_DECODER_H */
