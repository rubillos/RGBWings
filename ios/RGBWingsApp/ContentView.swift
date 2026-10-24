import SwiftUI

struct ContentView: View {
    @StateObject private var bluetooth = WingsBluetooth()
    @State private var brightness = 64.0
    @State private var speed = 100.0
    @State private var editingBrightness = false
    @State private var editingSpeed = false
    @State private var showAdjust = false
    @ScaledMetric(relativeTo: .largeTitle) private var headingGlyphHeight = 34

    var body: some View {
        NavigationStack {
            VStack(spacing: 8) {
                HStack(spacing: 10) {
                    Circle().fill(.green).frame(width: 14, height: 14)
                    Text("RGBWings").font(.largeTitle.bold())
                    Spacer()
                    if bluetooth.connecting { ProgressView() }
                    Image("WingGlyph")
                        .renderingMode(.template)
                        .resizable()
                        .scaledToFit()
                        .frame(width: headingGlyphHeight, height: headingGlyphHeight)
                        .foregroundStyle(.primary)
                        .padding(.trailing, 15)
                        .accessibilityHidden(true)
                }.padding(.horizontal)
                if bluetooth.connected { controls }
                else { scanner }
            }
            .navigationBarTitleDisplayMode(.inline)
            .toolbar {
                if bluetooth.connected || bluetooth.connecting {
                    Button(bluetooth.connecting ? "Cancel" : "Disconnect") { bluetooth.disconnect() }
                }
            }
            .safeAreaInset(edge: .bottom) {
                VStack(spacing: 8) {
                if let message = bluetooth.message {
                    Text(message)
                        .font(.footnote)
                        .foregroundStyle(.primary)
                        .padding()
                        .frame(maxWidth: .infinity, alignment: .leading)
                        .background(.orange.opacity(0.15))
                        .accessibilityLabel("Controller message: \(message)")
                }
                if bluetooth.connected {
                    GeometryReader { geometry in
                        HStack {
                            BatteryGauge(name: "Left", percent: bluetooth.battery1, width: geometry.size.width * 0.15)
                            Spacer()
                            Button("Adjust") { showAdjust = true }
                                .disabled(!bluetooth.ready)
                                .allowsHitTesting(!bluetooth.busy)
                            Spacer()
                            BatteryGauge(name: "Right", percent: bluetooth.battery2, width: geometry.size.width * 0.15)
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
            .onChange(of: bluetooth.connected) { _, connected in
                if !connected { showAdjust = false }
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
                    Image(systemName: "antenna.radiowaves.left.and.right")
                        .font(.largeTitle).foregroundStyle(.cyan)
                    Text("Find your wings").font(.title2.bold())
                    Text(bluetooth.status).foregroundStyle(.secondary)
                    if bluetooth.scanning || bluetooth.connecting { ProgressView() }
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
        GeometryReader { geometry in
            VStack(spacing: 0) {
                VStack(alignment: .leading, spacing: 8) {
                    if !bluetooth.ready {
                        Spacer()
                        Text(bluetooth.status).foregroundStyle(.secondary).frame(maxWidth: .infinity)
                        Spacer()
                    } else {
                        List {
                            Section("Patterns") {
                                ForEach(bluetooth.patterns) { pattern in
                                    Button { bluetooth.selectPattern(pattern) } label: {
                                        HStack {
                                            Text(pattern.name).foregroundStyle(.primary)
                                            Spacer()
                                            if bluetooth.state?.leftPattern == pattern.id {
                                                Image(systemName: "checkmark.circle.fill").foregroundStyle(.cyan)
                                            }
                                        }
                                        .padding(.vertical, 5)
                                    }
                                    .disabled(!canControl)
                                    .allowsHitTesting(!bluetooth.busy)
                                    .accessibilityAddTraits(bluetooth.state?.leftPattern == pattern.id ? .isSelected : [])
                                }
                            }
                        }
                        .listStyle(.insetGrouped)
                    }
                }
                .frame(height: geometry.size.height * 2 / 3)
                Divider()
                ScrollView {
                    VStack(alignment: .leading, spacing: 12) {
                        HStack {
                            Label("Brightness", systemImage: "sun.max")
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
                    .padding()
                }
                .frame(maxHeight: .infinity)
            }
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


private struct BatteryGauge: View {
    let name: String
    let percent: Int?
    let width: CGFloat
    private var color: Color {
        guard let percent else { return .gray }
        if percent < 10 { return .red }
        if percent < 30 { return .yellow }
        return .white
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
