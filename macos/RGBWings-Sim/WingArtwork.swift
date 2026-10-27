import AppKit
import Metal
import simd

struct WingArtwork {
    let texture: MTLTexture
    let emitters: [SIMD4<Float>]

    init(device: MTLDevice) throws {
        guard let image = NSImage(named: "WingOutline"),
              let source = image.cgImage(forProposedRect: nil, context: nil, hints: nil) else {
            throw PreviewError.message("The wing-outline artwork is missing.")
        }
        let side = 768
        var rgba = [UInt8](repeating: 255, count: side * side * 4)
        let drawn = rgba.withUnsafeMutableBytes { bytes -> Bool in
            guard let context = CGContext(data: bytes.baseAddress, width: side, height: side,
                                          bitsPerComponent: 8, bytesPerRow: side * 4,
                                          space: CGColorSpaceCreateDeviceRGB(),
                                          bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue) else { return false }
            context.draw(source, in: CGRect(x: 0, y: 0, width: side, height: side))
            return true
        }
        guard drawn else { throw PreviewError.message("Cannot decode the wing artwork.") }
        // Flood only the white background connected to the image edges. White
        // islands enclosed by the outer black contour are the diffuser windows.
        var outside = [Bool](repeating: false, count: side * side)
        var queue = [Int]()
        func enqueue(_ index: Int) {
            guard !outside[index], rgba[index * 4] > 128 else { return }
            outside[index] = true
            queue.append(index)
        }
        for index in 0..<side {
            enqueue(index); enqueue((side - 1) * side + index)
            enqueue(index * side); enqueue(index * side + side - 1)
        }
        var cursor = 0
        while cursor < queue.count {
            let index = queue[cursor]
            cursor += 1
            let column = index % side, row = index / side
            if column > 0 { enqueue(index - 1) }
            if column + 1 < side { enqueue(index + 1) }
            if row > 0 { enqueue(index - side) }
            if row + 1 < side { enqueue(index + side) }
        }
        var mask = [UInt8](repeating: 0, count: side * side * 2)
        for index in outside.indices where !outside[index] {
            mask[index * 2] = rgba[index * 4]
            mask[index * 2 + 1] = 255
        }
        let descriptor = MTLTextureDescriptor.texture2DDescriptor(pixelFormat: .rg8Unorm,
                                                                 width: side, height: side,
                                                                 mipmapped: false)
        descriptor.usage = .shaderRead
        guard let texture = device.makeTexture(descriptor: descriptor) else {
            throw PreviewError.message("Cannot allocate the wing mask texture.")
        }
        mask.withUnsafeBytes { bytes in
            texture.replace(region: MTLRegionMake2D(0, 0, side, side), mipmapLevel: 0,
                            withBytes: bytes.baseAddress!, bytesPerRow: side * 2)
        }
        self.texture = texture

        // Follow the actual smooth outer edge in the reference artwork, rather
        // than placing the upper strip along the provisional straight chord.
        var upper: [SIMD2<Float>] = [SIMD2(0.889, 0.910689)]
        let firstRow = Int(0.89 * Float(side)), lastRow = Int(0.035 * Float(side))
        for row in stride(from: firstRow, through: lastRow, by: -1) {
            if let column = (0..<side).reversed().first(where: { !outside[row * side + $0] }) {
                upper.append(SIMD2(Float(column) / Float(side), Float(row) / Float(side)))
            }
        }
        upper.append(SIMD2(0.1, 0.022))
        var distances: [Float] = [0]
        for index in 1..<upper.count {
            distances.append(distances.last! + simd_distance(upper[index - 1], upper[index]))
        }
        func coordinate(_ position: Float) -> SIMD2<Float> {
            let tip: Float = 511 / 1706
            if position < tip {
                let distance = position / tip * distances.last!
                let next = min(distances.firstIndex(where: { $0 >= distance }) ?? distances.count - 1,
                               distances.count - 1)
                let previous = max(0, next - 1)
                let fraction = (distance - distances[previous]) / max(0.00001, distances[next] - distances[previous])
                return upper[previous] + (upper[next] - upper[previous]) * fraction
            }
            var horizontal: Float = 0, vertical: Float = 0
            simCoordinate(position, &horizontal, &vertical)
            return SIMD2(horizontal, vertical)
        }
        let count = Int(simPixelCount())
        emitters = (0..<count).map { index in
            let position = (Float(index) + 0.5) / Float(count)
            let center = coordinate(position)
            let tangent = simd_normalize(coordinate(min(1, position + 0.0005)) -
                                         coordinate(max(0, position - 0.0005)))
            // The left outline is traversed counterclockwise in image space.
            let inward = SIMD2(tangent.y, -tangent.x)
            return SIMD4(center.x, center.y, inward.x, inward.y)
        }
    }
}

enum PreviewError: Error, LocalizedError {
    case message(String)
    var errorDescription: String? {
        switch self { case .message(let text): return text }
    }
}
