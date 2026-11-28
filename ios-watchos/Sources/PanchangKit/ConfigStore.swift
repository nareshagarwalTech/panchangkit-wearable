import Foundation

/// Configuration shared by the watch app and its widget extension through an App Group,
/// and mirrored phone -> watch as a WatchConnectivity application context.
public enum ConfigStore {
    public static let appGroup = "group.com.nareshagarwal.panchangkit"
    public static let contextKey = "panchang.config"

    private static var defaults: UserDefaults { UserDefaults(suiteName: appGroup) ?? .standard }

    public static func load() -> PanchangConfig {
        guard let data = defaults.data(forKey: contextKey),
              let config = try? JSONDecoder().decode(PanchangConfig.self, from: data) else {
            return .newDelhi
        }
        return config
    }

    public static func save(_ config: PanchangConfig) {
        guard let data = try? JSONEncoder().encode(config) else { return }
        defaults.set(data, forKey: contextKey)
    }

    /// Payload for `WCSession.updateApplicationContext`.
    public static func applicationContext(for config: PanchangConfig) -> [String: Any] {
        guard let data = try? JSONEncoder().encode(config) else { return [:] }
        return [contextKey: data]
    }

    public static func config(fromApplicationContext context: [String: Any]) -> PanchangConfig? {
        guard let data = context[contextKey] as? Data else { return nil }
        return try? JSONDecoder().decode(PanchangConfig.self, from: data)
    }
}
