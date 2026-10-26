import SwiftUI

struct AdjustView: View {
    @ObservedObject var bluetooth: WingsBluetooth
    @Environment(\.dismiss) private var dismiss
    @State private var closing = false
    private let colors: [Color] = [.white, .red, .green, .blue]
    private let names = ["White", "Red", "Green", "Blue"]

    private func step(_ delta: Int) {
        guard !closing, !bluetooth.busy, let state = bluetooth.state else { return }
        let index = min(Int(bluetooth.deviceInfo?.pixelCount ?? 1) - 1, max(0, Int(state.pixelIndex) + delta))
        guard index != Int(state.pixelIndex) else { return }
        bluetooth.setAdjust(enabled: true, index: UInt16(index), color: state.dotColor)
    }

    var body: some View {
        NavigationStack {
            VStack(spacing: 28) {
                HStack(spacing: 16) {
                    ForEach(0..<4) { index in
                        Button {
                            guard !closing else { return }
                            if let state = bluetooth.state {
                                bluetooth.setAdjust(enabled: true, index: state.pixelIndex, color: UInt8(index))
                            }
                        } label: {
                            RoundedRectangle(cornerRadius: 8)
                                .fill(colors[index])
                                .frame(width: 52, height: 52)
                                .overlay(RoundedRectangle(cornerRadius: 8).stroke(.gray, lineWidth: 1))
                                .overlay {
                                    if bluetooth.state?.dotColor == UInt8(index) {
                                        Image(systemName: "checkmark").font(.headline)
                                            .foregroundStyle(index == 0 ? .black : .white)
                                    }
                                }
                        }
                        .accessibilityLabel(names[index])
                        .accessibilityAddTraits(bluetooth.state?.dotColor == UInt8(index) ? .isSelected : [])
                        .allowsHitTesting(!bluetooth.busy && !closing)
                    }
                }
                Text("Pixel index").foregroundStyle(.secondary)
                HStack(spacing: 30) {
                    RepeatingControl(symbol: "minus", label: "Previous pixel") { step(-1) }
                    Text("\(bluetooth.state?.pixelIndex ?? 0)")
                        .font(.system(size: 48, weight: .semibold, design: .monospaced))
                        .frame(minWidth: 100)
                        .accessibilityLabel("Pixel index \(bluetooth.state?.pixelIndex ?? 0)")
                    RepeatingControl(symbol: "plus", label: "Next pixel") { step(1) }
                }
                Text("0–\(max(0, Int(bluetooth.deviceInfo?.pixelCount ?? 1) - 1)) • Hold to repeat")
                    .font(.footnote).foregroundStyle(.secondary)

                if let message = bluetooth.message { Text(message).font(.footnote).foregroundStyle(.orange) }
                Spacer()
            }
            .padding(.top, 32).padding(.horizontal)
            .disabled(!bluetooth.ready)
            .navigationTitle("Adjust")
            .navigationBarTitleDisplayMode(.inline)
            .toolbar {
                Button("Done") {
                    guard !closing else { return }
                    closing = true
                    bluetooth.endAdjust()
                }
                .disabled(!bluetooth.ready)
            }
            .interactiveDismissDisabled(true)
            .onChange(of: bluetooth.busy) { _, busy in
                if closing && !busy {
                    closing = false
                    if bluetooth.state?.adjusting == false { dismiss() }
                }
            }
            .onAppear {
                bluetooth.setAdjust(enabled: true, index: 0, color: 0)
            }
        }
    }
}

private struct RepeatingControl: View {
    let symbol: String
    let label: String
    let action: () -> Void
    @State private var repeatTask: Task<Void, Never>?

    var body: some View {
        Image(systemName: symbol)
            .font(.title2.bold()).frame(width: 54, height: 54)
            .background(.quaternary, in: Circle())
            .contentShape(Circle())
            .gesture(DragGesture(minimumDistance: 0)
                .onChanged { _ in
                    guard repeatTask == nil else { return }
                    action()
                    repeatTask = Task { @MainActor in
                        try? await Task.sleep(for: .milliseconds(350))
                        while !Task.isCancelled {
                            action()
                            try? await Task.sleep(for: .milliseconds(120))
                        }
                    }
                }
                .onEnded { _ in stop() })
            .onDisappear { stop() }
            .accessibilityLabel(label)
            .accessibilityAddTraits(.isButton)
            .accessibilityAction { action() }
    }
    private func stop() { repeatTask?.cancel(); repeatTask = nil }
}
