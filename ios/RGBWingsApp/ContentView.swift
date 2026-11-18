import SwiftUI

private let sliderRowHeight: CGFloat = 32

struct ContentView: View {
    private var brightnessLabel: String {
        if let state = bluetooth.state, state.brightnessLimitPercent < 100 {
            return "Brightness (limited to \(state.brightnessLimitPercent)%)"
        }
        return "Brightness"
    }
    @StateObject private var bluetooth = WingsBluetooth()
    @State private var brightness = 64.0
    @State private var speed = 100.0
    @State private var editingBrightness = false
    @State private var editingSpeed = false
    @State private var editingCycleTime = false
    @State private var cycleTime = 30.0
    @State private var showAdjust = false
    @State private var showBatteries = false
    @ScaledMetric(relativeTo: .largeTitle) private var headingGlyphHeight = 34

    var body: some View {
        NavigationStack {
            VStack(spacing: 8) {
                HStack(spacing: 10) {
                    Circle().fill(bluetooth.connected ? Color.green : Color.gray).frame(width: 14, height: 14)
                    Text("RGBWings").font(.largeTitle.bold())
                    Spacer()
                    Image("WingGlyph")
                        .renderingMode(.template)
                        .resizable()
                        .scaledToFit()
                        .frame(width: headingGlyphHeight, height: headingGlyphHeight)
                        .foregroundStyle(.primary)
                        .padding(.trailing, 15)
                        .accessibilityHidden(true)
                }.padding(.horizontal)
                if bluetooth.connected, let state = bluetooth.state,
                   state.brightnessLimitPercent < 100 || (state.currentLimitMA ?? 3000) < 3000 || (state.rightCurrentLimitMA ?? 3000) < 3000 {
                    VStack(alignment: .leading, spacing: 2) {
                        if let limit = state.currentLimitMA {
                            Text("Battery limits: L \(Double(limit) / 1000, specifier: "%.2f") A · R \(Double(state.rightCurrentLimitMA ?? limit) / 1000, specifier: "%.2f") A")
                            Text("Both wings limited to \(state.brightnessLimitPercent)% brightness")
                        } else {
                            Text("Brightness limited to \(state.brightnessLimitPercent)%")
                        }
                        if let left = state.leftAverageMA, let right = state.rightAverageMA {
                            Text("Battery discharge, 5 min: L \(Double(left) / 1000, specifier: "%.2f") A · R \(Double(right) / 1000, specifier: "%.2f") A")
                        }
                    }
                    .font(.caption).monospacedDigit().foregroundStyle(.orange)
                    .frame(maxWidth: .infinity, alignment: .leading).padding(.horizontal)
                }
                if bluetooth.connected { controls }
                else { scanner }
            }
            .navigationBarTitleDisplayMode(.inline)
            .safeAreaInset(edge: .bottom, spacing: 0) {
                VStack(spacing: 8) {
                if let message = bluetooth.message {
                    let isConnectionTimeout = message == WingsBluetooth.connectionTimeoutMessage
                    Text(message)
                        .font(.footnote)
                        .foregroundStyle(isConnectionTimeout ? Color.white : Color.primary)
                        .multilineTextAlignment(.center)
                        .padding()
                        .frame(maxWidth: .infinity, alignment: .center)
                        .background(isConnectionTimeout ? Color(red: 0.8, green: 0, blue: 0) : .orange.opacity(0.15))
                        .accessibilityLabel("Controller message: \(message)")
                        .transition(.opacity)
                }
                if bluetooth.connected {
                    GeometryReader { geometry in
                        HStack {
                            Button { showBatteries = true } label: {
                                BatteryGauge(name: "Left", percent: bluetooth.batteries?.leftPercent, width: geometry.size.width * 0.15)
                            }
                            .buttonStyle(.plain)
                            Spacer()
                            Button("Adjust") {
                                showAdjust = true
                            }
                                .disabled(!bluetooth.ready)
                                .allowsHitTesting(!bluetooth.busy)
                            Spacer()
                            Button { showBatteries = true } label: {
                                BatteryGauge(name: "Right", percent: bluetooth.batteries?.rightPercent, width: geometry.size.width * 0.15)
                            }
                            .buttonStyle(.plain)
                        }
                        .padding(.horizontal, 12)
                        .frame(height: 50)
                    }.frame(height: 54)
                }
                }
            }
            .sheet(isPresented: $showAdjust) {
                AdjustView(bluetooth: bluetooth)
            }
            .sheet(isPresented: $showBatteries) {
                BatteryDetailsView(bluetooth: bluetooth)
            }
            .onChange(of: bluetooth.connected) { _, connected in
                if !connected {
                    editingBrightness = false
                    showAdjust = false
                    showBatteries = false
                }
            }
            .onChange(of: bluetooth.state) { _, _ in updateSliders() }
            .onChange(of: bluetooth.busy) { _, busy in if !busy { updateSliders() } }
            .task(id: bluetooth.message) {
                guard bluetooth.message == WingsBluetooth.connectionTimeoutMessage else { return }
                do {
                    try await Task.sleep(for: .seconds(5))
                } catch {
                    return
                }
                guard !Task.isCancelled,
                      bluetooth.message == WingsBluetooth.connectionTimeoutMessage else { return }
                withAnimation(.easeOut(duration: 0.3)) {
                    bluetooth.message = nil
                }
            }
        }
        .tint(.cyan)
    }

    private var scanner: some View {
        List {
            Section {
                VStack(alignment: .leading, spacing: 12) {
                    HStack(alignment: .top) {
                        Image(systemName: "antenna.radiowaves.left.and.right")
                            .font(.largeTitle).foregroundStyle(.cyan)
                        Spacer()
                        if bluetooth.scanning || bluetooth.connecting {
                            ProgressView()
                                .scaleEffect(2)
                                .frame(width: 40, height: 40)
                        }
                    }
                    Text("Finding your wings").font(.title2.bold())
                    if bluetooth.status != "Looking for wings nearby…" {
                        Text(bluetooth.status).foregroundStyle(.secondary)
                    }
                }
                .padding(.vertical, 12)
            }
            Section("Nearby controllers") {
                if bluetooth.devices.isEmpty {
                    Text("Power on your wings or the test module and keep it nearby.")
                        .foregroundStyle(.secondary)
                }
                ForEach(bluetooth.devices) { device in
                    Button { bluetooth.connect(device) } label: {
                        HStack {
                            Image(systemName: "light.beacon.max.fill").foregroundStyle(.cyan)
                            VStack(alignment: .leading, spacing: 4) {
                                Text(device.name).font(.headline).foregroundStyle(.primary)
                                Text(String(device.id.uuidString.prefix(8)))
                                    .font(.caption.monospaced()).foregroundStyle(.secondary)
                            }
                            Spacer()
                            if device.rssi != 127 {
                                Text("\(device.rssi) dBm").font(.caption).foregroundStyle(.secondary)
                            }
                            Image(systemName: "chevron.right").foregroundStyle(.secondary)
                        }
                        .padding(.vertical, 6)
                    }
                    .disabled(bluetooth.connecting)
                }
            }
        }
    }

    private var controls: some View {
        VStack(spacing: 0) {
            VStack(alignment: .leading, spacing: 8) {
                if !bluetooth.ready {
                    Spacer()
                    Text(bluetooth.status).foregroundStyle(.secondary).frame(maxWidth: .infinity)
                    Spacer()
                } else {
                    ScrollViewReader { scrollProxy in
                        List {
                            Section {
                                ForEach(bluetooth.patterns) { pattern in
                                    patternRow(pattern).id(pattern.id)
                                }
                                selectedRow
                            }
                        }
                        .listStyle(.insetGrouped)
                        .contentMargins(.top, 10, for: .scrollContent)
                        .environment(\.defaultMinListRowHeight, 26)
                        .onAppear {
                            if let currentPattern = bluetooth.state?.leftPattern {
                                scrollProxy.scrollTo(currentPattern, anchor: .center)
                            }
                        }
                        .onChange(of: bluetooth.state?.leftPattern) { _, currentPattern in
                            if let currentPattern {
                                withAnimation {
                                    scrollProxy.scrollTo(currentPattern, anchor: .center)
                                }
                            }
                        }
                        .onChange(of: bluetooth.cycle.active) { _, active in
                            if active, let currentPattern = bluetooth.state?.leftPattern {
                                withAnimation { scrollProxy.scrollTo(currentPattern, anchor: .center) }
                            }
                        }
                    }
                }
            }
            .frame(maxHeight: .infinity)
            Divider()
            VStack(alignment: .leading, spacing: 12) {
                if let state = bluetooth.state, let color = state.patternColor,
                   bluetooth.patterns.contains(where: { $0.id == state.leftPattern && $0.hasColor }) {
                    ColorSelection(color: color, enabled: canControl && !bluetooth.busy) { selection in
                        bluetooth.setPatternColor(selection, patternID: state.leftPattern)
                    }
                    .id(state.leftPattern)
                }
                HStack {
                    Label(brightnessLabel, systemImage: "sun.max")
                    Spacer()
                    Text("\(Int((brightness / 255 * 100).rounded()))%")
                        .monospacedDigit()
                }
                Slider(value: Binding(get: { brightness }, set: { value in
                    brightness = value
                    bluetooth.setBrightness(value)
                }), in: 0...255, step: 1) { editing in
                    editingBrightness = editing
                    if !editing { bluetooth.setBrightness(brightness) }
                }
                .frame(height: sliderRowHeight)
                .accessibilityLabel("Brightness")
                .disabled(!canControl)
                if hasSpeed {
                    HStack {
                        Label("Speed", systemImage: "speedometer")
                        Spacer()
                        Text("\(Int(speed))%").monospacedDigit()
                    }
                    Slider(value: $speed, in: 10...200, step: 1) { editing in
                        editingSpeed = editing
                        if !editing { bluetooth.setSpeed(speed) }
                    }
                    .frame(height: sliderRowHeight)
                    .accessibilityLabel("Animation speed")
                    .disabled(!canControl)
                            .allowsHitTesting(!bluetooth.busy)
                }
                if bluetooth.cycle.active {
                    HStack {
                        Label("Cycle Time", systemImage: "timer")
                        Spacer()
                        Text("\(Int(cycleTime) / 60):\(String(format: "%02d", Int(cycleTime) % 60))")
                            .monospacedDigit()
                    }
                    Slider(value: $cycleTime, in: 30...180, step: 1) { editing in
                        editingCycleTime = editing
                        if !editing { bluetooth.setCycleTime(cycleTime) }
                    }
                        .frame(height: sliderRowHeight)
                        .accessibilityLabel("Cycle Time")
                        .allowsHitTesting(!bluetooth.busy)
                        .accessibilityValue("\(Int(cycleTime)) seconds per pattern")
                }
            }
            .font(.subheadline)
            .padding([.top, .horizontal])
            .padding(.bottom, 20)
            .fixedSize(horizontal: false, vertical: true)
        }
    }

    private var canControl: Bool {
        bluetooth.ready && bluetooth.state != nil
    }

    private var selectedRow: some View {
        Button { bluetooth.startCycling() } label: {
            HStack {
                if !bluetooth.motionPatternIDs.isEmpty {
                    Image(systemName: "figure.walk.motion")
                        .hidden()
                        .accessibilityHidden(true)
                }
                Image(systemName: "repeat").frame(width: 28, alignment: .leading)
                Text("Cycle Selected").foregroundStyle(.primary)
                Spacer()
            }
            .foregroundStyle(.cyan)
            .padding(.vertical, 1)
            .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .disabled(!canControl || bluetooth.state?.supportsCycling != true || !bluetooth.patterns.contains(where: { bluetooth.cycle.markedIDs.contains($0.id) }))
        .allowsHitTesting(!bluetooth.busy)
        .accessibilityHint(bluetooth.state?.supportsCycling == true
                           ? "Cycles through marked patterns on the wings, even without the phone. Mark at least one pattern to enable."
                           : "Update the wings firmware to enable cycling.")
        .accessibilityAddTraits(bluetooth.cycle.active ? .isSelected : [])
        .listRowBackground(bluetooth.cycle.active ? Color.cyan.opacity(0.28) : nil)
    }

    private func patternRow(_ pattern: WingPattern) -> some View {
        let marked = bluetooth.cycle.markedIDs.contains(pattern.id)
        let current = bluetooth.state?.leftPattern == pattern.id
        let motionReactive = bluetooth.motionPatternIDs.contains(pattern.id)
        return HStack(spacing: 8) {
            Button { bluetooth.selectPattern(pattern) } label: {
                HStack {
                    if !bluetooth.motionPatternIDs.isEmpty {
                        Image(systemName: "figure.walk.motion")
                            .foregroundStyle(.primary)
                            .opacity(motionReactive ? 1 : 0)
                            .accessibilityHidden(true)
                    }
                    Text(pattern.name).foregroundStyle(.primary)
                    Spacer()
                }
                .frame(maxWidth: .infinity, minHeight: 22)
                .contentShape(Rectangle())
            }
            .buttonStyle(.plain)
            .disabled(!canControl)
            .accessibilityLabel(motionReactive ? "\(pattern.name), motion reactive" : pattern.name)
            .accessibilityHint("Selects this pattern and stops cycling")
            .accessibilityAddTraits(current ? .isSelected : [])
            Button { bluetooth.togglePatternMark(pattern) } label: {
                Image(systemName: marked ? "checkmark.square.fill" : "square")
                    .foregroundStyle(marked ? Color.cyan : Color.secondary)
                    .frame(width: 28, height: 22)
                    .contentShape(Rectangle())
            }
            .buttonStyle(.plain)
            .disabled(bluetooth.state?.supportsCycling != true)
            .allowsHitTesting(!bluetooth.busy)
            .accessibilityLabel("\(pattern.name), marked for cycling")
            .accessibilityValue(marked ? "Yes" : "No")
            .accessibilityHint("Double tap to \(marked ? "unmark" : "mark")")
        }
        .listRowBackground(current ? Color.cyan.opacity(0.28) : nil)
    }

    private var hasSpeed: Bool {
        bluetooth.patterns.first(where: { $0.id == bluetooth.state?.leftPattern })?.has_speed == true
    }

    private func updateSliders() {
        guard let state = bluetooth.state else { return }
        if !editingCycleTime { cycleTime = bluetooth.cycle.duration }
        if !editingBrightness && !bluetooth.busy { brightness = Double(state.leftBrightness) }
        if !editingSpeed { speed = Double(min(200, max(10, state.leftSpeed))) }
    }
}

private struct ColorSelection: View {
    let color: WingColor
    let enabled: Bool
    let select: (WingColor) -> Void

    @State private var showChannels: Bool?
    @State private var draftHue = 0.0
    @State private var editingHue = false

    private static let spectrumMasks: [UInt8] = [1, 3, 2, 6, 4, 5]
    private static let spectrum = LinearGradient(
        colors: (0...6).map { Color(hue: Double($0) / 6, saturation: 1, brightness: 1) },
        startPoint: .leading, endPoint: .trailing
    )

    private var usesChannels: Bool {
        if let showChannels { return showChannels }
        if case .channels = color { return true }
        return false
    }

    private var channelMask: UInt8 {
        switch color {
        case .channels(let mask): mask
        case .spectrum(let hue): Self.spectrumMasks[((Int(hue) + 30) / 60) % 6]
        }
    }

    private var hue: Double {
        switch color {
        case .spectrum(let hue): Double(hue)
        case .channels(let mask): Double((Self.spectrumMasks.firstIndex(of: mask & 7) ?? 0) * 60)
        }
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 12) {
            Label("Color Selection", systemImage: "paintpalette")
            HStack(spacing: 12) {
                Button {
                    showChannels = !usesChannels
                } label: {
                    Image(systemName: usesChannels ? "slider.horizontal.3" : "square.grid.2x2")
                        .frame(width: 36, height: sliderRowHeight)
                        .background(Color.secondary.opacity(0.15), in: RoundedRectangle(cornerRadius: 6))
                }
                .buttonStyle(.plain)
                .accessibilityLabel(usesChannels ? "Show spectrum slider" : "Show RGBW channels")

                if usesChannels {
                    channelButton("R", name: "Red", tint: .red, bit: 1)
                    channelButton("G", name: "Green", tint: .green, bit: 2)
                    channelButton("B", name: "Blue", tint: .blue, bit: 4)
                    channelButton("W", name: "White", tint: .white, bit: 8)
                } else {
                    Slider(value: $draftHue, in: 0...359, step: 1) { editing in
                        editingHue = editing
                        if !editing { select(.spectrum(UInt16(draftHue))) }
                    }
                    .tint(Color(hue: draftHue / 360, saturation: 1, brightness: 1))
                    .background(alignment: .bottom) {
                        Capsule().fill(Self.spectrum)
                            .frame(height: 4)
                            .padding(.horizontal, 12)
                            .allowsHitTesting(false)
                    }
                    .accessibilityLabel("Color spectrum")
                    .accessibilityValue("\(Int(draftHue)) degrees")
                    .accessibilityAdjustableAction { direction in
                        let change: Int
                        switch direction {
                        case .increment: change = 1
                        case .decrement: change = -1
                        @unknown default: return
                        }
                        let value = UInt16((Int(draftHue) + change + 360) % 360)
                        select(.spectrum(value))
                    }
                }
            }
            .frame(height: sliderRowHeight)
        }
        .disabled(!enabled)
        .onAppear { draftHue = hue }
        .onChange(of: enabled) { _, isEnabled in
            if isEnabled && !editingHue { draftHue = hue }
        }
        .onChange(of: hue) { _, value in
            if !editingHue { draftHue = value }
        }
    }

    private func channelButton(_ label: String, name: String, tint: Color, bit: UInt8) -> some View {
        let selected = channelMask & bit != 0
        return Button {
            select(.channels(channelMask ^ bit))
        } label: {
            Text(label)
                .fontWeight(.semibold)
                .foregroundStyle(selected ? (bit == 4 ? Color.white : .black) : .primary)
                .frame(maxWidth: .infinity, minHeight: sliderRowHeight)
                .background(selected ? tint : Color.secondary.opacity(0.15),
                            in: RoundedRectangle(cornerRadius: 6))
        }
        .buttonStyle(.plain)
        .accessibilityLabel(name)
        .accessibilityAddTraits(selected ? .isSelected : [])
    }
}

#Preview {
    ContentView()
}


private struct BatteryDetailsView: View {
    @ObservedObject var bluetooth: WingsBluetooth
    @Environment(\.dismiss) private var dismiss

    var body: some View {
        let batteries = bluetooth.batteries
        let state = bluetooth.state
        NavigationStack {
            List {
                Section {
                    LabeledContent("Runtime", value: runtimeLabel(batteries?.runtimeMinutes))
                        .monospacedDigit()
                }
                batterySection("Left Battery", percent: batteries?.leftPercent,
                               millivolts: batteries?.leftMillivolts,
                               current: batteries?.leftCurrentMA)
                batterySection("Right Battery", percent: batteries?.rightPercent,
                               millivolts: batteries?.rightMillivolts,
                               current: batteries?.rightCurrentMA)
                Section("Current Limiting") {
                    if let state {
                        if state.brightnessLimitPercent < 100 {
                            LabeledContent("Effective brightness", value: "\(state.brightnessLimitPercent)%")
                        } else if (state.currentLimitMA ?? 3000) < 3000 || (state.rightCurrentLimitMA ?? 3000) < 3000 {
                            Text("Reduced current ceiling active")
                        } else {
                            Text("No active reduction")
                        }
                    } else {
                        Text("Unavailable")
                    }
                }
                Section {
                    Button("Battery Level Reset") { bluetooth.resetBatteryLevels() }
                        .disabled(!bluetooth.ready || bluetooth.busy)
                    if let message = bluetooth.message {
                        Text(message)
                            .font(.footnote)
                            .foregroundStyle(.secondary)
                    }
                }
            }
            .navigationTitle("Batteries")
            .navigationBarTitleDisplayMode(.inline)
            .toolbar {
                ToolbarItem(placement: .confirmationAction) {
                    Button("Done") { dismiss() }
                }
            }
        }
    }

    private func runtimeLabel(_ minutes: UInt16?) -> String {
        guard let minutes else { return "Unavailable" }
        return "\(minutes / 60)h\(minutes % 60)m"
    }

    private func voltageColor(_ millivolts: UInt16) -> Color {
        if millivolts >= 4150 { return .blue }
        if millivolts >= 3600 { return .green }
        if millivolts >= 3300 { return .orange }
        return .red
    }

    private func batterySection(_ title: String, percent: Int?, millivolts: UInt16?,
                                current: Int16?) -> some View {
        Section(title) {
            LabeledContent("Level") {
                Text(percent.map { "\($0)%" } ?? "Unavailable")
                    .foregroundStyle(batteryLevelColor(percent))
            }
            if let millivolts {
                LabeledContent("Voltage") {
                    Text("\(Double(millivolts) / 1000, specifier: "%.3f") V")
                        .foregroundStyle(voltageColor(millivolts))
                }
            } else {
                LabeledContent("Voltage", value: "Unavailable")
            }
            if let current {
                LabeledContent("Current") {
                    Text("\(Double(current) / 1000, specifier: "%.3f") A")
                        .foregroundStyle(current < 0 ? Color.green : current > 0 ? Color.red : Color.secondary)
                }
            } else {
                LabeledContent("Current", value: "Unavailable")
            }
        }
        .monospacedDigit()
    }
}

private func batteryLevelColor(_ percent: Int?) -> Color {
    guard let percent else { return .gray }
    if percent > 20 { return .green }
    if percent > 10 { return .orange }
    return .red
}

private struct BatteryGauge: View {
    let name: String
    let percent: Int?
    let width: CGFloat
    private var color: Color {
        batteryLevelColor(percent)
    }
    var body: some View {
        VStack(spacing: 4) {
            HStack(spacing: 2) {
                ZStack {
                    RoundedRectangle(cornerRadius: 4).fill(Color.black)
                    RoundedRectangle(cornerRadius: 4).stroke(Color.gray, lineWidth: 2)
                    if let percent {
                        HStack(spacing: 2) {
                            ForEach(0..<10) { index in
                                Rectangle().fill(index < Int(ceil(Double(percent)/10)) ? color : Color.clear)
                            }
                        }.padding(4)
                    } else {
                        Text("—").font(.caption).foregroundStyle(.gray)
                    }
                }.frame(width: max(20, width - 5), height: 24)
                RoundedRectangle(cornerRadius: 1).fill(.gray).frame(width: 3, height: 10)
            }
            Text(percent.map { "\($0)%" } ?? "—")
                .font(.caption2).foregroundStyle(.secondary)
                .lineLimit(1)
                .minimumScaleFactor(0.7)
                .frame(width: width)
        }
        // Constrain the complete gauge, including its label, to the requested
        // 15% of the screen (60% of the previous quarter-screen width).
        .frame(width: width)
        .accessibilityElement(children: .ignore)
        .accessibilityLabel("\(name) battery")
        .accessibilityValue(percent.map { "\($0) percent" } ?? "Unavailable")
    }
}
