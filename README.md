# PanchangKit

A Hindu Panchang (lunar calendar) engine that runs entirely on the device, with watch-face
complications for Apple Watch and Wear OS and a compact offline table for RTOS watches.
No server, no network permission, no account.

- **`core-c`**: a C99 library with no dependencies beyond `libm`. Sunrise, tithi, paksha,
  nakshatra, lunar month with adhika masa, Vikram and Shaka Samvat years, moon phase and
  illumination, vrat tags and Rahu Kalam, plus names in seven languages.
- **`ios-watchos`**: Swift bridge, SwiftUI companion app, WidgetKit complications.
- **`android-wearos`**: Kotlin/JNI bridge, Compose companion app, Wear OS complication source,
  Watch Face Format face.
- **`ble-spec`**: a 498-byte, 30-day binary table and a single-header decoder for watches that
  cannot run an ephemeris.

![Wear OS watch face, interactive and ambient](docs/images/wearos-watchface.png)

![watchOS complication families](docs/images/watchos-complications.png)

*Layout mock-ups rendered from the face and complication specs, using real engine output for
Mumbai on 2025-07-06. They are not device screenshots.*

## Status

What has been built and run, and what has only been written:

| Part | State |
| :--- | :--- |
| `core-c` | Builds with `-std=c99 -pedantic -Wall -Wextra -Werror` (GCC 13). 93,588 test checks pass, also under ASan + UBSan and through CMake/CTest |
| Accuracy | Within 10 s of Swiss Ephemeris on the 20 benchmark days; within 21 s across 4,000 random instants 2000–2050 (tables below) |
| JNI bridge | Compiled and exercised on a desktop JVM (`tests/jni`) |
| Kotlin engine wrapper (`android-wearos/core`) | Compiles with `kotlinc -Werror` and passes `tests/kotlin-host` against the real native library |
| Firmware decoder (`ble-spec`) | Clean under `-std=c89 -pedantic`; agrees with the engine at 12,237 sampled instants |
| Android `mobile`, `wear`, `watchface` modules | **Written, not compiled.** No Android SDK was available where this was developed |
| Watch Face Format XML | Well-formed; every element, attribute and enum value checked against Google's published XSD files. **Not run through Google's validator or on a watch** |
| Swift package (`PanchangKit`: C bridge, models) | Compiles and passes `swift test` on macOS in CI |
| iOS and watchOS apps, WidgetKit extension | **Written, not compiled.** CI builds only the Swift package, not the app targets |
| Comparison with drikpanchang.com | **Not done.** See "What the benchmark is measured against" |

## Architecture

```mermaid
flowchart TB
    subgraph core["core-c  (C99, libm only)"]
        time["astro_time.c<br/>Unix → JD → JDE → T, ΔT"]
        solar["solar.c<br/>VSOP87 Sun, nutation,<br/>sunrise / sunset"]
        lunar["lunar.c<br/>ELP-2000/82 Moon (60+60 terms),<br/>Lahiri ayanamsa, moonrise"]
        panchang["panchang.c<br/>tithi · nakshatra · masa · moon phase · vrat<br/>bisection root-finders"]
        i18n["i18n_tables.c<br/>EN HI GU MR TE TA KN"]
        ser["serialize.c<br/>JSON + BLE binary"]
        time --> solar --> panchang
        time --> lunar --> panchang
        panchang --> ser
    end

    subgraph apple["ios-watchos"]
        swift["PanchangKit (Swift)<br/>PanchangEngine"]
        iosapp["iOS app<br/>SwiftUI settings"]
        watchapp["watchOS app"]
        widgets["WidgetKit complications<br/>inline · rectangular · circular · corner"]
        swift --> iosapp
        swift --> watchapp
        swift --> widgets
        iosapp -- "WatchConnectivity<br/>application context" --> watchapp
        watchapp -- "App Group" --> widgets
    end

    subgraph android["android-wearos"]
        jni[":core<br/>panchang_jni.c + PanchangEngine.kt"]
        mobile[":mobile<br/>Compose settings"]
        wear[":wear<br/>complication data source"]
        wff[":watchface<br/>Watch Face Format XML"]
        jni --> mobile
        jni --> wear
        mobile -- "Wearable DataClient" --> wear
        wear -- "SHORT_TEXT · LONG_TEXT · RANGED_VALUE" --> wff
    end

    subgraph oem["RTOS watch"]
        dec["panchang_ble_decoder.h<br/>integer-only lookup"]
    end

    core --> swift
    core --> jni
    ser -- "498-byte table over BLE" --> dec
```

How a complication stays correct without waking up:

```mermaid
sequenceDiagram
    participant Phone as Phone app
    participant Watch as Watch (app / data source)
    participant Engine as core-c
    participant Face as Watch face

    Phone->>Watch: place, tradition, language (once, and on change)
    Face->>Watch: request timeline
    Watch->>Engine: tithi at now, then at each end + 1 s
    Engine-->>Watch: spans [start, end) with exact end instants
    Watch-->>Face: timeline of entries, one per span
    Note over Face: entries switch by themselves at the transition second.<br/>No polling, no network, nothing to wake in ambient mode
    Face->>Watch: next request when the timeline runs low
```

## Repository layout

```
core-c/            C99 engine: include/panchang.h, src/*.c, CMakeLists.txt
tests/             test_panchang.c, reference_data.h (frozen Swiss Ephemeris values),
                   tools/ (reference generator, wide sweep), jni/, kotlin-host/
tools/             panchang-cli
ble-spec/          firmware decoder header, sample payloads
docs/              OEM_BLE_SPEC.md, PRIVACY.md, images, store/ (icon artwork, store notes)
ios-watchos/       Swift sources, XcodeGen project.yml
android-wearos/    Gradle project: core, mobile, wear, watchface
Package.swift      SwiftPM manifest (at the root so it can compile core-c from source)
Makefile           make / make test / make cli / make samples
```

## Build and test

Requirements for the core: a C99 compiler and `make`. Nothing else.

```bash
make test
```

That builds `build/libpanchang.a` with `-std=c99 -pedantic -Wall -Wextra -Werror` and runs the
suite. The same through CMake:

```bash
cmake -S core-c -B build/cmake && cmake --build build/cmake && ctest --test-dir build/cmake
```

Try it from the command line:

```bash
make cli
```

```bash
./build/panchang-cli day 28.6139 77.2090 330 2025-10-21 purnimanta hi
```

```
2025-10-21  lat 28.6139 lon 77.2090  UTC+5.5  purnimanta
  Masa       कार्तिक
  Samvat     Vikram 2082 (Kartikadi 2081), Shaka 1947
  Tithi      कृष्ण अमावस्या (30)  until 17:55
  Nakshatra  चित्रा (14)  until 22:59
  Sun        rise 06:25  set 17:45
  Moonrise   06:06
  Moon       New Moon, 0% lit
  Rahu Kalam 14:55 - 16:20
  Tags       Amavasya
```

Arguments are latitude, longitude (east positive), UTC offset in minutes, date, then optionally
the tradition and a language code.

### Using the library

```c
#include "panchang.h"

panchang_config_t cfg = { 19.0760, 72.8777, 19800, PANCHANG_AMANTA };   /* Mumbai, IST */
panchang_day_t day;

if (panchang_compute_day(&cfg, unix_now, &day) == PANCHANG_OK) {
    printf("%s %s, %s\n",
           panchang_paksha_name(PANCHANG_LANG_EN, day.paksha),
           panchang_tithi_name(PANCHANG_LANG_EN, day.tithi_index),
           panchang_masa_name(PANCHANG_LANG_EN, day.masa_index));
    /* day.tithi_ends_at, day.sunrise_ts, day.rahu_start_ts ... are Unix UTC seconds */
    /* day.year / month / day: the Gregorian (solar calendar) date, e.g. 2025-07-06   */
    /* day.moon_phase, day.moon_illumination_pct: phase octant and % lit at sunrise   */
    /* day.vikram_samvat, day.vikram_samvat_kartikadi, day.shaka_samvat: era years    */
}

int64_t ends_at;
uint8_t tithi_now = panchang_tithi_at(unix_now, &ends_at);   /* for complication timelines */
uint8_t phase     = panchang_moon_phase_for_tithi(tithi_now); /* PANCHANG_MOON_WAXING_GIBBOUS ... */
double  lit       = panchang_moon_illumination(unix_now);     /* 0.0 new .. 1.0 full */
```

Every function is re-entrant: no heap, no globals, no stdio. `panchang_compute_day()` returns
`PANCHANG_ERR_POLAR` where the Sun does not rise or set on that date.

Code size on x86-64 with `-O2`: about 25 KB of text for the engine plus 11 KB for the seven-language
string tables. `sizeof(panchang_day_t)` is 192 bytes. Cortex-M sizes have not been measured.

### iOS and watchOS

Requires macOS with Xcode 15 or later (iOS 17, watchOS 10).

```bash
swift test
```

```bash
brew install xcodegen && cd ios-watchos && xcodegen generate && open PanchangKit.xcodeproj
```

Set your development team in `project.yml`, and register the App Group
`group.com.nareshagarwal.panchangkit` for the watch app and the widget extension. The Swift
package compiles `core-c` from source for each platform; `ios-watchos/scripts/build_xcframework.sh`
is there only for consumers who want a prebuilt `PanchangCore.xcframework`.

### Android and Wear OS

Requires Android Studio with SDK 35 and NDK 27. The `android-wearos` folder has no Gradle
wrapper committed; open it in Android Studio or run `gradle wrapper` once.

```bash
cd android-wearos && gradle :mobile:assembleDebug :wear:assembleDebug :watchface:assembleDebug
```

- `:mobile` and `:wear` share the application id `com.nareshagarwal.panchangkit`, which the
  Wearable Data Layer requires for phone-to-watch sync.
- `:watchface` is resource-only (`hasCode="false"`), Watch Face Format version 1, so it installs
  on Wear OS 4 and later. Its three slots default to the PanchangKit complication source.

The bridge can be checked without an emulator:

```bash
tests/jni/run_host_jni_test.sh
```

```bash
gradle -p tests/kotlin-host run
```

The second command compiles `android-wearos/core`'s Kotlin on a plain JVM and runs it against the
library the first one built. During development Maven Central was rate-limiting, so that check
was run with `kotlinc` directly on the same sources; the Gradle build file itself is untested.

## Accuracy

### What the benchmark is measured against

The brief asked for ±2 minutes against Drik Panchang. drikpanchang.com could not be reached
from the development environment, so that comparison has **not** been made. The reference
is Swiss Ephemeris 2.10 (Moshier mode) with Lahiri ayanamsa, the library Drik Panchang is
generally understood to compute with. `tests/tools/gen_reference.py` derives sunrise, tithi,
nakshatra, new moons and vrat flags from Swiss Ephemeris with its own code (nothing shared with
`core-c`) and freezes them into `tests/reference_data.h`, so CI needs no Python.

Two known syzygies give an independent anchor: the new moon of the 2024-04-08 solar eclipse
(18:20:47 UTC) is reproduced to +9 s and the full moon of the 2025-03-14 lunar eclipse
(06:54:39 UTC) to −5 s.

Before publishing accuracy claims against Drik Panchang, spot-check a handful of the rows below
against the site by hand. Published times there are rounded to the minute and may use a
different refraction or rounding convention.

### 20 benchmark days

Δ is PanchangKit minus the reference, in seconds. Acceptance window: ±120 s. Times are local;
an end time earlier than sunrise falls on the following day.

| City | Date | Sunrise | Δ s | Tithi at sunrise | Ends | Δ s | Nakshatra ends | Δ s |
| :--- | :--- | :--- | ---: | :--- | :--- | ---: | :--- | ---: |
| New Delhi | 2025-01-01 | 07:13:57 | -1 | Shukla Dwitiya | 02:24:37 | +0 | 23:46:15 | -2 |
| New Delhi | 2025-03-14 | 06:32:03 | -2 | Purnima (Holi) | 12:24:34 | -7 | 08:54:16 | -3 |
| New Delhi | 2025-10-21 | 06:25:40 | -2 | Amavasya (Diwali) | 17:55:12 | +2 | 22:59:00 | +4 |
| New Delhi | 2023-08-10 | 05:47:23 | -4 | Krishna Dashami, Adhika Shravana | 05:06:46 | -10 | 04:00:58 | -7 |
| New Delhi | 2026-05-20 | 05:27:53 | -4 | Shukla Chaturthi, Adhika Jyeshtha | 11:07:18 | +3 | 06:12:08 | +6 |
| New Delhi | 2025-03-17 | 06:28:37 | -2 | Krishna Tritiya, Sankashti | 19:33:38 | +4 | 14:47:15 | +3 |
| Mumbai | 2025-07-06 | 06:06:09 | -4 | Shukla Ekadashi | 21:15:33 | -1 | 22:41:59 | -1 |
| Mumbai | 2025-08-27 | 06:22:29 | -3 | Shukla Chaturthi (Ganesh Chaturthi) | 15:44:57 | +3 | 08:43:47 | +1 |
| Mumbai | 2025-06-21 | 06:01:51 | -4 | Krishna Dashami, Ekadashi kshaya | 07:19:18 | +1 | 19:50:28 | +2 |
| Mumbai | 2025-04-10 | 06:25:09 | -3 | Shukla Trayodashi, Pradosh | 01:01:05 | -4 | 12:24:38 | -3 |
| Mumbai | 2030-06-15 | 06:00:47 | -4 | Purnima | 00:10:59 | -2 | 23:29:53 | -3 |
| Chennai | 2025-04-14 | 05:56:54 | -3 | Krishna Pratipada, vriddhi | 08:25:37 | +6 | 00:13:46 | +4 |
| Chennai | 2025-11-05 | 06:03:55 | -2 | Purnima | 18:49:24 | +3 | 09:40:29 | +3 |
| Chennai | 2025-06-08 | 05:41:44 | -3 | Shukla Dwadashi, vriddhi, Pradosh | 07:18:22 | -6 | 12:42:02 | -4 |
| Chennai | 2024-06-21 | 05:43:51 | -4 | Shukla Chaturdashi | 07:32:13 | -2 | 18:18:47 | -2 |
| Chennai | 2040-01-15 | 06:35:01 | -1 | Shukla Dwitiya | 02:03:36 | +1 | 23:32:33 | +0 |
| Houston | 2025-02-26 | 06:50:00 | -2 | Krishna Chaturdashi | 21:25:18 | +10 | 04:13:52 | +8 |
| Houston | 2025-05-24 | 06:23:46 | -4 | Krishna Dwadashi, kshaya, Pradosh | 08:50:47 | +3 | 00:42:30 | +0 |
| Houston | 2025-12-21 | 07:12:47 | -2 | Shukla Dwitiya | 23:22:16 | -1 | 16:06:08 | -3 |
| Houston | 2026-06-01 | 06:21:22 | -4 | Krishna Dwitiya, Adhika Jyeshtha | 08:31:40 | +2 | 08:38:52 | +6 |

Worst case across the set: sunrise 4 s, sunset 4 s, tithi end 10 s, nakshatra end 8 s, new moon
17 s, moonrise 2 s. Tithi, nakshatra, month in both traditions, adhika flag and all eight day
flags match the reference on every row.

### Wide sweep, 2000–2050

`tests/tools/validate_wide.py` over 4,000 random instants and 1,000 random city-days, against the
same reference. Not part of CI.

| Quantity | Samples | Mean | RMS | 99th pct | Max |
| :--- | ---: | ---: | ---: | ---: | ---: |
| Sun longitude (arcsec) | 4000 | -0.04 | 0.50 | 1.36 | 1.94 |
| Moon longitude (arcsec) | 4000 | -0.64 | 2.79 | 7.63 | 11.78 |
| Moon latitude (arcsec) | 4000 | +0.01 | 0.86 | 2.15 | 3.21 |
| Lahiri ayanamsa (arcsec) | 4000 | -0.00 | 0.12 | 0.27 | 0.34 |
| Tithi end (s) | 3999 | +1.09 | 5.51 | 14.52 | 20.81 |
| Nakshatra end (s) | 4000 | +1.05 | 5.01 | 13.03 | 19.15 |
| Sunrise (s) | 1000 | -2.72 | 2.89 | 4.71 | 4.84 |
| Sunset (s) | 1000 | +2.30 | 2.48 | 4.17 | 4.43 |
| Moonrise (s) | 964 | -1.86 | 1.90 | 2.66 | 2.92 |

Moon illumination was compared separately over 3,000 random instants: it stays within 0.01
percentage points of Swiss Ephemeris.

The brief's target for lunar longitude was under 10 arcseconds. The 60-term series meets that
at the 99th percentile (7.6″) but not at the extreme: the largest error seen was 11.8″, which is
about 21 seconds of tithi time.

### What the test suite covers

| Section | Checks |
| :--- | :--- |
| Textbook answers | Meeus worked examples for the Moon (47.a), Sun (25.a/b), nutation (22.a) and illuminated fraction (48.a); epoch identities; ΔT; the Lahiri anchor |
| Syzygies | Two eclipse new/full moons with published instants; illumination and phase at new, full and both quarters of March 2025 |
| Benchmarks | The 20 days above, every field, both traditions |
| Calendar facts | Holi, Diwali, Ganesh Chaturthi, Ashadhi Ekadashi and Ram Navami 2025; Adhika Shravana 2023 and Adhika Jyeshtha 2026 including the days either side; tithi-to-phase mapping; the Gregorian year across a local New Year; Shaka and Vikram years either side of Gudi Padwa 2025 and 2026 and the Gujarati new year 2025; Rahu Kalam by weekday |
| Invariants | 800 consecutive days: tithi never skips more than one, kshaya and vriddhi flags agree with the day-to-day step, new moons bracket every sunrise, exactly one adhika month in 2025–26, era years step only on Chaitra or Kartika Shukla 1 |
| Serializers | 30-day BLE payload is 498 bytes and JSON 1,128 bytes (budget 2,048); round-trip of every field; CRC catches a flipped bit |
| Firmware decoder | `ble-spec/panchang_ble_decoder.h` against the engine every 7 minutes over two 30-day tables, including its moon phase, illumination and era years |
| i18n | Every string in all seven languages is present and valid UTF-8 |
| Errors | NULL arguments, out-of-range latitude, polar day |

## Astronomical method

| Step | Method |
| :--- | :--- |
| Time | Unix UTC → Julian Day → Julian Ephemeris Day (JD + ΔT) → centuries from J2000 |
| ΔT | Cubic fit for 2000–2050, residual under 1 s |
| Sun | L₀, M, e and equation of center (Meeus ch. 25 / NOAA) for the radius vector and equation of time; true longitude from VSOP87 truncated to 45 terms; apparent = true + aberration + nutation |
| Sunrise, sunset | Hour-angle iteration at zenith 90.833°, declination and equation of time re-evaluated at the event, five passes |
| Moon | Meeus ch. 47 abridgement of ELP-2000/82: 60 longitude and distance terms, 60 latitude terms, plus the Venus, Jupiter and flattening corrections |
| Moonrise | Sign change of altitude − (0.7275 π − 34′), then bisection |
| Moon phase | Eight 45° octants of the elongation, centred on new, first quarter, full and last quarter. For a timeline entry the octant is taken at mid-tithi, so Purnima is always Full and Amavasya always New |
| Illumination | Meeus ch. 48: k = (1 + cos i) / 2 from the geocentric elongation and the Sun and Moon distances |
| Era years | Shaka = Gregorian − 78 from Chaitra Shukla 1 (−79 before it). Vikram (Chaitradi) = Shaka + 135. Vikram (Kartikadi) = Shaka + 135 from Kartika Shukla 1, otherwise + 134 |
| Solar date | Proleptic Gregorian year, month and day of the local civil date (`ts + utc_offset`) |
| Ayanamsa | Lahiri, true value 23°51′11.76″ at J2000.0, IAU 1976 precession |
| Tithi | ⌊(λ☾ − λ☉) / 12°⌋ + 1. End found by 14 bisections of a 30-hour bracket plus one secant step |
| Nakshatra | ⌊sidereal λ☾ / 13°20′⌋ + 1, same solver |
| Masa | New moons either side of sunrise by bisection; sidereal solar rashi at each. Month index = rashi at the opening new moon + 1; equal rashis mean adhika |
| Kshaya, vriddhi | Two tithi endings inside one sunrise-to-sunrise day; one tithi at two consecutive sunrises |
| Rahu Kalam | Daytime in eight parts; Sunday to Saturday take parts 8, 2, 7, 5, 6, 4, 3 |

### Where the implementation departs from the brief, and why

1. **Sun longitude uses VSOP87 instead of L₀ + C alone.** Measured against Swiss Ephemeris the
   plain equation-of-center Sun was off by up to 35″ in 2000–2050, around a minute of tithi time
   on its own. The truncated VSOP87 series brings that under 2″. L₀, M and C are still computed
   and exposed.
2. **ΔT is a new cubic, not the Espenak–Meeus parabola.** That parabola now reads about 5 s
   high and would be about 15 s high by 2045, which shifts the Moon by 3–8″. The cubic is fitted
   to observed values through 2025 and to Swiss Ephemeris' extrapolation after that. Future ΔT
   is a forecast in any model.
3. **The Lahiri anchor of 23°51′11.76″ is treated as the true ayanamsa.** That figure includes
   nutation (−13.8″ at J2000.0). The engine stores the corresponding mean value, 23.857092°, and
   adds nutation back; the test suite checks the true value at J2000.0 against the brief's figure.
4. **Purnimanta has one exception to "+1 in Krishna Paksha".** An adhika month sits whole between
   the two halves of the regular month of the same name, so its dark fortnight keeps that name.
   Without this, 2–16 August 2023 would be labelled Adhika Bhadrapada instead of Adhika Shravana.
5. **Tithi names: 16 strings, not 15.** The fifteenth tithi is Purnima in one fortnight and
   Amavasya in the other.
6. **The Wear OS source is `SuspendingTimelineComplicationDataSourceService`.** It is the
   timeline sibling of the class named in the brief. A plain data source can only answer "now"
   and must be polled; the timeline form hands the face three days of spans that switch at the
   exact second.
7. **The watch face targets Watch Face Format 1, not 2.** Wear OS 4 only runs version 1, and
   this face needs nothing from version 2.
8. **The BLE record is 16 bytes, not the minimum possible.** Two extra bytes carry a second
   nakshatra end, without which the watch would show the wrong nakshatra for some hours on days
   that contain two endings.

## Watch layouts

watchOS, `accessoryRectangular`:

```
┌──────────────────────────┐
│ ◐ Ashadha 2082           │   moon phase, masa and Vikram Samvat year ("· Pradosh" on a vrat)
│ Shukla Ekadashi          │   paksha + tithi prevailing now
│ 6 Jul 2025 · till 21:15  │   Gregorian date with year, exact end; hidden in always-on
└──────────────────────────┘
```

watchOS, the other three families:

```
accessoryInline      ◐ Ashadha · Shukla Ekadashi     (◐ = moon phase symbol)

accessoryCircular     ╭─────╮        ring: day within the fortnight, 0…15
                      │ 11  │        centre: tithi number
                      ╰──◐──╯        below: moon phase symbol

accessoryCorner       ◐  ⌒ Shukla Ekadashi ⌒   (moon phase; label curves along the bezel)
```

The moon symbol is one of eight SF Symbols (`moonphase.*`) chosen from the tithi. The timeline
has an entry at every tithi end, every sunrise and every local midnight, so the symbol, the
panchang day and the date with its year each change at the right moment.

Wear OS watch face, 450 × 450 round:

```
            ╭──────────────────────────╮
         ╭──╯            ◐             ╰──╮     slot 0  moon phase icon (from the complication)
       ╭─╯   Ashadha 2082 · till 21:15    ╰─╮   slot 0  LONG_TEXT   title (masa, Vikram Samvat year)
      │          Shukla Ekadashi            │   slot 0  LONG_TEXT   text
      │              10:08                  │   DigitalClock
      │          Sun 6 Jul 2025             │   weekday, Gregorian date and year
       ╰─╮       ( S 11 )    ( ◔ S 11 )   ╭─╯   slot 1  SHORT_TEXT     slot 2  RANGED_VALUE
         ╰──╮     Ashadha               ╭──╯
            ╰──────────────────────────╯

ambient:  the moon icon and "Shukla Ekadashi" (both dimmed) and the time in a thin grey weight remain
```

The complication source attaches one of eight single-colour moon icons
(`wear/src/main/res/drawable/ic_moon_0…7.xml`, generated by `tools/gen_moon_icons.py`) to every
complication type, so the moon also shows on other watch faces that draw complication icons.
Icons are drawn as seen from the northern hemisphere (waxing = lit on the right).

## OEM BLE table

For watches that cannot run the engine, the phone sends a precomputed table and the watch does
integer lookups.

| | |
| :--- | :--- |
| 30 days, binary | 498 bytes: 16 header, 16 per day, CRC-16 |
| 30 days, JSON | about 1.1 KB |
| Watch RAM | the table plus about 40 bytes of stack |
| Moon phase and Samvat years on the watch | derived from the tithi, month and date; no extra bytes in the table |
| Watch code | one header, about 1 KB, no float |

Full byte layout, the lookup algorithm, a worked hex example and a GATT transport are in
[`docs/OEM_BLE_SPEC.md`](docs/OEM_BLE_SPEC.md). The decoder and sample payloads are in
[`ble-spec/`](ble-spec/).

## Languages

English, Hindi, Gujarati, Marathi, Telugu, Tamil and Kannada, for 12 masas, 2 pakshas, 16 tithi
names and 27 nakshatras. Names follow everyday regional usage (Gujarati સુદ / વદ, પૂનમ; Tamil
nakshatra names such as திருவாதிரை) rather than transliterated Sanskrit. They were written
from knowledge of the languages and have not been reviewed by native speakers; corrections
are welcome.

## Limits

- **Vrat rules are the simple ones.** Ekadashi is tithi 11 or 26 at sunrise, Pradosh is 13 or 28
  at sunset, Sankashti is 19 at moonrise. Sampradaya-specific rules, such as Vaishnava Ekadashi
  with its Dashami-viddha exclusion or Pradosh judged over the whole twilight period, are not
  implemented. On a vriddhi Ekadashi both days are tagged.
- **Kshaya masa** (a lunar month containing two sankrantis, last in 1983, next in 2124) is not
  given special naming.
- **Elevation and local horizon** are ignored; sunrise is for sea level at standard refraction.
- **Era years.** The watch shows the Vikram Samvat year next to the month: the Kartikadi count
  (new year the day after Diwali) when the language is Gujarati, the Chaitradi count otherwise.
  The apps also show Shaka Samvat, and the engine returns all three. The choice follows the
  language rather than a separate setting. When Chaitra itself is an adhika month the new year is
  taken to start with the adhika month; that case has not been checked against a published panchang.
- **Moon phase names are English only**, and the icons assume a northern-hemisphere view.
- **One UTC offset per call.** A 30-day table that spans a daylight-saving change should be
  regenerated at the change. The Swift and Kotlin wrappers read the offset from the system time
  zone for each date.
- **High latitudes.** Days without a sunrise or sunset return `PANCHANG_ERR_POLAR`.
- **Outside 2000–2050** the engine still runs, with ΔT from older published fits and without
  validation.

## Licence

MIT. Copyright © 2026 Naresh Kumar Agarwal (nareshagarwalTech). See [`LICENSE`](LICENSE).

The lunar and solar series are the abridgements published in J. Meeus, *Astronomical Algorithms*
(2nd ed.), of ELP-2000/82 (Chapront-Touzé & Chapront) and VSOP87 (Bretagnon & Francou).
Swiss Ephemeris is used only by the optional reference-generation scripts under `tests/tools`
and is not linked into, or distributed with, the library.
