import PanchangKit
import WidgetKit

struct PanchangEntry: TimelineEntry {
    let date: Date
    let span: TithiSpan
    let day: PanchangDay?
    let text: PanchangText

    /// Vrat days are worth surfacing in the Smart Stack.
    var relevance: TimelineEntryRelevance? {
        guard let flags = day?.flags else { return nil }
        let isVrat = !flags.isDisjoint(with: [.ekadashi, .pradosh, .sankashti, .purnima, .amavasya])
        return TimelineEntryRelevance(score: isVrat ? 80 : 10)
    }
}

/// Builds a timeline whose entries start at the exact instants the display must change:
/// every tithi transition (which also changes the moon-phase symbol), every sunrise (the
/// panchang day, and with it the masa line and vrat tags, turns over at sunrise), and every
/// local midnight (the Gregorian date and year shown on the rectangular family). Between
/// those instants nothing on the complication moves, so WidgetKit never has to wake the
/// extension.
struct PanchangTimelineProvider: TimelineProvider {
    private static let horizon: TimeInterval = 48 * 3600

    func placeholder(in context: Context) -> PanchangEntry {
        Self.entry(at: Date(timeIntervalSince1970: 1_751_760_000), config: .newDelhi) // Ashadhi Ekadashi 2025
    }

    func getSnapshot(in context: Context, completion: @escaping (PanchangEntry) -> Void) {
        completion(context.isPreview ? placeholder(in: context) : Self.entry(at: .now, config: ConfigStore.load()))
    }

    func getTimeline(in context: Context, completion: @escaping (Timeline<PanchangEntry>) -> Void) {
        let config = ConfigStore.load()
        let now = Date()
        let boundaries = Self.boundaries(from: now, config: config)
        let entries = boundaries.map { Self.entry(at: $0, config: config) }
        // Ask again at the last scheduled change; by then a fresh 48 h is needed anyway.
        let refresh = boundaries.last.map { max($0, now.addingTimeInterval(6 * 3600)) } ?? now.addingTimeInterval(3600)
        completion(Timeline(entries: entries, policy: .after(refresh)))
    }

    /// `from`, then every tithi end, sunrise and local midnight inside the horizon, ascending
    /// and de-duplicated.
    static func boundaries(from: Date, config: PanchangConfig) -> [Date] {
        let limit = from.addingTimeInterval(horizon)
        var instants: Set<Date> = [from]

        for span in PanchangEngine.tithiTimeline(from: from, hours: horizon / 3600) where span.end < limit {
            instants.insert(span.end.addingTimeInterval(1))
        }
        for dayOffset in 0...2 {
            let probe = from.addingTimeInterval(Double(dayOffset) * 86_400)
            if let sunrise = PanchangEngine.day(for: probe, config: config)?.sunrise, sunrise > from, sunrise < limit {
                instants.insert(sunrise)
            }
            let midnight = Calendar.current.startOfDay(for: probe)
            if midnight > from, midnight < limit {
                instants.insert(midnight)
            }
        }
        return instants.sorted()
    }

    static func entry(at date: Date, config: PanchangConfig) -> PanchangEntry {
        let span = PanchangEngine.tithi(at: date)
        let day = PanchangEngine.day(for: date, config: config)
        return PanchangEntry(date: date, span: span, day: day,
                             text: PanchangText(span: span, day: day, language: config.language))
    }
}
