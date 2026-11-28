import com.nareshagarwal.panchangkit.core.PanchangNative;

/** Host-side check that panchang_jni.c marshals correctly. Run via run_host_jni_test.sh. */
public final class JniSmokeTest {
    private static int failures = 0;

    private static void check(boolean ok, String what) {
        if (!ok) {
            failures++;
            System.out.println("  FAIL " + what);
        }
    }

    public static void main(String[] args) {
        System.load(args[0]);
        final double lat = 28.6139, lon = 77.2090;
        final int ist = 19800;

        // Holi 2025-03-14, New Delhi, 12:00 IST.
        long noon = 1741890600L + 43200L;
        long[] d = PanchangNative.nativeComputeDay(lat, lon, ist, 1, noon);
        check(d != null && d.length == 33, "computeDay returns 33 fields");
        check(d[0] == 2025 && d[1] == 3 && d[2] == 14 && d[3] == 5, "civil date + weekday");
        check(d[9] == 15 && d[10] == 0 && d[11] == 15, "Purnima, Shukla, 15th of paksha");
        check(Math.abs(d[5] - 1741914125L) <= 120, "sunrise within 2 min of reference");
        check(Math.abs(d[12] - 1741935281L) <= 120, "tithi end within 2 min of reference");
        check(d[19] == 11 && d[22] == 0, "Phalguna, not adhika");
        check((d[27] & 0x08) != 0, "PURNIMA flag");
        check(d[28] == 4 && d[29] >= 99, "full moon at sunrise: phase 4, >= 99% lit");
        check(d[30] == 1946 && d[31] == 2081 && d[32] == 2081, "Holi 2025: Shaka 1946, Vikram 2081");
        check(PanchangNative.nativeMoonPhaseForTithi(15) == 4 && PanchangNative.nativeMoonPhaseForTithi(30) == 0
              && PanchangNative.nativeMoonPhaseForTithi(8) == 2 && PanchangNative.nativeMoonPhaseForTithi(99) == 0,
              "tithi -> moon phase");
        check(PanchangNative.nativeMoonPhaseAt(1741935279L) == 4, "phase at the 2025-03-14 full moon");
        check(PanchangNative.nativeMoonIllumination(1741935279L) > 0.998, "illumination at full moon");

        long[] t = PanchangNative.nativeTithiAt(d[5] + 5);
        check(t.length == 2 && t[0] == d[9] && Math.abs(t[1] - d[12]) <= 1, "tithiAt agrees with computeDay");
        long[] n = PanchangNative.nativeNakshatraAt(d[5] + 5);
        check(n[0] == d[17] && Math.abs(n[1] - d[18]) <= 1, "nakshatraAt agrees with computeDay");

        byte[] ble = PanchangNative.nativePackBle(lat, lon, ist, 0, noon, 30);
        check(ble != null && ble.length == 498, "30-day BLE payload is 498 bytes");
        check(ble[0] == 'P' && ble[1] == 'K' && ble[2] == 1 && ble[3] == 30, "BLE header");
        check(PanchangNative.nativePackBle(lat, lon, ist, 0, noon, 0) == null, "0 days -> null");
        check(PanchangNative.nativePackBle(95.0, lon, ist, 0, noon, 30) == null, "bad latitude -> null");

        String json = PanchangNative.nativeScheduleJson(lat, lon, ist, 0, noon, 30);
        check(json != null && json.startsWith("{\"v\":1") && json.endsWith("]}") && json.length() < 2048,
              "30-day JSON under 2 KB");

        check("Ekadashi".equals(PanchangNative.nativeName(2, 0, 11)), "EN tithi name");
        check("पूर्णिमा".equals(PanchangNative.nativeName(2, 1, 15)),
              "HI Purnima survives NewStringUTF");
        check("ફાગણ".equals(PanchangNative.nativeName(0, 2, 11)), "GU Phagan");
        check(PanchangNative.nativeName(3, 0, 28).isEmpty() && PanchangNative.nativeName(9, 0, 1).isEmpty(),
              "out-of-range -> empty");
        check(PanchangNative.nativeComputeDay(78.22, 15.65, 3600, 0, 1750507200L) == null, "polar day -> null");

        System.out.println(failures == 0 ? "JNI bridge OK" : failures + " JNI failure(s)");
        System.exit(failures == 0 ? 0 : 1);
    }
}
