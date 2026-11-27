import CoreBluetooth
import Combine
import Foundation
import UIKit

@MainActor
final class BLECoverBridge: NSObject, ObservableObject {
    @Published var status = "Bluetooth starting…"
    @Published var isConnected = false
    @Published var title = ""
    @Published var artist = ""
    @Published var album = ""
    @Published var coverImage: UIImage?
    @Published var sourceLabel = "Dynamic bird fallback"

    private let uartService = CBUUID(string: "6E400001-B5A3-F393-E0A9-E50E24DCCA9E")
    private let uartRX = CBUUID(string: "6E400002-B5A3-F393-E0A9-E50E24DCCA9E")
    private let uartTX = CBUUID(string: "6E400003-B5A3-F393-E0A9-E50E24DCCA9E")
    private var central: CBCentralManager!
    private var earring: CBPeripheral?
    private var rx: CBCharacteristic?
    private var receiveBuffer = Data()
    private var sendQueue = [Data]()
    private var sending = false
    private var lookupTask: Task<Void, Never>?
    private let lookup = ArtworkLookup()

    override init() {
        super.init()
        central = CBCentralManager(delegate: self, queue: .main,
                                   options: [CBCentralManagerOptionRestoreIdentifierKey: "aura.cover.central"])
    }

    func toggleConnection() {
        if let device = earring, device.state == .connected { central.cancelPeripheralConnection(device) }
        else { startScan() }
    }

    private func startScan() {
        guard central.state == .poweredOn else { status = "Turn on Bluetooth"; return }
        if let connected = central.retrieveConnectedPeripherals(withServices: [uartService]).first {
            earring = connected; connected.delegate = self
            status = "Opening the existing iOS connection…"
            central.connect(connected)
            return
        }
        status = "Looking for AURA Earring…"
        /* Firmware advertises AMS solicitation, so foreground discovery matches
         * the local name instead of filtering by Nordic UART UUID. */
        central.scanForPeripherals(withServices: nil, options: [CBCentralManagerScanOptionAllowDuplicatesKey: false])
    }

    private func accept(_ data: Data) {
        receiveBuffer.append(data)
        while let newline = receiveBuffer.firstIndex(of: 0x0A) {
            let lineData = receiveBuffer.prefix(upTo: newline)
            receiveBuffer.removeSubrange(...newline)
            guard let line = String(data: lineData, encoding: .utf8) else { continue }
            handle(line.trimmingCharacters(in: .newlines))
        }
    }

    private func handle(_ line: String) {
        let fields = line.split(separator: "\t", omittingEmptySubsequences: false).map(String.init)
        guard fields.count >= 2, fields[0] == "META" else { return }
        let newTitle = fields[1]
        let newArtist = fields.count > 2 ? fields[2] : ""
        let newAlbum = fields.count > 3 ? fields[3] : ""
        guard !newTitle.isEmpty else { return }
        title = newTitle; artist = newArtist; album = newAlbum
        lookupTask?.cancel()
        coverImage = nil; sourceLabel = "Searching NetEase Cloud Music…"
        lookupTask = Task { [weak self] in
            guard let self else { return }
            do {
                let result = try await lookup.find(title: newTitle, artist: newArtist, album: newAlbum)
                guard !Task.isCancelled else { return }
                coverImage = result.image
                sourceLabel = result.source
                status = "Sending 64×64 cover to earring…"
                try enqueueArtwork(result.image)
            } catch {
                guard !Task.isCancelled else { return }
                sourceLabel = "No cover match · dynamic bird active"
                status = "Connected · waiting for the next track"
            }
        }
    }

    private func enqueueArtwork(_ image: UIImage) throws {
        guard let peripheral = earring, let rx else { return }
        let pixels = try image.rgb565(width: 64, height: 64)
        let maximum = peripheral.maximumWriteValueLength(for: .withResponse)
        /* Firmware line buffer is 128 bytes; 24 pixels = 96 hex chars and
         * leaves room for the command and a four-digit pixel offset. */
        let pixelsPerLine = max(2, min(24, (maximum - 18) / 4))
        var packets = [Data("ARTBEGIN\t4096\n".utf8)]
        var offset = 0
        while offset < pixels.count {
            let end = min(offset + pixelsPerLine, pixels.count)
            let hex = pixels[offset..<end].map { String(format: "%04X", $0) }.joined()
            packets.append(Data("ART\t\(offset)\t\(hex)\n".utf8))
            offset = end
        }
        packets.append(Data("ARTEND\n".utf8))
        sendQueue = packets
        sending = false
        sendNext()
    }

    private func sendNext() {
        guard !sending, !sendQueue.isEmpty, let peripheral = earring, let rx else {
            if sendQueue.isEmpty && isConnected && coverImage != nil { status = "Cover active on earring" }
            return
        }
        sending = true
        peripheral.writeValue(sendQueue.removeFirst(), for: rx, type: .withResponse)
    }
}

extension BLECoverBridge: CBCentralManagerDelegate {
    nonisolated func centralManagerDidUpdateState(_ central: CBCentralManager) {
        Task { @MainActor in
            status = central.state == .poweredOn ? "Ready to connect" : "Bluetooth unavailable"
            if central.state == .poweredOn { startScan() }
        }
    }

    nonisolated func centralManager(_ central: CBCentralManager, willRestoreState dict: [String : Any]) {
        Task { @MainActor in
            if let device = (dict[CBCentralManagerRestoredStatePeripheralsKey] as? [CBPeripheral])?.first {
                earring = device; device.delegate = self
                if device.state == .connected { device.discoverServices([uartService]) }
                else { central.connect(device) }
            }
        }
    }

    nonisolated func centralManager(_ central: CBCentralManager, didDiscover peripheral: CBPeripheral,
                                    advertisementData: [String : Any], rssi RSSI: NSNumber) {
        let advertised = advertisementData[CBAdvertisementDataLocalNameKey] as? String
        guard peripheral.name == "AURA Earring" || advertised == "AURA Earring" else { return }
        Task { @MainActor in
            central.stopScan(); earring = peripheral; peripheral.delegate = self
            status = "Connecting…"; central.connect(peripheral)
        }
    }

    nonisolated func centralManager(_ central: CBCentralManager, didConnect peripheral: CBPeripheral) {
        Task { @MainActor in
            isConnected = true; status = "Discovering cover channel…"
            peripheral.discoverServices([uartService])
        }
    }

    nonisolated func centralManager(_ central: CBCentralManager, didFailToConnect peripheral: CBPeripheral,
                                    error: Error?) {
        Task { @MainActor in status = "Connection failed: \(error?.localizedDescription ?? "unknown")" }
    }

    nonisolated func centralManager(_ central: CBCentralManager, didDisconnectPeripheral peripheral: CBPeripheral,
                                    error: Error?) {
        Task { @MainActor in
            isConnected = false; rx = nil; status = "Disconnected · tap to reconnect"
        }
    }
}

extension BLECoverBridge: CBPeripheralDelegate {
    nonisolated func peripheral(_ peripheral: CBPeripheral, didDiscoverServices error: Error?) {
        Task { @MainActor in
            guard error == nil, let service = peripheral.services?.first(where: { $0.uuid == uartService }) else {
                status = "Nordic UART service not found"; return
            }
            peripheral.discoverCharacteristics([uartRX, uartTX], for: service)
        }
    }

    nonisolated func peripheral(_ peripheral: CBPeripheral, didDiscoverCharacteristicsFor service: CBService,
                                error: Error?) {
        Task { @MainActor in
            guard error == nil else { status = "Characteristic discovery failed"; return }
            rx = service.characteristics?.first(where: { $0.uuid == uartRX })
            if let tx = service.characteristics?.first(where: { $0.uuid == uartTX }) {
                peripheral.setNotifyValue(true, for: tx)
                status = "Connected · play a song in NetEase Cloud Music"
            }
        }
    }

    nonisolated func peripheral(_ peripheral: CBPeripheral, didUpdateValueFor characteristic: CBCharacteristic,
                                error: Error?) {
        guard error == nil, let data = characteristic.value else { return }
        Task { @MainActor in accept(data) }
    }

    nonisolated func peripheral(_ peripheral: CBPeripheral, didWriteValueFor characteristic: CBCharacteristic,
                                error: Error?) {
        Task { @MainActor in
            sending = false
            if let error { sendQueue.removeAll(); status = "Cover transfer failed: \(error.localizedDescription)" }
            else { sendNext() }
        }
    }
}

private extension UIImage {
    func rgb565(width: Int, height: Int) throws -> [UInt16] {
        let format = UIGraphicsImageRendererFormat.default()
        format.scale = 1
        let rendered = UIGraphicsImageRenderer(size: CGSize(width: width, height: height), format: format).image { _ in
            let target = CGSize(width: width, height: height)
            let scale = max(target.width / size.width, target.height / size.height)
            let scaled = CGSize(width: size.width * scale, height: size.height * scale)
            draw(in: CGRect(x: (target.width-scaled.width)/2, y: (target.height-scaled.height)/2,
                            width: scaled.width, height: scaled.height))
        }
        guard let cg = rendered.cgImage else { throw ArtworkLookupError.invalidImage }
        var bytes = [UInt8](repeating: 0, count: width * height * 4)
        guard let context = CGContext(data: &bytes, width: width, height: height,
                                      bitsPerComponent: 8, bytesPerRow: width * 4,
                                      space: CGColorSpaceCreateDeviceRGB(),
                                      bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue) else {
            throw ArtworkLookupError.invalidImage
        }
        context.translateBy(x: 0, y: CGFloat(height)); context.scaleBy(x: 1, y: -1)
        context.draw(cg, in: CGRect(x: 0, y: 0, width: width, height: height))
        return stride(from: 0, to: bytes.count, by: 4).map { index in
            let r = UInt16(bytes[index]), g = UInt16(bytes[index+1]), b = UInt16(bytes[index+2])
            return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)
        }
    }
}
