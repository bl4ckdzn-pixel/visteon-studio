import XCTest
import SwiftUI
import AppKit
import StudioCore
@testable import VisteonStudio

final class ExecutiveLiveMenuTests: XCTestCase {
    @MainActor
    func testRenderRealCapturedMenusAndVehiclePanel() throws {
        guard let base = ProcessInfo.processInfo.environment["VS_LAYOUT_CAPTURE_ROOT"] else {
            throw XCTSkip("Opt-in visual check with actual local QEMU captures.")
        }
        let root = URL(fileURLWithPath: base)
        let inDir = root.appendingPathComponent("docs/emulacao-executivo")
        let outDir = root.appendingPathComponent("docs/emulacao-layout")
        try FileManager.default.createDirectory(at: outDir, withIntermediateDirectories: true)
        let captures = [
            ("menu-1-MEDIA", 82), ("menu-2-PHONE", 99), ("menu-3-APP", 4),
            ("menu-4-SETUP", 238), ("menu-5-RADIO", 249), ("menu-06-radio-setup", 250),
            ("sub-sound", 230), ("sub-screen", 239), ("sub-language", 237),
            ("sub-phone-settings", 102), ("sub-app-info", 3)
        ]
        var lab = VehicleLab()
        lab.profile = .sport; lab.load = 0.72
        for _ in 0..<120 { lab.advance(seconds: 0.25) }
        func render(_ name: String, _ image: CGImage, _ page: Int, vehicle: Bool, tab: String = "Desempenho") throws {
            let view = ExecutiveLiveMenu(image: image, page: page, vehicleMode: .constant(vehicle),
                                         lab: .constant(lab), onTouch: { _, _ in }, onButton: { _ in }, initialVehicleTab: tab)
            let renderer = ImageRenderer(content: view)
            renderer.scale = 1
            let rendered = try XCTUnwrap(renderer.cgImage)
            XCTAssertEqual(rendered.width, 800); XCTAssertEqual(rendered.height, 480)
            let png = try XCTUnwrap(NSBitmapImageRep(cgImage: rendered).representation(using: .png, properties: [:]))
            try png.write(to: outDir.appendingPathComponent(name + ".png"))
        }
        for (name, page) in captures {
            let ns = try XCTUnwrap(NSImage(contentsOf: inDir.appendingPathComponent(name + ".png")))
            var rect = CGRect(origin: .zero, size: ns.size)
            let img = try XCTUnwrap(ns.cgImage(forProposedRect: &rect, context: nil, hints: nil))
            XCTAssertEqual(img.width, 800); XCTAssertEqual(img.height, 480)
            try render(name, img, page, vehicle: false)
            if page == 249 {
                for (name, tab) in [("desempenho", "Desempenho"), ("consumo", "Consumo"), ("perfis", "Perfis"), ("informacoes", "Informações")] {
                    try render("veiculo-" + name, img, page, vehicle: true, tab: tab)
                }
            }
        }
    }
}
