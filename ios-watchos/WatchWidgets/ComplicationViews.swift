import PanchangKit
import SwiftUI
import WidgetKit

struct PanchangComplicationView: View {
    @Environment(\.widgetFamily) private var family
    @Environment(\.isLuminanceReduced) private var isLuminanceReduced
    let entry: PanchangEntry

    var body: some View {
        Group {
            switch family {
            case .accessoryInline: inline
            case .accessoryCircular: circular
            case .accessoryCorner: corner
            default: rectangular
            }
        }
        .containerBackground(.clear, for: .widget)
        // Nothing here is private; keep it readable on a locked, always-on wrist.
        .privacySensitive(false)
    }

    // "☾ Ashadha · Shukla Ekadashi" (the symbol is the moon phase)
    private var inline: some View {
        Label(entry.text.inline, systemImage: entry.span.moonPhase.symbolName)
    }

    // Three lines: moon + masa (+ vrat) / paksha + tithi / Gregorian date with year + end time
    private var rectangular: some View {
        VStack(alignment: .leading, spacing: 1) {
            HStack(spacing: 4) {
                Image(systemName: entry.span.moonPhase.symbolName)
                Text(headline)
            }
            .font(.headline)
            .widgetAccentable()
            Text(entry.text.long)
                .font(.body)
                .minimumScaleFactor(0.7)
            // Always-on: drop the tertiary line rather than dim it, fewer lit pixels.
            if !isLuminanceReduced {
                Text("\(entry.date, format: .dateTime.day().month(.abbreviated).year()) · till \(entry.span.end, format: .dateTime.hour().minute())")
                    .font(.caption)
                    .foregroundStyle(.secondary)
                    .minimumScaleFactor(0.8)
            }
        }
        .lineLimit(1)
        .frame(maxWidth: .infinity, alignment: .leading)
    }

    /// Masa with its Vikram Samvat year, plus the vrat when there is one: "Ashadha 2082 · Pradosh".
    private var headline: String {
        let masa = entry.text.masaWithYear.isEmpty ? " " : entry.text.masaWithYear
        guard let tag = vratTag else { return masa }
        return "\(masa) · \(tag)"
    }

    // Ring = progress through the fortnight; centre = tithi number; below = moon phase.
    private var circular: some View {
        Gauge(value: Double(entry.span.tithiInPaksha), in: 0...15) {
            Image(systemName: entry.span.moonPhase.symbolName)
        } currentValueLabel: {
            Text("\(entry.span.tithiInPaksha)")
        }
        .gaugeStyle(.accessoryCircular)
        .widgetAccentable()
    }

    // Moon phase in the corner, tithi curving along the bezel.
    private var corner: some View {
        Image(systemName: entry.span.moonPhase.symbolName)
            .font(.title2)
            .widgetAccentable()
            .widgetLabel(entry.text.long)
    }

    private var vratTag: String? {
        guard let flags = entry.day?.flags else { return nil }
        // Ekadashi, Purnima and Amavasya already read as the tithi on the next line.
        if flags.contains(.sankashti) { return "Sankashti" }
        if flags.contains(.pradosh) { return "Pradosh" }
        return nil
    }
}
