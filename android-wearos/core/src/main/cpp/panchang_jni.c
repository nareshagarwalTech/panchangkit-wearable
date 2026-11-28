/*
 * PanchangKit - JNI bridge for com.nareshagarwal.panchangkit.core.PanchangNative.
 * SPDX-License-Identifier: MIT
 *
 * The bridge is deliberately dumb: every call marshals primitives in and a
 * primitive array / String out, so there are no jfieldID caches to keep in
 * sync with Kotlin. Field order of the long[] is mirrored in PanchangEngine.kt.
 */
#include <jni.h>

#include "panchang.h"

#define PK_DAY_FIELDS 33

static panchang_config_t make_config(jdouble lat, jdouble lon, jint utc_offset_sec, jint tradition)
{
    panchang_config_t cfg;
    cfg.latitude_deg = lat;
    cfg.longitude_deg = lon;
    cfg.utc_offset_sec = utc_offset_sec;
    cfg.tradition = tradition == 1 ? PANCHANG_PURNIMANTA : PANCHANG_AMANTA;
    return cfg;
}

JNIEXPORT jlongArray JNICALL
Java_com_nareshagarwal_panchangkit_core_PanchangNative_nativeComputeDay(
    JNIEnv *env, jclass clazz, jdouble lat, jdouble lon, jint utc_offset_sec, jint tradition, jlong ts)
{
    panchang_config_t cfg = make_config(lat, lon, utc_offset_sec, tradition);
    panchang_day_t d;
    jlong v[PK_DAY_FIELDS];
    jlongArray out;
    (void)clazz;

    if (panchang_compute_day(&cfg, (int64_t)ts, &d) != PANCHANG_OK) {
        return NULL; /* Kotlin maps null to PanchangUnavailable (polar day, bad config) */
    }
    v[0] = d.year;
    v[1] = d.month;
    v[2] = d.day;
    v[3] = d.weekday;
    v[4] = d.local_midnight_ts;
    v[5] = d.sunrise_ts;
    v[6] = d.sunset_ts;
    v[7] = d.next_sunrise_ts;
    v[8] = d.moonrise_ts;
    v[9] = d.tithi_index;
    v[10] = d.paksha;
    v[11] = d.tithi_in_paksha;
    v[12] = d.tithi_ends_at;
    v[13] = d.next_tithi_index;
    v[14] = d.next_tithi_ends_at;
    v[15] = d.kshaya_tithi_index;
    v[16] = d.is_vriddhi_tithi ? 1 : 0;
    v[17] = d.nakshatra_index;
    v[18] = d.nakshatra_ends_at;
    v[19] = d.masa_index;
    v[20] = d.amanta_masa_index;
    v[21] = d.solar_rashi;
    v[22] = d.is_adhika_masa ? 1 : 0;
    v[23] = d.masa_start_new_moon_ts;
    v[24] = d.masa_end_new_moon_ts;
    v[25] = d.rahu_start_ts;
    v[26] = d.rahu_end_ts;
    v[27] = d.flags;
    v[28] = d.moon_phase;
    v[29] = d.moon_illumination_pct;
    v[30] = d.shaka_samvat;
    v[31] = d.vikram_samvat;
    v[32] = d.vikram_samvat_kartikadi;

    out = (*env)->NewLongArray(env, PK_DAY_FIELDS);
    if (out != NULL) {
        (*env)->SetLongArrayRegion(env, out, 0, PK_DAY_FIELDS, v);
    }
    return out;
}

static jlongArray pair(JNIEnv *env, jlong a, jlong b)
{
    jlong v[2];
    jlongArray out = (*env)->NewLongArray(env, 2);
    v[0] = a;
    v[1] = b;
    if (out != NULL) {
        (*env)->SetLongArrayRegion(env, out, 0, 2, v);
    }
    return out;
}

JNIEXPORT jlongArray JNICALL
Java_com_nareshagarwal_panchangkit_core_PanchangNative_nativeTithiAt(JNIEnv *env, jclass clazz, jlong ts)
{
    int64_t ends = 0;
    uint8_t idx = panchang_tithi_at((int64_t)ts, &ends);
    (void)clazz;
    return pair(env, idx, (jlong)ends);
}

JNIEXPORT jlongArray JNICALL
Java_com_nareshagarwal_panchangkit_core_PanchangNative_nativeNakshatraAt(JNIEnv *env, jclass clazz, jlong ts)
{
    int64_t ends = 0;
    uint8_t idx = panchang_nakshatra_at((int64_t)ts, &ends);
    (void)clazz;
    return pair(env, idx, (jlong)ends);
}

JNIEXPORT jint JNICALL
Java_com_nareshagarwal_panchangkit_core_PanchangNative_nativeMoonPhaseForTithi(JNIEnv *env, jclass clazz,
                                                                                jint tithi)
{
    (void)env;
    (void)clazz;
    return (tithi >= 1 && tithi <= 30) ? (jint)panchang_moon_phase_for_tithi((uint8_t)tithi) : 0;
}

JNIEXPORT jint JNICALL
Java_com_nareshagarwal_panchangkit_core_PanchangNative_nativeMoonPhaseAt(JNIEnv *env, jclass clazz, jlong ts)
{
    (void)env;
    (void)clazz;
    return (jint)panchang_moon_phase_at((int64_t)ts);
}

JNIEXPORT jdouble JNICALL
Java_com_nareshagarwal_panchangkit_core_PanchangNative_nativeMoonIllumination(JNIEnv *env, jclass clazz,
                                                                               jlong ts)
{
    (void)env;
    (void)clazz;
    return (jdouble)panchang_moon_illumination((int64_t)ts);
}

JNIEXPORT jbyteArray JNICALL
Java_com_nareshagarwal_panchangkit_core_PanchangNative_nativePackBle(
    JNIEnv *env, jclass clazz, jdouble lat, jdouble lon, jint utc_offset_sec, jint tradition,
    jlong start_ts, jint days)
{
    panchang_config_t cfg = make_config(lat, lon, utc_offset_sec, tradition);
    uint8_t buf[PANCHANG_BLE_PAYLOAD_SIZE(PANCHANG_BLE_MAX_DAYS)];
    size_t len = 0;
    jbyteArray out;
    (void)clazz;

    if (days < 1 || days > (jint)PANCHANG_BLE_MAX_DAYS ||
        panchang_pack_ble_binary(&cfg, (int64_t)start_ts, (uint8_t)days, buf, sizeof buf, &len) !=
            PANCHANG_OK) {
        return NULL;
    }
    out = (*env)->NewByteArray(env, (jsize)len);
    if (out != NULL) {
        (*env)->SetByteArrayRegion(env, out, 0, (jsize)len, (const jbyte *)buf);
    }
    return out;
}

JNIEXPORT jstring JNICALL
Java_com_nareshagarwal_panchangkit_core_PanchangNative_nativeScheduleJson(
    JNIEnv *env, jclass clazz, jdouble lat, jdouble lon, jint utc_offset_sec, jint tradition,
    jlong start_ts, jint days)
{
    panchang_config_t cfg = make_config(lat, lon, utc_offset_sec, tradition);
    char buf[4096]; /* 60 days of JSON is ~2.1 KB */
    size_t len = 0;
    (void)clazz;

    if (days < 1 || days > (jint)PANCHANG_BLE_MAX_DAYS ||
        panchang_generate_schedule_json(&cfg, (int64_t)start_ts, (uint8_t)days, buf, sizeof buf, &len) !=
            PANCHANG_OK) {
        return NULL;
    }
    return (*env)->NewStringUTF(env, buf); /* pure ASCII */
}

/* kind: 0 = masa (0..11), 1 = paksha (0..1), 2 = tithi (1..30), 3 = nakshatra (1..27).
 * All table strings are BMP-only, so standard UTF-8 == JNI modified UTF-8. */
JNIEXPORT jstring JNICALL
Java_com_nareshagarwal_panchangkit_core_PanchangNative_nativeName(JNIEnv *env, jclass clazz, jint kind,
                                                                   jint lang, jint index)
{
    const char *s = "";
    panchang_lang_t l = (panchang_lang_t)lang;
    (void)clazz;
    if (index >= 0 && index <= 255) {
        switch (kind) {
        case 0: s = panchang_masa_name(l, (uint8_t)index); break;
        case 1: s = panchang_paksha_name(l, (uint8_t)index); break;
        case 2: s = panchang_tithi_name(l, (uint8_t)index); break;
        case 3: s = panchang_nakshatra_name(l, (uint8_t)index); break;
        default: break;
        }
    }
    return (*env)->NewStringUTF(env, s);
}
