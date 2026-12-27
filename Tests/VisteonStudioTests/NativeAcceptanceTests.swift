import XCTest
import Foundation
@testable import VisteonStudio

final class NativeAcceptanceTests: XCTestCase {
    @MainActor
    func testPortugueseCapture() async throws {
        guard ProcessInfo.processInfo.environment["VS_CAPTURE_PT"] == "1" else { throw XCTSkip("Opt-in QEMU") }
        let engine = EmulatorEngine()
        engine.vipPort = 4467
        engine.refreshSeconds = 0.6
        let base = URL(fileURLWithPath: engine.forkDir).deletingLastPathComponent()
        engine.firmwareTar = (ProcessInfo.processInfo.environment["VS_TEST_FIRMWARE"] ?? base.appendingPathComponent("variants/5532-redesign-QEMU-APENAS.tar").path)
        engine.start()
        defer { engine.stop() }
        func awaitPage(_ expected: Int, timeout: Double = 24) async throws {
            let deadline = Date().addingTimeInterval(timeout)
            while engine.running && Date() < deadline {
                if engine.currentPage == expected && engine.guestUIVisible {
                    try await Task.sleep(nanoseconds: 3_200_000_000); await engine.refresh(); return
                }
                try await Task.sleep(nanoseconds: 250000000)
            }
            XCTFail("Expected \(expected), got \(String(describing:engine.currentPage))"); throw NSError(domain:"NativeAcceptance",code:expected)
        }
        try await awaitPage(249,timeout:270)
        let dir = try XCTUnwrap(engine.logFile).deletingLastPathComponent()
        print("PT CAPTURES:",dir.path)
        func snap(_ name: String) throws {
            let data = try Data(contentsOf: dir.appendingPathComponent("frame.ppm"))
            try data.write(to:dir.appendingPathComponent(name+".ppm"))
            print("CAPTURE",name,"PAGE",engine.currentPage ?? -1)
        }
        func button(_ key: String, _ page: Int, _ name:String) async throws {
            engine.button(key);try await awaitPage(page);try snap(name)
        }
        func touch(_ x:Int,_ y:Int,_ desired:Int?,_ name:String) async throws {
            engine.tap(x:x,y:y)
            if let desired { try await awaitPage(desired) }
            else { try await Task.sleep(nanoseconds: 2500000000) }
            try snap(name)
        }
        try await button("SETUP",238,"en-settings")
        try await touch(330,235,237,"en-language")
        try await touch(330,302,nil,"pt-selected")
        try await Task.sleep(nanoseconds: 3000000000)
        try await button("SETUP",238,"pt-settings")
        try await touch(330,99,230,"pt-sound")
        try await touch(330,99,254,"pt-volume")
        try await button("SETUP",238,"pt-settings-return")
        try await touch(330,99,230,"pt-sound-return")
        try await touch(330,166,246,"pt-balance")
        try await button("SETUP",238,"pt-settings-return2")
        try await touch(330,99,230,"pt-sound-return2")
        try await touch(330,235,247,"pt-equalizer")
        try await button("SETUP",238,"pt-settings-return3")
        try await touch(330,166,239,"pt-screen")
        try await button("SETUP",238,"pt-settings-return4")
        try await touch(330,235,237,"pt-language")
        try await button("MEDIA",82,"pt-media")
        try await touch(60,448,nil,"pt-media-sources")
        try await button("PHONE",99,"pt-phone")
        try await touch(750,450,102,"pt-phone-settings")
        try await touch(330,166,93,"pt-bluetooth")
        try await button("APP",4,"pt-app")
        try await touch(70,450,3,"pt-app-info")
        try await button("RADIO",249,"pt-radio")
        if engine.firmwareTar.contains("performance-nativa") {
            try await touch(510,440,nil,"pt-native-sport")
            XCTAssertTrue(engine.vehiclePanelOpen)
            try await touch(500,93,nil,"pt-native-drive")
            try await touch(340,165,nil,"pt-native-eco")
            try await touch(340,257,nil,"pt-native-normal")
            try await touch(340,339,nil,"pt-native-performance")
            try await touch(670,93,nil,"pt-native-info")
            try await touch(293,93,nil,"pt-native-consumption")
            try await touch(736,32,nil,"pt-native-close")
            let raw = try String(contentsOf: dir.appendingPathComponent("boot.log"),encoding: .utf8)
            XCTAssertTrue(raw.contains("VST-GUEST: native menu OPEN"))
            XCTAssertTrue(raw.contains("VST-GUEST: native menu CLOSE"))
            for mode in 0...2 {
                XCTAssertTrue(raw.contains("tab=2 profile=\(mode) speed="))
            }
            XCTAssertFalse(engine.vehiclePanelOpen)
        }
        try await touch(750,450,250,"pt-radio-settings")
        try await touch(747,28,249,"pt-radio-return")
        try await touch(230,450,nil,"pt-station-list")
        XCTAssertTrue(engine.running)
    }
}
