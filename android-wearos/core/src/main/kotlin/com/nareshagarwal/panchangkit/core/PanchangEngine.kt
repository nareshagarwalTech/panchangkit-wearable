package com.nareshagarwal.panchangkit.core

import java.time.Instant
import java.util.TimeZone

enum class Tradition { AMANTA, PURNIMANTA }

enum class Paksha { SHUKLA, KRISHNA }

/** Eight octants of the Moon-Sun elongation. Order matches panchang_moon_phase_t in panchang.h. */
enum class MoonPhase(val label: String) {
    NEW("New Moon"),
    WAXING_CRESCENT("Waxing Crescent"),
    FIRST_QUARTER("First Quarter"),
    WAXING_GIBBOUS("Waxing Gibbous"),
    FULL("Full Moon"),
    WANING_GIBBOUS("Waning Gibbous"),
    LAST_QUARTER("Last Quarter"),
    WANING_CRESCENT("Waning Crescent"),
}

/** Order matches panchang_lang_t in panchang.h. */
enum class PanchangLanguage(val code: String, val label: String) {
    EN("en", "English"),
    HI("hi", "हिन्दी"),
    GU("gu", "ગુજરાતી"),
    MR("mr", "मराठी"),
    TE("te", "తెలుగు"),
    TA("ta", "தமிழ்"),
    KN("kn", "ಕನ್ನಡ");

    companion object {
        fun fromCode(code: String?): PanchangLanguage = entries.firstOrNull { it.code == code } ?: EN
    }
}

data class PanchangConfig(
    val latitude: Double,
    val longitude: Double,
    val tradition: Tradition = Tradition.AMANTA,
    val language: PanchangLanguage = PanchangLanguage.EN,
    val placeName: String = "",
) {
    companion object {
        val NEW_DELHI = PanchangConfig(28.6139, 77.2090, Tradition.PURNIMANTA, placeName = "New Delhi")
    }
}

/** One local civil day, as prevailing at sunrise. All instants are UTC. */
data class PanchangDay(
    /** Gregorian (solar calendar) year of the local date, e.g. 2025. */
    val year: Int,
    val month: Int,
    val day: Int,
    val weekday: Int,
    val localMidnight: Instant,
    val sunrise: Instant,
    val sunset: Instant,
    val nextSunrise: Instant,
    val moonrise: Instant?,
    val tithi: Int,
    val paksha: Paksha,
    val tithiInPaksha: Int,
    val tithiEndsAt: Instant,
    val nextTithi: Int,
    val nextTithiEndsAt: Instant,
    val kshayaTithi: Int?,
    val isVriddhiTithi: Boolean,
    val nakshatra: Int,
    val nakshatraEndsAt: Instant,
    val masa: Int,
    val amantaMasa: Int,
    val solarRashi: Int,
    val isAdhikaMasa: Boolean,
    val masaStartNewMoon: Instant,
    val masaEndNewMoon: Instant,
    val rahuStart: Instant,
    val rahuEnd: Instant,
    val flags: Int,
    /** Phase and lit percentage of the disc at sunrise. */
    val moonPhase: MoonPhase,
    val moonIlluminationPct: Int,
    /** Shaka era year; turns over at Chaitra Shukla 1 (Gudi Padwa / Ugadi). */
    val shakaSamvat: Int,
    /** Vikram era year, Chaitradi reckoning (North India): turns over at Chaitra Shukla 1. */
    val vikramSamvat: Int,
    /** Vikram era year, Kartikadi reckoning (Gujarat): turns over the day after Diwali. */
    val vikramSamvatKartikadi: Int,
) {
    /** The Vikram year as people using [language] usually count it. */
    fun vikramSamvatFor(language: PanchangLanguage): Int =
        if (language == PanchangLanguage.GU) vikramSamvatKartikadi else vikramSamvat

    val isEkadashi get() = flags and FLAG_EKADASHI != 0
    val isPradosh get() = flags and FLAG_PRADOSH != 0
    val isSankashti get() = flags and FLAG_SANKASHTI != 0
    val isPurnima get() = flags and FLAG_PURNIMA != 0
    val isAmavasya get() = flags and FLAG_AMAVASYA != 0

    companion object {
        const val FLAG_EKADASHI = 0x01
        const val FLAG_PRADOSH = 0x02
        const val FLAG_SANKASHTI = 0x04
        const val FLAG_PURNIMA = 0x08
        const val FLAG_AMAVASYA = 0x10
        const val FLAG_KSHAYA = 0x20
        const val FLAG_VRIDDHI = 0x40
        const val FLAG_ADHIKA = 0x80
    }
}

/** A tithi that prevails over [start, end). */
data class TithiSpan(val tithi: Int, val start: Instant, val end: Instant) {
    val paksha: Paksha get() = if (tithi <= 15) Paksha.SHUKLA else Paksha.KRISHNA
    val tithiInPaksha: Int get() = if (tithi <= 15) tithi else tithi - 15

    /** Phase at the middle of this tithi; constant over the span, so one icon per timeline entry. */
    val moonPhase: MoonPhase get() = PanchangEngine.moonPhaseForTithi(tithi)
}

/** Kotlin face of the C99 engine. Stateless and thread-safe. */
object PanchangEngine {

    /** Civil UTC offset at [at] for the device zone; DST-aware, unlike a stored constant. */
    fun utcOffsetSeconds(at: Instant, zone: TimeZone = TimeZone.getDefault()): Int =
        zone.getOffset(at.toEpochMilli()) / 1000

    /** Panchang of the local civil date containing [at]; null on a polar day or invalid config. */
    fun computeDay(config: PanchangConfig, at: Instant, zone: TimeZone = TimeZone.getDefault()): PanchangDay? {
        val v = PanchangNative.nativeComputeDay(
            config.latitude, config.longitude, utcOffsetSeconds(at, zone), config.tradition.ordinal, at.epochSecond,
        ) ?: return null
        fun t(i: Int) = Instant.ofEpochSecond(v[i])
        return PanchangDay(
            year = v[0].toInt(), month = v[1].toInt(), day = v[2].toInt(), weekday = v[3].toInt(),
            localMidnight = t(4), sunrise = t(5), sunset = t(6), nextSunrise = t(7),
            moonrise = if (v[8] != 0L) t(8) else null,
            tithi = v[9].toInt(), paksha = Paksha.entries[v[10].toInt()], tithiInPaksha = v[11].toInt(),
            tithiEndsAt = t(12), nextTithi = v[13].toInt(), nextTithiEndsAt = t(14),
            kshayaTithi = v[15].toInt().takeIf { it != 0 }, isVriddhiTithi = v[16] != 0L,
            nakshatra = v[17].toInt(), nakshatraEndsAt = t(18),
            masa = v[19].toInt(), amantaMasa = v[20].toInt(), solarRashi = v[21].toInt(),
            isAdhikaMasa = v[22] != 0L, masaStartNewMoon = t(23), masaEndNewMoon = t(24),
            rahuStart = t(25), rahuEnd = t(26), flags = v[27].toInt(),
            moonPhase = MoonPhase.entries[v[28].toInt().coerceIn(0, 7)], moonIlluminationPct = v[29].toInt(),
            shakaSamvat = v[30].toInt(), vikramSamvat = v[31].toInt(), vikramSamvatKartikadi = v[32].toInt(),
        )
    }

    /** Tithi prevailing at [at] and the instant it ends. */
    fun tithiAt(at: Instant): TithiSpan {
        val v = PanchangNative.nativeTithiAt(at.epochSecond)
        return TithiSpan(v[0].toInt(), at, Instant.ofEpochSecond(v[1]))
    }

    /**
     * Consecutive tithi spans covering [from, from + horizonHours]. Each span starts where the
     * previous one ended, so a complication timeline built from this flips at the exact transition.
     */
    fun tithiTimeline(from: Instant, horizonHours: Long = 72): List<TithiSpan> {
        val limit = from.plusSeconds(horizonHours * 3600)
        val spans = ArrayList<TithiSpan>()
        var cursor = from
        while (cursor.isBefore(limit) && spans.size < 16) {
            val span = tithiAt(cursor)
            spans += span
            cursor = span.end.plusSeconds(1)
        }
        return spans
    }

    fun moonPhaseForTithi(tithi: Int): MoonPhase =
        MoonPhase.entries[PanchangNative.nativeMoonPhaseForTithi(tithi).coerceIn(0, 7)]

    fun moonPhaseAt(at: Instant): MoonPhase =
        MoonPhase.entries[PanchangNative.nativeMoonPhaseAt(at.epochSecond).coerceIn(0, 7)]

    /** Lit fraction of the Moon's disc at [at], 0.0 (new) to 1.0 (full). */
    fun moonIllumination(at: Instant): Double = PanchangNative.nativeMoonIllumination(at.epochSecond)

    fun packBle(config: PanchangConfig, start: Instant, days: Int = 30, zone: TimeZone = TimeZone.getDefault()): ByteArray? =
        PanchangNative.nativePackBle(
            config.latitude, config.longitude, utcOffsetSeconds(start, zone), config.tradition.ordinal, start.epochSecond, days,
        )

    fun scheduleJson(config: PanchangConfig, start: Instant, days: Int = 30, zone: TimeZone = TimeZone.getDefault()): String? =
        PanchangNative.nativeScheduleJson(
            config.latitude, config.longitude, utcOffsetSeconds(start, zone), config.tradition.ordinal, start.epochSecond, days,
        )

    fun masaName(lang: PanchangLanguage, masa: Int): String = PanchangNative.nativeName(0, lang.ordinal, masa)
    fun pakshaName(lang: PanchangLanguage, paksha: Paksha): String = PanchangNative.nativeName(1, lang.ordinal, paksha.ordinal)
    fun tithiName(lang: PanchangLanguage, tithi: Int): String = PanchangNative.nativeName(2, lang.ordinal, tithi)
    fun nakshatraName(lang: PanchangLanguage, nakshatra: Int): String = PanchangNative.nativeName(3, lang.ordinal, nakshatra)
}
