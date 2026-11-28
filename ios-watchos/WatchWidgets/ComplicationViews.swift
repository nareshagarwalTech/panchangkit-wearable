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

    // "Ashadha · Shukla Ekadashi"
    private var inline: some View {
        Label(entry.text.inline, systemImage: moonSymbol)
    }

    // Three lines: masa / paksha + tithi / "till 21:15" (+ vrat tag)
    private var rectangular: some View {
        VStack(alignment: .leading, spacing: 1) {
            Text(entry.text.masa.isEmpty ? " " : entry.text.masa)
                .font(.headline)
                .widgetAccentable()
            Text(entry.text.long)
                .font(.body)
                .minimumScaleFactor(0.7)
            // Always-on: drop the tertiary line rather than dim it, fewer lit pixels.
            if !isLuminanceReduced {
                HStack(spacing: 4) {
                    Text("till \(entry.span.end, format: .dateTime.hour().minute())")
                    if let tag = vratTag { Text("· \(tag)") }
                }
                .font(.caption)
                .foregroundStyle(.secondary)
            }
        }
        .lineLimit(1)
        .frame(maxWidth: .infinity, alignment: .leading)
    }

    // Ring = progress through the fortnight; centre = tithi number.
    private var circular: some View {
        Gauge(value: Double(entry.span.tithiInPaksha), in: 0...15) {
            Text(entry.text.paksha.prefix(1))
        } currentValueLabel: {
            Text("\(entry.span.tithiInPaksha)")
        }
        .gaugeStyle(.accessoryCircular)
        .widgetAccentable()
    }

    private var corner: some View {
        Text("\(entry.span.tithiInPaksha)")
            .font(.title2.weight(.semibold))
            .widgetCurvesContent()
            .widgetLabel(entry.text.long)
    }

    private var vratTag: String? {
        guard let flags = entry.day?.flags else { return nil }
        if flags.contains(.ekadashi) { return "Ekadashi" }
        if flags.contains(.sankashti) { return "Sankashti" }
        if flags.contains(.pradosh) { return "Pradosh" }
        return nil
    }

    /// SF Symbols moon phase for the tithi (Shukla waxes, Krishna wanes).
    private var moonSymbol: String {
        switch entry.span.tithi {
        case 30: "moonphase.new.moon"
        case 1...6: "moonphase.waxing.crescent"
        case 7...8: "moonphase.first.quarter"
        case 9...14: "moonphase.waxing.gibbous"
        case 15: "moonphase.full.moon"
        case 16...21: "moonphase.waning.gibbous"
        case 22...23: "moonphase.last.quarter"
        default: "moonphase.waning.crescent"
        }
    }
}
