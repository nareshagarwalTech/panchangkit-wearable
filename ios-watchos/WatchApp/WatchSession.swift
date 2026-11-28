import Observation
import PanchangKit
import WatchConnectivity
import WidgetKit

/// Receives the configuration from the iPhone, stores it in the App Group, and reloads
/// the complication timelines so the watch face picks it up immediately.
@Observable
final class WatchSession: NSObject, WCSessionDelegate {
    private(set) var config = ConfigStore.load()

    override init() {
        super.init()
        guard WCSession.isSupported() else { return }
        WCSession.default.delegate = self
        WCSession.default.activate()
    }

    func session(_ session: WCSession, activationDidCompleteWith state: WCSessionActivationState, error: Error?) {
        // A context sent while the watch app was not running is waiting here.
        apply(session.receivedApplicationContext)
    }

    func session(_ session: WCSession, didReceiveApplicationContext applicationContext: [String: Any]) {
        apply(applicationContext)
    }

    private func apply(_ context: [String: Any]) {
        guard let received = ConfigStore.config(fromApplicationContext: context) else { return }
        ConfigStore.save(received)
        WidgetCenter.shared.reloadAllTimelines()
        Task { @MainActor in self.config = received }
    }
}
