import SwiftUI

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
                    Text(message)
                        .font(.footnote)
                        .foregroundStyle(.primary)
                        .multilineTextAlignment(.center)
                        .padding()
                        .frame(maxWidth: .infinity, alignment: .center)
                        .background(.orange.opacity(0.15))
                        .accessibilityLabel("Controller message: \(message)")
                }
                if bluetooth.connected {
                    GeometryReader { geometry in
                        HStack {
                            Button { showBatteries = true } label: {
                                BatteryGauge(name: "Left", percent: bluetooth.batteries?.leftPercent, width: geometry.size.width * 0.15)
                            }
                            .buttonStyle(.plain)
                            Spacer()
                            Button("Adjust") { showAdjust = true }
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
                    showAdjust = false
                    showBatteries = false
                }
            }
            .onChange(of: bluetooth.state) { _, _ in updateSliders() }
            .onChange(of: bluetooth.busy) { _, busy in if !busy { updateSliders() } }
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
                    Text("Find your wings").font(.title2.bold())
                    Text(bluetooth.status).foregroundStyle(.secondary)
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
            Button("Scan again", systemImage: "arrow.clockwise") { bluetooth.scan() }
                .disabled(bluetooth.connecting)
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
                                    Button { bluetooth.selectPattern(pattern) } label: {
                                        HStack {
                                            Text(pattern.name).foregroundStyle(.primary)
                                            Spacer()
                                            if bluetooth.state?.leftPattern == pattern.id {
                                                Image(systemName: "checkmark.circle.fill").foregroundStyle(.cyan)
                                            }
                                        }
                                        .padding(.vertical, 1)
                                    }
                                    .disabled(!canControl)
                                    .allowsHitTesting(!bluetooth.busy)
                                    .accessibilityAddTraits(bluetooth.state?.leftPattern == pattern.id ? .isSelected : [])
                                    .id(pattern.id)
                                }
                            }
                        }
                        .listStyle(.insetGrouped)
                        .contentMargins(.top, 10, for: .scrollContent)
                        .environment(\.defaultMinListRowHeight, 36)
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
                    }
                }
            }
            .frame(maxHeight: .infinity)
            Divider()
            VStack(alignment: .leading, spacing: 12) {
                HStack {
                    Label(brightnessLabel, systemImage: "sun.max")
                    Spacer()
                    Text("\(Int((brightness / 255 * 100).rounded()))%")
                        .monospacedDigit()
                }
                Slider(value: $brightness, in: 0...255, step: 1) { editing in
                    editingBrightness = editing
                    if !editing { bluetooth.setBrightness(brightness) }
                }
                .accessibilityLabel("Brightness")
                .disabled(!canControl)
                            .allowsHitTesting(!bluetooth.busy)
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
                    .accessibilityLabel("Animation speed")
                    .disabled(!canControl)
                            .allowsHitTesting(!bluetooth.busy)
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

    private var hasSpeed: Bool {
        bluetooth.patterns.first(where: { $0.id == bluetooth.state?.leftPattern })?.has_speed == true
    }

    private func updateSliders() {
        guard let state = bluetooth.state else { return }
        if !editingBrightness { brightness = Double(state.leftBrightness) }
        if !editingSpeed { speed = Double(min(200, max(10, state.leftSpeed))) }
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
                batterySection("Left Battery", percent: batteries?.leftPercent,
                               current: batteries?.leftCurrentMA, ceiling: state?.currentLimitMA)
                batterySection("Right Battery", percent: batteries?.rightPercent,
                               current: batteries?.rightCurrentMA, ceiling: state?.rightCurrentLimitMA)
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

    private func batterySection(_ title: String, percent: Int?, current: Int16?, ceiling: UInt16?) -> some View {
        Section(title) {
            LabeledContent("Level", value: percent.map { "\($0)%" } ?? "Unavailable")
            if let current {
                LabeledContent("Current") {
                    Text("\(Double(current) / 1000, specifier: "%.3f") A")
                }
                if current < 0 {
                    Text("Charging").foregroundStyle(.secondary)
                }
            } else {
                LabeledContent("Current", value: "Unavailable")
            }
            if let ceiling {
                LabeledContent("Current ceiling") {
                    Text("\(Double(ceiling) / 1000, specifier: "%.2f") A")
                        .foregroundStyle(ceiling < 3000 ? Color.orange : Color.secondary)
                }
            }
        }
        .monospacedDigit()
    }
}

private struct BatteryGauge: View {
    let name: String
    let percent: Int?
    let width: CGFloat
    private var color: Color {
        guard let percent else { return .gray }
        if percent > 20 { return .green }
        if percent > 10 { return .orange }
        return .red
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
