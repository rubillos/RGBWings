import Foundation

/// A local draft of the firmware's playlist configuration; the phone has no cycle timer.
struct PatternCycle: Equatable {
    var markedIDs: Set<UInt16>
    private(set) var duration: TimeInterval
    private(set) var active = false

    init(markedIDs: Set<UInt16> = [], duration: TimeInterval = 30, active: Bool = false) {
        self.markedIDs = markedIDs
        self.duration = Self.clampedDuration(duration)
        self.active = active
    }

    mutating func setDuration(_ seconds: TimeInterval) {
        duration = Self.clampedDuration(seconds)
    }

    mutating func setActive(_ enabled: Bool) { active = enabled }

    private static func clampedDuration(_ seconds: TimeInterval) -> TimeInterval {
        seconds.isFinite ? min(180, max(30, seconds.rounded())) : 30
    }

    func payload(speeds: [UInt16: UInt16]) -> [UInt8] {
        let seconds = UInt16(duration)
        var bytes: [UInt8] = [active ? 1 : 0, UInt8(seconds & 255), UInt8(seconds >> 8)]
        for byte in 0..<6 {
            var mask: UInt8 = 0
            for bit in 0..<8 where markedIDs.contains(UInt16(byte * 8 + bit)) { mask |= 1 << bit }
            bytes.append(mask)
        }
        for patternID in UInt16(0)..<48 {
            bytes.append(UInt8(min(200, max(10, speeds[patternID] ?? 100))))
        }
        return bytes
    }
}
