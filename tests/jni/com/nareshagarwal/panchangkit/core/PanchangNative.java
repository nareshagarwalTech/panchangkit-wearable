package com.nareshagarwal.panchangkit.core;

/**
 * Desktop-JVM twin of android-wearos/core/.../PanchangNative.kt.
 *
 * Same fully-qualified name and the same native signatures, so the JNI symbols
 * exported by panchang_jni.c resolve identically. It exists only so the bridge
 * can be exercised on a plain JDK in CI without an Android emulator.
 */
public final class PanchangNative {
    private PanchangNative() {}

    public static native long[] nativeComputeDay(double lat, double lon, int utcOffsetSec, int tradition, long ts);
    public static native long[] nativeTithiAt(long ts);
    public static native long[] nativeNakshatraAt(long ts);
    public static native int nativeMoonPhaseForTithi(int tithi);
    public static native int nativeMoonPhaseAt(long ts);
    public static native double nativeMoonIllumination(long ts);
    public static native byte[] nativePackBle(double lat, double lon, int utcOffsetSec, int tradition, long startTs, int days);
    public static native String nativeScheduleJson(double lat, double lon, int utcOffsetSec, int tradition, long startTs, int days);
    public static native String nativeName(int kind, int lang, int index);
}
