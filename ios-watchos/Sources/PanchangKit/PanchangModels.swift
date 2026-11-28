import Foundation

public enum Tradition: Int, Codable, CaseIterable, Sendable {
    case amanta = 0      // month ends at new moon
    case purnimanta = 1  // month ends at full moon
}

public enum Paksha: Int, Codable, Sendable {
    case shukla = 0
    case krishna = 1
}

/// Eight octants of the Moon–Sun elongation. Order matches `panchang_moon_phase_t` in panchang.h.
public enum MoonPhase: Int, Codable, CaseIterable, Sendable {
    case new = 0, waxingCrescent, firstQuarter, waxingGibbous, full, waningGibbous, lastQuarter, waningCrescent

    public var name: String {
        switch self {
        case .new: "New Moon"
        case .waxingCrescent: "Waxing Crescent"
        case .firstQuarter: "First Quarter"
        case .waxingGibbous: "Waxing Gibbous"
        case .full: "Full Moon"
        case .waningGibbous: "Waning Gibbous"
        case .lastQuarter: "Last Quarter"
        case .waningCrescent: "Waning Crescent"
        }
    }

    /// SF Symbols name for this phase.
    public var symbolName: String {
        switch self {
        case .new: "moonphase.new.moon"
        case .waxingCrescent: "moonphase.waxing.crescent"
        case .firstQuarter: "moonphase.first.quarter"
        case .waxingGibbous: "moonphase.waxing.gibbous"
        case .full: "moonphase.full.moon"
        case .waningGibbous: "moonphase.waning.gibbous"
        case .lastQuarter: "moonphase.last.quarter"
        case .waningCrescent: "moonphase.waning.crescent"
        }
    }
}

/// Order matches `panchang_lang_t` in panchang.h.
public enum PanchangLanguage: Int, Codable, CaseIterable, Identifiable, Sendable {
    case english = 0, hindi, gujarati, marathi, telugu, tamil, kannada

    public var id: Int { rawValue }

    public var nativeName: String {
        switch self {
        case .english: "English"
        case .hindi: "हिन्दी"
        case .gujarati: "ગુજરાતી"
        case .marathi: "मराठी"
        case .telugu: "తెలుగు"
        case .tamil: "தமிழ்"
        case .kannada: "ಕನ್ನಡ"
        }
    }
}

public struct PanchangConfig: Codable, Equatable, Sendable {
    public var latitude: Double
    public var longitude: Double   // east positive
    public var tradition: Tradition
    public var language: PanchangLanguage
    public var placeName: String

    public init(latitude: Double, longitude: Double, tradition: Tradition = .amanta,
                language: PanchangLanguage = .english, placeName: String = "") {
        self.latitude = latitude
        self.longitude = longitude
        self.tradition = tradition
        self.language = language
        self.placeName = placeName
    }

    public static let newDelhi = PanchangConfig(latitude: 28.6139, longitude: 77.2090,
                                                tradition: .purnimanta, placeName: "New Delhi")
    public static let presets: [PanchangConfig] = [
        .newDelhi,
        PanchangConfig(latitude: 19.0760, longitude: 72.8777, placeName: "Mumbai"),
        PanchangConfig(latitude: 13.0827, longitude: 80.2707, placeName: "Chennai"),
        PanchangConfig(latitude: 29.7604, longitude: -95.3698, placeName: "Houston"),
    ]
}

public struct VratFlags: OptionSet, Sendable {
    public let rawValue: UInt16
    public init(rawValue: UInt16) { self.rawValue = rawValue }

    public static let ekadashi = VratFlags(rawValue: 0x01)
    public static let pradosh = VratFlags(rawValue: 0x02)
    public static let sankashti = VratFlags(rawValue: 0x04)
    public static let purnima = VratFlags(rawValue: 0x08)
    public static let amavasya = VratFlags(rawValue: 0x10)
    public static let kshaya = VratFlags(rawValue: 0x20)
    public static let vriddhi = VratFlags(rawValue: 0x40)
    public static let adhika = VratFlags(rawValue: 0x80)
}

/// One local civil day, as prevailing at sunrise.
public struct PanchangDay: Equatable, Sendable {
    /// Gregorian (solar calendar) year of the local date, e.g. 2025.
    public let year: Int
    public let month: Int
    public let day: Int
    public let weekday: Int            // 0 = Sunday
    public let sunrise: Date
    public let sunset: Date
    public let nextSunrise: Date
    public let moonrise: Date?
    public let tithi: Int              // 1...30
    public let paksha: Paksha
    public let tithiInPaksha: Int      // 1...15
    public let tithiEndsAt: Date
    public let nextTithi: Int
    public let nextTithiEndsAt: Date
    public let kshayaTithi: Int?
    public let isVriddhiTithi: Bool
    public let nakshatra: Int          // 1...27
    public let nakshatraEndsAt: Date
    public let masa: Int               // 0 = Chaitra, per configured tradition
    public let amantaMasa: Int
    public let isAdhikaMasa: Bool
    public let rahuKalam: DateInterval
    public let flags: VratFlags
    /// Phase and lit percentage of the disc at sunrise.
    public let moonPhase: MoonPhase
    public let moonIlluminationPercent: Int
    /// Shaka era year; turns over at Chaitra Shukla 1 (Gudi Padwa / Ugadi).
    public let shakaSamvat: Int
    /// Vikram era year, Chaitradi reckoning (North India): turns over at Chaitra Shukla 1.
    public let vikramSamvat: Int
    /// Vikram era year, Kartikadi reckoning (Gujarat): turns over the day after Diwali.
    public let vikramSamvatKartikadi: Int

    /// The Vikram year as people using `language` usually count it.
    public func vikramSamvat(for language: PanchangLanguage) -> Int {
        language == .gujarati ? vikramSamvatKartikadi : vikramSamvat
    }
}

/// A tithi that prevails over `start ..< end`.
public struct TithiSpan: Equatable, Sendable {
    public let tithi: Int
    public let start: Date
    public let end: Date

    public init(tithi: Int, start: Date, end: Date) {
        self.tithi = tithi
        self.start = start
        self.end = end
    }

    public var paksha: Paksha { tithi <= 15 ? .shukla : .krishna }
    public var tithiInPaksha: Int { tithi <= 15 ? tithi : tithi - 15 }

    /// Phase at the middle of this tithi; constant over the span, so one symbol per timeline entry.
    public var moonPhase: MoonPhase { PanchangEngine.moonPhase(forTithi: tithi) }
}
