import SwiftUI
import MetalKit
import QuartzCore

struct WingPreview: NSViewRepresentable {
    let selected: UInt16
    let brightness: Double
    let speed: Double
    let falloff: Double
    let lean: Double
    let turn: Double
    @Binding var error: String?

    func makeCoordinator() -> Coordinator { Coordinator() }

    func makeNSView(context: Context) -> MTKView {
        let view = MTKView(frame: .zero, device: MTLCreateSystemDefaultDevice())
        view.preferredFramesPerSecond = 60
        view.colorPixelFormat = .bgra8Unorm
        view.clearColor = MTLClearColorMake(0.025, 0.03, 0.04, 1)
        do {
            try context.coordinator.prepare(view)
            view.delegate = context.coordinator
        } catch {
            let message = error.localizedDescription
            DispatchQueue.main.async { self.error = message }
        }
        return view
    }

    func updateNSView(_ view: MTKView, context: Context) {
        let coordinator = context.coordinator
        if coordinator.selected != selected {
            coordinator.selected = selected
            simSelectPattern(selected)
        }
        simSetBrightness(UInt8((brightness * 255 / 100).rounded()))
        simSetSpeed(UInt16(speed.rounded()))
        simSetMotion(Float(lean), Float(turn))
        coordinator.falloff = Float(falloff)
    }

    static func dismantleNSView(_ view: MTKView, coordinator: Coordinator) {
        view.isPaused = true
        view.delegate = nil
    }

    final class Coordinator: NSObject, MTKViewDelegate {
        var selected: UInt16?
        var falloff: Float = 0.22
        private var pipeline: MTLRenderPipelineState?
        private var commands: MTLCommandQueue?
        private var artwork: WingArtwork?
        private var geometry: MTLBuffer?
        private let start = CACurrentMediaTime()
        private var colors = [Float](repeating: 0, count: Int(simPixelCount()) * 2 * 4)

        func prepare(_ view: MTKView) throws {
            guard let device = view.device,
                  let shaderURL = Bundle.main.url(forResource: "WingLight.metal", withExtension: "txt") else {
                throw PreviewError.message("A Metal-capable Mac and the bundled shader are required.")
            }
            let source = try String(contentsOf: shaderURL, encoding: .utf8)
            let library = try device.makeLibrary(source: source, options: nil)
            guard let vertex = library.makeFunction(name: "wingVertex"),
                  let fragment = library.makeFunction(name: "wingFragment"),
                  let commands = device.makeCommandQueue() else {
                throw PreviewError.message("A Metal-capable Mac and the bundled shaders are required.")
            }
            let descriptor = MTLRenderPipelineDescriptor()
            descriptor.vertexFunction = vertex
            descriptor.fragmentFunction = fragment
            descriptor.colorAttachments[0].pixelFormat = view.colorPixelFormat
            pipeline = try device.makeRenderPipelineState(descriptor: descriptor)
            self.commands = commands
            let artwork = try WingArtwork(device: device)
            self.artwork = artwork
            geometry = artwork.emitters.withUnsafeBytes { bytes in
                device.makeBuffer(bytes: bytes.baseAddress!, length: bytes.count, options: .storageModeShared)
            }
            guard geometry != nil else { throw PreviewError.message("Cannot allocate LED geometry.") }
        }

        func mtkView(_ view: MTKView, drawableSizeWillChange size: CGSize) {}

        func draw(in view: MTKView) {
            // MTKView calls its delegate on the main thread for this AppKit view;
            // command buffers retain their own color buffers until GPU completion.
            guard let pipeline, let commands, let artwork, let geometry,
                  let pass = view.currentRenderPassDescriptor, let drawable = view.currentDrawable,
                  let command = commands.makeCommandBuffer(),
                  let encoder = command.makeRenderCommandEncoder(descriptor: pass) else { return }
            let elapsed = UInt64(max(0, (CACurrentMediaTime() - start) * 1_000_000))
            simRender(UInt32(truncatingIfNeeded: elapsed), &colors)
            struct Uniforms {
                var size: SIMD2<Float>
                var falloff: Float
                var count: UInt32
            }
            var uniforms = Uniforms(size: SIMD2(Float(view.drawableSize.width), Float(view.drawableSize.height)),
                                    falloff: falloff, count: UInt32(simPixelCount()))
            encoder.setRenderPipelineState(pipeline)
            encoder.setFragmentBytes(&uniforms, length: MemoryLayout<Uniforms>.stride, index: 0)
            encoder.setFragmentBuffer(geometry, offset: 0, index: 1)
            // setFragmentBytes is limited to 4 KB; two RGBW strips exceed that.
            let colorBuffer = colors.withUnsafeBytes { bytes in
                view.device!.makeBuffer(bytes: bytes.baseAddress!, length: bytes.count, options: .storageModeShared)
            }
            guard let colorBuffer else { encoder.endEncoding(); return }
            encoder.setFragmentBuffer(colorBuffer, offset: 0, index: 2)
            encoder.setFragmentTexture(artwork.texture, index: 0)
            encoder.drawPrimitives(type: .triangle, vertexStart: 0, vertexCount: 3)
            encoder.endEncoding()
            command.present(drawable)
            command.commit()
        }
    }
}
