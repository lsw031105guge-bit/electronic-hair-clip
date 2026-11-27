import SwiftUI

struct ContentView: View {
    @EnvironmentObject private var bridge: BLECoverBridge

    var body: some View {
        ZStack {
            LinearGradient(colors: [Color(red: 0.03, green: 0.04, blue: 0.10),
                                    Color(red: 0.08, green: 0.07, blue: 0.18)],
                           startPoint: .topLeading, endPoint: .bottomTrailing)
                .ignoresSafeArea()
            VStack(spacing: 24) {
                VStack(spacing: 5) {
                    Text("AURA COVER")
                        .font(.system(size: 13, weight: .semibold, design: .rounded))
                        .tracking(3)
                        .foregroundStyle(.white.opacity(0.72))
                    Text("Album art bridge")
                        .font(.system(size: 28, weight: .medium, design: .rounded))
                        .foregroundStyle(.white)
                }

                ZStack {
                    Circle().fill(.white.opacity(0.055)).frame(width: 244, height: 244)
                    Circle().stroke(.purple.opacity(0.42), lineWidth: 1).frame(width: 224, height: 224)
                    if let image = bridge.coverImage {
                        Image(uiImage: image)
                            .resizable().scaledToFill()
                            .frame(width: 194, height: 194).clipShape(Circle())
                            .overlay(Circle().stroke(.white.opacity(0.35), lineWidth: 1))
                    } else {
                        Image(systemName: "bird.fill")
                            .font(.system(size: 82, weight: .light))
                            .foregroundStyle(.cyan.opacity(0.82), .purple.opacity(0.9))
                    }
                    Circle().fill(Color(red: 0.03, green: 0.04, blue: 0.09))
                        .frame(width: 31, height: 31)
                    Circle().stroke(.cyan.opacity(0.8), lineWidth: 2).frame(width: 18, height: 18)
                }

                VStack(spacing: 7) {
                    Text(bridge.title.isEmpty ? "Waiting for music" : bridge.title)
                        .font(.system(size: 22, weight: .semibold, design: .rounded))
                        .foregroundStyle(.white).lineLimit(1)
                    Text(bridge.artist.isEmpty ? "Play a song on your iPhone" : bridge.artist)
                        .font(.system(size: 15, design: .rounded))
                        .foregroundStyle(.white.opacity(0.58)).lineLimit(1)
                    Text(bridge.sourceLabel)
                        .font(.system(size: 12, weight: .medium, design: .rounded))
                        .foregroundStyle(.cyan.opacity(0.85))
                }

                Button {
                    bridge.toggleConnection()
                } label: {
                    HStack(spacing: 9) {
                        Circle().fill(bridge.isConnected ? Color.cyan : Color.white.opacity(0.4))
                            .frame(width: 7, height: 7)
                        Text(bridge.isConnected ? "Connected to AURA Earring" : "Connect AURA Earring")
                            .font(.system(size: 15, weight: .semibold, design: .rounded))
                    }
                    .frame(maxWidth: .infinity).padding(.vertical, 15)
                    .background(.white.opacity(0.09), in: Capsule())
                    .overlay(Capsule().stroke(.white.opacity(0.16), lineWidth: 1))
                }
                .buttonStyle(.plain).foregroundStyle(.white)

                Text(bridge.status)
                    .font(.system(size: 12, design: .monospaced))
                    .foregroundStyle(.white.opacity(0.45))
                    .multilineTextAlignment(.center)
            }
            .padding(28)
        }
    }
}
