import Foundation
import XCTest
@testable import VisteonStudio

final class ARM23Tests: XCTestCase {
    @MainActor
    func testGuestTouchAndParkingHandoff() async throws {
        let env = ProcessInfo.processInfo.environment
        guard env["VS_TEST_ARM23"] == "1", let firmware = env["VS_TEST_FIRMWARE"],
              let port = env["VS_TEST_VIP_PORT"].flatMap(Int.init) else {
            throw XCTSkip("Requires the local ARM23 + RH850 QEMU fixture.")
        }
        let engine = EmulatorEngine()
        engine.firmwareTar = firmware
        engine.vipPort = port
        engine.canSpeed = env["VS_TEST_CAN"] ?? "HS"
        let sensorsOnly = env["VS_TEST_OEM_RVC"] == nil && env["VS_TEST_OPS"] != "0"
        if !sensorsOnly { engine.codingHex = "0E000440040013" }
        engine.refreshSeconds = 0.5
        guard engine.arm23 && !engine.vmf23 else {
            return XCTFail("Expected an ARM23 image with a single QMP display.")
        }
        engine.start()
        defer { engine.stop() }
        let log = try XCTUnwrap(engine.logFile)
        let root = log.deletingLastPathComponent()
        let frame = root.appendingPathComponent("frame.ppm")
        print("ARM23 session", root.path)

        func serial() throws -> Data { try Data(contentsOf: log) }
        func wait(_ markers: [String], after offset: Int = 0, seconds: Double = 15) async throws {
            let deadline = Date().addingTimeInterval(seconds)
            while engine.running && Date() < deadline {
                let text = String(decoding: try serial().dropFirst(offset), as: UTF8.self)
                if markers.allSatisfy({ text.contains($0) }) { return }
                try await Task.sleep(nanoseconds: 150_000_000)
            }
            let boot = String(decoding: try serial(), as: UTF8.self)
            for milestone in ["VST-ARM23 display ready", "gl_fb_shim: fb0", "VPowerProxy::WS_RUNNING",
                              "gl_fb_shim: eglSwapBuffers", "VPageManager::ShowPage 249", "VST-ARM23 FM"] {
                print("ARM23 startup", milestone, boot.contains(milestone))
            }
            XCTFail("Missing ARM23 log markers \(markers) in \(log.path)")
            throw NSError(domain: "ARM23Tests", code: 1)
        }
        func capture(_ name: String) async throws -> Data {
            let files = try FileManager.default.contentsOfDirectory(atPath: root.path)
            XCTAssertFalse(files.contains("vmf.sock"))
            XCTAssertFalse(files.contains { $0.hasPrefix("vmf-") && $0.hasSuffix(".ppm") })
            XCTAssertNil(engine.panel23.image)
            // A guest log entry can precede the next QMP screendump.
            let since = Date()
            try await Task.sleep(nanoseconds: 1_100_000_000)
            let prefix = Data("P6\n800 480\n255\n".utf8)
            for _ in 0..<12 {
                await engine.refresh()
                if let attributes = try? FileManager.default.attributesOfItem(atPath: frame.path),
                   let modified = attributes[.modificationDate] as? Date,
                   modified >= since, let raw = try? Data(contentsOf: frame),
                   raw.starts(with: prefix), raw.count == prefix.count + 800 * 480 * 3 {
                    XCTAssertTrue(raw.dropFirst(prefix.count).contains { $0 > 32 }, "Empty display, including controls")
                    try raw.write(to: root.appendingPathComponent("arm23-\(name).ppm"))
                    return raw
                }
                try await Task.sleep(nanoseconds: 200_000_000)
            }
            XCTFail("Missing fresh 800 × 480 QMP frame for \(name)")
            throw NSError(domain: "ARM23Tests", code: 2)
        }

        // An OEM popup can close without logging a second ShowPage. Verify
        // the actual QMP pixels before the client opens, not only a log ID.
        try await wait(["VPageManager::ShowPage 249", "VST-ARM23 FM"], seconds: 90)
        let headerFM = Data("P6\n800 480\n255\n".utf8)
        var observedFM = false
        for _ in 0..<10 {
            await engine.refresh()
            if let pixels = try? Data(contentsOf: frame), pixels.starts(with: headerFM),
               pixels.count == headerFM.count + 800 * 480 * 3 {
                var hash: UInt32 = 2166136261
                for i in stride(from: headerFM.count + 42 * 800 * 3, to: pixels.count, by: 3) {
                    let rgb = UInt32(pixels[i]) << 16 | UInt32(pixels[i+1]) << 8 | UInt32(pixels[i+2])
                    hash = (hash ^ rgb) &* 16777619
                }
                if hash == 0x895936eb {
                    observedFM = true
                    try pixels.write(to: root.appendingPathComponent("arm23-fm.ppm"))
                    break
                }
            }
            try await Task.sleep(nanoseconds: 75_000_000)
        }
        XCTAssertTrue(observedFM, "Missing original radio frame before UI23")
        try await wait(["VST-ARM23 OPEN menu"], seconds: 15)
        let initial = String(decoding: try serial(), as: UTF8.self)
        let privateFrame = try XCTUnwrap(initial.range(of: "UI23 private frame menu 1152000 bytes"))
        let shown = try XCTUnwrap(initial.range(of: "VST-ARM23 OPEN menu"))
        XCTAssertLessThan(privateFrame.lowerBound, shown.lowerBound)
        XCTAssertEqual(initial.components(separatedBy: "UI23 private frame ").count, 2)
        let menu = try await capture("menu")
        let firstTap = try serial().count
        engine.tap(x: 310, y: 300)
        try await wait(["VST-ARM23 PAGE vehicle"], after: firstTap)
        let vehicle = try await capture("vehicle")
        XCTAssertNotEqual(menu, vehicle)
        let secondTap = try serial().count
        engine.tap(x: 155, y: 170)
        try await wait(["VST-ARM23 PAGE status"], after: secondTap)
        let status = try await capture("status")
        XCTAssertNotEqual(vehicle, status)

        if sensorsOnly {
            // The original HMI animates the two banks on separate frames.
            // Compare complete PPM buffers after both sides have settled.
            func stableParking(_ name: String) async throws -> Data {
                var last = try await capture(name)
                for _ in 0..<4 {
                    let current = try await capture(name)
                    if current == last { return current }
                    last = current
                }
                XCTFail("ParkPilot did not settle for \(name)")
                throw NSError(domain: "ARM23Tests", code: 3)
            }
            XCTAssertEqual(engine.codingHex, "0E000400040013")
            let start = try serial().count
            engine.virtualParking(1)
            try await wait(["VST-ARM23 CLOSE", "ShowPage 26", "vcar_ops"], after: start)
            let obstacle = try await stableParking("ops")
            XCTAssertNotEqual(obstacle, status)
            engine.virtualParking(2)
            let near = try await stableParking("ops-near")
            // Compare the front and rear regions, excluding the message strip.
            func changes(_ columns: Range<Int>) -> Int {
                var changed = 0
                for y in 120..<370 {
                    let offset = headerFM.count + 3 * (y * 800 + columns.lowerBound)
                    for index in stride(from: offset, to: offset + 3 * columns.count, by: 3)
                    where obstacle[index] != near[index] { changed += 1 }
                }
                return changed
            }
            XCTAssertGreaterThan(changes(90..<220), 100)
            XCTAssertGreaterThan(changes(580..<710), 100)
            // VMF sends changes. An unchanged obstacle can remain on the OEM
            // display after raw sample expiry, even without reverse.
            let held = try await capture("ops-held")
            XCTAssertEqual(near, held)
            let beforeReverse = String(decoding: try serial().dropFirst(start), as: UTF8.self)
            XCTAssertTrue(beforeReverse.contains("VST-VMF23 1 3 0 0 1 "))
            XCTAssertFalse(beforeReverse.contains("vcar_ops Page End"))
            let reverse = try serial().count
            engine.virtualReverse(true)
            try await wait(["VST-VMF23 1 3 1 1 1 "], after: reverse)
            let reversing = try await capture("ops-reverse")
            XCTAssertEqual(reversing, near)
            let release = try serial().count
            engine.virtualReverse(false)
            try await wait(["VST-VMF23 1 3 0 0 1 "], after: release)
            let stop = try serial().count
            engine.virtualParking(0)
            try await wait(["vcar_ops Page End", "VST-VMF23 1 3 0 0 0 ", "VST-ARM23 OPEN status"], after: stop, seconds: 22)
            let log = String(decoding: try serial().dropFirst(start), as: UTF8.self)
            XCTAssertFalse(log.contains("vcar_rvc Page Start"))
            let end = try XCTUnwrap(log.range(of: "vcar_ops Page End"))
            for action in ["OPEN", "PAGE", "REFRESH"] {
                XCTAssertFalse(log[..<end.lowerBound].contains("VST-ARM23 " + action))
            }
            let restored = try await capture("restored")
            XCTAssertNotEqual(restored, near)
            // Prove that input reached the restored guest UI after each handoff.
            // Navigation stays on the private surface, never inside ParkPilot.
            func checkTouchAfterParking() async throws {
                for (x,y,target) in [(80,22,"menu"),(310,300,"vehicle"),(155,170,"status")] {
                    let offset = try serial().count
                    engine.tap(x: x, y: y)
                    try await wait(["VST-ARM23 PAGE " + target], after: offset)
                }
            }
            try await checkTouchAfterParking()
            // Neither activation may depend on the manual button being selected.
            for gear in [false, true, true] {
                let offset = try serial().count
                if gear { engine.virtualReverse(true) } else { engine.virtualParking(2) }
                let reading = gear ? "VST-VMF23 1 3 1 1 1 " : "VST-VMF23 1 3 0 0 1 "
                try await wait(["VST-ARM23 CLOSE", "ShowPage 26", "vcar_ops", reading], after: offset)
                let active = try await stableParking(gear ? "reverse-only" : "approach-only")
                XCTAssertEqual(active, gear ? obstacle : near)
                let clear = try serial().count
                if gear { engine.virtualReverse(false) } else { engine.virtualParking(0) }
                try await wait(["vcar_ops Page End", "VST-VMF23 1 3 0 0 0 ", "VST-ARM23 OPEN status"],
                               after: clear, seconds: 22)
                let cycle = String(decoding: try serial().dropFirst(offset), as: UTF8.self)
                XCTAssertFalse(cycle.contains("vcar_rvc Page Start"))
                let closed = try XCTUnwrap(cycle.range(of: "vcar_ops Page End"))
                XCTAssertFalse(cycle[..<closed.lowerBound].contains("VST-ARM23 OPEN"))
                try await checkTouchAfterParking()
            }
            print("ARM23 OEM ParkPilot, button, approach, two reverse cycles, touch after all four")
        } else {
            let reverse = try serial().count
            engine.virtualReverse(true)
            try await wait(["VST-ARM23 CLOSE", "vcar_rvc Page Start"], after: reverse)
            let camera = try await capture("rvc")
            XCTAssertNotEqual(status, camera)
            if let baseline = env["VS_TEST_OEM_RVC"] {
                let original = try Data(contentsOf: URL(fileURLWithPath: baseline))
                XCTAssertEqual(camera, original, "The factory RVC frame changed")
                let second = try await capture("rvc-later")
                XCTAssertEqual(second, original, "Unexpected overlay during reverse")
            }
            let rvc = String(decoding: try serial().dropFirst(reverse), as: UTF8.self)
            XCTAssertFalse(rvc.contains("VST-ARM23 OPEN"))
            XCTAssertFalse(rvc.contains("vcar_rvc Page End"))
            // Switching to the OEM camera page does not prove a live video feed.
            let header = "P6\n800 480\n255\n".utf8.count
            let black = (135..<325).allSatisfy { row in
                let start = header + (row * 800 + 200) * 3
                return camera[start..<(start + 400 * 3)].allSatisfy { $0 == 0 }
            }
            print("ARM23 OEM camera page selected, black center", black,
                  "V4L2 capture error", rvc.contains("ERROR: v4l2 capture:"))
            let release = try serial().count
            engine.virtualReverse(false)
            try await wait(["vcar_rvc Page End"], after: release, seconds: 18)
            try await wait(["VST-ARM23 OPEN status"], after: release, seconds: 14)
            let handoff = String(decoding: try serial().dropFirst(reverse), as: UTF8.self)
            let closed = try XCTUnwrap(handoff.range(of: "VST-ARM23 CLOSE"))
            let started = try XCTUnwrap(handoff.range(of: "vcar_rvc Page Start"))
            let ended = try XCTUnwrap(handoff.range(of: "vcar_rvc Page End"))
            let opened = try XCTUnwrap(handoff.range(of: "VST-ARM23 OPEN status"))
            XCTAssertLessThan(closed.lowerBound, started.lowerBound)
            XCTAssertLessThan(started.lowerBound, ended.lowerBound)
            XCTAssertLessThan(ended.lowerBound, opened.lowerBound)
            let during = handoff[closed.upperBound..<ended.lowerBound]
            for action in ["OPEN", "PAGE", "REFRESH"] {
                XCTAssertFalse(during.contains("VST-ARM23 " + action))
            }
            let restored = try await capture("restored")
            XCTAssertNotEqual(restored, camera)
        }
        for (delta, raw) in [(1, 11), (-1, 10)] {
            let offset = try serial().count
            engine.volume(delta)
            try await wait(["AUDIO_AM_PRIMARY_VOLUME_STATUS \(raw) ", "VST-VMF23 1 3 0 0 0 \(raw) "], after: offset)
            print("ARM23 volume", raw)
        }
        XCTAssertTrue(engine.running)
    }
}
