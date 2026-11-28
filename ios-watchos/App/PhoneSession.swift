import Observation
import PanchangKit
import WatchConnectivity

/// Owns the configuration on the iPhone and mirrors every change to the watch.
@Observable
final class PhoneSession: NSObject, WCSessionDelegate {
    enum SyncState: Equatable {
        case idle, sent, noWatch, failed(String)
    }

    var config: PanchangConfig = ConfigStore.load() {
        didSet {
            guard config != oldValue else { return }
            ConfigStore.save(config)
            push()
        }
    }
    private(set) var syncState: SyncState = .idle

    override init() {
        super.init()
        guard WCSession.isSupported() else { return }
        WCSession.default.delegate = self
        WCSession.default.activate()
    }

    /// Application context is last-value-wins and is delivered even if the watch app is not
    /// running, which is the right semantics for settings.
    func push() {
        guard WCSession.isSupported(), WCSession.default.activationState == .activated,
              WCSession.default.isPaired, WCSession.default.isWatchAppInstalled else {
            syncState = .noWatch
            return
        }
        do {
            try WCSession.default.updateApplicationContext(ConfigStore.applicationContext(for: config))
            syncState = .sent
        } catch {
            syncState = .failed(error.localizedDescription)
        }
    }

    func session(_ session: WCSession, activationDidCompleteWith state: WCSessionActivationState, error: Error?) {
        Task { @MainActor in self.push() }
    }

    func sessionDidBecomeInactive(_ session: WCSession) {}

    func sessionDidDeactivate(_ session: WCSession) {
        WCSession.default.activate() // user switched watches
    }
}
