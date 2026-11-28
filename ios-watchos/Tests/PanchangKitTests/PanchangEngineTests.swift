import XCTest
@testable import PanchangKit

final class PanchangEngineTests: XCTestCase {
    private let ist = TimeZone(identifier: "Asia/Kolkata")!

    private func utc(_ iso: String) -> Date { ISO8601DateFormatter().date(from: iso)! }

    func testHoli2025IsPhalgunaPurnima() throws {
        let day = try XCTUnwrap(PanchangEngine.day(for: utc("2025-03-14T06:30:00Z"), config: .newDelhi, timeZone: ist))
        XCTAssertEqual([day.year, day.month, day.day, day.weekday], [2025, 3, 14, 5])
        XCTAssertEqual(day.tithi, 15)
        XCTAssertEqual(day.paksha, .shukla)
        XCTAssertEqual(day.masa, 11)
        XCTAssertFalse(day.isAdhikaMasa)
        XCTAssertTrue(day.flags.contains(.purnima))
        XCTAssertEqual(day.moonPhase, .full)
        XCTAssertGreaterThanOrEqual(day.moonIlluminationPercent, 99)
        // Swiss Ephemeris reference values, +-2 minutes.
        XCTAssertEqual(day.sunrise.timeIntervalSince1970, 1_741_914_125, accuracy: 120)
        XCTAssertEqual(day.tithiEndsAt.timeIntervalSince1970, 1_741_935_281, accuracy: 120)
    }

    func testTraditionChangesKrishnaPakshaMonth() throws {
        let diwali = utc("2025-10-21T06:30:00Z")
        let purnimanta = try XCTUnwrap(PanchangEngine.day(for: diwali, config: .newDelhi, timeZone: ist))
        var amantaConfig = PanchangConfig.newDelhi
        amantaConfig.tradition = .amanta
        let amanta = try XCTUnwrap(PanchangEngine.day(for: diwali, config: amantaConfig, timeZone: ist))
        XCTAssertTrue(purnimanta.flags.contains(.amavasya))
        XCTAssertEqual([purnimanta.shakaSamvat, purnimanta.vikramSamvat, purnimanta.vikramSamvatKartikadi], [1947, 2082, 2081])
        XCTAssertEqual(purnimanta.vikramSamvat(for: .gujarati), 2081)
        XCTAssertEqual(PanchangText(span: PanchangEngine.tithi(at: diwali), day: purnimanta, language: .english).masaWithYear, "Kartika 2082")
        XCTAssertEqual(purnimanta.masa, 7) // Kartika
        XCTAssertEqual(amanta.masa, 6)     // Ashwin
    }

    func testAdhikaShravana2023() throws {
        let day = try XCTUnwrap(PanchangEngine.day(for: utc("2023-07-25T06:30:00Z"), config: .newDelhi, timeZone: ist))
        XCTAssertTrue(day.isAdhikaMasa)
        XCTAssertEqual(day.masa, 4)
    }

    func testTimelineIsContiguous() {
        let spans = PanchangEngine.tithiTimeline(from: utc("2025-03-14T06:30:00Z"), hours: 72)
        XCTAssertTrue((3...5).contains(spans.count))
        for (a, b) in zip(spans, spans.dropFirst()) {
            XCTAssertEqual(b.start, a.end.addingTimeInterval(1))
            XCTAssertEqual(b.tithi, a.tithi % 30 + 1)
        }
    }

    func testMoonPhase() {
        XCTAssertEqual(PanchangEngine.moonPhase(forTithi: 15), .full)
        XCTAssertEqual(PanchangEngine.moonPhase(forTithi: 30), .new)
        XCTAssertEqual(PanchangEngine.moonPhase(forTithi: 8), .firstQuarter)
        XCTAssertEqual(PanchangEngine.moonPhase(forTithi: 23), .lastQuarter)
        XCTAssertEqual(PanchangEngine.moonPhase(at: utc("2025-03-22T11:29:00Z")), .lastQuarter)
        XCTAssertEqual(PanchangEngine.moonIllumination(at: utc("2025-03-06T16:32:00Z")), 0.5, accuracy: 0.01)
        XCTAssertGreaterThan(PanchangEngine.moonIllumination(at: utc("2025-03-14T06:54:39Z")), 0.998)
        XCTAssertEqual(TithiSpan(tithi: 11, start: .now, end: .now).moonPhase, .waxingGibbous)
        XCTAssertEqual(MoonPhase.full.symbolName, "moonphase.full.moon")
    }

    func testNamesAndSchedules() {
        XCTAssertEqual(PanchangEngine.tithiName(11, .english), "Ekadashi")
        XCTAssertEqual(PanchangEngine.tithiName(15, .hindi), "पूर्णिमा")
        XCTAssertEqual(PanchangEngine.masaName(11, .gujarati), "ફાગણ")
        XCTAssertEqual(PanchangEngine.tithiName(99, .english), "")
        let start = utc("2025-06-01T00:00:00Z")
        XCTAssertEqual(PanchangEngine.blePayload(from: start, config: .newDelhi, timeZone: ist)?.count, 498)
        XCTAssertLessThan(PanchangEngine.scheduleJSON(from: start, config: .newDelhi, timeZone: ist)?.utf8.count ?? .max, 2048)
    }

    func testPolarDayReturnsNil() {
        let svalbard = PanchangConfig(latitude: 78.22, longitude: 15.65)
        XCTAssertNil(PanchangEngine.day(for: utc("2025-06-21T12:00:00Z"), config: svalbard,
                                        timeZone: TimeZone(identifier: "UTC")!))
    }

    func testConfigRoundTripsThroughApplicationContext() {
        let config = PanchangConfig(latitude: 19.076, longitude: 72.8777, tradition: .amanta,
                                    language: .marathi, placeName: "Mumbai")
        let context = ConfigStore.applicationContext(for: config)
        XCTAssertEqual(ConfigStore.config(fromApplicationContext: context), config)
    }
}
