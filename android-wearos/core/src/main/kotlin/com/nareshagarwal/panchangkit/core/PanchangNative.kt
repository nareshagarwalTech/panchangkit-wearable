package com.nareshagarwal.panchangkit.core

/**
 * Raw JNI surface of libpanchang_jni.so. Signatures are mirrored by
 * tests/jni/.../PanchangNative.java so the bridge can be tested on a desktop JVM;
 * change both together.
 */
internal object PanchangNative {
    init {
        System.loadLibrary("panchang_jni")
    }

    @JvmStatic external fun nativeComputeDay(lat: Double, lon: Double, utcOffsetSec: Int, tradition: Int, ts: Long): LongArray?
    @JvmStatic external fun nativeTithiAt(ts: Long): LongArray
    @JvmStatic external fun nativeNakshatraAt(ts: Long): LongArray
    @JvmStatic external fun nativeMoonPhaseForTithi(tithi: Int): Int
    @JvmStatic external fun nativeMoonPhaseAt(ts: Long): Int
    @JvmStatic external fun nativeMoonIllumination(ts: Long): Double
    @JvmStatic external fun nativePackBle(lat: Double, lon: Double, utcOffsetSec: Int, tradition: Int, startTs: Long, days: Int): ByteArray?
    @JvmStatic external fun nativeScheduleJson(lat: Double, lon: Double, utcOffsetSec: Int, tradition: Int, startTs: Long, days: Int): String?
    @JvmStatic external fun nativeName(kind: Int, lang: Int, index: Int): String
}
