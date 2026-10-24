import Foundation
import CoreBluetooth

enum WingsProtocol {
    static let service = uuid(0)
    static let command = uuid(1)
    static let result = uuid(2)
    static let state = uuid(3)
    static let batteries = uuid(4)
    static let catalog = uuid(5)
    static let characteristics = [command, result, state, batteries, catalog]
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

struct WingPattern: Decodable, Identifiable, Equatable {
    let id: UInt16
    let name: String
    let flags: UInt8
    var mirrors: Bool { flags & 1 != 0 }
    var has_speed: Bool { flags & 2 != 0 }
}

struct PatternCatalog: Decodable {
    let version: UInt8
    let patterns: [WingPattern]

    static func decode(_ data: Data) throws -> [WingPattern] {
        guard data.count <= 512 else { throw ProtocolError.invalid("Pattern catalog is too large") }
        let catalog = try JSONDecoder().decode(Self.self, from: data)
        guard catalog.version == 5 else { throw ProtocolError.version }
        guard !catalog.patterns.isEmpty,
              catalog.patterns.contains(where: { $0.id == 0 }),
              Set(catalog.patterns.map(\.id)).count == catalog.patterns.count,
              catalog.patterns.allSatisfy({ !$0.name.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty && $0.flags <= 3 })
        else { throw ProtocolError.invalid("Invalid pattern catalog") }
        return catalog.patterns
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

    init(data: Data) throws {
        let b = Array(data)
        guard b.count == 18 else { throw ProtocolError.invalid("Invalid state length") }
        guard b[0] == 5 else { throw ProtocolError.version }
        func word(_ i: Int) -> UInt16 { UInt16(b[i]) | UInt16(b[i + 1]) << 8 }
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
    }
}
