import XCTest
import Foundation
@testable import VisteonStudio

final class VMFPanelTests: XCTestCase {
    @MainActor
    func testGate() async {
        let good = "VST-VMF23 1 3 0 0 0 0 0 3 2 END"
        XCTAssertTrue(VMFPanel.Report(good)?.available == true)
        XCTAssertNil(VMFPanel.Report(good.dropLast().description))
        XCTAssertNil(VMFPanel.Report("VST-VMF23 1 3 0 0 0 0 0 7 2 END"))
        for fields in ["0 3 0 0 0", "1 1 0 0 0", "1 3 1 0 0", "1 3 0 1 0", "1 3 0 0 1",
                       "1 3 0 -1 0", "1 3 -1 0 0"] {
            XCTAssertEqual(VMFPanel.Report("VST-VMF23 " + fields + " -1 -1 3 7 END")?.available, false)
        }
        XCTAssertFalse(VMFPanel.radio(Data(repeating: 255, count: 1152015)))
        XCTAssertNil(VMFPanel.input(page: .home, x: 800, y: 120))
        XCTAssertNil(VMFPanel.input(page: .menu, x: 410, y: 118))
        XCTAssertNil(VMFPanel.input(page: .sport, x: 701, y: 93))
        XCTAssertNil(VMFPanel.input(page: .status, x: 57, y: 250))
        XCTAssertEqual(VMFPanel.input(page: .menu, x: 310, y: 120), .native("MEDIA"))
        XCTAssertEqual(VMFPanel.input(page: .menu, x: 306, y: 325), .panel)
        XCTAssertEqual(VMFPanel.input(page: .more, x: 93, y: 330), .panel)
        XCTAssertEqual(VMFPanel.input(page: .more, x: 457, y: 132), .native("SETUP"))
    }

    @MainActor
    func testPanelAndOEM() async throws {
        let env = ProcessInfo.processInfo.environment
        guard env["VS_TEST_PANEL23"] == "1", let fw = env["VS_TEST_FIRMWARE"],
              let port = env["VS_TEST_VIP_PORT"].flatMap(Int.init) else {
            throw XCTSkip("Requires local ARM + RH850 VMF23 fixture.")
        }
        let engine = EmulatorEngine()
        engine.firmwareTar = fw
        engine.vipPort = port
        engine.canSpeed = env["VS_TEST_CAN"] ?? "LS"
        engine.refreshSeconds = 0.5
        XCTAssertTrue(engine.vmf23)
        engine.start()
        defer { engine.stop() }
        let panel = engine.panel23
        let log = try XCTUnwrap(engine.logFile)
        let root = log.deletingLastPathComponent()
        let frame = root.appendingPathComponent("frame.ppm")
        print("VMF session",root.path)
        func wait(_ label: String, _ seconds: Double, _ condition: () -> Bool) async throws {
            let deadline = Date().addingTimeInterval(seconds)
            while engine.running && !condition() && Date() < deadline {
                try await Task.sleep(nanoseconds: 150_000_000)
            }
            print("VMF", label, condition(), engine.currentPage ?? -1, panel.report?.page.rawValue ?? -1,
                  panel.warning ?? "", engine.inputWarning ?? "")
            if !condition() {
                XCTFail("Timeout: " + label)
                throw NSError(domain: "VMFPanel",code: 1)
            }
        }
        func serial() -> String { (try? String(decoding: Data(contentsOf: log), as: UTF8.self)) ?? "" }
        func trace(_ action: String) {
            print("VMF audio",action,panel.report?.volume ?? -1,panel.report?.mute ?? -1)
        }
        var seen: Date?
        try await wait("radio",100) {
            if !panel.ready || engine.currentPage != 249 || !engine.guestUIVisible {
                seen = nil
                return false
            }
            if seen == nil { seen = Date() }
            return Date().timeIntervalSince(seen!) >= 2
        }
        try Data(contentsOf: frame).write(to: root.appendingPathComponent("fm.ppm"))
        if panel.ready {
            engine.openVMF(.menu)
            try await wait("menu",25) { panel.visiblePage == .menu }
            XCTAssertTrue(engine.frame === panel.image)
            engine.tap(x:310,y:300)
            try await wait("vehicle",30) { panel.visiblePage == .vehicle }
            engine.tap(x:143,y:151)
            try await wait("status",30) { panel.visiblePage == .status }
        } else {
            XCTFail("No fresh radio + VMF23 signal")
        }
        trace("initial")
        for (delta,raw) in [(1,11),(-1,10)] {
            let last = serial().count
            engine.volume(delta)
            try await wait("audio " + String(delta),8) {
                panel.report?.volume == raw &&
                serial().dropFirst(last).contains("AUDIO_AM_PRIMARY_VOLUME_STATUS " + String(raw) + " ")
            }
            trace(String(delta))
        }
        for _ in 0..<2 {
            engine.volume(0)
            try await Task.sleep(nanoseconds: 2_000_000_000)
            trace("mute")
        }
        try await Task.sleep(nanoseconds: 2_500_000_000)
        if !panel.ready { engine.button("RADIO") }
        try await wait("radio before reverse",12) { panel.ready }
        engine.openVMF(.home)
        try await wait("home",25) { panel.visiblePage == .home }
        let off = serial().count
        engine.tap(x:670,y:390)
        XCTAssertTrue(panel.active)
        engine.virtualReverse(true)
        XCTAssertFalse(panel.active)
        try await Task.sleep(nanoseconds: 6_000_000_000)
        let rvc = serial().dropFirst(off)
        print("VMF RVC",rvc.contains("vcar_rvc Page Start"),rvc.contains("HandleCameraRvc 1"),panel.report?.reverse ?? -1, panel.report?.exReverse ?? -1)
        // Page selection is all this fixture can verify. Keep capture
        // failures visible even on a successful routing test.
        print("VMF V4L2 capture error",rvc.contains("ERROR: v4l2 capture:"))
        XCTAssertTrue(rvc.contains("vcar_rvc Page Start"))
        XCTAssertTrue(rvc.contains("HandleCameraRvc 1"))
        XCTAssertEqual(panel.report?.reverse,1)
        XCTAssertEqual(panel.report?.exReverse,1)
        XCTAssertFalse(panel.active)
        let rear = try Data(contentsOf: frame)
        try rear.write(to:root.appendingPathComponent("rvc.ppm"))
        let fm = try Data(contentsOf: root.appendingPathComponent("fm.ppm"))
        XCTAssertNotEqual(fm,rear)
        let release = serial().count
        engine.virtualReverse(false)
        try await wait("rvc end",18) { serial().dropFirst(release).contains("vcar_rvc Page End") }
        try await wait("fm return",12) { engine.currentPage == 249 && panel.report?.reverse == 0 && panel.report?.exReverse == 0 }
        XCTAssertFalse(panel.active)
        try await wait("reopen",10) { panel.ready }
        engine.openVMF(.menu)
        try await wait("panel return",25) { panel.visiblePage == .menu }
        engine.tap(x:312,y:105)
        try await wait("native media",10) { engine.currentPage == 82 && !panel.active }
        engine.button("RADIO")
        try await wait("native FM",10) { engine.currentPage == 249 && panel.ready }
        engine.tap(x:750,y:450)
        try await wait("native touch",8) { engine.currentPage == 250 && !panel.active }
        XCTAssertTrue(engine.running)
    }
}
