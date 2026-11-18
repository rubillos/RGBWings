import Foundation
import CoreBluetooth

enum WingsProtocol {
    static let service = uuid(0)
    static let command = uuid(1)
    static let result = uuid(2)
    static let state = uuid(3)
    static let batteries = uuid(4)
    static let catalog = uuid(5)
    static let deviceInfo = uuid(6)
    static let motionCatalog = uuid(7)
    static let characteristics = [command, result, state, batteries, catalog, deviceInfo, motionCatalog]
    static func uuid(_ suffix: Int) -> CBUUID {
        CBUUID(string: String(format: "9c7a%04x-6e89-4b4a-a2c4-3f9049e62410", suffix))
    }
    static func word(_ value: UInt16) -> [UInt8] {
        [UInt8(value & 255), UInt8(value >> 8)]
    }
    static func rejection(_ status: UInt8) -> String {
        switch status {
        case 1: "Unsupported protocol version"
        case 2: "Unknown command"
        case 3: "Invalid command length"
        case 4: "Invalid target or wing mode"
        case 5: "Setting is out of range"
        case 6: "Pattern is unavailable"
        case 7: "Controller is busy"
        case 8: "Controller reported an internal error"
        default: "Unexpected command result (\(status))"
        }
    }
}

enum WingColor: Equatable {
    case spectrum(UInt16)
    case channels(UInt8)

    init?(wireValue: UInt16) {
        switch wireValue {
        case 0..<360: self = .spectrum(wireValue)
        case 0x1000...0x100f: self = .channels(UInt8(wireValue & 15))
        default: return nil
        }
    }

    var wireValue: UInt16 {
        switch self {
        case .spectrum(let hue): hue
        case .channels(let mask): 0x1000 | UInt16(mask)
        }
    }
}

struct WingPattern: Decodable, Identifiable, Equatable {
    let id: UInt16
    let name: String
    let flags: UInt8
    var mirrors: Bool { flags & 1 != 0 }
    var has_speed: Bool { flags & 2 != 0 }
    var hasColor: Bool { flags & 4 != 0 }
}

struct PatternCatalog: Decodable {
    let version: UInt8
    let patterns: [WingPattern]

    static func decode(_ data: Data, extensionCatalog: Bool = false) throws -> [WingPattern] {
        guard data.count <= 512 else { throw ProtocolError.invalid("Pattern catalog is too large") }
        if data.first == 5 {
            let bytes = Array(data)
            guard bytes.count >= 2 else { throw ProtocolError.invalid("Truncated catalog") }
            var offset = 2
            var entries: [WingPattern] = []
            for _ in 0..<Int(bytes[1]) {
                guard offset + 2 < bytes.count,
                      let end = bytes[(offset + 2)...].firstIndex(of: 0),
                      let name = String(bytes: bytes[(offset + 2)..<end], encoding: .utf8),
                      !name.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty,
                      bytes[offset + 1] <= 7
                else { throw ProtocolError.invalid("Invalid compact catalog") }
                entries.append(WingPattern(id: UInt16(bytes[offset]), name: name, flags: bytes[offset + 1]))
                offset = end + 1
            }
            guard offset == bytes.count, !entries.isEmpty,
                  entries.contains(where: { $0.id == 0 }) != extensionCatalog,
                  Set(entries.map(\.id)).count == entries.count
            else { throw ProtocolError.invalid("Invalid compact catalog") }
            return entries
        }
        guard !extensionCatalog else { throw ProtocolError.invalid("Invalid motion catalog") }
        let catalog = try JSONDecoder().decode(Self.self, from: data)
        guard catalog.version == 5 else { throw ProtocolError.version }
        guard !catalog.patterns.isEmpty,
              catalog.patterns.contains(where: { $0.id == 0 }),
              Set(catalog.patterns.map(\.id)).count == catalog.patterns.count,
              catalog.patterns.allSatisfy({ !$0.name.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty && $0.flags <= 3 })
        else { throw ProtocolError.invalid("Invalid pattern catalog") }
        return catalog.patterns
    }

    static func merging(_ base: [WingPattern], with extra: [WingPattern]) throws -> [WingPattern] {
        let combined = base + extra
        guard Set(combined.map(\.id)).count == combined.count else {
            throw ProtocolError.invalid("Duplicate pattern across catalogs")
        }
        guard !extra.isEmpty else { return base }
        let special: [UInt16] = [30, 12, 0] // Align, Feather Test, Off
        return combined.sorted { first, second in
            let firstRank = special.firstIndex(of: first.id).map { $0 + 1 } ?? 0
            let secondRank = special.firstIndex(of: second.id).map { $0 + 1 } ?? 0
            return firstRank == secondRank ? first.name < second.name : firstRank < secondRank
        }
    }
}

enum ProtocolError: LocalizedError {
    case version
    case invalid(String)
    var errorDescription: String? {
        switch self {
        case .version: "This controller uses an unsupported protocol version."
        case .invalid(let message): message
        }
    }
}

struct WingState: Equatable {
    let mode: UInt8
    let leftPattern: UInt16
    let leftBrightness: UInt8
    let leftSpeed: UInt16
    let rightPattern: UInt16
    let rightBrightness: UInt8
    let rightSpeed: UInt16
    let adjusting: Bool
    let pixelIndex: UInt16
    let dotColor: UInt8
    let pixelCount: UInt16
    let brightnessLimitPercent: UInt8

    let leftAverageMA: UInt16?
    let rightAverageMA: UInt16?
    let currentLimitMA: UInt16?
    let rightCurrentLimitMA: UInt16?
    let patternColor: WingColor?
    let supportsCycling: Bool
    let cycle: PatternCycle?

    init(data: Data) throws {
        let b = Array(data)
        guard [18, 19, 25, 27, 29, 38].contains(b.count) else { throw ProtocolError.invalid("Invalid state length") }
        guard b[0] == 5 else { throw ProtocolError.version }
        func word(_ i: Int) -> UInt16 { UInt16(b[i]) | UInt16(b[i + 1]) << 8 }
        brightnessLimitPercent = b.count >= 19 ? b[18] : 100
        guard brightnessLimitPercent <= 100 else { throw ProtocolError.invalid("Invalid brightness limit") }
        leftAverageMA = b.count >= 25 && word(19) != 65535 ? word(19) : nil
        rightAverageMA = b.count >= 25 && word(21) != 65535 ? word(21) : nil
        currentLimitMA = b.count >= 25 ? word(23) : nil
        rightCurrentLimitMA = b.count >= 27 ? word(25) : currentLimitMA
        if b.count >= 29, word(27) != 0xffff {
            guard let color = WingColor(wireValue: word(27)) else {
                throw ProtocolError.invalid("Invalid pattern color")
            }
            patternColor = color
        } else {
            patternColor = nil
        }
        if let limit = rightCurrentLimitMA, !(1800...3000).contains(limit) {
            throw ProtocolError.invalid("Invalid right current limit")
        }
        if let limit = currentLimitMA, !(1800...3000).contains(limit) {
            throw ProtocolError.invalid("Invalid current limit")
        }
        mode = b[1]
        leftPattern = word(2); leftBrightness = b[4]; leftSpeed = word(5)
        rightPattern = word(7); rightBrightness = b[9]; rightSpeed = word(10)
        adjusting = b[12] == 1; pixelIndex = word(13); dotColor = b[15]; pixelCount = word(16)
        guard b[12] <= 1, dotColor <= 3, pixelCount > 0, pixelIndex < pixelCount else {
            throw ProtocolError.invalid("Invalid Adjust state")
        }
        // Version 5 uses pattern-owned mirroring and 10...200% speed.
        guard mode <= 1, (10...200).contains(leftSpeed), (10...200).contains(rightSpeed),
              leftPattern == rightPattern && leftBrightness == rightBrightness && leftSpeed == rightSpeed
        else { throw ProtocolError.invalid("Invalid controller state") }
        supportsCycling = b.count == 38
        if supportsCycling {
            let flags = b[29]
            let seconds = word(30)
            var marked: Set<UInt16> = []
            for patternID in UInt16(0)..<48 where b[32 + Int(patternID / 8)] & (1 << (patternID % 8)) != 0 {
                guard ![2, 3, 10, 14, 19, 24, 26, 28, 29, 31, 39].contains(patternID) else { throw ProtocolError.invalid("Invalid cycle pattern") }
                marked.insert(patternID)
            }
            let active = flags & 1 != 0
            guard flags <= 3, (30...180).contains(seconds),
                  !active || (flags & 2 != 0 && !adjusting && marked.contains(leftPattern)) else {
                throw ProtocolError.invalid("Invalid cycle state")
            }
            cycle = flags & 2 != 0 ? PatternCycle(markedIDs: marked, duration: Double(seconds), active: active) : nil
        } else {
            cycle = nil
        }
    }
}

struct WingBatteries {
    let leftPercent: Int?
    let rightPercent: Int?
    let leftCurrentMA: Int16?
    let rightCurrentMA: Int16?
    let leftMillivolts: UInt16?
    let rightMillivolts: UInt16?
    let runtimeMinutes: UInt16?

    init(data: Data) throws {
        let bytes = Array(data)
        guard [3, 7, 11, 13].contains(bytes.count) else {
            throw ProtocolError.invalid("Invalid battery data")
        }
        guard bytes[0] == 5 else { throw ProtocolError.version }
        guard bytes[1...2].allSatisfy({ $0 <= 100 || $0 == 255 }) else {
            throw ProtocolError.invalid("Invalid battery percentage")
        }
        func word(at offset: Int) -> UInt16? {
            guard offset + 1 < bytes.count else { return nil }
            return UInt16(bytes[offset]) | UInt16(bytes[offset + 1]) << 8
        }
        func current(at offset: Int) -> Int16? {
            guard let raw = word(at: offset) else { return nil }
            let value = Int16(bitPattern: raw)
            return value == .min ? nil : value
        }
        func availableWord(at offset: Int) -> UInt16? {
            let value = word(at: offset)
            return value == UInt16.max ? nil : value
        }
        leftPercent = bytes[1] == 255 ? nil : Int(bytes[1])
        rightPercent = bytes[2] == 255 ? nil : Int(bytes[2])
        leftCurrentMA = current(at: 3)
        rightCurrentMA = current(at: 5)
        leftMillivolts = availableWord(at: 7)
        rightMillivolts = availableWord(at: 9)
        runtimeMinutes = availableWord(at: 11)
    }
}

struct WingDeviceInfo {
    let pixelCount: UInt16

    init(data: Data) throws {
        let bytes = Array(data)
        guard bytes.count == 3 else { throw ProtocolError.invalid("Invalid device info") }
        guard bytes[0] == 5 else { throw ProtocolError.version }
        pixelCount = UInt16(bytes[1]) | UInt16(bytes[2]) << 8
        guard pixelCount > 0 else { throw ProtocolError.invalid("Invalid LED count") }
    }
}
