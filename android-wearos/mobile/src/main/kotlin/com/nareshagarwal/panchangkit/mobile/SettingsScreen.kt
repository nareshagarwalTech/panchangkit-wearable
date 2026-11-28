package com.nareshagarwal.panchangkit.mobile

import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ExperimentalLayoutApi
import androidx.compose.foundation.layout.FlowRow
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.safeDrawingPadding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.Button
import androidx.compose.material3.Card
import androidx.compose.material3.FilterChip
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.unit.dp
import com.nareshagarwal.panchangkit.core.PanchangConfig
import com.nareshagarwal.panchangkit.core.PanchangDay
import com.nareshagarwal.panchangkit.core.PanchangEngine
import com.nareshagarwal.panchangkit.core.PanchangLanguage
import com.nareshagarwal.panchangkit.core.Tradition
import java.time.Instant
import java.time.ZoneId
import java.time.format.DateTimeFormatter
import kotlinx.coroutines.launch

private val PRESETS = listOf(
    PanchangConfig(28.6139, 77.2090, Tradition.PURNIMANTA, placeName = "New Delhi"),
    PanchangConfig(19.0760, 72.8777, Tradition.AMANTA, placeName = "Mumbai"),
    PanchangConfig(13.0827, 80.2707, Tradition.AMANTA, placeName = "Chennai"),
    PanchangConfig(29.7604, -95.3698, Tradition.AMANTA, placeName = "Houston"),
)

@OptIn(ExperimentalLayoutApi::class)
@Composable
fun SettingsScreen(store: SettingsStore) {
    val context = LocalContext.current
    val scope = rememberCoroutineScope()
    var config by remember { mutableStateOf(store.load()) }
    var latText by remember { mutableStateOf(config.latitude.toString()) }
    var lonText by remember { mutableStateOf(config.longitude.toString()) }
    var status by remember { mutableStateOf("") }

    fun update(next: PanchangConfig) {
        config = next
        store.save(next)
    }

    Column(
        modifier = Modifier
            .safeDrawingPadding()
            .verticalScroll(rememberScrollState())
            .padding(16.dp),
        verticalArrangement = Arrangement.spacedBy(16.dp),
    ) {
        Text("PanchangKit", style = MaterialTheme.typography.headlineMedium)

        TodayCard(config)

        Text("Place", style = MaterialTheme.typography.titleMedium)
        FlowRow(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            PRESETS.forEach { preset ->
                FilterChip(
                    selected = config.placeName == preset.placeName,
                    onClick = {
                        latText = preset.latitude.toString()
                        lonText = preset.longitude.toString()
                        update(preset.copy(language = config.language))
                    },
                    label = { Text(preset.placeName) },
                )
            }
        }
        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            CoordinateField("Latitude", latText, -90.0..90.0, Modifier.weight(1f)) { text, value ->
                latText = text
                if (value != null) update(config.copy(latitude = value, placeName = "Custom"))
            }
            CoordinateField("Longitude (east +)", lonText, -180.0..180.0, Modifier.weight(1f)) { text, value ->
                lonText = text
                if (value != null) update(config.copy(longitude = value, placeName = "Custom"))
            }
        }

        Text("Month ends at", style = MaterialTheme.typography.titleMedium)
        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            FilterChip(
                selected = config.tradition == Tradition.AMANTA,
                onClick = { update(config.copy(tradition = Tradition.AMANTA)) },
                label = { Text("New moon (Amanta)") },
            )
            FilterChip(
                selected = config.tradition == Tradition.PURNIMANTA,
                onClick = { update(config.copy(tradition = Tradition.PURNIMANTA)) },
                label = { Text("Full moon (Purnimanta)") },
            )
        }

        Text("Language", style = MaterialTheme.typography.titleMedium)
        FlowRow(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            PanchangLanguage.entries.forEach { lang ->
                FilterChip(
                    selected = config.language == lang,
                    onClick = { update(config.copy(language = lang)) },
                    label = { Text(lang.label) },
                )
            }
        }

        Button(
            modifier = Modifier.fillMaxWidth(),
            onClick = {
                scope.launch {
                    status = WatchSync.push(context, config).fold(
                        onSuccess = { nodes ->
                            if (nodes == 0) "Saved. No watch is connected right now; it will sync when one is."
                            else "Sent to $nodes watch${if (nodes == 1) "" else "es"}."
                        },
                        onFailure = { "Couldn't reach the watch: ${it.localizedMessage ?: "unknown error"}" },
                    )
                }
            },
        ) { Text("Send to watch") }

        if (status.isNotEmpty()) Text(status, style = MaterialTheme.typography.bodyMedium)

        val bleBytes = remember(config) { PanchangEngine.packBle(config, Instant.now())?.size }
        Text(
            if (bleBytes != null) "30-day offline table for RTOS watches: $bleBytes bytes"
            else "30-day offline table unavailable at this latitude",
            style = MaterialTheme.typography.bodySmall,
        )
    }
}

@Composable
private fun CoordinateField(
    label: String,
    text: String,
    range: ClosedFloatingPointRange<Double>,
    modifier: Modifier,
    onChange: (String, Double?) -> Unit,
) {
    val parsed = text.toDoubleOrNull()?.takeIf { it in range }
    OutlinedTextField(
        value = text,
        onValueChange = { onChange(it, it.toDoubleOrNull()?.takeIf { v -> v in range }) },
        label = { Text(label) },
        isError = parsed == null,
        supportingText = {
            if (parsed == null) Text("Enter ${range.start.toInt()} to ${range.endInclusive.toInt()}")
        },
        singleLine = true,
        keyboardOptions = KeyboardOptions(keyboardType = KeyboardType.Text),
        modifier = modifier,
    )
}

@Composable
private fun TodayCard(config: PanchangConfig) {
    val day: PanchangDay? = remember(config) { PanchangEngine.computeDay(config, Instant.now()) }
    val time = remember { DateTimeFormatter.ofPattern("HH:mm").withZone(ZoneId.systemDefault()) }
    // Gregorian (solar calendar) date, year included: "Sun, 6 Jul 2025".
    val date = remember { DateTimeFormatter.ofPattern("EEE, d MMM yyyy").withZone(ZoneId.systemDefault()) }
    val lang = config.language

    Card(modifier = Modifier.fillMaxWidth()) {
        Column(Modifier.padding(16.dp), verticalArrangement = Arrangement.spacedBy(4.dp)) {
            if (day == null) {
                Text("The Sun doesn't rise or set here today, so there is no sunrise panchang.")
                return@Column
            }
            val masa = PanchangEngine.masaName(lang, day.masa) + if (day.isAdhikaMasa) " (Adhika)" else ""
            Text(
                "${PanchangEngine.pakshaName(lang, day.paksha)} ${PanchangEngine.tithiName(lang, day.tithi)}",
                style = MaterialTheme.typography.titleLarge,
            )
            Text("$masa · until ${time.format(day.tithiEndsAt)}")
            Text(date.format(Instant.now()), style = MaterialTheme.typography.bodyMedium)
            Text("Vikram Samvat ${day.vikramSamvatFor(lang)} · Shaka ${day.shakaSamvat}")
            Text("Moon: ${day.moonPhase.label}, ${day.moonIlluminationPct}% lit")
            Text("${PanchangEngine.nakshatraName(lang, day.nakshatra)} until ${time.format(day.nakshatraEndsAt)}")
            Text("Sunrise ${time.format(day.sunrise)} · Sunset ${time.format(day.sunset)}")
            Text("Rahu Kalam ${time.format(day.rahuStart)}–${time.format(day.rahuEnd)}")
            val tags = buildList {
                if (day.isEkadashi) add("Ekadashi")
                if (day.isPradosh) add("Pradosh")
                if (day.isSankashti) add("Sankashti Chaturthi")
                if (day.isPurnima) add("Purnima")
                if (day.isAmavasya) add("Amavasya")
                day.kshayaTithi?.let { add("Kshaya: ${PanchangEngine.tithiName(lang, it)}") }
                if (day.isVriddhiTithi) add("Vriddhi tithi")
            }
            if (tags.isNotEmpty()) Text(tags.joinToString(" · "), style = MaterialTheme.typography.labelLarge)
        }
    }
}
