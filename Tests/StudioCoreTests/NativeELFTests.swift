import Foundation
import XCTest
@testable import StudioCore

final class NativeELFTests: XCTestCase {
    private func put(_ value: UInt32, at offset: Int, in data: inout Data) {
        for i in 0..<4 { data[offset + i] = UInt8(truncatingIfNeeded: value >> (8 * i)) }
    }

    // Synthetic ELF32, no section headers. The string table lives in a
    // separate LOAD with a different translation from address to file offset.
    private func fixture() -> Data {
        let strings = Data("\0liba.so\0libb.so\0self.so\0".utf8)
        var data = Data(repeating: 0, count: 224)
        data.append(strings)
        data.replaceSubrange(0..<7, with: [0x7f, 69, 76, 70, 1, 1, 1])
        data[16] = 3
        data[18] = 40
        data[20] = 1
        data[28] = 52
        data[40] = 52
        data[42] = 32
        data[44] = 3
        let headers: [UInt32] = [
            1, 0, 0x8000, 0, 224, 224, 6, 4,
            2, 160, 0x80a0, 0, 64, 64, 6, 4,
            1, 224, 0x9200, 0, UInt32(strings.count), 128, 4, 4
        ]
        for (i, value) in headers.enumerated() { put(value, at: 52 + 4 * i, in: &data) }
        let entries: [UInt32] = [
            1, 1, 1, 9, 1, 1, 14, 17, 5, 0x9200, 10, UInt32(strings.count), 0x6ffffffb, 0, 0, 0
        ]
        for (i, value) in entries.enumerated() { put(value, at: 160 + 4 * i, in: &data) }
        return data
    }

    func testReadSharedObjectFromSlice() throws {
        let data = Data([42]) + fixture()
        let elf = try NativeELF(data.dropFirst())
        XCTAssertTrue(elf.isSharedObject)
        XCTAssertEqual(elf.needed, ["liba.so", "libb.so"])
        XCTAssertEqual(elf.soname, "self.so")
    }

    func testExecutableAndPIE() throws {
        var data = fixture()
        data[16] = 2
        data[184] = 4 // DT_HASH instead of DT_SONAME
        let elf = try NativeELF(data)
        XCTAssertNil(elf.soname)
        XCTAssertFalse(elf.isSharedObject)
        data[16] = 3
        put(0x08000000, at: 212, in: &data)
        XCTAssertFalse(try NativeELF(data).isSharedObject)
    }

    func testRejectsTruncationAndMalformedHeaders() {
        let source = fixture()
        for n in 0..<source.count {
            XCTAssertThrowsError(try NativeELF(source.prefix(n)), "prefix \(n)")
        }
        let mutations: [(Int, UInt32)] = [
            (0, 0), (4, 2), (18, 62), (28, .max), (44, 65535),
            (88, .max), (92, 0x8000), (100, 63), (136, 1),
            (164, .max), (164, 0), (184, 5), (196, 0x9210),
            (204, .max), (216, 1), (224, 1)
        ]
        for (offset, value) in mutations {
            var data = source
            put(value, at: offset, in: &data)
            XCTAssertThrowsError(try NativeELF(data), "offset \(offset)")
        }
        var data = source
        data[data.count - 1] = 65
        XCTAssertThrowsError(try NativeELF(data))
    }
}
