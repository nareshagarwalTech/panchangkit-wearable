import SwiftUI
import WidgetKit

@main
struct PanchangWidgetBundle: WidgetBundle {
    var body: some Widget {
        PanchangComplication()
    }
}

struct PanchangComplication: Widget {
    static let kind = "com.nareshagarwal.panchangkit.tithi"

    var body: some WidgetConfiguration {
        StaticConfiguration(kind: Self.kind, provider: PanchangTimelineProvider()) { entry in
            PanchangComplicationView(entry: entry)
        }
        .configurationDisplayName("Tithi & Masa")
        .description("Today's lunar day, fortnight and month.")
        .supportedFamilies([.accessoryInline, .accessoryRectangular, .accessoryCircular, .accessoryCorner])
    }
}

#Preview(as: .accessoryRectangular) {
    PanchangComplication()
} timeline: {
    PanchangTimelineProvider.entry(at: Date(timeIntervalSince1970: 1_751_760_000), config: .newDelhi)
}
