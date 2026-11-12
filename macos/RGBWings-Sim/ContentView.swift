import SwiftUI

struct SimulationPattern: Identifiable {
    let id: UInt16
    let name: String
    let hasSpeed: Bool
    let mirrors: Bool

    static let catalog: [Self] = (0..<simPatternCount()).map { index in
        let identifier = simPatternID(index)
        return Self(id: identifier, name: String(cString: simPatternName(identifier)),
                    hasSpeed: simPatternHasSpeed(identifier), mirrors: simPatternMirrors(identifier))
    }.sorted { first, second in
        let last = ["Align", "Feather Test", "Off"]
        let firstRank = last.firstIndex(of: first.name).map { $0 + 1 } ?? 0
        let secondRank = last.firstIndex(of: second.name).map { $0 + 1 } ?? 0
        return firstRank == secondRank ? first.name < second.name : firstRank < secondRank
    }
}

struct ContentView: View {
    @AppStorage("selectedPatternID") private var savedPatternID = 1
    @State private var brightness = 100.0
    @State private var speeds: [UInt16: Double] = [:]
    @AppStorage("falloff") private var falloff = 0.22
    @State private var rendererError: String?
    @State private var lean = 0.0
    @State private var turn = 0.0
    private var selected: UInt16 {
        get {
            guard let identifier = UInt16(exactly: savedPatternID),
                  SimulationPattern.catalog.contains(where: { $0.id == identifier }) else { return 1 }
            return identifier
        }
        nonmutating set { savedPatternID = Int(newValue) }
    }
    private var pattern: SimulationPattern { SimulationPattern.catalog.first { $0.id == selected }! }

    var body: some View {
        VStack(spacing: 0) {
            HStack(spacing: 18) {
                Text("RGBWings").font(.title2.weight(.semibold))
                Text("Simulator").foregroundStyle(.secondary)
                Spacer()
                Picker("Pattern", selection: Binding(get: { selected }, set: { selected = $0 })) {
                    ForEach(SimulationPattern.catalog) { pattern in
                        Text(pattern.name).tag(pattern.id)
                    }
                }
                .frame(width: 280)
                .help("Use the arrow keys to select the previous or next pattern")
            }
            .padding(20)
            Divider()
            ZStack {
                WingPreview(selected: selected, brightness: brightness,
                            speed: speeds[selected] ?? 100, falloff: falloff, lean: lean, turn: turn,
                            error: $rendererError)
                if let rendererError {
                    ContentUnavailableView("Preview unavailable", systemImage: "exclamationmark.triangle",
                                           description: Text(rendererError))
                }
            }
            .frame(maxWidth: .infinity, maxHeight: .infinity)
            Divider()
            HStack(spacing: 28) {
                control("Brightness", value: $brightness, range: 0...100, suffix: "%")
                if pattern.hasSpeed {
                    control("Speed", value: Binding(get: { speeds[selected] ?? 100 },
                                                   set: { speeds[selected] = $0 }),
                            range: 10...200, suffix: "%")
                }
                control("Falloff", value: $falloff, range: 0.04...0.6, suffix: "", multiplier: 100)
            }
            .padding(.horizontal, 24).padding(.top, 18)
            if simPatternUsesMotion(selected) {
                HStack(spacing: 18) {
                    Slider(value: $lean, in: -0.8...0.8) { Text("Lean") }
                        .help("Positive values raise the right wing")
                    Slider(value: $turn, in: -3...3) { Text("Twist") }
                        .help("Positive values rotate the right wing forward")
                    Button("Center") { lean = 0; turn = 0 }
                    Button("Step") { simTriggerImpact(0.37) }
                    Button("Stomp") { simTriggerImpact(1.15) }
                }
                .padding(.horizontal, 24).padding(.top, 14)
            }
            HStack {
                Text("\(simPixelCount()) RGBW LEDs per wing · 60 Hz")
                Spacer()
                Text(pattern.mirrors ? "Mirrored" : "Independent wings")
                Text("↑ ↓ ← → patterns").padding(.leading, 12)
            }
            .font(.caption).foregroundStyle(.secondary)
            .padding(.horizontal, 24).padding(.vertical, 14)
        }
        .onChange(of: selected) { _, _ in lean = 0; turn = 0 }
        .frame(minWidth: 800, minHeight: 560)
        .background(Color(nsColor: .windowBackgroundColor))
        .background(PatternKeys { step($0) }.frame(width: 0, height: 0))
    }

    private func control(_ title: String, value: Binding<Double>, range: ClosedRange<Double>,
                         suffix: String, multiplier: Double = 1) -> some View {
        VStack(alignment: .leading, spacing: 8) {
            HStack {
                Text(title)
                Spacer()
                Text("\(Int((value.wrappedValue * multiplier).rounded()))\(suffix)")
                    .monospacedDigit().foregroundStyle(.secondary)
            }
            Slider(value: value, in: range).accessibilityLabel(title)
        }.frame(maxWidth: .infinity)
    }

    private func step(_ direction: Int) {
        let catalog = SimulationPattern.catalog
        guard let index = catalog.firstIndex(where: { $0.id == selected }) else { return }
        selected = catalog[(index + direction + catalog.count) % catalog.count].id
    }
}

// A local event monitor keeps arrow navigation available when a slider or picker
// has focus. Only this window's unmodified arrow keys are intercepted.
private struct PatternKeys: NSViewRepresentable {
    let step: (Int) -> Void
    func makeNSView(context: Context) -> KeyView { KeyView(step: step) }
    func updateNSView(_ view: KeyView, context: Context) { view.step = step }

    final class KeyView: NSView {
        var step: (Int) -> Void
        private var monitor: Any?
        init(step: @escaping (Int) -> Void) {
            self.step = step
            super.init(frame: .zero)
            monitor = NSEvent.addLocalMonitorForEvents(matching: .keyDown) { [weak self] event in
                guard let self, let window = self.window, event.window === window,
                      event.modifierFlags.intersection([.command, .option, .control, .shift]).isEmpty,
                      [123, 124, 125, 126].contains(event.keyCode) else { return event }
                self.step([123, 126].contains(event.keyCode) ? -1 : 1)
                return nil
            }
        }
        required init?(coder: NSCoder) { fatalError("init(coder:) has not been implemented") }
        deinit { if let monitor { NSEvent.removeMonitor(monitor) } }
    }
}
