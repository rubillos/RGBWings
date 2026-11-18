import Foundation
import Combine
import CoreBluetooth

struct DiscoveredWing: Identifiable {
    let peripheral: CBPeripheral
    var name: String
    var rssi: Int
    var id: UUID { peripheral.identifier }
}

@MainActor
final class WingsBluetooth: NSObject, ObservableObject {
    @Published private(set) var devices: [DiscoveredWing] = []
    @Published private(set) var connected = false
    @Published private(set) var connecting = false
    @Published private(set) var scanning = false
    @Published private(set) var ready = false
    @Published private(set) var busy = false
    @Published private(set) var status = "Starting Bluetooth…"
    @Published private(set) var deviceName = "RGBWings"
    @Published private(set) var patterns: [WingPattern] = []
    var motionPatternIDs: Set<UInt16> { Set(motionPatterns.map(\.id)) }
    @Published private(set) var state: WingState?
    @Published private(set) var deviceInfo: WingDeviceInfo?
    @Published private(set) var batteries: WingBatteries?
    static let connectionTimeoutMessage = "Connection timed out."
    @Published var message: String?
    @Published private(set) var cycle = PatternCycle(
        markedIDs: Set((UserDefaults.standard.array(forKey: "markedPatternIDs") as? [Int] ?? []).compactMap { UInt16(exactly: $0) }),
        duration: UserDefaults.standard.object(forKey: "patternCycleTime") as? Double ?? 30
    )

    func togglePatternMark(_ pattern: WingPattern) {
        guard ready, !busy, state?.supportsCycling == true else { return }
        if cycle.markedIDs.contains(pattern.id) { cycle.markedIDs.remove(pattern.id) }
        else { cycle.markedIDs.insert(pattern.id) }
        if !patterns.contains(where: { cycle.markedIDs.contains($0.id) }) { cycle.setActive(false) }
        saveCyclePreferences()
        sendCycleConfiguration()
    }

    func setCycleTime(_ seconds: Double) {
        guard ready, !busy, state?.supportsCycling == true else { return }
        cycle.setDuration(seconds)
        saveCyclePreferences()
        sendCycleConfiguration()
    }

    func startCycling() {
        guard ready, !busy, state?.supportsCycling == true,
              patterns.contains(where: { cycle.markedIDs.contains($0.id) }) else { return }
        cycle.setActive(true)
        sendCycleConfiguration()
    }

    private func saveCyclePreferences() {
        UserDefaults.standard.set(cycle.markedIDs.sorted().map(Int.init), forKey: "markedPatternIDs")
        UserDefaults.standard.set(cycle.duration, forKey: "patternCycleTime")
    }

    private func sendCycleConfiguration() {
        var speeds: [UInt16: UInt16] = [:]
        for pattern in patterns {
            let saved = UserDefaults.standard.integer(forKey: speedKey(pattern.id))
            speeds[pattern.id] = UInt16((10...200).contains(saved) ? saved : 100)
        }
        if let state { speeds[state.leftPattern] = state.leftSpeed }
        var configuration = cycle
        configuration.markedIDs.formIntersection(Set(patterns.map(\.id)))
        queue = [Command(id: 8, payload: configuration.payload(speeds: speeds))]
        sendNext()
    }

    private func readCycleState() {
        guard let state else { return }
        if let configuration = state.cycle {
            guard cycle != configuration else { return }
            cycle = configuration
            saveCyclePreferences()
        } else if cycle.active {
            cycle.setActive(false)
        }
    }

    private var central: CBCentralManager!
    private var peripheral: CBPeripheral?
    private var attributes: [CBUUID: CBCharacteristic] = [:]
    private var subscribed: Set<CBUUID> = []
    private var basePatterns: [WingPattern] = []
    private var motionPatterns: [WingPattern] = []
    private var received: Set<CBUUID> = []
    private var deadline: DispatchWorkItem?
    private var sequence: UInt8 = 0
    private struct Command {
        let id: UInt8
        let payload: [UInt8]
        var rememberedSpeed: (UInt16, UInt16)? = nil
    }
    private struct Pending {
        let command: Command
        let sequence: UInt8
        var acknowledged = false
        var result: UInt8?
    }
    private var pending: Pending?
    private var queue: [Command] = []
    // Keep only the newest drag value while a BLE command/readback is in flight.
    private var queuedBrightness: UInt8?
    private var refreshing = false
    private var recovering: Set<CBUUID> = []

    override init() {
        super.init()
        central = CBCentralManager(delegate: self, queue: .main)
    }

    func scan() {
        guard central.state == .poweredOn, peripheral == nil else { return }
        devices = []
        message = nil
        scanning = true
        status = "Looking for wings nearby…"
        central.scanForPeripherals(withServices: [WingsProtocol.service])
    }

    func connect(_ device: DiscoveredWing) {
        guard central.state == .poweredOn, peripheral == nil else { return }
        central.stopScan(); scanning = false
        message = nil
        peripheral = device.peripheral
        deviceName = device.name
        connecting = true
        status = "Connecting to \(device.name)…"
        device.peripheral.delegate = self
        central.connect(device.peripheral)
        armTimeout(seconds: 15) { [weak self] in self?.fail(Self.connectionTimeoutMessage) }
    }

    func disconnect() {
        deadline?.cancel()
        if let peripheral { central.cancelPeripheralConnection(peripheral) }
    }

    private func fail(_ text: String) {
        queuedBrightness = nil
        message = text
        ready = false
        disconnect()
    }

    private func connectionErrorMessage(_ error: Error?) -> String? {
        if let bluetoothError = error as? CBError, bluetoothError.code == .connectionTimeout {
            return Self.connectionTimeoutMessage
        }
        return message ?? error?.localizedDescription
    }

    private func clearConnection() {
        deadline?.cancel(); deadline = nil
        peripheral?.delegate = nil; peripheral = nil
        cycle.setActive(false)
        connected = false; connecting = false; ready = false; busy = false
        attributes = [:]; subscribed = []; received = []
        basePatterns = []; motionPatterns = []; patterns = []; state = nil; deviceInfo = nil; batteries = nil
        pending = nil; queue = []; refreshing = false; recovering = []
        queuedBrightness = nil
    }

    private func armTimeout(seconds: Double, action: @escaping @MainActor () -> Void) {
        deadline?.cancel()
        let work = DispatchWorkItem { action() }
        deadline = work
        DispatchQueue.main.asyncAfter(deadline: .now() + seconds, execute: work)
    }

    private func speedKey(_ pattern: UInt16) -> String {
        "wingSpeed.\(peripheral?.identifier.uuidString ?? "unknown").\(pattern)"
    }

    func selectPattern(_ pattern: WingPattern) {
        guard ready, state != nil else { return }
        enqueuePattern(pattern)
    }

    private func enqueuePattern(_ pattern: WingPattern) {
        let saved = UserDefaults.standard.integer(forKey: speedKey(pattern.id))
        let speed = UInt16((10...200).contains(saved) ? saved : 100)
        // Brightness is global and is intentionally not changed on selection.
        queue = [Command(id: 1, payload: WingsProtocol.word(pattern.id))]
        if pattern.has_speed {
            queue.append(Command(id: 3, payload: WingsProtocol.word(speed), rememberedSpeed: (pattern.id, speed)))
        }
        sendNext()
    }

    func setBrightness(_ value: Double) {
        guard ready, recovering.isEmpty, state != nil else { return }
        queuedBrightness = UInt8(max(0, min(255, value.rounded())))
        sendNext()
    }

    func resetBatteryLevels() {
        guard ready, !busy else { return }
        queue = [Command(id: 7, payload: [])]
        sendNext()
    }

    func setSpeed(_ value: Double) {
        guard ready, !busy, let state, patterns.first(where: { $0.id == state.leftPattern })?.has_speed == true else { return }
        let speed = UInt16(max(10, min(200, value.rounded())))
        queue = [Command(id: 3, payload: WingsProtocol.word(speed), rememberedSpeed: (state.leftPattern, speed))]
        sendNext()
    }

    func setPatternColor(_ color: WingColor, patternID: UInt16) {
        guard ready, !busy, let state, !state.adjusting,
              state.leftPattern == patternID, let currentColor = state.patternColor, currentColor != color,
              patterns.first(where: { $0.id == patternID })?.hasColor == true else { return }
        let payload = WingsProtocol.word(patternID) + WingsProtocol.word(color.wireValue)
        queue = [Command(id: 6, payload: payload)]
        sendNext()
    }

    func setAdjust(enabled: Bool, index: UInt16, color: UInt8) {
        guard ready, !busy, let deviceInfo, index < deviceInfo.pixelCount else { return }
        queue = [Command(id: 5, payload: [enabled ? 1 : 0] + WingsProtocol.word(index) + [color])]
        sendNext()
    }

    func endAdjust() {
        guard ready, let state else { return }
        // Preserve an exit request even if the last repeated index write is pending.
        queue = [Command(id: 5, payload: [0] + WingsProtocol.word(state.pixelIndex) + [state.dotColor])]
        sendNext()
    }

    private func sendNext() {
        guard pending == nil, !refreshing, recovering.isEmpty else { return }
        if queue.isEmpty, let brightness = queuedBrightness {
            queuedBrightness = nil
            if state?.leftBrightness != brightness {
                queue.append(Command(id: 2, payload: [brightness]))
            }
        }
        guard !queue.isEmpty else { readCycleState(); busy = false; status = "Connected"; return }
        guard let peripheral, let characteristic = attributes[WingsProtocol.command] else { return }
        busy = true; message = nil; status = "Applying setting…"
        let command = queue.removeFirst()
        let currentSequence = sequence
        sequence &+= 1
        pending = Pending(command: command, sequence: currentSequence)
        peripheral.writeValue(Data([5, currentSequence, command.id, 0] + command.payload), for: characteristic, type: .withResponse)
        armTimeout(seconds: 2) { [weak self] in self?.recover() }
    }

    private func recover() {
        queuedBrightness = nil
        guard let peripheral else { return }
        pending = nil; queue = []; refreshing = false
        recovering = [WingsProtocol.result, WingsProtocol.state]
        message = "The controller did not confirm the setting. Check the controller connection. No command was retried."
        status = "Reading controller state…"
        for uuid in recovering {
            if let characteristic = attributes[uuid] { peripheral.readValue(for: characteristic) }
        }
        armTimeout(seconds: 3) { [weak self] in self?.fail("Controller is not responding. Reconnect to try again.") }
    }

    private func finishCommandIfPossible() {
        guard let pending, pending.acknowledged, let result = pending.result else { return }
        deadline?.cancel()
        self.pending = nil
        if result == 0 {
            if let (pattern, speed) = pending.command.rememberedSpeed {
                UserDefaults.standard.set(Int(speed), forKey: speedKey(pattern))
            }
        } else {
            queue = []
            queuedBrightness = nil
            if pending.command.id == 7 && result == 8 {
                message = "Battery Level Reset could not reach both gauges."
            } else if pending.command.id == 7 && (result == 2 || result == 5) {
                message = "This controller does not support Battery Level Reset."
            } else {
                message = WingsProtocol.rejection(result)
            }
        }
        // Read state after confirmation even if the notification arrived first.
        refreshing = true
        if let characteristic = attributes[WingsProtocol.state] { peripheral?.readValue(for: characteristic) }
        armTimeout(seconds: 3) { [weak self] in self?.fail("Unable to read the updated controller state.") }
    }

    private func updateReady() {
        guard !ready, subscribed.count == 3, received.isSuperset(of: [WingsProtocol.state, WingsProtocol.batteries, WingsProtocol.catalog, WingsProtocol.deviceInfo]), let state else { return }
        guard attributes[WingsProtocol.motionCatalog] == nil || received.contains(WingsProtocol.motionCatalog) else { return }
        do { patterns = try PatternCatalog.merging(basePatterns, with: motionPatterns) }
        catch { fail(error.localizedDescription); return }
        guard patterns.contains(where: { $0.id == state.leftPattern }), patterns.contains(where: { $0.id == state.rightPattern }) else {
            fail("The current pattern is missing from the controller catalog."); return
        }
        readCycleState()
        ready = true; status = "Connected"; deadline?.cancel()
        // Reconnection uses the controller's current value, never replays saved UI settings.
        if (10...200).contains(state.leftSpeed) {
            UserDefaults.standard.set(Int(state.leftSpeed), forKey: speedKey(state.leftPattern))
        }
    }
}

extension WingsBluetooth: @preconcurrency CBCentralManagerDelegate {
    func centralManagerDidUpdateState(_ central: CBCentralManager) {
        if central.state == .poweredOn { scan(); return }
        clearConnection(); devices = []; scanning = false
        switch central.state {
        case .poweredOff: status = "Turn on Bluetooth to find your wings."
        case .unauthorized: status = "Allow Bluetooth access in Settings to connect to your wings."
        case .unsupported: status = "Bluetooth LE is unavailable. Use a physical iPhone for connection testing."
        case .resetting: status = "Bluetooth is restarting…"
        default: status = "Starting Bluetooth…"
        }
    }

    func centralManager(_ central: CBCentralManager, didDiscover peripheral: CBPeripheral, advertisementData: [String: Any], rssi RSSI: NSNumber) {
        guard scanning, self.peripheral == nil else { return }
        let device = DiscoveredWing(peripheral: peripheral, name: advertisementData[CBAdvertisementDataLocalNameKey] as? String ?? peripheral.name ?? "RGBWings", rssi: RSSI.intValue)
        if let index = devices.firstIndex(where: { $0.id == device.id }) { devices[index] = device }
        else { devices.append(device) }
        // Scanning is filtered to the Wings service; connect to the first available controller.
        connect(device)
    }

    func centralManager(_ central: CBCentralManager, didConnect peripheral: CBPeripheral) {
        guard peripheral == self.peripheral else { return }
        connected = true; connecting = false; status = "Reading wing controls…"
        peripheral.discoverServices([WingsProtocol.service])
        armTimeout(seconds: 10) { [weak self] in self?.fail("Service discovery timed out. Check the controller firmware.") }
    }

    func centralManager(_ central: CBCentralManager, didFailToConnect peripheral: CBPeripheral, error: Error?) {
        guard peripheral == self.peripheral else { return }
        let reason = connectionErrorMessage(error) ?? "Could not connect. Try again."
        clearConnection(); scan(); message = reason
    }

    func centralManager(_ central: CBCentralManager, didDisconnectPeripheral peripheral: CBPeripheral, error: Error?) {
        guard peripheral == self.peripheral else { return }
        let reason = connectionErrorMessage(error)
        clearConnection(); scan(); message = reason
    }
}

extension WingsBluetooth: @preconcurrency CBPeripheralDelegate {
    func peripheral(_ peripheral: CBPeripheral, didDiscoverServices error: Error?) {
        guard error == nil, let service = peripheral.services?.first(where: { $0.uuid == WingsProtocol.service }) else {
            fail("The RGBWings service is unavailable."); return
        }
        peripheral.discoverCharacteristics(WingsProtocol.characteristics, for: service)
    }

    func peripheral(_ peripheral: CBPeripheral, didDiscoverCharacteristicsFor service: CBService, error: Error?) {
        guard error == nil else { fail("Unable to discover wing controls."); return }
        for characteristic in service.characteristics ?? [] { attributes[characteristic.uuid] = characteristic }
        let required: [(CBUUID, CBCharacteristicProperties)] = [
            (WingsProtocol.command, .write), (WingsProtocol.result, [.read, .indicate]),
            (WingsProtocol.state, [.read, .notify]), (WingsProtocol.batteries, [.read, .notify]),
            (WingsProtocol.catalog, .read), (WingsProtocol.deviceInfo, .read)
        ]
        guard required.allSatisfy({ attributes[$0.0]?.properties.contains($0.1) == true }) else {
            fail("Required BLE characteristics are missing. Update the controller firmware."); return
        }
        for uuid in [WingsProtocol.result, WingsProtocol.state, WingsProtocol.batteries] {
            peripheral.setNotifyValue(true, for: attributes[uuid]!)
        }
        for uuid in [WingsProtocol.state, WingsProtocol.batteries, WingsProtocol.catalog, WingsProtocol.deviceInfo] {
            peripheral.readValue(for: attributes[uuid]!)
        }
        if let motionCatalog = attributes[WingsProtocol.motionCatalog] {
            peripheral.readValue(for: motionCatalog)
        }
    }

    func peripheral(_ peripheral: CBPeripheral, didUpdateNotificationStateFor characteristic: CBCharacteristic, error: Error?) {
        guard error == nil, characteristic.isNotifying else { fail("Unable to subscribe to controller updates."); return }
        subscribed.insert(characteristic.uuid)
        updateReady()
    }

    func peripheral(_ peripheral: CBPeripheral, didWriteValueFor characteristic: CBCharacteristic, error: Error?) {
        guard characteristic.uuid == WingsProtocol.command, pending != nil else { return }
        guard error == nil else { recover(); return }
        pending?.acknowledged = true
        finishCommandIfPossible()
    }

    func peripheral(_ peripheral: CBPeripheral, didUpdateValueFor characteristic: CBCharacteristic, error: Error?) {
        guard error == nil, let data = characteristic.value else { fail("Unable to read controller data."); return }
        do {
            switch characteristic.uuid {
            case WingsProtocol.state:
                state = try WingState(data: data)
                if !busy { readCycleState() }
            case WingsProtocol.deviceInfo:
                deviceInfo = try WingDeviceInfo(data: data)
            case WingsProtocol.catalog:
                basePatterns = try PatternCatalog.decode(data)
            case WingsProtocol.motionCatalog:
                motionPatterns = try PatternCatalog.decode(data, extensionCatalog: true)
            case WingsProtocol.batteries:
                batteries = try WingBatteries(data: data)
            case WingsProtocol.result:
                let b = Array(data)
                guard b.count == 4 else { throw ProtocolError.invalid("Invalid command result") }
                guard b[0] == 5 else { throw ProtocolError.version }
                if let pending, b[1] == pending.sequence, b[2] == pending.command.id, b[3] != 255 {
                    self.pending?.result = b[3]
                    finishCommandIfPossible()
                }
            default: return
            }
            received.insert(characteristic.uuid)
            if !recovering.isEmpty {
                recovering.remove(characteristic.uuid)
                if recovering.isEmpty { deadline?.cancel(); readCycleState(); busy = false; status = "Connected" }
            } else if refreshing && characteristic.uuid == WingsProtocol.state {
                refreshing = false; deadline?.cancel(); sendNext()
            }
            updateReady()
        } catch { fail(error.localizedDescription) }
    }
}
