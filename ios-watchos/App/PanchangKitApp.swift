import SwiftUI

@main
struct PanchangKitApp: App {
    @State private var session = PhoneSession()

    var body: some Scene {
        WindowGroup {
            SettingsView(session: session)
        }
    }
}
