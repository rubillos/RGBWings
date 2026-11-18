import Foundation

@main
struct PatternCycleChecks {
    static func main() {
        var cycle = PatternCycle(markedIDs: [0, 4, 7, 12, 30, 47], duration: 180, active: true)
        let bytes = cycle.payload(speeds: [4: 150, 7: 65])
        precondition(bytes.count == 57)
        precondition(bytes.prefix(3) == [1, 180, 0])
        precondition(Array(bytes[3..<9]) == [145, 16, 0, 64, 0, 128])
        precondition(bytes[9 + 4] == 150 && bytes[9 + 7] == 65 && bytes[9 + 47] == 100)
        cycle.setActive(false)
        cycle.setDuration(30)
        precondition(cycle.payload(speeds: [:]).prefix(3) == [0, 30, 0])
        precondition(cycle.markedIDs.count == 6)
        cycle.setDuration(0)
        precondition(cycle.duration == 30)
        cycle.setDuration(999)
        precondition(cycle.duration == 180)
        cycle.setDuration(.nan)
        precondition(cycle.duration == 30)
        precondition(cycle.payload(speeds: [4: 0, 7: 65535])[9 + 4] == 10)
        precondition(cycle.payload(speeds: [4: 0, 7: 65535])[9 + 7] == 200)
        print("Firmware cycle configuration encoding checks passed")
    }
}
