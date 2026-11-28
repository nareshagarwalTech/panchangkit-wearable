import CPanchang
import Foundation

/// Swift face of the C99 engine in /core-c. Stateless; safe to call from any thread,
/// including a WidgetKit timeline provider.
public enum PanchangEngine {

    // MARK: Day

    /// Panchang of the local civil date containing `date`.
    /// Returns nil where the Sun does not rise or set that day, or for an invalid config.
    public static func day(for date: Date, config: PanchangConfig,
                           timeZone: TimeZone = .current) -> PanchangDay? {
        var cfg = cConfig(config, at: date, timeZone: timeZone)
        var out = panchang_day_t()
        guard panchang_compute_day(&cfg, ts(date), &out) == PANCHANG_OK.rawValue else { return nil }

        return PanchangDay(
            year: Int(out.year), month: Int(out.month), day: Int(out.day), weekday: Int(out.weekday),
            sunrise: instant(out.sunrise_ts), sunset: instant(out.sunset_ts),
            nextSunrise: instant(out.next_sunrise_ts),
            moonrise: out.moonrise_ts == 0 ? nil : instant(out.moonrise_ts),
            tithi: Int(out.tithi_index),
            paksha: Paksha(rawValue: Int(out.paksha)) ?? .shukla,
            tithiInPaksha: Int(out.tithi_in_paksha),
            tithiEndsAt: instant(out.tithi_ends_at),
            nextTithi: Int(out.next_tithi_index),
            nextTithiEndsAt: instant(out.next_tithi_ends_at),
            kshayaTithi: out.is_kshaya_tithi ? Int(out.kshaya_tithi_index) : nil,
            isVriddhiTithi: out.is_vriddhi_tithi,
            nakshatra: Int(out.nakshatra_index),
            nakshatraEndsAt: instant(out.nakshatra_ends_at),
            masa: Int(out.masa_index),
            amantaMasa: Int(out.amanta_masa_index),
            isAdhikaMasa: out.is_adhika_masa,
            rahuKalam: DateInterval(start: instant(out.rahu_start_ts), end: instant(out.rahu_end_ts)),
            flags: VratFlags(rawValue: out.flags),
            moonPhase: MoonPhase(rawValue: Int(out.moon_phase)) ?? .new,
            moonIlluminationPercent: Int(out.moon_illumination_pct),
            shakaSamvat: Int(out.shaka_samvat),
            vikramSamvat: Int(out.vikram_samvat),
            vikramSamvatKartikadi: Int(out.vikram_samvat_kartikadi)
        )
    }

    // MARK: Instant

    /// Tithi prevailing at `date` and the instant it ends.
    public static func tithi(at date: Date) -> TithiSpan {
        var ends: Int64 = 0
        let index = panchang_tithi_at(ts(date), &ends)
        return TithiSpan(tithi: Int(index), start: date, end: instant(ends))
    }

    /// Consecutive tithi spans covering `from ..< from + hours`. Each begins where the
    /// previous one ended, so a timeline built from it flips at the exact transition.
    public static func tithiTimeline(from: Date, hours: Double = 72) -> [TithiSpan] {
        let limit = from.addingTimeInterval(hours * 3600)
        var spans: [TithiSpan] = []
        var cursor = from
        while cursor < limit, spans.count < 16 {
            let span = tithi(at: cursor)
            spans.append(span)
            cursor = span.end.addingTimeInterval(1)
        }
        return spans
    }

    // MARK: Moon

    public static func moonPhase(forTithi tithi: Int) -> MoonPhase {
        MoonPhase(rawValue: Int(panchang_moon_phase_for_tithi(UInt8(clamping: tithi)))) ?? .new
    }

    public static func moonPhase(at date: Date) -> MoonPhase {
        MoonPhase(rawValue: Int(panchang_moon_phase_at(ts(date)))) ?? .new
    }

    /// Lit fraction of the Moon's disc, 0.0 (new) to 1.0 (full).
    public static func moonIllumination(at date: Date) -> Double {
        panchang_moon_illumination(ts(date))
    }

    // MARK: Offline schedules

    /// 30-day binary table for RTOS watches (498 bytes). See docs/OEM_BLE_SPEC.md.
    public static func blePayload(from date: Date, days: Int = 30, config: PanchangConfig,
                                  timeZone: TimeZone = .current) -> Data? {
        guard (1...60).contains(days) else { return nil }
        var cfg = cConfig(config, at: date, timeZone: timeZone)
        let capacity = 16 + days * 16 + 2
        var buffer = [UInt8](repeating: 0, count: capacity)
        var length = 0
        let rc = panchang_pack_ble_binary(&cfg, ts(date), UInt8(days), &buffer, capacity, &length)
        return rc == PANCHANG_OK.rawValue ? Data(buffer.prefix(length)) : nil
    }

    public static func scheduleJSON(from date: Date, days: Int = 30, config: PanchangConfig,
                                    timeZone: TimeZone = .current) -> String? {
        guard (1...60).contains(days) else { return nil }
        var cfg = cConfig(config, at: date, timeZone: timeZone)
        let capacity = 4096
        var buffer = [CChar](repeating: 0, count: capacity)
        var length = 0
        let rc = panchang_generate_schedule_json(&cfg, ts(date), UInt8(days), &buffer, capacity, &length)
        guard rc == PANCHANG_OK.rawValue else { return nil }
        return String(decoding: buffer.prefix(length).map { UInt8(bitPattern: $0) }, as: UTF8.self)
    }

    // MARK: Names

    public static func masaName(_ masa: Int, _ language: PanchangLanguage) -> String {
        String(cString: panchang_masa_name(cLang(language), UInt8(clamping: masa)))
    }

    public static func pakshaName(_ paksha: Paksha, _ language: PanchangLanguage) -> String {
        String(cString: panchang_paksha_name(cLang(language), UInt8(paksha.rawValue)))
    }

    public static func tithiName(_ tithi: Int, _ language: PanchangLanguage) -> String {
        String(cString: panchang_tithi_name(cLang(language), UInt8(clamping: tithi)))
    }

    public static func nakshatraName(_ nakshatra: Int, _ language: PanchangLanguage) -> String {
        String(cString: panchang_nakshatra_name(cLang(language), UInt8(clamping: nakshatra)))
    }

    // MARK: Bridging helpers

    private static func cConfig(_ c: PanchangConfig, at date: Date, timeZone: TimeZone) -> panchang_config_t {
        panchang_config_t(
            latitude_deg: c.latitude,
            longitude_deg: c.longitude,
            // Offset in force on that date, so DST zones (Houston) stay correct.
            utc_offset_sec: Int32(timeZone.secondsFromGMT(for: date)),
            tradition: c.tradition == .purnimanta ? PANCHANG_PURNIMANTA : PANCHANG_AMANTA
        )
    }

    private static func cLang(_ l: PanchangLanguage) -> panchang_lang_t {
        panchang_lang_t(rawValue: UInt32(l.rawValue))
    }

    private static func ts(_ date: Date) -> Int64 { Int64(date.timeIntervalSince1970.rounded(.down)) }
    private static func instant(_ ts: Int64) -> Date { Date(timeIntervalSince1970: TimeInterval(ts)) }
}
