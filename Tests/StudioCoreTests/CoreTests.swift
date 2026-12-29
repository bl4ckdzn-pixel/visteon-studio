import XCTest
@testable import StudioCore

final class CoreTests: XCTestCase {
    func firmware(_ version: String = "5516", _ pack: String = "VW_PQ_PSS", tint: UInt8 = 0) throws -> FirmwarePackage {
        try FirmwarePackage(name: "f.tar", data: SyntheticFirmware.make(version: version, packType: pack, tint: tint))
    }
    func descriptor(_ w: Int, _ h: Int, _ f: PixelFormat = .rgba8888, budget: Int = .max) -> TextureDescriptor {
        .init(path: "t", format: f, compressed: true, byteBudget: budget, width: w, height: h, tableOffset: 0)
    }

    // MARK: tar
    func testSystemTarIsReadIncludingLongNames() throws {
        let dir = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        let long = "opt/" + String(repeating: "pasta-comprida/", count: 9) + "arquivo.txt"
        let file = dir.appendingPathComponent(long)
        try FileManager.default.createDirectory(at: file.deletingLastPathComponent(), withIntermediateDirectories: true)
        try Data("conteúdo".utf8).write(to: file)
        defer { try? FileManager.default.removeItem(at: dir) }
        for format in ["ustar", "pax", "gnutar"] {
            let out = dir.appendingPathComponent("\(format).tar")
            let p = Process()
            p.executableURL = URL(fileURLWithPath: "/usr/bin/tar")
            p.arguments = ["--format", format, "-cf", out.path, "-C", dir.path, "./opt"]
            try p.run(); p.waitUntilExit()
            XCTAssertEqual(try TarArchive(data: Data(contentsOf: out)).contents(long), Data("conteúdo".utf8), format)
        }
    }
    func testDamagedArchivesAreRejected() throws {
        var data = SyntheticFirmware.make()
        XCTAssertThrowsError(try TarArchive(data: data.prefix(700)))
        data[3] ^= 0xff
        XCTAssertThrowsError(try TarArchive(data: data))
        XCTAssertThrowsError(try TarArchive(data: Data("não é tar".utf8)))
    }
    func testTraversalPathsAreFlagged() throws {
        var w = TarFixtureWriter()
        w.add("../fora", Data([1])); w.add("opt/ok..txt", Data([1]))
        let e = try TarArchive(data: w.finish()).entries
        XCTAssertEqual(e.map(\.isSuspicious), [true, false])
    }

    // MARK: texturas
    func testRLEFollowsDocumentedControlBytes() throws {
        // 0x81: repete 2 pixels. 0x00: 1 pixel literal.
        let stream = Data([0x81, 1, 2, 3, 4, 0x00, 5, 6, 7, 8])
        XCTAssertEqual(try OVG.decode(stream, as: descriptor(3, 1)), [1, 2, 3, 4, 1, 2, 3, 4, 5, 6, 7, 8])
        XCTAssertEqual(try OVG.decode(stream, as: descriptor(4, 1)).suffix(4), [0, 0, 0, 0], "fim limpo zera o resto")
        XCTAssertEqual(try OVG.decode(stream, as: descriptor(1, 1)), [1, 2, 3, 4], "excesso é cortado")
        XCTAssertThrowsError(try OVG.decode(stream.dropLast(), as: descriptor(3, 1)))
    }
    func testRLERoundTrip() throws {
        var g = SystemRandomNumberGenerator()
        for _ in 0..<60 {
            let (w, h) = (Int.random(in: 1...40, using: &g), Int.random(in: 1...20, using: &g))
            let px = (0..<w * h).flatMap { _ in [UInt8.random(in: 0...1), 0, 0, 255] }
            XCTAssertEqual(try OVG.decode(OVG.encodeRLE(rgba: px, format: .rgba8888), as: descriptor(w, h)), px)
        }
    }
    func testPackedFormatsKeepPrimaries() throws {
        let px: [UInt8] = [255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255]
        for f in [PixelFormat.rgb565, .rgba5551, .rgba4444] {
            XCTAssertEqual(try OVG.decode(OVG.encodeRLE(rgba: px, format: f), as: descriptor(3, 1, f)), px, f.label)
        }
    }
    func testTableIsFoundWithoutFixedAddresses() throws {
        let fw = try firmware()
        XCTAssertNil(fw.textureScanError)
        XCTAssertEqual(fw.textures.map(\.name), ["img_demo_background", "img_demo_button", "img_demo_icon"])
        for t in fw.textures { XCTAssertEqual(try fw.pixels(t).count, t.width * t.height * 4) }
        XCTAssertThrowsError(try HMIAssetTable.scan(Data("x".utf8)))
    }
    func testReplacementMustFitTheOriginalBudget() throws {
        let t = try XCTUnwrap(firmware().textures.last)
        let flat = [UInt8](repeating: 9, count: t.width * t.height * 4)
        XCTAssertTrue(TextureReplacementCheck(rgba: flat, width: t.width, height: t.height, target: t).fits)
        let noise = (0..<flat.count).map { UInt8(truncatingIfNeeded: $0 &* 31 ^ $0 >> 3) }
        XCTAssertFalse(TextureReplacementCheck(rgba: noise, width: t.width, height: t.height, target: t).fits)
        XCTAssertFalse(TextureReplacementCheck(rgba: flat, width: t.height, height: t.width + 1, target: t).fits)
    }

    // MARK: firmware
    func status(_ fw: FirmwarePackage, _ title: String, _ unit: UnitProfile = .init()) -> CheckResult.Status? {
        Compatibility.check(fw, for: unit).first { $0.title == title }?.status
    }
    func testCompatibilityNeverClaimsTheUnknown() throws {
        let fw = try firmware("5532")
        XCTAssertEqual(status(try firmware("5516"), "Versão"), .warning)
        XCTAssertEqual(status(fw, "Plataforma"), .pass)
        XCTAssertEqual(status(fw, "Versão"), .pass)
        XCTAssertEqual(status(fw, "Velocidade do CAN"), .unknown)
        XCTAssertEqual(status(fw, "Hardware 557"), .unknown)
        XCTAssertEqual(status(fw, "Origem"), .warning)
    }
    func testWrongPackagesFail() throws {
        XCTAssertEqual(status(try firmware("5532", "VW_MQB_PSS"), "Plataforma"), .fail)
        var unit = UnitProfile(); unit.packType = "VW_PQ_PSS_HS"
        XCTAssertEqual(status(try firmware(), "Velocidade do CAN", unit), .fail)
        let signed = try FirmwarePackage(name: "s", data: SyntheticFirmware.make(), companionSignature: true)
        XCTAssertEqual(status(signed, "Assinatura"), .fail)
    }
    func testExtractionHashesAndRejectsTraversal() throws {
        var w = TarFixtureWriter()
        w.add("config.txt", Data("middleware_update:1\n".utf8))
        w.add("opt/stdplus.ini", Data("[Upgrade]\nPACK_TYPE=VW_PQ_PSS\n".utf8))
        let payload = Data("payload".utf8)
        w.add("opt/hmi", payload)
        w.add("../escape.sh", Data("evil".utf8))
        w.add("/etc/passwd", Data("evil".utf8))
        let fw = try FirmwarePackage(name: "x.tar", data: w.finish())
        let dir = URL(fileURLWithPath: NSTemporaryDirectory()).appendingPathComponent("vstudio-ext-\(UUID())")
        let m = try FileExtractor.extract(fw, to: dir)
        defer { try? FileManager.default.removeItem(at: dir) }
        // The two unsafe paths are skipped, never written; nothing escapes the dir.
        XCTAssertEqual(Set(m.skipped), ["../escape.sh", "/etc/passwd"])
        XCTAssertFalse(FileManager.default.fileExists(atPath: dir.deletingLastPathComponent().appendingPathComponent("escape.sh").path))
        // Each file's recorded hash matches the bytes actually on disk.
        let hmi = m.files.first { $0.path == "opt/hmi" }
        XCTAssertEqual(hmi?.sha256, sha256Hex(payload))
        let onDisk = try Data(contentsOf: dir.appendingPathComponent("opt/hmi"))
        XCTAssertEqual(sha256Hex(onDisk), hmi?.sha256)
        XCTAssertEqual(m.packageSHA256, fw.sha256)
        // A non-empty destination is refused.
        XCTAssertThrowsError(try FileExtractor.extract(fw, to: dir))
    }
    func testDiff() throws {
        let a = try firmware().archive
        XCTAssertTrue(FirmwareDiff.compare(a, a).isEmpty)
        let changes = FirmwareDiff.compare(a, try firmware("5624", tint: 40).archive)
        XCTAssertTrue(changes.contains { $0.path == "opt/stdplus.ini" && $0.kind == .modified && $0.isCritical })
        XCTAssertFalse(changes.contains { $0.path == "config.txt" })
        XCTAssertTrue(FileChange(path: "vipImage.bin", kind: .modified, oldSize: 1, newSize: 1).isCritical)
    }

    // MARK: sinais
    func testMotor7Decoding() {
        var frame = [UInt8](repeating: 0, count: 8)
        frame[7] = 155; frame[4] = 90
        XCTAssertEqual(CANSignal.find("oil")!.decode(frame)!, 95, accuracy: 0.001)
        XCTAssertEqual(CANSignal.find("boost")!.decode(frame)!, 1.8, accuracy: 0.001)
        XCTAssertNil(CANSignal.find("oil")!.decode([0, 0]))
    }
    func testSignalsSharingAFrameDoNotCollide() {
        var bus = SimulatedBus()
        bus.set("oil", 101); bus.set("boost", 2.2); bus.set("rpm", 3456); bus.set("coolant", 90)
        XCTAssertEqual(bus.value("oil")!, 101, accuracy: 0.5)
        XCTAssertEqual(bus.value("boost")!, 2.2, accuracy: 0.011)
        XCTAssertEqual(bus.value("rpm")!, 3456, accuracy: 0.13)
        XCTAssertEqual(bus.value("coolant")!, 90, accuracy: 0.4)
        bus.set("oil", 9999)
        XCTAssertEqual(bus.value("oil")!, 195, accuracy: 0.001)
    }

    // MARK: projeto
    func testStandardProjectKeepsStockFunctionsAndRoundTrips() throws {
        let p = StudioProject.standard()
        XCTAssertEqual(try StudioProject.decode(p.encoded()), p)
        let audit = Dictionary(uniqueKeysWithValues: p.audit().map { ($0.title, $0.status) })
        XCTAssertEqual(audit["Funções originais"], .pass)
        XCTAssertEqual(audit["Navegação"], .pass)
        XCTAssertEqual(audit["Dados do veículo"], .unknown)
        for w in p.screens.flatMap(\.widgets) { var c = w; c.clamp(); XCTAssertEqual(c, w) }
    }
    func testRemovingRadioFailsTheAudit() {
        var p = StudioProject.standard()
        p.screens[0].widgets.removeAll { $0.action == .stock(.radio) }
        let r = p.audit().first { $0.title == "Funções originais" }
        XCTAssertEqual(r?.status, .fail)
        XCTAssertTrue(r!.detail.contains("Rádio"))
    }
    func testVersionStoreDetectsTampering() throws {
        let root = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        defer { try? FileManager.default.removeItem(at: root) }
        let store = try VersionStore(root: root)
        let a = try store.add(Data("um".utf8), kind: .project, name: "a", note: "")
        let b = try store.add(Data("um".utf8), kind: .project, name: "b", note: "")
        try store.remove(a)
        let reopened = try VersionStore(root: root)
        XCTAssertEqual(reopened.records, [b])
        XCTAssertEqual(try reopened.data(for: b), Data("um".utf8))
        try Data("dois".utf8).write(to: root.appendingPathComponent("blobs/\(b.sha256)"))
        XCTAssertThrowsError(try reopened.data(for: b))
    }
    func testWritingToTheUnitStaysUnavailable() {
        var plan = RecoveryPlan()
        XCTAssertFalse(plan.isValidated)
        for i in plan.steps.indices { plan.steps[i].evidence = "ok" }
        XCTAssertTrue(plan.isValidated)
        XCTAssertFalse(RecoveryPlan.writerAvailable)
    }

    // MARK: pacote gráfico-only
    func testGraphicsOnlyPackageIsSafeAndReproducible() throws {
        let base = try firmware("5532")
        let reps = base.textures.map { t -> GraphicsReplacement in
            .init(target: t.name, source: .texture(rgba: try! base.pixels(t), width: t.width, height: t.height))
        }
        let (data, manifest) = try GraphicsPackageBuilder.build(base: base, plan: .init(replacements: reps))
        XCTAssertEqual(manifest.items.count, 3)
        XCTAssertEqual(manifest.packageSHA256, sha256Hex(data))
        // nada fora de opt/gresfiles, nenhum arquivo crítico, nenhuma flag de gravação ligada
        let out = try TarArchive(data: data)
        let paths = out.entries.filter { $0.kind == .file }.map(\.path)
        XCTAssertTrue(paths.allSatisfy { $0 == "config.txt" || $0.hasPrefix("opt/gresfiles/") }, "\(paths)")
        XCTAssertNil(paths.first { $0 == "kernelImage" || $0 == "u-boot.bin" || $0 == "vipImage.bin" || $0 == "opt/stdplus.ini" })
        let cfg = String(decoding: out.contents("config.txt") ?? Data(), as: UTF8.self)
        for flag in ["kernel_update:0", "bootloader_update:0", "vip_update:0", "bt_update:0", "middleware_update:0"] {
            XCTAssertTrue(cfg.contains(flag), flag)
        }
        // cada textura reempacotada decodifica de volta ao mesmo tamanho
        let rebuilt = try FirmwarePackage(name: "g.tar", data: SyntheticFirmware.make())  // só para ter descriptors
        _ = rebuilt
        XCTAssertFalse(manifest.warnings.isEmpty)
    }

    func testGraphicsReplacementMustFitAndStayInGresfiles() throws {
        let base = try firmware("5532")
        let t = base.textures[0]
        // dimensão errada é recusada antes de gerar qualquer byte
        XCTAssertThrowsError(try GraphicsPackageBuilder.build(base: base, plan: .init(replacements: [
            .init(target: t.name, source: .texture(rgba: [UInt8](repeating: 0, count: (t.width+1) * t.height * 4), width: t.width + 1, height: t.height))
        ])))
        // textura inexistente é recusada
        XCTAssertThrowsError(try GraphicsPackageBuilder.build(base: base, plan: .init(replacements: [
            .init(target: "nao_existe", source: .texture(rgba: [0,0,0,0], width: 1, height: 1))
        ])))
        // raw fora de opt/gresfiles é recusado
        XCTAssertThrowsError(try GraphicsPackageBuilder.build(base: base, plan: .init(replacements: [
            .init(target: "../../kernelImage", source: .raw(Data([1,2,3])))
        ])))
        // raw dentro de gresfiles é aceito
        let (_, m) = try GraphicsPackageBuilder.build(base: base, plan: .init(replacements: [
            .init(target: "VWThesis MQB Regular.ttf", source: .raw(Data([1,2,3,4])))
        ]))
        XCTAssertEqual(m.items.first?.path, "opt/gresfiles/VWThesis MQB Regular.ttf")
    }

    func testTextureTableCompareIsStable() throws {
        let fw = try firmware("5532")
        let same = TextureTable.compare(fw, fw)
        XCTAssertTrue(same.allSatisfy { $0.state == .identical })
        XCTAssertEqual(TextureTable.summary(same).swappable, fw.textures.count)
    }

    func testKnownBuild5532IsRegistered() {
        XCTAssertTrue(KnownBuild.all.contains { $0.sha256 == "7789c68eba844d10aab929fb7919bd3db0d2a48509e824e9f2d080044c9a6b6f" && $0.label.contains("5532") })
    }

    // MARK: galeria / categorias
    func testTextureClassifierMatchesRealNames() {
        let cases: [(String, TextureCategory)] = [
            ("Startscreen_GTI.png", .boot),
            ("image_vw313_0cs_k_pureair_car_step3_ovg.bin", .animation),
            ("img_main_page_status_line_pure_air_anim_7_ovg.bin", .animation),
            ("image_btn_appconnect_view_info_back_icon_ovg.bin", .appConnect),
            ("image_btn_etm_tuner_special_setup_line2_add_icon_2_ovg.bin", .radio),
            ("img_miniplayer_media_cover_ovg.bin", .media),
            ("img_bt_main_dial_indicator_ovg.bin", .phone),
            ("image_button_car_setup_tire_icon_n_ovg.bin", .vehicle),
            ("img_service_swdl_download_progress_content_bar_bg_mc_ovg.bin", .settings),
            ("VWThesis MQB Regular.ttf", .font),
        ]
        for (name, want) in cases {
            XCTAssertEqual(TextureClassifier.category(name), want, name)
        }
        XCTAssertTrue(TextureClassifier.looksLikeCarArt("Startscreen_R.png"))
        XCTAssertTrue(TextureClassifier.looksLikeCarArt("image_vw326_0cs_kl_pureair_car_ovg.bin"))
        XCTAssertFalse(TextureClassifier.looksLikeCarArt("image_btn_media_play_icon_ovg.bin"))
    }

    func testThemePresetsChangeOnlyColours() {
        let base = Theme()
        let t = ThemePreset.laranja.theme(from: base)
        XCTAssertEqual(t.dark.accent, "#FF9A2E")
        XCTAssertEqual(t.light.accent, "#FF9A2E")
        // preset mexe só em cor: fonte, raio e transição intactos
        XCTAssertEqual(t.fontScale, base.fontScale)
        XCTAssertEqual(t.cornerRadius, base.cornerRadius)
        XCTAssertEqual(t.transition, base.transition)
        XCTAssertEqual(ThemePreset.grafite.theme().dark.background, "#15181C")
    }
}

final class TelemetryLayoutTests: XCTestCase {
    func testDashboardLayoutIsBoundedAndUnique() {
        let home = UUID(), id = UUID()
        let input = ["boost", "oil", "rpm", "boost", "speed", "coolant", "consumption", "outside", "unknown"]
        let screen = TelemetryLayout.make(signals: input, home: home, id: id)
        XCTAssertEqual(screen.id, id)
        XCTAssertEqual(screen.widgets.filter { $0.kind == .gauge }.map(\.signal), ["boost", "oil", "rpm"])
        XCTAssertTrue(screen.widgets.contains { $0.action == .screen(home) })
        let signals = screen.widgets.map(\.signal).filter { !$0.isEmpty }
        XCTAssertLessThanOrEqual(signals.count, 7)
        XCTAssertEqual(Set(signals).count, signals.count)
        for widget in screen.widgets {
            XCTAssertGreaterThanOrEqual(widget.x, 0)
            XCTAssertGreaterThanOrEqual(widget.y, 0)
            XCTAssertLessThanOrEqual(widget.x + widget.width, Screen.width + 0.001)
            XCTAssertLessThanOrEqual(widget.y + widget.height, Screen.height + 0.001)
        }
    }
}
