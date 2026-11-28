import PanchangKit
import SwiftUI

@main
struct PanchangWatchApp: App {
    @State private var session = WatchSession()

    var body: some Scene {
        WindowGroup {
            WatchTodayView(config: session.config)
        }
    }
}

struct WatchTodayView: View {
    let config: PanchangConfig

    var body: some View {
        TimelineView(.everyMinute) { context in
            let span = PanchangEngine.tithi(at: context.date)
            let day = PanchangEngine.day(for: context.date, config: config)
            let text = PanchangText(span: span, day: day, language: config.language)

            ScrollView {
                VStack(alignment: .leading, spacing: 6) {
                    Text(text.masa).font(.headline).foregroundStyle(.orange)
                    Text(text.long).font(.title3)
                    Text("till \(span.end, format: .dateTime.hour().minute())")
                        .font(.footnote).foregroundStyle(.secondary)
                    if let day {
                        Divider()
                        LabeledContent("Nakshatra", value: PanchangEngine.nakshatraName(day.nakshatra, config.language))
                        LabeledContent("Sunrise") { Text(day.sunrise, format: .dateTime.hour().minute()) }
                        LabeledContent("Sunset") { Text(day.sunset, format: .dateTime.hour().minute()) }
                        LabeledContent("Rahu Kalam") {
                            Text("\(day.rahuKalam.start, format: .dateTime.hour().minute())–\(day.rahuKalam.end, format: .dateTime.hour().minute())")
                        }
                    } else {
                        Text("No sunrise here today, so there is no day panchang.")
                            .font(.footnote).foregroundStyle(.secondary)
                    }
                }
                .frame(maxWidth: .infinity, alignment: .leading)
            }
            .navigationTitle(config.placeName.isEmpty ? "Panchang" : config.placeName)
        }
    }
}
