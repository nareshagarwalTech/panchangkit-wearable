package com.nareshagarwal.panchangkit.wear

import android.graphics.drawable.Icon
import androidx.wear.watchface.complications.data.ComplicationData
import androidx.wear.watchface.complications.data.ComplicationType
import androidx.wear.watchface.complications.data.LongTextComplicationData
import androidx.wear.watchface.complications.data.MonochromaticImage
import androidx.wear.watchface.complications.data.PlainComplicationText
import androidx.wear.watchface.complications.data.RangedValueComplicationData
import androidx.wear.watchface.complications.data.ShortTextComplicationData
import androidx.wear.watchface.complications.datasource.ComplicationDataTimeline
import androidx.wear.watchface.complications.datasource.ComplicationRequest
import androidx.wear.watchface.complications.datasource.SuspendingTimelineComplicationDataSourceService
import androidx.wear.watchface.complications.datasource.TimeInterval
import androidx.wear.watchface.complications.datasource.TimelineEntry
import com.nareshagarwal.panchangkit.core.PanchangConfig
import com.nareshagarwal.panchangkit.core.PanchangEngine
import com.nareshagarwal.panchangkit.core.TithiSpan
import java.time.Instant
import java.time.ZoneId
import java.time.format.DateTimeFormatter

/**
 * Tithi / masa complication source.
 *
 * This is the timeline flavour of SuspendingComplicationDataSourceService: one request returns
 * every tithi span of the next 72 hours, each valid over [start, end). The watch face switches
 * entries by itself at the exact transition second, with no wake-up and no polling, which is
 * what keeps this cheap enough for always-on display.
 *
 *   SHORT_TEXT    "S 11" / title "Ashadha"
 *   LONG_TEXT     "Shukla Ekadashi" / title "Ashadha 2082 - till 21:15" (Vikram Samvat year)
 *   RANGED_VALUE  day within the fortnight, 0..15, with the same short text
 *
 * Every type also carries a monochromatic moon-phase icon (one of eight, chosen from the
 * tithi), which a watch face may draw and tint.
 */
class PanchangComplicationService : SuspendingTimelineComplicationDataSourceService() {

    override suspend fun onComplicationRequest(request: ComplicationRequest): ComplicationDataTimeline? {
        if (request.complicationType !in SUPPORTED) return null
        val config = WearConfigStore(this).load()
        val spans = PanchangEngine.tithiTimeline(Instant.now(), horizonHours = 72)
        if (spans.isEmpty()) return null

        val entries = spans.map { span ->
            TimelineEntry(TimeInterval(span.start, span.end), build(request.complicationType, config, span))
        }
        // The default is what shows if the watch outlives the timeline before the next request.
        return ComplicationDataTimeline(build(request.complicationType, config, spans.first()), entries)
    }

    override fun getPreviewData(type: ComplicationType): ComplicationData? {
        if (type !in SUPPORTED) return null
        val now = Instant.ofEpochSecond(1751760000) // 2025-07-06, Ashadhi Ekadashi
        return build(type, PanchangConfig.NEW_DELHI, TithiSpan(11, now, now.plusSeconds(6 * 3600)))
    }

    private fun build(type: ComplicationType, config: PanchangConfig, span: TithiSpan): ComplicationData {
        val lang = config.language
        // Masa and adhika are read at the midpoint of the span, i.e. for the day that owns it.
        val mid = Instant.ofEpochSecond((span.start.epochSecond + span.end.epochSecond) / 2)
        val day = PanchangEngine.computeDay(config, mid)
        val masa = day?.let { PanchangEngine.masaName(lang, it.masa) }.orEmpty()
        // "Ashadha 2082": month with its Vikram Samvat year (Kartikadi count for Gujarati).
        val masaYear = day?.let { "$masa ${it.vikramSamvatFor(lang)}" }.orEmpty()
        val paksha = PanchangEngine.pakshaName(lang, span.paksha)
        val tithi = PanchangEngine.tithiName(lang, span.tithi)
        val until = HH_MM.withZone(ZoneId.systemDefault()).format(span.end) // zone read per request: it can change

        val short = "${paksha.firstGrapheme()} ${span.tithiInPaksha}"
        val long = "$paksha $tithi"
        val spoken = PlainComplicationText.Builder("$masaYear, $long, ${span.moonPhase.label}, until $until").build()
        val moon = MonochromaticImage.Builder(Icon.createWithResource(this, MOON_ICONS[span.moonPhase.ordinal])).build()

        return when (type) {
            ComplicationType.SHORT_TEXT ->
                ShortTextComplicationData.Builder(text(short), spoken)
                    .setTitle(text(masa))
                    .setMonochromaticImage(moon)
                    .build()

            ComplicationType.LONG_TEXT ->
                LongTextComplicationData.Builder(text(long), spoken)
                    .setTitle(text(if (masa.isEmpty()) "till $until" else "$masaYear · till $until"))
                    .setMonochromaticImage(moon)
                    .build()

            else ->
                RangedValueComplicationData.Builder(
                    value = span.tithiInPaksha.toFloat(),
                    min = 0f,
                    max = 15f,
                    contentDescription = spoken,
                )
                    .setText(text(short))
                    .setTitle(text(masa))
                    .setMonochromaticImage(moon)
                    .build()
        }
    }

    private fun text(s: String) = PlainComplicationText.Builder(s).build()

    /** First user-perceived character; Indic scripts need the vowel sign kept with its consonant. */
    private fun String.firstGrapheme(): String {
        if (isEmpty()) return ""
        var end = 1
        while (end < length && (Character.getType(this[end]).let {
                it == Character.NON_SPACING_MARK.toInt() || it == Character.COMBINING_SPACING_MARK.toInt()
            })
        ) end++
        return substring(0, end)
    }

    private companion object {
        val SUPPORTED = setOf(ComplicationType.SHORT_TEXT, ComplicationType.LONG_TEXT, ComplicationType.RANGED_VALUE)
        val HH_MM: DateTimeFormatter = DateTimeFormatter.ofPattern("HH:mm")

        /** Indexed by MoonPhase.ordinal; generated by tools/gen_moon_icons.py. */
        val MOON_ICONS = intArrayOf(
            R.drawable.ic_moon_0, R.drawable.ic_moon_1, R.drawable.ic_moon_2, R.drawable.ic_moon_3,
            R.drawable.ic_moon_4, R.drawable.ic_moon_5, R.drawable.ic_moon_6, R.drawable.ic_moon_7,
        )
    }
}
