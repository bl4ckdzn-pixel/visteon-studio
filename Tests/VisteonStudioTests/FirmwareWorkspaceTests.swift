import XCTest
import SwiftUI
import StudioCore
@testable import VisteonStudio

final class FirmwareWorkspaceTests: XCTestCase {
    private func folder() throws -> URL {
        let dir = URL.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        try FileManager.default.createDirectory(at: dir, withIntermediateDirectories: false)
        addTeardownBlock { try FileManager.default.removeItem(at: dir) }
        return dir
    }

    private func fixturePair(_ dir: URL) throws -> (URL, URL) {
        let stock = dir.appendingPathComponent("parece-ui23.TAR")
        let ui = dir.appendingPathComponent("parece-5532.tar")
        try SyntheticFirmware.make(version: "5532").write(to: stock)
        var tar = TarFixtureWriter()
        tar.add("opt/stdplus.ini", Data("[Version]\nCUSTM_PQ=5532\n[Upgrade]\nPACK_TYPE=VW_PQ_PSS\n".utf8))
        for name in ["jetta23", "b8.raw", "font.raw", "media5532.raw", "volume5532.raw"] {
            tar.add("opt/vstudio/" + name, Data([1]))
        }
        try tar.finish().write(to: ui)
        return (stock, ui)
    }

    func testAssignByContentsAndCompareWithoutEnablingUnverifiedBuilds() throws {
        let dir = try folder()
        let (stock, ui) = try fixturePair(dir)
        let pair = try PackagePair().importing([ui, stock])
        XCTAssertEqual(pair.inputs[.original]?.url, stock)
        XCTAssertEqual(pair.inputs[.ui23]?.url, ui)
        XCTAssertFalse(pair.verified)
        XCTAssertNil(pair.nativeInspection)
        XCTAssertThrowsError(try pair.prepareNative(modules: dir, in: dir))
        let diff = try XCTUnwrap(pair.comparison)
        XCTAssertEqual(diff.counts[.added], 5)
        XCTAssertEqual(diff.changes.first?.kind, .modified)
        XCTAssertTrue(diff.changes.contains { $0.path == "opt/hmi" && $0.kind == .removed && $0.isCritical })
        let report = try pair.report()
        XCTAssertFalse(String(decoding: report, as: UTF8.self).contains(dir.path))
        let json = try XCTUnwrap(JSONSerialization.jsonObject(with: report) as? [String: Any])
        XCTAssertEqual((json["diferencas"] as? [Any])?.count, diff.changes.count)
        let output = dir.appendingPathComponent(WorkbenchBuilder.suggestedFilename)
        XCTAssertThrowsError(try pair.generate(adapter: dir, destination: output))
        XCTAssertFalse(FileManager.default.fileExists(atPath: output.path))
    }

    @MainActor func testNativePairAndGuestHaveSeparateDestinations() async throws {
        guard let path = ProcessInfo.processInfo.environment["VS_NATIVE23_MODULES"] else {
            throw XCTSkip("Requer os arquivos ARM e as referências locais.")
        }
        let suite = "NativeWorkspace-" + UUID().uuidString
        let defaults = try XCTUnwrap(UserDefaults(suiteName: suite))
        defer { defaults.removePersistentDomain(forName: suite) }
        let root = URL(fileURLWithPath: #filePath).deletingLastPathComponent()
            .deletingLastPathComponent().deletingLastPathComponent().appendingPathComponent("emulator")
        let model = FirmwareWorkspace(defaults: defaults, base: root, nativeModules: URL(fileURLWithPath: path))
        func wait() async throws {
            for _ in 0..<600 where model.progress != nil { try await Task.sleep(nanoseconds: 50_000_000) }
            XCTAssertNil(model.progress)
            XCTAssertNil(model.error)
        }
        let dir = try folder()
        model.load(model.projectURLs)
        try await wait()
        XCTAssertTrue(model.pair.verified)
        XCTAssertEqual(model.target, .headUnit)
        let report = try XCTUnwrap(JSONSerialization.jsonObject(with: model.pair.report()) as? [String: Any])
        let headUnit = try XCTUnwrap(report["central"] as? [String: Any])
        XCTAssertEqual(headUnit["dependenciaDiretaUI23"] as? Bool, false)
        model.prepareNative(in: dir)
        try await wait()
        XCTAssertEqual(model.nativeFolder?.lastPathComponent, NativeIntegration.folderName)
        let export = try XCTUnwrap(model.nativeFolder)
        XCTAssertEqual(export.lastPathComponent, "UI23")
        XCTAssertEqual(try FileManager.default.contentsOfDirectory(atPath: export.path).sorted(),
                       ["integracao.json", "lib", "opt", "usr"])
        XCTAssertEqual(try Data(contentsOf: export.appendingPathComponent("opt/hmi")),
                       try Data(contentsOf: URL(fileURLWithPath: path).appendingPathComponent("ui23.arm")))
        XCTAssertNil(model.builtURL)
        XCTAssertNil(model.requestedEmulationURL)
        model.remove(.ui23)
        XCTAssertNil(model.pair.nativeInspection)
        XCTAssertNil(model.nativeFolder)
    }

    func testRejectIncorrectInputsAndInvalidateOldComparisonOnRemoval() throws {
        let dir = try folder()
        let (stock, ui) = try fixturePair(dir)
        let invalid = dir.appendingPathComponent("invalid.tar")
        try Data("arquivo incompleto".utf8).write(to: invalid)
        var pair = try PackagePair().importing([ui], expecting: .ui23)
        XCTAssertThrowsError(try pair.importing([stock], expecting: .ui23))
        XCTAssertThrowsError(try pair.importing([stock, invalid]))
        XCTAssertThrowsError(try pair.importing([ui, ui]))
        XCTAssertThrowsError(try pair.importing([ui, stock, invalid]))
        XCTAssertNil(pair.inputs[.original])
        pair = try pair.importing([stock])
        XCTAssertNotNil(pair.comparison)
        pair.remove(.ui23)
        XCTAssertNil(pair.comparison)
        XCTAssertThrowsError(try pair.report())
        XCTAssertEqual(pair.inputs[.original]?.url, stock)
    }

    @MainActor
    func testOnlyFirmwarePagesAndNoOverwrites() async throws {
        XCTAssertEqual(FirmwareWorkspace.Page.allCases.map(\.rawValue),
                       ["Pacotes TAR", "Comparação", "Gerar firmware", "Emulador"])
        let dir = try folder()
        let first = FirmwareWorkspace.freeDestination(in: dir)
        try Data([9]).write(to: first)
        let second = FirmwareWorkspace.freeDestination(in: dir)
        XCTAssertNotEqual(first, second)
        XCTAssertTrue(WorkbenchBuilder.validFilename(second.lastPathComponent))
        XCTAssertEqual(try Data(contentsOf: first), Data([9]))
    }

    @MainActor
    func testReadGenerateRestoreAndRemove() async throws {
        guard ProcessInfo.processInfo.environment["VS_WORKBENCH_TEST"] == "1" else {
            throw XCTSkip("Os TARs privados da 5532 e UI23.1 são necessários.")
        }
        let base = URL(fileURLWithPath: #filePath).deletingLastPathComponent()
            .deletingLastPathComponent().deletingLastPathComponent().appendingPathComponent("emulator")
        let suite = "Workspace-" + UUID().uuidString
        let defaults = try XCTUnwrap(UserDefaults(suiteName: suite))
        defer { defaults.removePersistentDomain(forName: suite) }
        let model = FirmwareWorkspace(defaults: defaults, base: base)
        func wait(_ workspace: FirmwareWorkspace) async throws {
            let start = Date()
            while workspace.progress != nil, Date().timeIntervalSince(start) < 30 {
                try await Task.sleep(for: .milliseconds(40))
            }
            XCTAssertNil(workspace.progress)
            XCTAssertNil(workspace.error)
        }
        let files = model.projectURLs
        XCTAssertEqual(files.count, 2)
        model.load(Array(files.reversed()))
        try await wait(model)
        XCTAssertTrue(model.pair.verified)
        let comparison = try XCTUnwrap(model.pair.comparison)
        XCTAssertEqual(comparison.counts, [.added: 5, .modified: 2, .removed: 2864])
        XCTAssertEqual(comparison.identical, 800)
        let dir = try folder()
        let output = FirmwareWorkspace.freeDestination(in: dir)
        model.generate(at: output)
        try await wait(model)
        XCTAssertEqual(model.output?.sha256, WorkbenchBuilder.outputSHA256)
        XCTAssertEqual(model.builtURL, output)
        let reopened = FirmwareWorkspace(defaults: defaults, base: base)
        reopened.restore()
        try await wait(reopened)
        XCTAssertEqual(reopened.output, model.output)
        XCTAssertEqual(reopened.requestedEmulationURL, output)
        reopened.remove(.original)
        XCTAssertNil(reopened.builtURL)
        XCTAssertNil(reopened.requestedEmulationURL)
        XCTAssertNil(reopened.pair.comparison)
        XCTAssertNotNil(reopened.ui23URL)
        XCTAssertTrue(FileManager.default.fileExists(atPath: output.path))
    }
}
