/*
 * panchang-cli - print a day's panchang or export an offline schedule.
 * SPDX-License-Identifier: MIT
 *
 *   panchang-cli day  LAT LON UTC_OFFSET_MIN YYYY-MM-DD [amanta|purnimanta] [lang]
 *   panchang-cli json LAT LON UTC_OFFSET_MIN YYYY-MM-DD DAYS [amanta|purnimanta]
 *   panchang-cli ble  LAT LON UTC_OFFSET_MIN YYYY-MM-DD DAYS OUT.bin [amanta|purnimanta]
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "panchang.h"

static int64_t days_from_civil(int y, int m, int d)
{
    int64_t yy = y - (m <= 2);
    int64_t era = (yy >= 0 ? yy : yy - 399) / 400;
    int64_t yoe = yy - era * 400;
    int64_t doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    return era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
}

static const char *clock_str(int64_t ts, int32_t tz, int64_t midnight, char *buf)
{
    int64_t local = ts + tz;
    int64_t sod = ((local % 86400) + 86400) % 86400;
    sprintf(buf, "%02d:%02d%s", (int)(sod / 3600), (int)(sod / 60 % 60),
            ts >= midnight + 86400 ? " (+1)" : "");
    return buf;
}

static int usage(void)
{
    fprintf(stderr,
            "usage:\n"
            "  panchang-cli day  LAT LON UTC_OFFSET_MIN YYYY-MM-DD [amanta|purnimanta] [en|hi|gu|mr|te|ta|kn]\n"
            "  panchang-cli json LAT LON UTC_OFFSET_MIN YYYY-MM-DD DAYS [amanta|purnimanta]\n"
            "  panchang-cli ble  LAT LON UTC_OFFSET_MIN YYYY-MM-DD DAYS OUT.bin [amanta|purnimanta]\n");
    return 2;
}

int main(int argc, char **argv)
{
    panchang_config_t cfg;
    int y, m, d, days, rc;
    int64_t ts;

    if (argc < 6 || sscanf(argv[5], "%d-%d-%d", &y, &m, &d) != 3) {
        return usage();
    }
    cfg.latitude_deg = atof(argv[2]);
    cfg.longitude_deg = atof(argv[3]);
    cfg.utc_offset_sec = atoi(argv[4]) * 60;
    cfg.tradition = PANCHANG_AMANTA;
    ts = days_from_civil(y, m, d) * 86400 - cfg.utc_offset_sec + 43200;

    if (strcmp(argv[1], "day") == 0) {
        panchang_day_t p;
        panchang_lang_t lang = PANCHANG_LANG_EN;
        char b1[16], b2[16], b3[16], b4[16];
        int i;
        for (i = 6; i < argc; i++) {
            int l;
            if (strcmp(argv[i], "purnimanta") == 0) {
                cfg.tradition = PANCHANG_PURNIMANTA;
            }
            for (l = 0; l < PANCHANG_LANG_COUNT; l++) {
                if (strcmp(argv[i], panchang_lang_code((panchang_lang_t)l)) == 0) {
                    lang = (panchang_lang_t)l;
                }
            }
        }
        rc = panchang_compute_day(&cfg, ts, &p);
        if (rc != PANCHANG_OK) {
            fprintf(stderr, "panchang_compute_day failed: %d%s\n", rc,
                    rc == PANCHANG_ERR_POLAR ? " (no sunrise/sunset at this latitude on this date)" : "");
            return 1;
        }
        printf("%04d-%02d-%02d  lat %.4f lon %.4f  UTC%+.1f  %s\n", p.year, p.month, p.day, cfg.latitude_deg,
               cfg.longitude_deg, cfg.utc_offset_sec / 3600.0,
               cfg.tradition == PANCHANG_PURNIMANTA ? "purnimanta" : "amanta");
        printf("  Masa       %s%s\n", panchang_masa_name(lang, p.masa_index), p.is_adhika_masa ? " (Adhika)" : "");
        printf("  Samvat     Vikram %d (Kartikadi %d), Shaka %d\n", (int)p.vikram_samvat,
               (int)p.vikram_samvat_kartikadi, (int)p.shaka_samvat);
        printf("  Tithi      %s %s (%d)  until %s\n", panchang_paksha_name(lang, p.paksha),
               panchang_tithi_name(lang, p.tithi_index), p.tithi_index,
               clock_str(p.tithi_ends_at, cfg.utc_offset_sec, p.local_midnight_ts, b1));
        if (p.is_kshaya_tithi) {
            printf("  Kshaya     %s  until %s\n", panchang_tithi_name(lang, p.kshaya_tithi_index),
                   clock_str(p.next_tithi_ends_at, cfg.utc_offset_sec, p.local_midnight_ts, b1));
        }
        printf("  Nakshatra  %s (%d)  until %s\n", panchang_nakshatra_name(lang, p.nakshatra_index),
               p.nakshatra_index, clock_str(p.nakshatra_ends_at, cfg.utc_offset_sec, p.local_midnight_ts, b1));
        printf("  Sun        rise %s  set %s\n", clock_str(p.sunrise_ts, cfg.utc_offset_sec, p.local_midnight_ts, b1),
               clock_str(p.sunset_ts, cfg.utc_offset_sec, p.local_midnight_ts, b2));
        if (p.moonrise_ts != 0) {
            printf("  Moonrise   %s\n", clock_str(p.moonrise_ts, cfg.utc_offset_sec, p.local_midnight_ts, b3));
        }
        printf("  Moon       %s, %d%% lit\n", panchang_moon_phase_name(p.moon_phase), p.moon_illumination_pct);
        printf("  Rahu Kalam %s - %s\n", clock_str(p.rahu_start_ts, cfg.utc_offset_sec, p.local_midnight_ts, b3),
               clock_str(p.rahu_end_ts, cfg.utc_offset_sec, p.local_midnight_ts, b4));
        printf("  Tags      %s%s%s%s%s%s%s\n", (p.flags & PANCHANG_FLAG_EKADASHI) ? " Ekadashi" : "",
               (p.flags & PANCHANG_FLAG_PRADOSH) ? " Pradosh" : "",
               (p.flags & PANCHANG_FLAG_SANKASHTI) ? " Sankashti" : "",
               (p.flags & PANCHANG_FLAG_PURNIMA) ? " Purnima" : "",
               (p.flags & PANCHANG_FLAG_AMAVASYA) ? " Amavasya" : "",
               (p.flags & PANCHANG_FLAG_VRIDDHI) ? " Vriddhi" : "", (p.flags & 0x1F) == 0 && !p.is_vriddhi_tithi ? " -" : "");
        return 0;
    }

    if (argc < 7 || (days = atoi(argv[6])) < 1 || days > (int)PANCHANG_BLE_MAX_DAYS) {
        return usage();
    }
    if (strcmp(argv[1], "json") == 0) {
        static char buf[8192];
        size_t len = 0;
        if (argc > 7 && strcmp(argv[7], "purnimanta") == 0) {
            cfg.tradition = PANCHANG_PURNIMANTA;
        }
        rc = panchang_generate_schedule_json(&cfg, ts, (uint8_t)days, buf, sizeof buf, &len);
        if (rc != PANCHANG_OK) {
            fprintf(stderr, "panchang_generate_schedule_json failed: %d\n", rc);
            return 1;
        }
        puts(buf);
        return 0;
    }
    if (strcmp(argv[1], "ble") == 0 && argc >= 8) {
        static uint8_t buf[PANCHANG_BLE_PAYLOAD_SIZE(PANCHANG_BLE_MAX_DAYS)];
        size_t len = 0;
        FILE *f;
        if (argc > 8 && strcmp(argv[8], "purnimanta") == 0) {
            cfg.tradition = PANCHANG_PURNIMANTA;
        }
        rc = panchang_pack_ble_binary(&cfg, ts, (uint8_t)days, buf, sizeof buf, &len);
        if (rc != PANCHANG_OK) {
            fprintf(stderr, "panchang_pack_ble_binary failed: %d\n", rc);
            return 1;
        }
        f = fopen(argv[7], "wb");
        if (f == NULL || fwrite(buf, 1, len, f) != len || fclose(f) != 0) {
            fprintf(stderr, "cannot write %s\n", argv[7]);
            return 1;
        }
        printf("%s: %u bytes, %d days\n", argv[7], (unsigned)len, days);
        return 0;
    }
    return usage();
}
