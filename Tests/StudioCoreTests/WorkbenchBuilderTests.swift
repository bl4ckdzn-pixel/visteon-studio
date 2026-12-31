import XCTest
@testable import StudioCore

final class WorkbenchBuilderTests: XCTestCase {
    private typealias Builder = WorkbenchBuilder

    private func temporaryFolder() throws -> URL {
        let folder = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: false)
        addTeardownBlock { try FileManager.default.removeItem(at: folder) }
        return folder
    }

    func testNamesKeepTheEmulatorProfile() {
        XCTAssertTrue(Builder.validFilename(Builder.suggestedFilename))
        XCTAssertTrue(Builder.validFilename("5532-ARM23-pq28-QEMU-APENAS.tar"))
        for invalid in ["5532-ARM23-QEMU-APENAS.tar", "5532-ARM23--QEMU-APENAS.tar",
                        "5532-ARM23-a.tar", "5532-VMF-UI23-QEMU-APENAS.tar",
                        "5532-ARM23-x/y-QEMU-APENAS.tar", "std_plus_pss-6.5inch_5532_VW_PQ_ROW_LS.tar"] {
            XCTAssertFalse(Builder.validFilename(invalid), invalid)
        }
    }

    func testUnrecognizedTarsNeverWriteAnOutput() throws {
        let folder = try temporaryFolder()
        let url = folder.appendingPathComponent(Builder.suggestedFilename)
        let other = try FirmwarePackage(name: "5532-LS.tar", data: SyntheticFirmware.make(version: "5532"))
        XCTAssertThrowsError(try Builder.validate(stock: other, ui23: other))
        XCTAssertThrowsError(try Builder.build(stock: other, ui23: other, adapter: folder, to: url))
        XCTAssertFalse(FileManager.default.fileExists(atPath: url.path))
    }

    func testMissingAndSubstitutedClientsAreRejected() throws {
        let folder = try temporaryFolder()
        XCTAssertThrowsError(try Builder.validate(adapter: folder))
        let fake = Data(repeating: 0, count: 96_132)
        try fake.write(to: folder.appendingPathComponent("jetta23-vmf"))
        XCTAssertThrowsError(try Builder.validate(adapter: folder))
        var archive = TarFixtureWriter()
        archive.add("opt/vstudio/jetta23-vmf", fake)
        let url = folder.appendingPathComponent("adapter.tar")
        try archive.finish().write(to: url)
        XCTAssertThrowsError(try Builder.validate(adapter: url))
    }

    /// Private TARs stay on the Mac. Run with VS_WORKBENCH_TEST=1.
    func testBuildMatchesTheIndependentARM23LabImage() throws {
        guard ProcessInfo.processInfo.environment["VS_WORKBENCH_TEST"] == "1" else {
            throw XCTSkip("O ensaio da imagem ARM23 usa os TARs privados da bancada.")
        }
        let root = URL(fileURLWithPath: #filePath).deletingLastPathComponent()
            .deletingLastPathComponent().deletingLastPathComponent().appendingPathComponent("emulator")
        let stockURL = root.appendingPathComponent("firmware/std_plus_pss-6.5inch_5532_VW_PQ_ROW_LS.tar")
        let uiURL = root.appendingPathComponent("variants/5532-passat-b8-r1-UI23-JETTA-BR10-QEMU-APENAS.tar")
        let adapter = root.appendingPathComponent("variants/5532-ARM23-pq28-QEMU-APENAS.tar")
        let stock = try FirmwarePackage(url: stockURL, scanTextures: false)
        let ui23 = try FirmwarePackage(url: uiURL, scanTextures: false)
        let folder = try temporaryFolder()
        let output = folder.appendingPathComponent(Builder.suggestedFilename)
        XCTAssertThrowsError(try Builder.validate(stock: ui23, ui23: stock))
        XCTAssertThrowsError(try Builder.validate(stock: stock, ui23: stock))
        XCTAssertThrowsError(try Builder.build(stock: stock, ui23: ui23, adapter: adapter, to: stockURL))
        XCTAssertThrowsError(try Builder.build(stock: stock, ui23: ui23, adapter: adapter, to: adapter))

        let reference = try TarArchive(data: Data(contentsOf: adapter, options: .mappedIfSafe))
        for name in ["jetta23-vmf", "arm23-display"] {
            try XCTUnwrap(reference.contents("opt/vstudio/" + name)).write(to: folder.appendingPathComponent(name))
        }
        let result = try Builder.build(stock: stock, ui23: ui23, adapter: folder, to: output)
        XCTAssertEqual(result.url, output)
        XCTAssertEqual(result.byteCount, reference.source.count)
        XCTAssertEqual(result.fileCount, reference.entries.count)
        XCTAssertEqual(result.sha256, sha256Hex(reference.source))
        XCTAssertEqual(result, try Builder.verify(stock: stock, ui23: ui23, adapter: adapter, at: output))
        let built = try TarArchive(data: Data(contentsOf: output, options: .mappedIfSafe))
        XCTAssertEqual(built.contents("opt/hmi"), stock.archive.contents("opt/hmi"))
        XCTAssertEqual(built.contents("opt/vstudio/font.raw"), ui23.archive.contents("opt/vstudio/font.raw"))
        XCTAssertFalse(built.entries.contains { $0.path == "config.txt" || $0.path == "u-boot.bin" ||
            $0.path == "script" || $0.path.hasPrefix("script/") })
        XCTAssertThrowsError(try Builder.build(stock: stock, ui23: ui23, adapter: folder, to: output))

        let file = try FileHandle(forWritingTo: output)
        try file.seek(toOffset: UInt64(result.byteCount - 1))
        try file.write(contentsOf: Data([1]))
        try file.close()
        XCTAssertThrowsError(try Builder.verify(stock: stock, ui23: ui23, adapter: folder, at: output))
        XCTAssertEqual(sha256Hex(stock.archive.source), Builder.stockSHA256)
        XCTAssertEqual(sha256Hex(ui23.archive.source), Builder.ui23SHA256)
    }
}
