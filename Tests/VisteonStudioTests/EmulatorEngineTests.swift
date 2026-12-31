import XCTest
import Foundation
import CoreGraphics
import StudioCore
@testable import VisteonStudio

final class EmulatorEngineTests: XCTestCase {
    func testOnlyWorkbenchImagesAreSelectable() {
        let stock = URL(fileURLWithPath: "/tmp/base.tar")
        let ui = URL(fileURLWithPath: "/tmp/versão nova.tar")
        let built = URL(fileURLWithPath: "/tmp/resultado.tar")
        let empty = EmulationImage.available(original: nil, ui23: nil, built: nil)
        XCTAssertNil(EmulationImage.preferred(empty, requested: stock))
        let imported = EmulationImage.available(original: stock, ui23: ui, built: nil)
        XCTAssertEqual(imported.map(\.profile), [.original, .ui23])
        XCTAssertEqual(EmulationImage.preferred(imported, requested: built)?.url, ui)
        let ready = EmulationImage.available(original: stock, ui23: ui, built: built)
        XCTAssertEqual(EmulationImage.preferred(ready, requested: nil)?.profile, .built)
        XCTAssertEqual(EmulationImage.preferred(ready, requested: stock)?.profile, .original)
        XCTAssertEqual(EmulationImage.preferred(ready, requested: ui)?.profile, .ui23)
    }

    @MainActor
    func testCanonicalNamesSelectMatchingGuestAndInputDriver() async {
        let engine = EmulatorEngine()
        engine.firmwareTar = EmulationImage.Profile.original.filename
        XCTAssertFalse(engine.jetta23 || engine.arm23 || engine.vmf23)
        engine.firmwareTar = EmulationImage.Profile.ui23.filename
        XCTAssertTrue(engine.jetta23 && engine.b8Selected)
        XCTAssertFalse(engine.arm23 || engine.vmf23)
        engine.firmwareTar = EmulationImage.Profile.built.filename
        XCTAssertTrue(engine.arm23)
        XCTAssertFalse(engine.jetta23 || engine.vmf23)
    }

    func testChangedTARCannotReplaceSnapshotOrLaunch() async throws {
        let fm = FileManager.default
        let root = fm.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        let profile = EmulationImage.Profile.ui23
        let dir = root.appendingPathComponent(profile.digest)
        try fm.createDirectory(at: dir, withIntermediateDirectories: true)
        defer { try? fm.removeItem(at: root) }
        let source = root.appendingPathComponent("nova versão.tar")
        let stored = dir.appendingPathComponent(profile.filename)
        try Data("changed".utf8).write(to: source)
        try Data("last".utf8).write(to: stored)
        do {
            _ = try await EmulationImage(profile: profile, url: source).snapshot(in: root)
            XCTFail("An unverified archive was accepted.")
        } catch StudioError.integrity { }
        XCTAssertEqual(try Data(contentsOf: source), Data("changed".utf8))
        XCTAssertEqual(try Data(contentsOf: stored), Data("last".utf8))
        XCTAssertEqual(try fm.contentsOfDirectory(atPath: dir.path), [profile.filename])
    }

    func testRenamedImagesUseVerifiedSnapshots() async throws {
        let env = ProcessInfo.processInfo.environment
        guard env["VS_WORKBENCH_EMU"] == "1" || env["VS_WORKBENCH_TEST"] == "1" else {
            throw XCTSkip("Requires the local 5532 LS, UI23.1 and ARM23 archives.")
        }
        let fm = FileManager.default
        let root = fm.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        try fm.createDirectory(at: root, withIntermediateDirectories: true)
        defer { try? fm.removeItem(at: root) }
        let folder = URL(fileURLWithPath: #filePath).deletingLastPathComponent()
            .deletingLastPathComponent().deletingLastPathComponent().appendingPathComponent("emulator")
        for profile in [EmulationImage.Profile.original, .ui23, .built] {
            let folderName = profile == .original ? "firmware" : "variants"
            let name = profile == .built ? "5532-ARM23-pq28-QEMU-APENAS.tar" : profile.filename
            let source = folder.appendingPathComponent(folderName).appendingPathComponent(name)
            let renamed = root.appendingPathComponent("\(profile.rawValue) cópia.tar")
            try fm.copyItem(at: source, to: renamed)
            let file = try await EmulationImage(profile: profile, url: renamed).snapshot(in: root)
            XCTAssertEqual(file.lastPathComponent, profile.filename)
            XCTAssertEqual(sha256Hex(try Data(contentsOf: file, options: .mappedIfSafe)), profile.digest)
            XCTAssertTrue(fm.fileExists(atPath: renamed.path))
        }
    }

    @MainActor
    func testVerboseRunnerDoesNotBlockAndExitIsReported() async throws {
        let dir = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        let tools = dir.appendingPathComponent("tools")
        try FileManager.default.createDirectory(at: tools, withIntermediateDirectories: true)
        defer { try? FileManager.default.removeItem(at: dir) }
        let script = tools.appendingPathComponent("run_rcd330.sh")
        try """
        #!/bin/bash
        /usr/bin/head -c 1048576 /dev/zero
        touch completed
        exit 17
        """.write(to: script, atomically: true, encoding: .utf8)
        try FileManager.default.setAttributes([.posixPermissions: 0o755], ofItemAtPath: script.path)
        let daemon = dir.appendingPathComponent("daemon.py")
        try "import sys\nfor line in sys.stdin:\n print('ERR waiting', flush=True)\n".write(to: daemon, atomically: true, encoding: .utf8)
        let firmware = dir.appendingPathComponent("fixture.tar")
        try Data().write(to: firmware)
        let engine = EmulatorEngine()
        engine.forkDir = dir.path
        engine.daemon = daemon.path
        engine.firmwareTar = firmware.path
        engine.skipSafe = false
        engine.start()
        defer { engine.stop() }
        let deadline = Date().addingTimeInterval(5)
        while Date() < deadline && engine.running {
            try await Task.sleep(nanoseconds: 100_000_000)
        }
        XCTAssertTrue(FileManager.default.fileExists(atPath: dir.appendingPathComponent("completed").path),
                      "Runner must be able to write >1 MiB without blocking")
        XCTAssertFalse(engine.running, "A dead runner must not be presented as running")
        XCTAssertTrue(engine.log.contains("17"), "The exit code must be visible, got \(engine.log)")
    }

    @MainActor
    func testRealFirmwareBootAndInputDelivery() async throws {
        guard ProcessInfo.processInfo.environment["VS_REAL_EMU_TEST"] == "1" else {
            throw XCTSkip("Opt-in integration test; needs local 5532 firmware and QEMU.")
        }
        let engine = EmulatorEngine()
        engine.skipSafe = false // No anti-theft state change during this test.
        engine.refreshSeconds = 0.6
        engine.codingFileOverride = URL(fileURLWithPath: engine.forkDir)
            .deletingLastPathComponent().appendingPathComponent("coding/coding_pq.json").path
        engine.start()
        defer { engine.stop() }
        let deadline = Date().addingTimeInterval(90)
        var loaded = false
        while Date() < deadline && engine.running {
            if let url = engine.logFile,
               let text = try? String(contentsOf: url, encoding: .utf8),
               text.contains("VPageManager::ShowPage 232"),
               engine.frame?.width == 800, engine.frame?.height == 480,
               let image = try? Data(contentsOf: url.deletingLastPathComponent().appendingPathComponent("frame.ppm")),
               // The booting VM initially returns a completely black 800x480 PPM.
               // Wait for the keypad/UI rather than simply accepting a valid header.
               image.dropFirst(15).filter({ $0 > 180 }).count > 3000 {
                loaded = true
                break
            }
            try await Task.sleep(nanoseconds: 500_000_000)
        }
        XCTAssertTrue(loaded, "HMI did not reach live framebuffer: \(engine.log)")
        guard loaded, let url = engine.logFile else { return }
        try await Task.sleep(nanoseconds: 2_000_000_000)
        let dir = url.deletingLastPathComponent()
        let frameURL = dir.appendingPathComponent("frame.ppm")
        let before = try Data(contentsOf: frameURL)
        try before.write(to: dir.appendingPathComponent("before-touch.ppm"))
        print("REAL EMULATOR LOG:", url.path, "frame", before.count)
        let beforeLog = try String(contentsOf: url, encoding: .utf8)
        let touchMarker = "hmi_wrapper_igdt_touch_event"
        // Single touch at a visible keyboard key; no attempt to submit an access code.
        engine.tap(x: 268, y: 170)
        try await Task.sleep(nanoseconds: 3_000_000_000)
        let after = try Data(contentsOf: frameURL)
        try after.write(to: dir.appendingPathComponent("after-touch.ppm"))
        let afterLog = try String(contentsOf: url, encoding: .utf8)
        XCTAssertGreaterThan(afterLog.components(separatedBy: touchMarker).count,
                             beforeLog.components(separatedBy: touchMarker).count,
                             "HMI must receive the emulated touch")
        if before == after {
            print("GUEST UI WARNING: framebuffer did not change; subspeller error:",
                  afterLog.contains("m_subspeller == NULL"))
        }
        if ProcessInfo.processInfo.environment["VS_REAL_EMU_STRICT_UI"] == "1" {
            XCTAssertNotEqual(before, after, "Guest UI must visibly respond to touch")
        }
        XCTAssertTrue(engine.running, "QEMU must stay alive after touch")
        engine.stop()
        try await Task.sleep(nanoseconds: 1_000_000_000)
        XCTAssertFalse(engine.running)
    }

    @MainActor
    func testDefaultEmulatorProfileMenus() async throws {
        guard ProcessInfo.processInfo.environment["VS_OBSERVE_PROFILE"] == "1" else {
            throw XCTSkip("Opt-in observation of the existing Studio default profile.")
        }
        let engine = EmulatorEngine()
        if let path = ProcessInfo.processInfo.environment["VS_TEST_FIRMWARE"] { engine.firmwareTar = path }
        if let port = ProcessInfo.processInfo.environment["VS_TEST_VIP_PORT"].flatMap(Int.init) { engine.vipPort = port }
        engine.refreshSeconds = 0.5
        engine.start()
        defer { engine.stop() }
        let deadline = Date().addingTimeInterval(100)
        var dir: URL?
        while Date() < deadline && engine.running {
            if let log = engine.logFile,
               let text = try? String(contentsOf: log, encoding: .utf8),
               text.contains("VPageManager::ShowPage 249"),
               let f = try? Data(contentsOf: log.deletingLastPathComponent().appendingPathComponent("frame.ppm")),
               f.dropFirst(15).filter({ $0 > 180 }).count > 3000 {
                dir = log.deletingLastPathComponent()
                break
            }
            try await Task.sleep(nanoseconds: 500_000_000)
        }
        let output = try XCTUnwrap(dir, "HMI never reached its radio page")
        print("MENU CAPTURES:", output.path)
        try await Task.sleep(nanoseconds: 2_000_000_000)
        let frame = output.appendingPathComponent("frame.ppm")
        let log = output.appendingPathComponent("boot.log")
        try Data(contentsOf: frame).write(to: output.appendingPathComponent("menu-00-boot.ppm"))
        let names = ["MEDIA", "PHONE", "APP", "SETUP", "RADIO"]
        var unique = Set<Data>()
        for (index, name) in names.enumerated() {
            let before = try Data(contentsOf: frame)
            let beforeLog = try String(contentsOf: log, encoding: .utf8)
            engine.button(name)
            try await Task.sleep(nanoseconds: 6_000_000_000)
            let after = try Data(contentsOf: frame)
            let afterLog = try String(contentsOf: log, encoding: .utf8)
            try after.write(to: output.appendingPathComponent("menu-\(index + 1)-\(name).ppm"))
            unique.insert(after)
            print("MENU", name, "frame changed:", before != after,
                  "new pages:", afterLog.components(separatedBy: "VPageManager::ShowPage").count - beforeLog.components(separatedBy: "VPageManager::ShowPage").count)
            XCTAssertTrue(engine.running, "QEMU stopped while opening \(name)")
            if ProcessInfo.processInfo.environment["VS_LAYOUT_INTEGRATION"] == "1" {
                let expected = ["MEDIA": 82, "PHONE": 99, "APP": 4, "SETUP": 238, "RADIO": 249]
                XCTAssertEqual(engine.currentPage, expected[name], "Live page recognition for \(name)")
            }
            XCTAssertGreaterThan(afterLog.components(separatedBy: "VPageManager::ShowPage").count, beforeLog.components(separatedBy: "VPageManager::ShowPage").count, "HMI did not navigate to \(name)")
        }
        XCTAssertGreaterThan(unique.count, 1, "No menu changed")
        // Press the FM setup control via the actual executive coordinate map.
        func mappedTap(_ x: Int, _ y: Int) {
            guard ProcessInfo.processInfo.environment["VS_LAYOUT_INTEGRATION"] == "1" else {
                engine.tap(x: x, y: y); return
            }
            let layout = LiveMenuLayout.forPage(engine.currentPage)
            let p = CGPoint(x: x, y: y)
            guard let display = layout.displayPoint(for: p),
                  let origin = layout.originalPoint(at: display) else { return XCTFail("Missing touch mapping") }
            XCTAssertEqual(origin, p)
            engine.tap(x: Int(origin.x), y: Int(origin.y))
        }
        mappedTap(750, 450)
        try await Task.sleep(nanoseconds: 3_000_000_000)
        try Data(contentsOf: frame).write(to: output.appendingPathComponent("menu-06-radio-setup.ppm"))
        func capture(_ name: String, action: () -> Void, seconds: UInt64 = 4) async throws {
            action()
            try await Task.sleep(nanoseconds: seconds * 1_000_000_000)
            try Data(contentsOf: frame).write(to: output.appendingPathComponent("sub-\(name).ppm"))
            XCTAssertTrue(engine.running, "QEMU stopped on \(name)")
        }
        try await capture("settings", action: { engine.button("SETUP") })
        try await capture("sound", action: { mappedTap(330, 99) })
        try await capture("settings-return", action: { mappedTap(748, 30) })
        try await capture("screen", action: { mappedTap(300, 165) })
        try await capture("settings-return2", action: { mappedTap(748, 30) })
        try await capture("language", action: { mappedTap(330, 235) })
        try await capture("media", action: { engine.button("MEDIA") }, seconds: 8)
        try await capture("phone", action: { engine.button("PHONE") })
        try await capture("phone-settings", action: { mappedTap(750, 450) })
        try await capture("app", action: { engine.button("APP") })
        try await capture("app-info", action: { mappedTap(70, 450) })
        let finalLog = try String(contentsOf: log, encoding: .utf8)
        XCTAssertFalse(finalLog.contains("free: not found"), "Guest cache helper is missing free")
        XCTAssertFalse(finalLog.contains("awk: not found"), "Guest cache helper is missing awk")
        XCTAssertFalse(finalLog.contains("can't cd to /carplay/bin"), "CarPlay guest runtime path is missing")
    }

    @MainActor
    func testVirtualMediaImage() async throws {
        guard ProcessInfo.processInfo.environment["VS_MEDIA_TEST"] == "1" else {
            throw XCTSkip("Opt-in virtual media test; requires the synthetic FAT32 fixture.")
        }
        let engine = EmulatorEngine()
        let base = URL(fileURLWithPath: engine.forkDir).deletingLastPathComponent()
        let usb = base.appendingPathComponent("media/usb-test.img")
        engine.usbImage = usb.path
        if let path = ProcessInfo.processInfo.environment["VS_TEST_FIRMWARE"] { engine.firmwareTar = path }
        engine.refreshSeconds = 0.6
        engine.start()
        defer { engine.stop() }
        let deadline = Date().addingTimeInterval(100)
        var session: URL?
        while Date() < deadline && engine.running {
            if let url = engine.logFile, let log = try? String(contentsOf: url, encoding: .utf8),
               log.contains("VPageManager::ShowPage 249"), log.contains("sda: sda1") {
                session = url.deletingLastPathComponent(); break
            }
            try await Task.sleep(nanoseconds: 500_000_000)
        }
        let dir = try XCTUnwrap(session, "Guest did not enumerate the USB disk and reach radio")
        XCTAssertNotEqual(dir.appendingPathComponent("usb.img").path, usb.path)
        print("VIRTUAL MEDIA CAPTURES:", dir.path)
        engine.button("MEDIA")
        try await Task.sleep(nanoseconds: 8_000_000_000)
        engine.button("MEDIA")
        try await Task.sleep(nanoseconds: 8_000_000_000)
        let frame = dir.appendingPathComponent("frame.ppm")
        try Data(contentsOf: frame).write(to: dir.appendingPathComponent("media-usb.ppm"))
        let log = try String(contentsOf: dir.appendingPathComponent("boot.log"), encoding: .utf8)
        print("USB mount response:", log.contains("MSG_MEDIA_APP_MOUNT_PATH_RET"),
              "playtime message:", log.contains("MSG_MEDIA_APP_PLAYTIME_RET"))
        XCTAssertTrue(log.contains("sda: sda1"), "USB partition did not enumerate")
        XCTAssertTrue(log.contains("MSG_MEDIA_APP_PLAYTIME_RET"), "HMI did not receive USB playtime status")
        XCTAssertTrue(engine.running)
    }

}
