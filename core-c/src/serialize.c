/*
 * PanchangKit - schedule serializers: compact JSON and the OEM BLE binary.
 * SPDX-License-Identifier: MIT
 *
 * No stdio: numbers are formatted by hand so the object file stays tiny and
 * usable on bare-metal targets.
 */
#include "pk_internal.h"

/* ----------------------------------------------------------- text writer */

typedef struct {
    char *buf;
    size_t cap;
    size_t len;
    bool overflow;
} pk_writer_t;

static void w_char(pk_writer_t *w, char c)
{
    if (w->len + 1 < w->cap) { /* always keep room for the NUL */
        w->buf[w->len++] = c;
    } else {
        w->overflow = true;
    }
}

static void w_str(pk_writer_t *w, const char *s)
{
    while (*s != '\0') {
        w_char(w, *s++);
    }
}

static void w_uint_pad(pk_writer_t *w, uint64_t v, int min_digits)
{
    char tmp[20];
    int n = 0;
    do {
        tmp[n++] = (char)('0' + (int)(v % 10u));
        v /= 10u;
    } while (v != 0u);
    while (n < min_digits) {
        tmp[n++] = '0';
    }
    while (n > 0) {
        w_char(w, tmp[--n]);
    }
}

static void w_int(pk_writer_t *w, int64_t v)
{
    if (v < 0) {
        w_char(w, '-');
        w_uint_pad(w, (uint64_t)(-(v + 1)) + 1u, 1);
    } else {
        w_uint_pad(w, (uint64_t)v, 1);
    }
}

/* Fixed-point with 4 decimals (enough for ~11 m of latitude). */
static void w_fixed4(pk_writer_t *w, double v)
{
    int64_t scaled;
    if (v < 0.0) {
        w_char(w, '-');
        v = -v;
    }
    scaled = (int64_t)(v * 10000.0 + 0.5);
    w_uint_pad(w, (uint64_t)(scaled / 10000), 1);
    w_char(w, '.');
    w_uint_pad(w, (uint64_t)(scaled % 10000), 4);
}

/* Minutes from the record's local midnight, rounded, clamped to uint16. */
static uint16_t minutes_from(int64_t midnight_ts, int64_t ts)
{
    int64_t m;
    if (ts <= midnight_ts) {
        return 0;
    }
    m = (ts - midnight_ts + 30) / 60;
    return (uint16_t)(m > 65535 ? 65535 : m);
}

/* The nakshatra after the sunrise one, if it too ends before next sunrise. */
static uint16_t second_nakshatra_end(const panchang_day_t *day)
{
    if (day->next_nakshatra_ends_at < day->next_sunrise_ts) {
        return minutes_from(day->local_midnight_ts, day->next_nakshatra_ends_at);
    }
    return 0;
}

/* ------------------------------------------------------------------ JSON */

/*
 * {"v":1,"lat":28.6139,"lon":77.2090,"tz":19800,"trad":0,"start":"2025-01-01",
 *  "cols":"t,n,m,sr,ss,te,te2,ne,ne2,f","days":[[2,21,9,434,1055,1503,0,1392,0,0],...]}
 *
 * Column meanings match the BLE record one-to-one (see docs/OEM_BLE_SPEC.md):
 * tithi, nakshatra, masa, sunrise, sunset, tithi end, second tithi end,
 * nakshatra end, second nakshatra end (minutes from that day's local
 * midnight; the "second" columns are 0 unless that end precedes the next
 * sunrise), flags.
 */
int panchang_generate_schedule_json(const panchang_config_t *cfg, int64_t start_ts, uint8_t days,
                                    char *buf, size_t cap, size_t *out_len)
{
    pk_writer_t w;
    int64_t ld0;
    int32_t y;
    uint8_t mo, d, i;
    int rc = pk_check_config(cfg);

    if (rc != PANCHANG_OK) {
        return rc;
    }
    if (buf == NULL || cap == 0 || days == 0) {
        return PANCHANG_ERR_ARG;
    }
    w.buf = buf;
    w.cap = cap;
    w.len = 0;
    w.overflow = false;

    ld0 = pk_local_day(cfg, start_ts);
    pk_civil_from_days(ld0, &y, &mo, &d);

    w_str(&w, "{\"v\":1,\"lat\":");
    w_fixed4(&w, cfg->latitude_deg);
    w_str(&w, ",\"lon\":");
    w_fixed4(&w, cfg->longitude_deg);
    w_str(&w, ",\"tz\":");
    w_int(&w, cfg->utc_offset_sec);
    w_str(&w, ",\"trad\":");
    w_int(&w, (int64_t)cfg->tradition);
    w_str(&w, ",\"start\":\"");
    w_int(&w, y);
    w_char(&w, '-');
    w_uint_pad(&w, mo, 2);
    w_char(&w, '-');
    w_uint_pad(&w, d, 2);
    w_str(&w, "\",\"cols\":\"t,n,m,sr,ss,te,te2,ne,ne2,f\",\"days\":[");

    for (i = 0; i < days; i++) {
        panchang_day_t day;
        int64_t mid;
        rc = panchang_compute_day(cfg, (ld0 + i) * 86400 - (int64_t)cfg->utc_offset_sec, &day);
        if (rc != PANCHANG_OK) {
            return rc;
        }
        mid = day.local_midnight_ts;
        if (i != 0) {
            w_char(&w, ',');
        }
        w_char(&w, '[');
        w_int(&w, day.tithi_index);
        w_char(&w, ',');
        w_int(&w, day.nakshatra_index);
        w_char(&w, ',');
        w_int(&w, day.masa_index);
        w_char(&w, ',');
        w_int(&w, minutes_from(mid, day.sunrise_ts));
        w_char(&w, ',');
        w_int(&w, minutes_from(mid, day.sunset_ts));
        w_char(&w, ',');
        w_int(&w, minutes_from(mid, day.tithi_ends_at));
        w_char(&w, ',');
        w_int(&w, day.is_kshaya_tithi ? minutes_from(mid, day.next_tithi_ends_at) : 0);
        w_char(&w, ',');
        w_int(&w, minutes_from(mid, day.nakshatra_ends_at));
        w_char(&w, ',');
        w_int(&w, second_nakshatra_end(&day));
        w_char(&w, ',');
        w_int(&w, day.flags & 0xFFu);
        w_char(&w, ']');
        if (w.overflow) {
            return PANCHANG_ERR_BUFFER;
        }
    }
    w_str(&w, "]}");
    if (w.overflow) {
        return PANCHANG_ERR_BUFFER;
    }
    w.buf[w.len] = '\0';
    if (out_len != NULL) {
        *out_len = w.len;
    }
    return PANCHANG_OK;
}

/* ------------------------------------------------------------ BLE binary */

static void put_u16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)(v >> 8);
}

static void put_u32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static uint16_t get_u16(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t get_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static int16_t to_cdeg(double deg)
{
    double v = deg * 100.0;
    return (int16_t)(v < 0.0 ? v - 0.5 : v + 0.5);
}

/* CRC-16/CCITT-FALSE: poly 0x1021, init 0xFFFF, no reflection, no xor-out. */
uint16_t panchang_crc16_ccitt(const uint8_t *data, size_t len)
{
    uint16_t crc = 0xFFFFu;
    size_t i;
    int b;
    for (i = 0; i < len; i++) {
        crc = (uint16_t)(crc ^ ((uint16_t)data[i] << 8));
        for (b = 0; b < 8; b++) {
            uint32_t shifted = (uint32_t)crc << 1;
            if ((crc & 0x8000u) != 0u) {
                shifted ^= 0x1021u;
            }
            crc = (uint16_t)(shifted & 0xFFFFu);
        }
    }
    return crc;
}

int panchang_pack_ble_binary(const panchang_config_t *cfg, int64_t start_ts, uint8_t days,
                             uint8_t *buf, size_t cap, size_t *out_len)
{
    size_t need = PANCHANG_BLE_PAYLOAD_SIZE(days);
    int64_t ld0;
    uint8_t i;
    int rc = pk_check_config(cfg);

    if (rc != PANCHANG_OK) {
        return rc;
    }
    if (buf == NULL || days == 0 || days > PANCHANG_BLE_MAX_DAYS) {
        return PANCHANG_ERR_ARG;
    }
    if (cap < need) {
        return PANCHANG_ERR_BUFFER;
    }
    ld0 = pk_local_day(cfg, start_ts);
    if (ld0 < 0) {
        return PANCHANG_ERR_ARG;
    }

    buf[0] = PANCHANG_BLE_MAGIC0;
    buf[1] = PANCHANG_BLE_MAGIC1;
    buf[2] = PANCHANG_BLE_VERSION;
    buf[3] = days;
    put_u32(buf + 4, (uint32_t)ld0);
    put_u16(buf + 8, (uint16_t)(int16_t)(cfg->utc_offset_sec / 60));
    put_u16(buf + 10, (uint16_t)to_cdeg(cfg->latitude_deg));
    put_u16(buf + 12, (uint16_t)to_cdeg(cfg->longitude_deg));
    buf[14] = (uint8_t)(cfg->tradition == PANCHANG_PURNIMANTA ? 1u : 0u);
    buf[15] = PANCHANG_BLE_RECORD_SIZE;

    for (i = 0; i < days; i++) {
        panchang_day_t day;
        uint8_t *r = buf + PANCHANG_BLE_HEADER_SIZE + (size_t)i * PANCHANG_BLE_RECORD_SIZE;
        int64_t mid;
        rc = panchang_compute_day(cfg, (ld0 + i) * 86400 - (int64_t)cfg->utc_offset_sec, &day);
        if (rc != PANCHANG_OK) {
            return rc;
        }
        mid = day.local_midnight_ts;
        r[0] = (uint8_t)(((day.tithi_index - 1u) & 0x1Fu) | (uint8_t)(day.weekday << 5));
        r[1] = (uint8_t)((day.nakshatra_index - 1u) & 0x1Fu);
        r[2] = (uint8_t)(day.masa_index & 0x0Fu);
        r[3] = (uint8_t)(day.flags & 0xFFu);
        put_u16(r + 4, minutes_from(mid, day.sunrise_ts));
        put_u16(r + 6, minutes_from(mid, day.sunset_ts));
        put_u16(r + 8, minutes_from(mid, day.tithi_ends_at));
        put_u16(r + 10, day.is_kshaya_tithi ? minutes_from(mid, day.next_tithi_ends_at) : 0u);
        put_u16(r + 12, minutes_from(mid, day.nakshatra_ends_at));
        put_u16(r + 14, second_nakshatra_end(&day));
    }
    put_u16(buf + need - PANCHANG_BLE_TRAILER_SIZE,
            panchang_crc16_ccitt(buf, need - PANCHANG_BLE_TRAILER_SIZE));
    if (out_len != NULL) {
        *out_len = need;
    }
    return PANCHANG_OK;
}

int panchang_ble_unpack_header(const uint8_t *buf, size_t len, panchang_ble_header_t *out)
{
    size_t need;
    if (buf == NULL || out == NULL) {
        return PANCHANG_ERR_ARG;
    }
    if (len < PANCHANG_BLE_HEADER_SIZE + PANCHANG_BLE_TRAILER_SIZE ||
        buf[0] != PANCHANG_BLE_MAGIC0 || buf[1] != PANCHANG_BLE_MAGIC1 ||
        buf[2] != PANCHANG_BLE_VERSION || buf[15] < PANCHANG_BLE_RECORD_SIZE) {
        return PANCHANG_ERR_FORMAT;
    }
    need = PANCHANG_BLE_HEADER_SIZE + (size_t)buf[3] * buf[15] + PANCHANG_BLE_TRAILER_SIZE;
    if (len < need ||
        get_u16(buf + need - PANCHANG_BLE_TRAILER_SIZE) !=
            panchang_crc16_ccitt(buf, need - PANCHANG_BLE_TRAILER_SIZE)) {
        return PANCHANG_ERR_FORMAT;
    }
    out->version = buf[2];
    out->day_count = buf[3];
    out->start_day = get_u32(buf + 4);
    out->utc_offset_min = (int16_t)get_u16(buf + 8);
    out->latitude_cdeg = (int16_t)get_u16(buf + 10);
    out->longitude_cdeg = (int16_t)get_u16(buf + 12);
    out->tradition = (uint8_t)(buf[14] & 0x01u);
    out->record_size = buf[15];
    return PANCHANG_OK;
}

int panchang_ble_unpack_day(const uint8_t *buf, size_t len, uint8_t index, panchang_ble_day_t *out)
{
    panchang_ble_header_t h;
    const uint8_t *r;
    int rc;
    if (out == NULL) {
        return PANCHANG_ERR_ARG;
    }
    rc = panchang_ble_unpack_header(buf, len, &h);
    if (rc != PANCHANG_OK) {
        return rc;
    }
    if (index >= h.day_count) {
        return PANCHANG_ERR_ARG;
    }
    r = buf + PANCHANG_BLE_HEADER_SIZE + (size_t)index * h.record_size;
    out->tithi_index = (uint8_t)((r[0] & 0x1Fu) + 1u);
    out->weekday = (uint8_t)(r[0] >> 5);
    out->nakshatra_index = (uint8_t)((r[1] & 0x1Fu) + 1u);
    out->masa_index = (uint8_t)(r[2] & 0x0Fu);
    out->flags = r[3];
    out->sunrise_min = get_u16(r + 4);
    out->sunset_min = get_u16(r + 6);
    out->tithi_end_min = get_u16(r + 8);
    out->tithi2_end_min = get_u16(r + 10);
    out->nakshatra_end_min = get_u16(r + 12);
    out->nakshatra2_end_min = get_u16(r + 14);
    return PANCHANG_OK;
}
