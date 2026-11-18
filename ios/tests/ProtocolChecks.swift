import Foundation
@main
struct ProtocolChecks {
    static func main() throws {
        let batteries = try WingBatteries(data: Data([5, 75, 255, 0x06, 0xff, 0xf4, 0x01]))
        precondition(batteries.leftPercent == 75 && batteries.rightPercent == nil)
        precondition(batteries.leftCurrentMA == -250 && batteries.rightCurrentMA == 500)
        precondition(batteries.leftMillivolts == nil && batteries.rightMillivolts == nil)
        let withVoltage = try WingBatteries(data: Data([5, 75, 50, 0x06, 0xff, 0xf4, 0x01, 0x04, 0x10, 0xd6, 0x0e]))
        precondition(withVoltage.leftMillivolts == 4100 && withVoltage.rightMillivolts == 3798)
        precondition(withVoltage.leftCurrentMA == -250 && withVoltage.rightCurrentMA == 500)
        precondition(withVoltage.runtimeMinutes == nil)
        let runtimePayload: [UInt8] = [5, 75, 50, 0x06, 0xff, 0xf4, 0x01, 0x04, 0x10, 0xd6, 0x0e]
        let withRuntime = try WingBatteries(data: Data(runtimePayload + [0x2c, 0x01]))
        precondition(withRuntime.runtimeMinutes == 300 && withRuntime.rightMillivolts == 3798)
        let missingRuntime = try WingBatteries(data: Data(runtimePayload + [0xff, 0xff]))
        precondition(missingRuntime.runtimeMinutes == nil)
        let zeroRuntime = try WingBatteries(data: Data(runtimePayload + [0, 0]))
        precondition(zeroRuntime.runtimeMinutes == 0)
        let missingVoltage = try WingBatteries(data: Data([5, 255, 50, 0, 0x80, 0, 0, 0xff, 0xff, 0xd6, 0x0e]))
        precondition(missingVoltage.leftMillivolts == nil && missingVoltage.rightMillivolts == 3798)
        let missingCurrent = try WingBatteries(data: Data([5, 255, 50, 0, 0x80, 0, 0]))
        precondition(missingCurrent.leftCurrentMA == nil && missingCurrent.rightCurrentMA == 0)
        let legacyBatteries = try WingBatteries(data: Data([5, 20, 10]))
        precondition(legacyBatteries.rightPercent == 10 && legacyBatteries.rightCurrentMA == nil)
        precondition(legacyBatteries.leftMillivolts == nil && legacyBatteries.rightMillivolts == nil)
        invalid { _ = try WingBatteries(data: Data([5, 75, 50, 0x06, 0xff, 0xf4, 0x01, 0x04, 0x10, 0xd6])) }
        invalid { _ = try WingBatteries(data: Data([5, 101, 50, 0, 0, 0, 0])) }
        invalid { _ = try WingBatteries(data: Data([5, 20, 10, 0, 0, 0])) }
        for count: UInt16 in [1, 147, 246, 512, 65535] {
            let info = try WingDeviceInfo(data: Data([5] + WingsProtocol.word(count)))
            precondition(info.pixelCount == count)
        }
        for bytes: [UInt8] in [[], [5], [5,246], [5,246,0,0], [4,246,0], [5,0,0]] {
            invalid { _ = try WingDeviceInfo(data: Data(bytes)) }
        }
        let boot = Data([5,0,1,0,64,100,0,1,0,64,100,0,0,0,0,0,144,0])
        let state = try WingState(data: boot)
        precondition(!state.supportsCycling && state.cycle == nil)
        var cycleBase = boot
        cycleBase[2] = 4; cycleBase[7] = 4
        let colorState = cycleBase + Data([100, 255, 255, 255, 255, 184, 11, 184, 11, 120, 0])
        let cycling = try WingState(data: colorState + Data([3, 30, 0, 16, 0, 0, 0, 0, 128]))
        precondition(cycling.supportsCycling && cycling.cycle?.active == true)
        precondition(cycling.cycle?.duration == 30 && cycling.cycle?.markedIDs == [4, 47])
        precondition(cycling.patternColor == .spectrum(120))
        let cycleBoot = try WingState(data: colorState + Data([0, 30, 0, 0, 0, 0, 0, 0, 0]))
        precondition(cycleBoot.supportsCycling && cycleBoot.cycle == nil)
        let configured = try WingState(data: colorState + Data([2, 180, 0, 0, 0, 0, 0, 0, 0]))
        precondition(configured.cycle?.active == false && configured.cycle?.markedIDs == [])
        for suffix: [UInt8] in [
            [4, 30, 0, 16, 0, 0, 0, 0, 0], // Unknown flags.
            [1, 30, 0, 16, 0, 0, 0, 0, 0], // Active without configuration.
            [3, 29, 0, 16, 0, 0, 0, 0, 0],
            [3, 181, 0, 16, 0, 0, 0, 0, 0],
            [3, 30, 0, 0, 0, 0, 0, 0, 0], // Active with empty playlist.
            [3, 30, 0, 128, 0, 0, 0, 0, 0], // Active pattern not marked.
            [2, 30, 0, 4, 0, 0, 0, 0, 0], // Retired pattern.
            [2, 30, 0, 0, 0, 0, 16, 0, 0], // Retired ID 28.
        ] { invalid { _ = try WingState(data: colorState + Data(suffix)) } }
        for retired in [10, 14, 19, 24, 26, 29, 31] {
            var suffix: [UInt8] = [2, 30, 0, 0, 0, 0, 0, 0, 0]
            suffix[3 + retired / 8] |= 1 << (retired % 8)
            invalid { _ = try WingState(data: colorState + Data(suffix)) }
        }
        precondition(state.brightnessLimitPercent == 100)
        for percent: UInt8 in [0, 37, 99, 100] {
            let limited = try WingState(data: boot + Data([percent]))
            precondition(limited.brightnessLimitPercent == percent && limited.leftBrightness == 64)
        }
        invalid { _ = try WingState(data: boot + Data([101])) }
        invalid { _ = try WingState(data: boot + Data([100, 100])) }
        let telemetry = try WingState(data: boot + Data([50, 196, 9, 252, 8, 8, 7]))
        precondition(telemetry.leftAverageMA == 2500 && telemetry.rightAverageMA == 2300)
        precondition(telemetry.currentLimitMA == 1800)
        let unavailable = try WingState(data: boot + Data([100, 255, 255, 255, 255, 184, 11]))
        precondition(unavailable.leftAverageMA == nil && unavailable.currentLimitMA == 3000)
        invalid { _ = try WingState(data: boot + Data([100, 0, 0, 0, 0, 0, 0])) }
        let independent = try WingState(data: boot + Data([50, 196, 9, 252, 8, 8, 7, 184, 11]))
        precondition(independent.currentLimitMA == 1800 && independent.rightCurrentLimitMA == 3000)
        precondition(telemetry.rightCurrentLimitMA == telemetry.currentLimitMA)
        precondition(independent.patternColor == nil)
        let currentState = boot + Data([50, 196, 9, 252, 8, 8, 7, 184, 11])
        for color: WingColor in [.spectrum(0), .spectrum(359), .channels(0), .channels(9), .channels(15)] {
            let colored = try WingState(data: currentState + Data(WingsProtocol.word(color.wireValue)))
            precondition(colored.patternColor == color && colored.rightCurrentLimitMA == 3000)
        }
        let unsupported = try WingState(data: currentState + Data([255, 255]))
        precondition(unsupported.patternColor == nil)
        invalid { _ = try WingState(data: currentState + Data(WingsProtocol.word(360))) }
        invalid { _ = try WingState(data: currentState + Data(WingsProtocol.word(0x1010))) }
        invalid { _ = try WingState(data: boot + Data([50, 196, 9, 252, 8, 8, 7, 0, 0])) }
        precondition(state.leftPattern == 1 && state.rightSpeed == 100)
        precondition(WingsProtocol.word(200) == [200,0])
        for length in 0..<18 { invalid { _ = try WingState(data: boot.prefix(length)) } }
        for (offset, value) in [(0,4),(1,2),(5,9),(5,201),(9,0),(12,2),(13,144),(15,4),(16,0)] {
            var bytes=Array(boot); bytes[offset]=UInt8(value)
            invalid { _ = try WingState(data: Data(bytes)) }
        }
        for color: UInt8 in 0...3 {
            var bytes = Array(boot)
            bytes[12] = 1; bytes[13] = 143; bytes[15] = color
            let adjusting = try WingState(data: Data(bytes))
            precondition(adjusting.adjusting && adjusting.pixelIndex == 143 && adjusting.dotColor == color && adjusting.pixelCount == 144)
        }
        let contract = try JSONSerialization.jsonObject(with: Data(contentsOf: URL(fileURLWithPath: "protocol/commands.json"))) as! [String:Any]
        let data = try JSONSerialization.data(withJSONObject: contract["pattern_catalog_example"]!)
        let patterns = try JSONDecoder().decode(PatternCatalog.self, from: data).patterns
        precondition(patterns.count == 30 && patterns.first?.name == "Bay Bridge")
        precondition(patterns.filter(\.has_speed).count == 27)
        precondition(patterns.filter { !$0.mirrors }.count == 17)
        for json in [
            #"{"version":1,"patterns":[]}"#,
            #"{"version":5,"patterns":[{"id":0,"name":"Off"}]}"#,
            #"{"version":5,"patterns":[{"id":0,"name":"Off","flags":1},{"id":0,"name":"Duplicate","flags":1}]}"#,
            #"{"version":5,"patterns":[{"id":0,"name":" ","flags":1}]}"#,
            #"{"version":5,"patterns":[{"id":0,"name":"Off","flags":4}]}"#,
            "not JSON"
        ] { invalid { _ = try PatternCatalog.decode(Data(json.utf8)) } }
        invalid { _ = try PatternCatalog.decode(Data(repeating:32,count:513)) }
        var compact = Data([5, UInt8(patterns.count)])
        for p in patterns { compact.append(contentsOf: [UInt8(p.id), p.flags]); compact.append(contentsOf: p.name.utf8); compact.append(0) }
        precondition(compact.count <= 512)
        let decodedCompact = try PatternCatalog.decode(compact)
        precondition(decodedCompact == patterns)
        let breathe = decodedCompact.first { $0.id == 4 }!
        precondition(breathe.name == "Breathe" && breathe.mirrors && breathe.has_speed)
        precondition(decodedCompact.filter(\.hasColor).map(\.name) ==
                     ["Bay Bridge", "Boing", "Breathe", "Color", "Flash", "Heartbeat", "Rain", "Sparkles",
                      "Twinkle Constellation", "Wave", "Wobble"])
        precondition(!decodedCompact.contains { [2, 3, 10, 14, 19, 24, 26, 28, 29, 31, 39].contains($0.id) })
        precondition(patterns.suffix(3).map(\.name) == ["Align", "Feather Test", "Off"])
        precondition(patterns.first(where: { $0.name == "Align" })?.has_speed == false)
        for bytes: [UInt8] in [[5], [5, 1], [5, 1, 0, 1, 65], [5, 1, 0, 8, 65, 0], [5, 0], [5, 1, 0, 1, 0]] {
            invalid { _ = try PatternCatalog.decode(Data(bytes)) }
        }
        invalid { _ = try PatternCatalog.decode(compact.dropLast()) }
        invalid { _ = try PatternCatalog.decode(compact + Data([0])) }
        let extended = try JSONSerialization.data(withJSONObject: contract["motion_catalog_example"]!)
        let motion = try JSONDecoder().decode(PatternCatalog.self, from: extended).patterns
        var motionBytes = Data([5, UInt8(motion.count)])
        for p in motion {
            motionBytes.append(contentsOf: [UInt8(p.id), p.flags])
            motionBytes.append(contentsOf: p.name.utf8)
            motionBytes.append(0)
        }
        let decodedMotion = try PatternCatalog.decode(motionBytes, extensionCatalog: true)
        precondition(decodedMotion.count == 7 && decodedMotion == motion)
        let merged = try PatternCatalog.merging(decodedCompact, with: decodedMotion)
        precondition(merged.count == 37 && merged.suffix(3).map(\.name) == ["Align", "Feather Test", "Off"])
        precondition(merged.dropLast(3).map(\.name) == merged.dropLast(3).map(\.name).sorted())
        invalid { _ = try PatternCatalog.decode(motionBytes) }
        invalid { _ = try PatternCatalog.decode(compact, extensionCatalog: true) }
        invalid { _ = try PatternCatalog.merging(decodedCompact, with: [breathe]) }
        print("Version 5 state, version, range, and catalog capability checks passed")
    }
    static func invalid(_ operation: () throws -> Void) {
        do {try operation(); fatalError("Invalid data accepted")} catch {}
    }
}
