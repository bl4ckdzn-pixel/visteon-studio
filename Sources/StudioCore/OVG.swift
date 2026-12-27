import Foundation

public enum PixelFormat: UInt8, Sendable, CaseIterable {
    case rgba8888Alt = 0x40, rgba8888 = 0x41, rgb565 = 0x03, rgba5551 = 0x44, rgba4444 = 0x45, a8 = 0x0b

    public var bytesPerPixel: Int {
        switch self {
        case .rgba8888, .rgba8888Alt: return 4
        case .rgb565, .rgba5551, .rgba4444: return 2
        case .a8: return 1
        }
    }
    public var label: String {
        switch self {
        case .rgba8888, .rgba8888Alt: return "RGBA8888"
        case .rgb565: return "RGB565"
        case .rgba5551: return "RGBA5551"
        case .rgba4444: return "RGBA4444"
        case .a8: return "A8"
        }
    }
}

/// One 24-byte texture descriptor from `opt/hmi`.
public struct TextureDescriptor: Hashable, Identifiable, Sendable {
    public let path: String
    public let format: PixelFormat
    public let compressed: Bool
    public let byteBudget: Int
    public let width: Int
    public let height: Int
    public let tableOffset: Int
    public var id: String { path }
    public var name: String { (path as NSString).lastPathComponent.replacingOccurrences(of: "_ovg.bin", with: "") }
}

/// Codec for `_ovg.bin`, following docs/assets-and-localization.md §1 of the reference repository.
public enum OVG {
    public static func decode(_ file: Data, as d: TextureDescriptor) throws -> [UInt8] {
        let bpp = d.format.bytesPerPixel
        let wanted = d.width * d.height * bpp
        guard d.width > 0, d.height > 0, wanted <= 64 << 20 else {
            throw StudioError.invalidAsset("dimensões inválidas em \(d.path)")
        }
        let input = [UInt8](file.prefix(d.byteBudget))
        var pixels: [UInt8] = []
        pixels.reserveCapacity(wanted)
        if d.compressed {
            var i = 0
            while i < input.count, pixels.count < wanted {
                let control = Int(input[i]); i += 1
                let count = (control & 0x7f) + 1
                let payload = control & 0x80 != 0 ? bpp : count * bpp
                guard i + payload <= input.count else {
                    throw StudioError.invalidAsset("fluxo RLE truncado em \(d.path)")
                }
                if control & 0x80 != 0 {
                    for _ in 0..<count where pixels.count < wanted { pixels += input[i..<i + bpp] }
                } else {
                    pixels += input[i..<i + min(payload, wanted - pixels.count)]
                }
                i += payload
            }
        } else {
            guard input.count >= wanted else { throw StudioError.invalidAsset("arquivo curto em \(d.path)") }
            pixels = Array(input.prefix(wanted))
        }
        pixels += [UInt8](repeating: 0, count: wanted - pixels.count)
        return toRGBA(pixels, d.format)
    }

    public static func encodeRLE(rgba: [UInt8], format: PixelFormat) -> Data {
        let raw = fromRGBA(rgba, format)
        let bpp = format.bytesPerPixel
        let count = raw.count / bpp
        func same(_ a: Int, _ b: Int) -> Bool {
            for k in 0..<bpp where raw[a * bpp + k] != raw[b * bpp + k] { return false }
            return true
        }
        var out = Data()
        var i = 0
        while i < count {
            var run = 1
            while run < 128, i + run < count, same(i, i + run) { run += 1 }
            if run > 1 {
                out.append(UInt8(0x80 | (run - 1)))
                out.append(contentsOf: raw[i * bpp..<(i + 1) * bpp])
                i += run
            } else {
                let start = i
                i += 1
                while i < count, i - start < 128, !(i + 1 < count && same(i, i + 1)) { i += 1 }
                out.append(UInt8(i - start - 1))
                out.append(contentsOf: raw[start * bpp..<i * bpp])
            }
        }
        return out
    }

    static func toRGBA(_ p: [UInt8], _ f: PixelFormat) -> [UInt8] {
        if f.bytesPerPixel == 4 { return p }
        var out: [UInt8] = []
        out.reserveCapacity(p.count / f.bytesPerPixel * 4)
        func scale(_ v: Int, _ top: Int) -> UInt8 { UInt8((v * 255 + top / 2) / top) }
        if f == .a8 {
            for a in p { out += [255, 255, 255, a] }
            return out
        }
        for i in stride(from: 0, to: p.count - 1, by: 2) {
            let v = Int(p[i]) | Int(p[i + 1]) << 8
            switch f {
            case .rgb565: out += [scale(v >> 11, 31), scale(v >> 5 & 63, 63), scale(v & 31, 31), 255]
            case .rgba5551: out += [scale(v >> 11, 31), scale(v >> 6 & 31, 31), scale(v >> 1 & 31, 31), v & 1 == 1 ? 255 : 0]
            default: out += [scale(v >> 12, 15), scale(v >> 8 & 15, 15), scale(v >> 4 & 15, 15), scale(v & 15, 15)]
            }
        }
        return out
    }

    static func fromRGBA(_ p: [UInt8], _ f: PixelFormat) -> [UInt8] {
        if f.bytesPerPixel == 4 { return p }
        var out: [UInt8] = []
        func q(_ v: UInt8, _ top: Int) -> Int { (Int(v) * top + 127) / 255 }
        for i in stride(from: 0, to: p.count - 3, by: 4) {
            let (r, g, b, a) = (p[i], p[i + 1], p[i + 2], p[i + 3])
            let v: Int
            switch f {
            case .a8: out.append(a); continue
            case .rgb565: v = q(r, 31) << 11 | q(g, 63) << 5 | q(b, 31)
            case .rgba5551: v = q(r, 31) << 11 | q(g, 31) << 6 | q(b, 31) << 1 | (a >= 128 ? 1 : 0)
            default: v = q(r, 15) << 12 | q(g, 15) << 8 | q(b, 15) << 4 | q(a, 15)
            }
            out += [UInt8(v & 0xff), UInt8(v >> 8)]
        }
        return out
    }
}

/// Finds the descriptor table by following pointers to `gresfiles/…_ovg.bin` strings,
/// so it does not depend on the fixed addresses of build 5624.
public enum HMIAssetTable {
    public static func scan(_ elf: Data) throws -> [TextureDescriptor] {
        let bytes = [UInt8](elf)
        guard bytes.count > 52, Array(bytes[0..<4]) == [0x7f, 0x45, 0x4c, 0x46], bytes[4] == 1, bytes[5] == 1 else {
            throw StudioError.invalidAsset("opt/hmi não é um ELF32 little-endian")
        }
        func u16(_ o: Int) -> Int { Int(bytes[o]) | Int(bytes[o + 1]) << 8 }
        func u32(_ o: Int) -> Int { u16(o) | u16(o + 2) << 16 }

        var segments: [(va: Int, off: Int, size: Int)] = []
        let (table, entrySize, count) = (u32(28), u16(42), u16(44))
        for i in 0..<count {
            let o = table + i * entrySize
            guard entrySize >= 32, o + 32 <= bytes.count else { break }
            if u32(o) == 1 { segments.append((u32(o + 8), u32(o + 4), u32(o + 16))) }
        }
        func address(_ off: Int) -> Int? {
            segments.first { off >= $0.off && off < $0.off + $0.size }.map { off - $0.off + $0.va }
        }

        let needle = Data("gresfiles/".utf8)
        var paths: [Int: String] = [:]
        var from = elf.startIndex
        while let hit = elf.range(of: needle, in: from..<elf.endIndex) {
            from = hit.upperBound
            let off = hit.lowerBound - elf.startIndex
            guard off == 0 || bytes[off - 1] == 0,
                  let end = bytes[off..<min(off + 256, bytes.count)].firstIndex(of: 0) else { continue }
            let path = String(decoding: bytes[off..<end], as: UTF8.self)
            if path.hasSuffix("_ovg.bin"), let va = address(off) { paths[va] = path }
        }
        guard let low = paths.keys.min(), let high = paths.keys.max() else { return [] }

        var best: [String: TextureDescriptor] = [:]
        for o in stride(from: 20, to: bytes.count - 3, by: 4) {
            let pointer = u32(o)
            guard pointer >= low, pointer <= high, let path = paths[pointer] else { continue }
            let s = o - 20
            let flags = bytes[s + 1] & 0x7f
            let (size, w, h) = (u32(s + 8), u16(s + 12), u16(s + 14))
            guard let format = PixelFormat(rawValue: bytes[s]), flags == 0 || flags == 2,
                  (1...4096).contains(w), (1...4096).contains(h), size > 0 else { continue }
            // Several slots may point at one file with clipped sizes; the largest is the real one.
            if let old = best[path], old.width * old.height >= w * h { continue }
            best[path] = TextureDescriptor(path: path, format: format, compressed: flags == 2,
                                           byteBudget: size, width: w, height: h, tableOffset: s)
        }
        return best.values.sorted { $0.path < $1.path }
    }
}
