import com.nareshagarwal.panchangkit.core.MoonPhase
import com.nareshagarwal.panchangkit.core.Paksha
import com.nareshagarwal.panchangkit.core.PanchangConfig
import com.nareshagarwal.panchangkit.core.PanchangConfigCodec
import com.nareshagarwal.panchangkit.core.PanchangEngine
import com.nareshagarwal.panchangkit.core.PanchangLanguage
import com.nareshagarwal.panchangkit.core.Tradition
import java.time.Instant
import java.util.TimeZone
import kotlin.math.abs
import kotlin.system.exitProcess

private var failures = 0

private fun check(ok: Boolean, what: String) {
    if (!ok) {
        failures++
        println("  FAIL $what")
    }
}

fun main() {
    val ist = TimeZone.getTimeZone("Asia/Kolkata")
    val delhi = PanchangConfig.NEW_DELHI
    val holiNoon = Instant.parse("2025-03-14T06:30:00Z")

    val day = PanchangEngine.computeDay(delhi, holiNoon, ist)
    check(day != null, "computeDay returns a day")
    day!!
    check(day.year == 2025 && day.month == 3 && day.day == 14 && day.weekday == 5, "civil date")
    check(day.tithi == 15 && day.paksha == Paksha.SHUKLA && day.isPurnima, "Holi is Purnima")
    check(day.masa == 11 && !day.isAdhikaMasa, "Phalguna")
    check(abs(day.sunrise.epochSecond - 1741914125L) <= 120, "sunrise")
    check(abs(day.tithiEndsAt.epochSecond - 1741935281L) <= 120, "tithi end")
    check(day.kshayaTithi == null && day.moonrise != null, "nullable fields")
    check(day.moonPhase == MoonPhase.FULL && day.moonIlluminationPct >= 99, "Holi: full moon, ${day.moonIlluminationPct}% lit")
    check(PanchangEngine.moonPhaseForTithi(30) == MoonPhase.NEW && PanchangEngine.moonPhaseForTithi(8) == MoonPhase.FIRST_QUARTER, "tithi -> phase")
    check(PanchangEngine.moonPhaseAt(Instant.parse("2025-03-22T11:29:00Z")) == MoonPhase.LAST_QUARTER, "last quarter 2025-03-22")
    check(abs(PanchangEngine.moonIllumination(Instant.parse("2025-03-06T16:32:00Z")) - 0.5) < 0.01, "first quarter is half lit")

    val diwali = PanchangEngine.computeDay(delhi, Instant.parse("2025-10-21T06:30:00Z"), ist)!!
    check(diwali.shakaSamvat == 1947 && diwali.vikramSamvat == 2082 && diwali.vikramSamvatKartikadi == 2081, "Diwali 2025 era years")
    check(diwali.vikramSamvatFor(PanchangLanguage.GU) == 2081 && diwali.vikramSamvatFor(PanchangLanguage.HI) == 2082, "Vikram year by language")
    check(diwali.isAmavasya && diwali.masa == 7 && diwali.amantaMasa == 6, "Diwali: Kartika (purnimanta) / Ashwin (amanta)")
    val amanta = PanchangEngine.computeDay(delhi.copy(tradition = Tradition.AMANTA), Instant.parse("2025-10-21T06:30:00Z"), ist)!!
    check(amanta.masa == 6, "tradition switch reaches the engine")

    val spans = PanchangEngine.tithiTimeline(holiNoon, horizonHours = 72)
    check(spans.size in 3..5, "72 h holds 3-5 tithis (got ${spans.size})")
    check(spans.zipWithNext().all { (a, b) -> b.start == a.end.plusSeconds(1) && b.tithi == a.tithi % 30 + 1 }, "timeline is contiguous and ordered")
    check(spans.first().moonPhase == MoonPhase.FULL, "timeline span carries its moon phase")
    check(spans.first().tithi == 15 && abs(spans.first().end.epochSecond - 1741935281L) <= 120, "timeline starts in Purnima")

    check(PanchangEngine.tithiName(PanchangLanguage.EN, 11) == "Ekadashi", "EN name")
    check(PanchangEngine.tithiName(PanchangLanguage.HI, 15) == "पूर्णिमा", "HI name")
    check(PanchangEngine.masaName(PanchangLanguage.GU, 11) == "ફાગણ", "GU name")
    check(PanchangEngine.pakshaName(PanchangLanguage.KN, Paksha.KRISHNA) == "ಕೃಷ್ಣ", "KN name")
    check(PanchangEngine.nakshatraName(PanchangLanguage.TA, 27) == "ரேவதி", "TA name")

    check(PanchangEngine.packBle(delhi, holiNoon, 30, ist)?.size == 498, "BLE payload size")
    check((PanchangEngine.scheduleJson(delhi, holiNoon, 30, ist)?.length ?: 9999) < 2048, "JSON size")
    check(PanchangEngine.computeDay(PanchangConfig(78.22, 15.65), Instant.parse("2025-06-21T12:00:00Z"), TimeZone.getTimeZone("UTC")) == null, "polar day -> null")

    // Houston crosses a DST boundary; the offset must come from the zone, not a constant.
    val houston = TimeZone.getTimeZone("America/Chicago")
    check(PanchangEngine.utcOffsetSeconds(Instant.parse("2025-01-15T12:00:00Z"), houston) == -21600, "CST offset")
    check(PanchangEngine.utcOffsetSeconds(Instant.parse("2025-07-15T12:00:00Z"), houston) == -18000, "CDT offset")

    val round = PanchangConfigCodec.fromValues(19.076, 72.8777, 1, "gu", "Mumbai")
    check(round.tradition == Tradition.PURNIMANTA && round.language == PanchangLanguage.GU, "codec")
    check(PanchangConfigCodec.fromValues(0.0, 0.0, 7, "xx", null).let { it.tradition == Tradition.AMANTA && it.language == PanchangLanguage.EN }, "codec tolerates junk")

    println(if (failures == 0) "Kotlin core OK" else "$failures Kotlin failure(s)")
    exitProcess(if (failures == 0) 0 else 1)
}
