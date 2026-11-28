import Foundation

/// Display strings shared by the apps and the complications.
public struct PanchangText: Equatable, Sendable {
    public let masa: String            // "Ashadha" / "Ashadha (Adhika)"
    public let masaWithYear: String    // "Ashadha 2082" (Vikram Samvat; Kartikadi count for Gujarati)
    public let samvat: String          // "Vikram Samvat 2082 · Shaka 1947"
    public let paksha: String          // "Shukla"
    public let tithi: String           // "Ekadashi"
    public let short: String           // "S 11"
    public let long: String            // "Shukla Ekadashi"
    public let inline: String          // "Ashadha · Shukla Ekadashi"

    public init(span: TithiSpan, day: PanchangDay?, language: PanchangLanguage) {
        let masaName = day.map { PanchangEngine.masaName($0.masa, language) } ?? ""
        masa = (day?.isAdhikaMasa ?? false) ? "\(masaName) (Adhika)" : masaName
        if let day {
            masaWithYear = "\(masa) \(day.vikramSamvat(for: language))"
            samvat = "Vikram Samvat \(day.vikramSamvat(for: language)) · Shaka \(day.shakaSamvat)"
        } else {
            masaWithYear = masa
            samvat = ""
        }
        paksha = PanchangEngine.pakshaName(span.paksha, language)
        tithi = PanchangEngine.tithiName(span.tithi, language)
        // `prefix(1)` on String is grapheme-aware, so "शु" stays one unit.
        short = "\(paksha.prefix(1)) \(span.tithiInPaksha)"
        long = "\(paksha) \(tithi)"
        inline = masa.isEmpty ? long : "\(masa) · \(long)"
    }
}
