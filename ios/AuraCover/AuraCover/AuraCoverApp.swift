import SwiftUI

@main
struct AuraCoverApp: App {
    @StateObject private var bridge = BLECoverBridge()

    var body: some Scene {
        WindowGroup {
            ContentView()
                .environmentObject(bridge)
        }
    }
}
