import XCTest
import Foundation
@testable import VisteonStudio

final class GuestVehicleTests: XCTestCase {
    @MainActor
    func testNativeVehicleGuest() async throws {
        guard ProcessInfo.processInfo.environment["VS_GUEST_VEHICLE"] == "1" else { throw XCTSkip("QEMU opt-in") }
        let engine = EmulatorEngine()
        engine.vipPort = Int(ProcessInfo.processInfo.environment["VS_VIP_PORT"] ?? "4459") ?? 4459
        engine.refreshSeconds = 0.8
        engine.firmwareTar = ProcessInfo.processInfo.environment["VS_TEST_FIRMWARE"] ?? URL(fileURLWithPath: engine.forkDir).deletingLastPathComponent()
            .appendingPathComponent("variants/5532-executivo-veiculo-GUEST-QEMU-APENAS.tar").path
        engine.start()
        defer { engine.stop() }
        let deadline = Date().addingTimeInterval(270)
        var ready = false
        while engine.running && Date()<deadline {
            if engine.guestUIVisible && engine.currentPage == 249 { ready=true;break }
            if engine.guestUIVisible && engine.currentPage == 38 && Date().timeIntervalSince(engine.bootStarted ?? Date()) > 40 {
                engine.button("RADIO")
                try await Task.sleep(nanoseconds: 3_000_000_000)
            }
            try await Task.sleep(nanoseconds: 500_000_000)
        }
        guard ready else { XCTFail("Firmware failed to reach radio"); return }
        let log = try XCTUnwrap(engine.logFile)
        let dir = log.deletingLastPathComponent()
        print("GUEST TEST",dir.path)
        try await Task.sleep(nanoseconds: 2_000_000_000)
        let startup = try String(contentsOf: log,encoding:.utf8)
        XCTAssertTrue(startup.contains("VST-GUEST: ARM library loaded in HMI"),"Library not loaded")
        XCTAssertTrue(startup.contains("VST-GUEST: framebuffer"),"No guest framebuffer")
        func capture(_ name: String, _ x: Int, _ y: Int) async throws {
            engine.tap(x:x,y:y)
            try await Task.sleep(nanoseconds: 2_300_000_000)
            await engine.refresh()
            try Data(contentsOf:dir.appendingPathComponent("frame.ppm")).write(to:dir.appendingPathComponent("guest-"+name+".ppm"))
        }
        try Data(contentsOf:dir.appendingPathComponent("frame.ppm")).write(to:dir.appendingPathComponent("guest-radio.ppm"))
        try await capture("sport",510,440)
        let opened=try String(contentsOf: log,encoding:.utf8)
        XCTAssertTrue(opened.contains("VST-GUEST: native menu OPEN"),"Native touch did not open")
        guard opened.contains("VST-GUEST: native menu OPEN") else{return}
        if ProcessInfo.processInfo.environment["VS_TEST_FIRMWARE"]?.contains("performance-nativa") == true {
            try await capture("speed",440,365)
            try await capture("load",440,425)
            try await capture("paused",690,425)
            let state = try String(contentsOf:log,encoding:.utf8)
            XCTAssertTrue(state.contains("speed=75 load=45 paused=1"))
            try await capture("resumed",690,425)
        }
        try await capture("consumption",270,93)
        try await capture("reset",120,405)
        try await capture("profiles",470,93)
        try await capture("selected-sport",400,330)
        if ProcessInfo.processInfo.environment["VS_TEST_FIRMWARE"]?.contains("performance-nativa") == true {
            XCTAssertTrue(try String(contentsOf:log,encoding:.utf8).contains("tab=2 profile=2"))
            try await capture("sport-profile",100,93)
        }
        try await capture("info",665,93)
        try await capture("return",733,30)
        let final=try String(contentsOf:log,encoding:.utf8)
        XCTAssertTrue(final.contains("VST-GUEST: native menu CLOSE"))
        XCTAssertTrue(engine.running)
        engine.button("MEDIA")
        try await Task.sleep(nanoseconds: 4_000_000_000)
        XCTAssertEqual(engine.currentPage,82)
    }
}
