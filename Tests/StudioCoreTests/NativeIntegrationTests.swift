import XCTest
@testable import StudioCore

final class NativeIntegrationTests: XCTestCase {
    func testReferenceCopiesRejectedByContentRegardlessOfFilename() throws {
        var tar = TarFixtureWriter()
        let oldHMI = Data([5, 5, 3, 2])
        let newHMI = Data([0, 0, 2, 3])
        tar.add("opt/hmi", oldHMI)
        tar.add("opt/hmi", Data([0, 1]))
        tar.add("etc/rc.d/rcS", Data([4, 3, 2, 1]))
        let reference = try TarArchive(data: tar.finish())
        XCTAssertThrowsError(try NativeIntegration.rejectReferenceCopies(["libui23.so": oldHMI], stock: reference))
        XCTAssertThrowsError(try NativeIntegration.rejectReferenceCopies(
            ["integracao.json": Data([4, 3, 2, 1])], stock: reference))
        XCTAssertThrowsError(try NativeIntegration.rejectReferenceCopies(
            ["libui23host.a": reference.source], stock: reference))
        XCTAssertNoThrow(try NativeIntegration.rejectReferenceCopies(["libui23.so": newHMI], stock: reference))
    }

    func testDemoOrUnrecognizedPackagesAreNotNativeInputs() throws {
        let fixture = try FirmwarePackage(name: "5532.tar", data: SyntheticFirmware.make(version: "5532"))
        XCTAssertThrowsError(try NativeIntegration.inspect(stock: fixture, ui23: fixture, changes: []))
        XCTAssertThrowsError(try NativeIntegration(stock: fixture, ui23: fixture, modules: .temporaryDirectory))
    }

    func testIntegratedBenchFromPrivatePair() throws {
        guard let path = ProcessInfo.processInfo.environment["VS_NATIVE23_MODULES"] else {
            throw XCTSkip("Depende dos módulos ARM privados e do par de TARs.")
        }
        let modules = URL(fileURLWithPath: path)
        let root = URL(fileURLWithPath: #filePath).deletingLastPathComponent()
            .deletingLastPathComponent().deletingLastPathComponent().appendingPathComponent("emulator")
        let stock = try FirmwarePackage(url: root.appendingPathComponent("firmware/std_plus_pss-6.5inch_5532_VW_PQ_ROW_LS.tar"), scanTextures: false)
        let ui = try FirmwarePackage(url: root.appendingPathComponent("variants/5532-passat-b8-r1-UI23-JETTA-BR10-QEMU-APENAS.tar"), scanTextures: false)
        let inspection = try NativeIntegration.inspect(stock: stock, ui23: ui, changes: FirmwareDiff.compare(stock.archive, ui.archive))
        XCTAssertFalse(inspection.hmiNeedsPage)
        XCTAssertFalse(inspection.ui23ProvidesHMI)
        XCTAssertEqual(inspection.hmiSHA256, "44ccad4211fc8f2fb21f2db46a04271155b8d894735427802baee7467630a6f2")
        XCTAssertEqual(inspection.changedStartup, ["etc/rc.d/rcS", "opt/launch.sh"])
        XCTAssertEqual(inspection.stockOnlyUpdater.count, 4)
        XCTAssertTrue(inspection.hmiLibraries.contains("libGLESv2.so.2"))
        XCTAssertTrue(inspection.hmiLibraries.contains("libvmf_client.so"))

        let fm = FileManager.default
        let tmp = URL.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        try fm.createDirectory(at: tmp, withIntermediateDirectories: false)
        defer { try? fm.removeItem(at: tmp) }
        let kit = try NativeIntegration(stock: stock, ui23: ui, modules: modules)
        let folder = try kit.save(in: tmp)
        XCTAssertEqual(folder.lastPathComponent, "UI23")
        XCTAssertEqual(try fm.contentsOfDirectory(atPath: folder.path).sorted(),
                       ["integracao.json", "lib", "opt", "usr"])
        XCTAssertThrowsError(try kit.save(in: tmp))
        let json = try Data(contentsOf: folder.appendingPathComponent("integracao.json"))
        XCTAssertEqual(json, try Data(contentsOf: modules.appendingPathComponent("assembly.json")))
        let details = try XCTUnwrap(JSONSerialization.jsonObject(with: json) as? [String: Any])
        XCTAssertEqual(details["entrypoint"] as? String, "opt/hmi")
        XCTAssertEqual(details["installable"] as? Bool, false)
        XCTAssertEqual(details["stock_hmi_included"] as? Bool, false)
        XCTAssertEqual(details["missing_oem"] as? [String], ["libQtCore.so.4"])
        XCTAssertEqual(details["missing_needed"] as? [String], [])
        let files = try XCTUnwrap(details["files"] as? [String: [String: Any]])
        XCTAssertEqual(files.values.filter { $0["kind"] as? String == "hmi" }.count, 1)
        XCTAssertEqual(files.values.filter { $0["kind"] as? String == "asset" }.count, 593)
        for (name, item) in files {
            let url = folder.appendingPathComponent(name)
            let hash = try sha256Hex(Data(contentsOf: url))
            XCTAssertEqual(hash, item["sha256"] as? String)
            XCTAssertNotEqual(hash, inspection.hmiSHA256)
            XCTAssertTrue(try url.resourceValues(forKeys: [.isRegularFileKey]).isRegularFile == true)
        }
        XCTAssertFalse(fm.fileExists(atPath: folder.appendingPathComponent("opt/launch.sh").path))
        XCTAssertFalse(fm.fileExists(atPath: folder.appendingPathComponent("script").path))
        let tampered = tmp.appendingPathComponent("tampered")
        try fm.createDirectory(at: tampered, withIntermediateDirectories: false)
        try Data(json.dropLast()).write(to: tampered.appendingPathComponent("assembly.json"))
        XCTAssertThrowsError(try NativeIntegration(stock: stock, ui23: ui, modules: tampered))
        try fm.removeItem(at: tampered)
        XCTAssertFalse(String(decoding: json, as: UTF8.self).contains(root.path))
        XCTAssertEqual(try fm.contentsOfDirectory(atPath: tmp.path), [folder.lastPathComponent])
        try Data([0]).write(to: folder.appendingPathComponent("opt/hmi"))
        XCTAssertThrowsError(try kit.save(in: tmp))
        XCTAssertEqual(try Data(contentsOf: folder.appendingPathComponent("opt/hmi")), Data([0]))
        XCTAssertThrowsError(try NativeIntegration(stock: stock, ui23: ui, modules: folder))
        XCTAssertThrowsError(try NativeIntegration(stock: ui, ui23: stock, modules: modules))
    }
}
