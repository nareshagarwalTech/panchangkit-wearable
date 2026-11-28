import PanchangKit
import SwiftUI

struct SettingsView: View {
    @Bindable var session: PhoneSession

    var body: some View {
        NavigationStack {
            Form {
                Section("Today") { TodaySummary(config: session.config) }

                Section("Place") {
                    Picker("City", selection: placeBinding) {
                        ForEach(PanchangConfig.presets, id: \.placeName) { Text($0.placeName).tag($0.placeName) }
                        Text("Custom").tag("Custom")
                    }
                    LabeledContent("Latitude") {
                        TextField("Latitude", value: $session.config.latitude, format: .number.precision(.fractionLength(4)))
                            .multilineTextAlignment(.trailing)
                            .keyboardType(.numbersAndPunctuation)
                    }
                    LabeledContent("Longitude (east +)") {
                        TextField("Longitude", value: $session.config.longitude, format: .number.precision(.fractionLength(4)))
                            .multilineTextAlignment(.trailing)
                            .keyboardType(.numbersAndPunctuation)
                    }
                    if !coordinatesValid {
                        Text("Latitude must be −90 to 90 and longitude −180 to 180.")
                            .font(.footnote).foregroundStyle(.red)
                    }
                }

                Section {
                    Picker("Month ends at", selection: $session.config.tradition) {
                        Text("New moon (Amanta)").tag(Tradition.amanta)
                        Text("Full moon (Purnimanta)").tag(Tradition.purnimanta)
                    }
                    Picker("Language", selection: $session.config.language) {
                        ForEach(PanchangLanguage.allCases) { Text($0.nativeName).tag($0) }
                    }
                } header: {
                    Text("Calendar")
                } footer: {
                    Text("Calculated on this device with the Drik method and Lahiri ayanamsa. Nothing is sent to a server.")
                }

                Section("Apple Watch") {
                    Button("Send to watch") { session.push() }
                    switch session.syncState {
                    case .idle: EmptyView()
                    case .sent: Label("Sent. The complication updates in a moment.", systemImage: "checkmark.circle")
                    case .noWatch: Label("No paired watch with PanchangKit installed.", systemImage: "applewatch.slash")
                    case .failed(let reason): Label("Couldn't send: \(reason)", systemImage: "exclamationmark.triangle")
                    }
                }
            }
            .navigationTitle("PanchangKit")
        }
    }

    private var coordinatesValid: Bool {
        (-90...90).contains(session.config.latitude) && (-180...180).contains(session.config.longitude)
    }

    /// Choosing a preset replaces the coordinates but keeps language; editing coordinates makes it "Custom".
    private var placeBinding: Binding<String> {
        Binding(
            get: {
                PanchangConfig.presets.first {
                    $0.latitude == session.config.latitude && $0.longitude == session.config.longitude
                }?.placeName ?? "Custom"
            },
            set: { name in
                guard let preset = PanchangConfig.presets.first(where: { $0.placeName == name }) else {
                    session.config.placeName = "Custom"
                    return
                }
                var next = preset
                next.language = session.config.language
                next.tradition = session.config.tradition
                session.config = next
            }
        )
    }
}

private struct TodaySummary: View {
    let config: PanchangConfig

    var body: some View {
        TimelineView(.everyMinute) { context in
            let span = PanchangEngine.tithi(at: context.date)
            if let day = PanchangEngine.day(for: context.date, config: config) {
                let text = PanchangText(span: span, day: day, language: config.language)
                VStack(alignment: .leading, spacing: 4) {
                    Text(text.long).font(.title3.weight(.semibold))
                    Text("\(text.masa) · till \(span.end, format: .dateTime.hour().minute())")
                        .foregroundStyle(.secondary)
                    Text(text.samvat)
                    // Gregorian (solar calendar) date, year included.
                    Text(context.date, format: .dateTime.weekday(.abbreviated).day().month(.abbreviated).year())
                    Label("\(span.moonPhase.name), \(Int((PanchangEngine.moonIllumination(at: context.date) * 100).rounded()))% lit",
                          systemImage: span.moonPhase.symbolName)
                    Group {
                        Text("\(PanchangEngine.nakshatraName(day.nakshatra, config.language)) till \(day.nakshatraEndsAt, format: .dateTime.hour().minute())")
                        Text("Sunrise \(day.sunrise, format: .dateTime.hour().minute()) · Sunset \(day.sunset, format: .dateTime.hour().minute())")
                        Text("Rahu Kalam \(day.rahuKalam.start, format: .dateTime.hour().minute())–\(day.rahuKalam.end, format: .dateTime.hour().minute())")
                    }
                    .font(.footnote).foregroundStyle(.secondary)
                    let tags = Self.tags(for: day, language: config.language)
                    if !tags.isEmpty {
                        Text(tags.joined(separator: " · ")).font(.footnote.weight(.semibold))
                    }
                }
            } else {
                Text("The Sun doesn't rise or set here today, so there is no sunrise panchang.")
                    .foregroundStyle(.secondary)
            }
        }
    }

    /// Vrat days and unusual tithis for the panchang day.
    private static func tags(for day: PanchangDay, language: PanchangLanguage) -> [String] {
        var tags: [String] = []
        if day.flags.contains(.ekadashi) { tags.append("Ekadashi") }
        if day.flags.contains(.pradosh) { tags.append("Pradosh") }
        if day.flags.contains(.sankashti) { tags.append("Sankashti Chaturthi") }
        if day.flags.contains(.purnima) { tags.append("Purnima") }
        if day.flags.contains(.amavasya) { tags.append("Amavasya") }
        if let kshaya = day.kshayaTithi { tags.append("Kshaya: \(PanchangEngine.tithiName(kshaya, language))") }
        if day.isVriddhiTithi { tags.append("Vriddhi tithi") }
        return tags
    }
}
