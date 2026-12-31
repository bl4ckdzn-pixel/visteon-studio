import Foundation

/// Direct dependencies of a dynamically linked ARM ELF32 image. No code is
/// loaded. A dependency alone does not prove that the HMI registers a page.
public struct NativeELF: Sendable {
    public let needed: Set<String>
    public let soname: String?
    public let isSharedObject: Bool

    public init(_ bytes: Data) throws {
        let invalid = StudioError.invalidArchive("ELF ARM32 inválido ou incompatível.")
        let data = bytes.startIndex == 0 ? bytes : Data(bytes)
        // All fields are unsigned 16/32-bit values widened to macOS Int. Read
        // them only inside a checked header, program table or dynamic segment.
        func u16(_ i: Int) -> Int { Int(data[i]) | Int(data[i + 1]) << 8 }
        func u32(_ i: Int) -> Int { u16(i) | u16(i + 2) << 16 }
        guard data.count >= 52, data.starts(with: [0x7f, 69, 76, 70, 1, 1, 1]),
              [2, 3].contains(u16(16)), u16(18) == 40, u32(20) == 1,
              u16(40) == 52, u16(42) == 32 else { throw invalid }
        let ph = u32(28), count = u16(44)
        guard ph >= 52, (1...1024).contains(count), ph + 32 * count <= data.count else {
            throw invalid
        }

        var loads: [(address: Int, offset: Int, size: Int)] = []
        var dynamic: Range<Int>?
        var dynamicAddress = 0
        var executable = u16(16) == 2
        for p in stride(from: ph, to: ph + 32 * count, by: 32) {
            let type = u32(p)
            if type == 0 { continue } // PT_NULL has undefined fields.
            let offset = u32(p + 4), address = u32(p + 8), size = u32(p + 16)
            guard offset + size <= data.count else { throw invalid }
            switch type {
            case 1: // PT_LOAD
                let memory = u32(p + 20)
                guard size <= memory, address + memory <= 1 << 32 else { throw invalid }
                loads.append((address, offset, size))
            case 2: // PT_DYNAMIC
                guard dynamic == nil, (8...32768).contains(size), size % 8 == 0 else { throw invalid }
                dynamic = offset..<(offset + size)
                dynamicAddress = address
            case 3: executable = true // PT_INTERP on a PIE
            default: break
            }
        }
        // Map virtual addresses only through file-backed bytes, never BSS.
        func fileOffset(_ address: Int, _ size: Int) throws -> Int {
            let matches = loads.filter { $0.address <= address && address + size <= $0.address + $0.size }
            guard matches.count == 1, let load = matches.first else { throw invalid }
            return load.offset + (address - load.address)
        }
        guard let dynamic, try fileOffset(dynamicAddress, dynamic.count) == dynamic.lowerBound else {
            throw invalid
        }

        var names: Set<Int> = []
        var table: Int?, length: Int?, ownName: Int?
        var terminated = false
        for p in stride(from: dynamic.lowerBound, to: dynamic.upperBound, by: 8) {
            let tag = u32(p), value = u32(p + 4)
            if tag == 0 { terminated = true; break } // DT_NULL
            switch tag {
            case 1: names.insert(value) // DT_NEEDED
            case 5: // DT_STRTAB
                guard table == nil else { throw invalid }
                table = value
            case 10: // DT_STRSZ
                guard length == nil else { throw invalid }
                length = value
            case 14: // DT_SONAME
                guard ownName == nil else { throw invalid }
                ownName = value
            case 0x6ffffffb where value & 0x08000000 != 0: executable = true // DF_1_PIE
            default: break
            }
        }
        guard terminated, let table, let length, length > 0 else { throw invalid }
        let start = try fileOffset(table, length)
        guard data[start] == 0, data[start + length - 1] == 0 else { throw invalid }
        func name(_ index: Int) throws -> String {
            guard index < length else { throw invalid }
            let first = start + index, limit = min(first + 4096, start + length)
            guard let end = data[first..<limit].firstIndex(of: 0), end > first,
                  let name = String(data: data[first..<end], encoding: .utf8) else { throw invalid }
            return name
        }
        needed = Set(try names.map(name))
        soname = try ownName.map(name)
        isSharedObject = !executable
    }
}
