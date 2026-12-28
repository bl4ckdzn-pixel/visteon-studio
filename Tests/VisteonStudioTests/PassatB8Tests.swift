import XCTest
import SwiftUI
import AVFoundation
import Foundation
@testable import VisteonStudio

final class PassatB8Tests: XCTestCase {
    @MainActor
    func testUI20PhoneAnimation() throws {
        let engine = EmulatorEngine()
        XCTAssertFalse(engine.demoTires)
        let base = URL(fileURLWithPath: engine.forkDir).deletingLastPathComponent()
        XCTAssertTrue(PhoneSequence5532.load(emulator:base.appendingPathComponent("absent")).isEmpty)
        guard FileManager.default.fileExists(atPath:base.appendingPathComponent("redux-lab/gallery-5532/09-animacoes").path)
        else { throw XCTSkip("Galeria privada da 5532 ausente") }
        let frames = PhoneSequence5532.load(emulator:base)
        XCTAssertEqual(frames.count,23)
        XCTAssertNotEqual(frames.first?.tiffRepresentation,frames.last?.tiffRepresentation)
    }

    @MainActor
    func testUI20Gallery() throws {
        // Only these guest frames can be exported. Never include desktop overlays,
        // keyboard input, Bluetooth results, local tracks or session files.
        guard ProcessInfo.processInfo.environment["VS_GALLERY"] == "1" else { throw XCTSkip("UI20 opt-in") }
        let root = URL(fileURLWithPath: EmulatorEngine().forkDir).deletingLastPathComponent().deletingLastPathComponent()
        let source = root.appendingPathComponent("docs/b8-lab/qemu20")
        let gallery = source.appendingPathComponent("gallery")
        try FileManager.default.createDirectory(at:gallery, withIntermediateDirectories:true)
        let scenes: [(Int, String, Bool)] = [
            (0,"01-menu",false),(9,"page-two",false),(1,"state",true),(41,"think-blue",true),
            (18,"climate",false),(22,"system",false),(22,"settings-scroll",false),
            (23,"tires",false),(23,"boot-tires",false),(23,"battery",false),(23,"brakes",false),(23,"oil",false),
            (4,"modes",false),(26,"phone",false),(31,"bluetooth",false),
            (3,"sport",false),(16,"widgets",false),(11,"map",false),(28,"equalizer",false)
        ]
        for (page, label, small) in scenes {
            let raw = try Data(contentsOf:source.appendingPathComponent(label + ".ppm"))
            XCTAssertTrue(EmulatorEngine.hasLitPixels(raw))
            let frame = try XCTUnwrap(EmulatorEngine.decodePPM(raw))
            let screen = MIBScreen(frame:frame, page:page, scale:1, compact:.constant(small), tap:{_,_ in})
            let image = try XCTUnwrap(ImageRenderer(content:screen).cgImage)
            XCTAssertEqual(image.width,800)
            XCTAssertEqual(image.height,480)
            let png = try XCTUnwrap(NSBitmapImageRep(cgImage:image).representation(using:.png,properties:[:]))
            try png.write(to:gallery.appendingPathComponent(label+".png"),options:.atomic)
        }
    }

    func testAppleWindowFilter() {
        XCTAssertTrue(CarPlayWindowPreview.accepts(owner:"com.apple.dt.Devices",title:"CarPlay Simulator - iPhone",count:1))
        XCTAssertFalse(CarPlayWindowPreview.accepts(owner:"another.application",title:"CarPlay Simulator",count:1))
        XCTAssertFalse(CarPlayWindowPreview.accepts(owner:"com.apple.dt.Devices",title:"iPhone",count:1))
        XCTAssertFalse(CarPlayWindowPreview.accepts(owner:"com.apple.dt.Devices",title:"CarPlay Simulator",count:2))
    }
    func testDarkStartRecovery() {
        func action(_ seconds: Double, _ page: Int?, ready: Bool = true, woke: Bool = false, retried: Bool = false, age: Double = 60) -> String? {
            EmulatorEngine.startupAction(darkSeconds:seconds,page:page,ready:ready,woke:woke,retried:retried,sinceStart:age)
        }
        XCTAssertNil(action(9,38))
        XCTAssertNil(action(12,38,ready:false))
        XCTAssertNil(action(12,249))
        XCTAssertEqual(action(12,38),"wake")
        XCTAssertNil(action(20,38,woke:true))
        XCTAssertNil(action(50,249,age:119))
        XCTAssertEqual(action(50,38,woke:true,age:125),"restart")
        XCTAssertNil(action(50,38,woke:true,retried:true,age:180))
        XCTAssertEqual(action(83,nil,ready:false,age:122),"restart")
    }
    @MainActor
    func testWelcomeNeedsActualHome() {
        var w = EmulatorEngine.WelcomeTransition(now: 100)
        XCTAssertEqual(w.observe(now: 102.7, grid: false), .wait)
        XCTAssertEqual(w.observe(now: 102.9, grid: false), .redrawHome)
        XCTAssertEqual(w.observe(now: 103.1, grid: false), .wait)
        XCTAssertEqual(w.observe(now: 105, grid: false), .redrawHome)
        XCTAssertEqual(w.observe(now: 108, grid: false), .manual)
        XCTAssertEqual(w.observe(now: 109, grid: true), .ready)
        var fast = EmulatorEngine.WelcomeTransition(now: 40)
        XCTAssertEqual(fast.observe(now: 40.1, grid: true), .ready)
    }
    func testHomeGridRejectsSplashAndPartialFrames() {
        var data = Data("P6\n800 480\n255\n".utf8)
        data.append(Data(repeating: 0, count: 800*480*3))
        XCTAssertFalse(EmulatorEngine.hasHomeGrid(data))
        for y in [51,245] {
            for x in [109,303,497,691] {
                XCTAssertFalse(EmulatorEngine.hasHomeGrid(data))
                let i = 15 + (y*800+x)*3
                data.replaceSubrange(i..<(i+3), with: [UInt8(120),121,126])
            }
        }
        XCTAssertTrue(EmulatorEngine.hasHomeGrid(data))
        data.removeLast()
        XCTAssertFalse(EmulatorEngine.hasHomeGrid(data))
    }
    func testVisualPreferences() {
        for value in ["008600","919612","614601"] { XCTAssertTrue(EmulatorEngine.validVisual(value)) }
        for value in ["007700","0076000","000612\\n","098601","009623","0 8600",""] {
            XCTAssertFalse(EmulatorEngine.validVisual(value))
        }
    }
    @MainActor
    func testNetworkReport() async {
        let report = "test translate::media::tests::urgent_mark_sets_the_ipv6_traffic_class ... ok\r\ntest result: ok. 290 passed; 0 failed; 4 ignored; 0 measured\r\nREDUX_WCPD_RESULT=0\n"
        XCTAssertTrue(CarPlayLabView.summary(report).contains("290 aprovados"))
        XCTAssertFalse(CarPlayLabView.summary("test result: ok. 290 passed; 0 failed; 4 ignored;").contains("IPv6 OK"))
    }

    @MainActor
    func testB8TouchRoutes() async throws {
        guard ProcessInfo.processInfo.environment["VS_B8"] == "1" else { throw XCTSkip("QEMU opt-in") }
        let e = EmulatorEngine()
        e.refreshSeconds = 0.55
        e.vipPort = 4478
        e.firmwareTar = ProcessInfo.processInfo.environment["VS_B8_IMAGE"] ?? URL(fileURLWithPath:e.forkDir).deletingLastPathComponent()
            .appendingPathComponent("variants/5532-passat-b8-UI21-JETTA-BR10-QEMU-APENAS.tar").path
        // Reproduce a slow launch (e.g. macOS file access dialog) without
        // changing the actual runner or granting any system permissions.
        let originalFork = e.forkDir
        let ui16 = e.jetta16
        let ui19 = e.jetta19
        let ui18 = ui19 || e.firmwareTar.hasSuffix("UI18-JETTA-BR10-QEMU-APENAS.tar")
        let ui17 = ui18 || e.firmwareTar.hasSuffix("UI17-JETTA-BR10-QEMU-APENAS.tar")
        let delayed = ProcessInfo.processInfo.environment["VS_TEST_SLOW_START"] == "1"
        let wrapper = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        defer { if delayed { try? FileManager.default.removeItem(at:wrapper) } }
        if delayed {
            let tools = wrapper.appendingPathComponent("tools")
            try FileManager.default.createDirectory(at:tools, withIntermediateDirectories:true)
            try FileManager.default.createSymbolicLink(at:wrapper.appendingPathComponent("real"),withDestinationURL:URL(fileURLWithPath:originalFork))
            let script = """
            set -e
            sleep 15
            cd -P real
            exec /bin/bash "$PWD/tools/run_rcd330.sh" "$@"
            """
            try script.write(to:tools.appendingPathComponent("run_rcd330.sh"),atomically:true,encoding:.utf8)
            e.forkDir = wrapper.path
        }
        e.start()
        e.forkDir = originalFork
        defer { e.stop() }
        if delayed {
            try await Task.sleep(nanoseconds:13_000_000_000)
            XCTAssertTrue(e.running)
            XCTAssertTrue(e.bootStage.contains("Aguardando o QEMU"))
            XCTAssertNil(e.frame)
        }
        let initialDir = try XCTUnwrap(e.logFile).deletingLastPathComponent()
        var dir: URL { e.logFile?.deletingLastPathComponent() ?? initialDir }
        let folder: String
        if e.jetta23 { folder = "qemu23" }
        else if e.jetta22 { folder = "qemu22" }
        else if e.jetta21 { folder = "qemu21" }
        else if e.jetta20 { folder = "qemu20" }
        else if ui19 { folder = "qemu19" }
        else if ui18 { folder = "qemu18" }
        else if ui17 { folder = "qemu17" }
        else if ui16 { folder = "qemu16" }
        else if ProcessInfo.processInfo.environment["VS_ART"] == "1" { folder = "br11/guest" }
        else if delayed { folder = "qemu10-delayed" }
        else { folder = ProcessInfo.processInfo.environment["VS_B8_SHORT"] == "1" ? "qemu10-startup" : "qemu14" }
        let out = URL(fileURLWithPath:e.forkDir).deletingLastPathComponent().deletingLastPathComponent()
            .appendingPathComponent("docs/b8-lab").appendingPathComponent(folder)
        try FileManager.default.createDirectory(at:out,withIntermediateDirectories:true)
        func wait(_ label:String, page:Int? = nil, native:Int? = nil, maxTime:Double=18) async throws {
            let limit = Date().addingTimeInterval(maxTime)
            var radioSent = false
            while Date() < limit && e.running {
                if e.guestUIVisible && e.b8Page == page && e.vehiclePanelOpen == (page != nil) && (native == nil || native == e.currentPage) {
                    try await Task.sleep(nanoseconds:page == nil ? 1_800_000_000 : 1_090_000_000)
                    await e.refresh()
                    if e.b8Page == page && (native == nil || native == e.currentPage) {
                        let data = try Data(contentsOf:dir.appendingPathComponent("frame.ppm"))
                        // Animated frames can be in the middle of a daemon write.
                        // A partial PPM cannot serve as a screen capture.
                        if e.jetta23 && data.count != 15 + 800*480*3 {
                            try await Task.sleep(for:.milliseconds(80))
                            continue
                        }
                        // HMI announces a target before its first frame. A radio
                        // badge on a supposed phone screen is a stale frame.
                        if let native, native != 249, EmulatorEngine.hasRadioBadge(data) {
                            try await Task.sleep(nanoseconds: 350_000_000)
                            continue
                        }
                        XCTAssertTrue(EmulatorEngine.hasLitPixels(data))
                        if (label == "01-menu" || label == "menu-mib") && e.firmwareTar.hasSuffix("-BR10-QEMU-APENAS.tar") {
                            guard EmulatorEngine.hasHomeGrid(data) else {
                                XCTFail("The log reported page 0 but the home tiles were not drawn")
                                throw NSError(domain:"BR10Home", code:1)
                            }
                        }
                        try data.write(to:out.appendingPathComponent(label + ".ppm"),options:.atomic)
                        print("B8",label,e.currentPage ?? -1,e.b8Page ?? -1)
                        return
                    }
                }
                if e.guestUIVisible && e.currentPage == 38 && !radioSent && Date().timeIntervalSince(e.bootStarted ?? Date()) > 40 {
                    radioSent = true; e.button("RADIO")
                }
                try await Task.sleep(nanoseconds:300_000_000)
            }
            XCTFail("Route \(label) did not open. Native \(e.currentPage ?? -1), B8 \(e.b8Page ?? -1), running \(e.running), \(dir.path)")
            throw NSError(domain:label,code:1)
        }
        func tap(_ x:Int,_ y:Int,_ name:String,_ page:Int) async throws {
            if e.jetta23 {
                let bar = MIBBarLayout.discover(page:e.b8Page,pickerOpen:e.pickerOpen)
                let input = MIBInput(page:e.b8Page,discover:true,gestures:true,
                                     compact:bar != nil && y >= 440,bar:bar,scrollOrigin:nil,
                                     interact:{},scroll:e.scrollSettings) { e.tap(x:$0,y:$1) }
                let surface = MIBInput.Surface(input)
                surface.frame.size = CGSize(width:712,height:427.2)
                let point = CGPoint(x:(CGFloat(x)+0.5)*0.89,y:(CGFloat(y)+0.5)*0.89)
                surface.begin(at:point,time:1)
                surface.end(at:point,time:1.08)
            } else { e.tap(x:x,y:y) }
            try await wait(name,page:page)
        }
        try await wait("01-menu",page:0,maxTime:e.jetta20 ? 115 : 280)
        if e.jetta20 {
            XCTAssertEqual(initialDir,dir)
            let log = String(decoding:try Data(contentsOf:dir.appendingPathComponent("boot.log")), as:UTF8.self)
            let guest = e.jetta23 ? "JETTA23" : e.jetta22 ? "JETTA22" : e.jetta21 ? "JETTA21" : "JETTA20"
            XCTAssertEqual(log.components(separatedBy:guest + ": first frame").count,2)
            XCTAssertTrue(log.contains(guest + ": touch ready"))
            for name in ["vip.log","arm.log"] {
                XCTAssertTrue(FileManager.default.fileExists(atPath:dir.appendingPathComponent(name).path))
            }
            XCTAssertFalse(log.contains("qemu-system-rh850: warning"))
            XCTAssertFalse(log.contains("HMI main start"))
            XCTAssertFalse(log.contains("VPageManager::ShowPage"))
            XCTAssertFalse(log.contains("Segmentation fault"))
            XCTAssertNil(e.currentPage)
            print(guest,Date().timeIntervalSince(e.bootStarted ?? Date()))
            if e.jetta22 {
                func key(_ key: String, _ label: String, _ page: Int) async throws {
                    e.button(key)
                    try await wait(label,page:page)
                }
                if e.jetta23 {
                    if ProcessInfo.processInfo.environment["VS_B8_HEAT"] == "1" {
                        try await tap(306,310,"estado",1)
                        try await tap(73,440,"selecao-estado",39)
                        try await tap(142,363,"antes-do-ar",1)
                        try await key("CLIMATE","climatizacao",49)
                        try await tap(73,440,"climatizacao-sem-menu",49)
                        for _ in 1...6 { e.button("RIGHT_UP"); try await Task.sleep(for:.milliseconds(230)) }
                        try await key("FACE","climatizacao-difusores",49)
                        try await key("FEET","climatizacao-difusores-pes",49)
                        try await key("FACE","climatizacao-pes",49)
                        try await key("GLASS","climatizacao-pes-vidro",49)
                        try await key("FEET","climatizacao-vidro",49)
                        try await key("FACE","climatizacao-difusores-vidro",49)
                        try await key("FEET","climatizacao-todas",49)
                        for _ in 1...3 { e.button("FAN_UP"); try await Task.sleep(for:.milliseconds(240)) }
                        try await key("FAN_UP","climatizacao-forte",49)
                        for _ in 1...5 { e.button("FAN_DOWN"); try await Task.sleep(for:.milliseconds(240)) }
                        try await key("FAN_DOWN","climatizacao-fraco",49)
                        try await key("SYNC","climatizacao-sync",49)
                        for _ in 1...6 { e.button("RIGHT_UP"); try await Task.sleep(for:.milliseconds(240)) }
                        for _ in 1...2 { e.button("FAN_UP"); try await Task.sleep(for:.milliseconds(240)) }
                        try await key("RECIRC","climatizacao-recirculacao",49)
                        try await key("RECIRC","climatizacao-externo",49)
                        try await key("AUTO","climatizacao-auto",49)
                        try await key("AC","climatizacao-sem-ac",49)
                        try await key("REAR_DEFOG","climatizacao-traseiro",49)
                        try await key("HVAC_POWER","climatizacao-off-traseiro",49)
                        try await key("REAR_DEFOG","climatizacao-desligada",49)
                        try await key("HVAC_POWER","climatizacao-ligada",49)
                        try await key("AC","climatizacao-ac",49)
                        try await key("HEAT_LEFT","banco-motorista",79)
                        try await tap(142,243,"banco-toque",79)
                        try await key("HEAT_RIGHT","bancos",79)
                        try await key("HEAT_RIGHT","bancos-niveis",79)
                        try await wait("retorno-ao-veiculo",page:1)
                        try await key("CLIMATE","climatizacao-bancos",49)
                        try await key("HEAT_LEFT","banco-medio",79)
                        try await key("HEAT_LEFT","banco-minimo",79)
                        try await key("HEAT_LEFT","banco-passageiro",79)
                        try await key("HEAT_RIGHT","passageiro-minimo",79)
                        try await key("HEAT_RIGHT","bancos-desligados",79)
                        try await wait("retorno-bancos-desligados",page:1)
                        try await key("FAN_UP","clima",18)
                        try await wait("climatizacao-retorno",page:1)
                        try await tap(733,440,"ajustes-veiculo",6)
                        try await tap(744,32,"volta-estado",1)
                        try await key("MENU","aquecimento-menu",0)
                        try await tap(748,450,"menu2",9)
                        try await tap(312,132,"imagens",70)
                        try await tap(547,439,"imagem-perfil",70)
                        try await tap(547,439,"imagem-traseira",70)
                        try await tap(547,439,"imagem-interior",70)
                        try await key("MENU","apos-interna",0)
                        try await tap(748,450,"mais-interna",9)
                        try await tap(300,303,"sem-atalho-clima",9)
                        try await key("CLIMATE","climatizacao-painel",49)
                        try await key("MENU","menu-depois-do-ar",0)
                        try await tap(306,310,"retorno-estado",1)
                        try await tap(73,440,"selecao",39)
                        try await tap(153,248,"viagem",2)
                        try await tap(758,72,"abastecimento",2)
                        try await tap(758,72,"longo",2)
                        try await tap(73,440,"selecao-viagem",39)
                        try await tap(138,76,"sport",3)
                        try await tap(400,238,"relogios",37)
                        try await tap(175,165,"sport-classico",3)
                        e.volume(1)
                        try await wait("volume-mais",page:3)
                        e.volume(-1)
                        try await wait("volume-menos",page:3)
                        e.volume(0)
                        try await wait("volume-mudo",page:3)
                        e.volume(0)
                        try await key("MENU","menu-apos-volume",0)
                        try await tap(744,445,"menu2",9)
                        try await tap(670,124,"modo-de-conducao",4)
                        try await key("SOUND","som",54)
                        try await tap(227,227,"balanco",47)
                        try await key("SETUP","04-sistema",22)
                        try await tap(562,98,"editar-home",33)
                        try await tap(180,98,"home-principal",33)
                        try await tap(190,171,"home-configurada",33)
                        try await tap(180,302,"home-modo",16)
                        try await key("SETUP","sistema-novamente",22)
                        try await tap(562,166,"inicializacao",14)
                        try await tap(600,355,"nome-inicializacao",61)
                        return
                    }
                    try await key("HOME","home",16)
                    try await tap(788,9,"home-selecao",33)
                    try await tap(541,101,"home-estado",16)
                    try await tap(96,160,"mapa",11)
                    try await key("MENU","menu",0)
                    try await tap(306,310,"estado",1)
                    try await tap(73,440,"selecao-estado",39)
                    try await tap(145,132,"offroad",40)
                    try await tap(75,440,"selecao-offroad",39)
                    try await key("CLIMATE","climatizacao",49)
                    // The cabin is a read-only display, including the vent areas.
                    try await tap(392,218,"climatizacao-toque",49)
                    try await tap(75,440,"climatizacao-rodape",49)
                    try await wait("selecao-climatizacao",page:39)
                    try await tap(138,363,"estado-novamente",1)
                    try await tap(733,440,"ajustes-veiculo",6)
                    try await tap(178,95,"conducao",4)
                    try await tap(94,354,"conducao-eco",4)
                    try await tap(244,354,"conducao-comfort",4)
                    try await tap(550,354,"conducao-sport",4)
                    try await tap(603,31,"individual",5)
                    try await tap(739,31,"conducao-individual",4)
                    try await tap(745,32,"volta-conducao",6)
                    try await tap(744,32,"volta-estado",1)
                    try await tap(72,427,"selecao",39)
                    try await tap(153,248,"viagem",2)
                    try await tap(758,72,"abastecimento",2)
                    try await tap(758,72,"longo",2)
                    try await tap(71,430,"selecao2",39)
                    try await tap(138,76,"sport",3)
                    e.setSportCompact(true)
                    try await wait("sport-repouso",page:3)
                    e.setSportCompact(false)
                    try await wait("sport-expandido",page:3)
                    try await tap(753,67,"lap",15)
                    try await tap(45,67,"sport2",3)
                    try await key("MENU","menu-retorno",0)
                    try await tap(744,445,"menu2",9)
                    try await tap(312,132,"imagens",70)
                    try await tap(741,104,"imagem-girada",70)
                    try await tap(740,39,"imagem-original",70)
                    try await tap(547,439,"imagem-perfil",70)
                    try await tap(547,439,"imagem-traseira",70)
                    try await tap(547,439,"imagem-interior",70)
                    try await tap(736,432,"ajustes-imagens",76)
                    try await tap(738,29,"volta-imagens",70)
                    try await key("MENU","menu-galeria",0)
                    try await tap(748,450,"mais-galeria",9)
                    try await key("FACE","clima",18)
                    // Change only the existing Climatronic simulator, then verify
                    // the vehicle page follows the independent passenger zone.
                    try await key("FEET","clima-pes",18)
                    for _ in 1...6 { e.button("RIGHT_UP"); try await Task.sleep(for:.milliseconds(230)) }
                    try await wait("clima-zonas",page:18)
                    try await key("MENU","menu-clima",0)
                    try await tap(304,297,"veiculo-clima",3)
                    try await tap(72,439,"lista-clima",39)
                    try await key("CLIMATE","climatizacao-pes",49)
                    try await key("MENU","menu-vidro",0)
                    try await tap(742,447,"mais-vidro",9)
                    try await key("FACE","clima-vidro",18)
                    try await key("GLASS","clima-misto",18)
                    try await key("FEET","clima-parabrisa",18)
                    try await key("MENU","retorno-vidro",0)
                    try await key("CLIMATE","climatizacao-vidro",49)
                    try await key("SETUP","04-sistema",22)
                    try await tap(170,98,"tela",56)
                    try await tap(166,305,"gestos-off",56)
                    XCTAssertFalse(e.discoverGestures)
                    try await tap(166,305,"gestos-on",56)
                    XCTAssertTrue(e.discoverGestures)
                    try await tap(749,32,"volta-tela",22)
                    try await tap(221,166,"hora",64)
                    try await tap(746,35,"volta-hora",22)
                    try await tap(213,371,"unidades",24)
                    try await tap(749,31,"volta-unidades",22)
                    try await tap(766,447,"05-sistema-fim",22)
                    try await key("SOUND","13-som",54)
                    try await tap(238,169,"equalizador",28)
                    try await tap(747,29,"volta-equalizador",54)
                    try await tap(227,227,"balanco",47)
                    try await tap(747,29,"volta-balanco",54)
                    try await tap(240,98,"12-volume",55)
                    try await tap(630,165,"voz",77)
                    try await tap(743,262,"voz-mais",77)
                } else {
                    try await key("SETUP","04-sistema",22)
                    try await tap(750,386,"05-sistema-fim",22)
                    try await tap(750,130,"sistema-inicio",22)
                    try await tap(170,98,"13-som",54)
                    try await tap(240,98,"12-volume",55)
                    try await tap(630,165,"velocidade",63)
                    try await tap(743,262,"velocidade-mais",63)
                }
                try await tap(750,32,"volta-volume",55)
                try await tap(750,32,"volta-som",54)
                try await tap(750,32,"volta-sistema",22)
                try await key("PHONE","06-telefone",26)
                try await tap(746,440,"07-ajustes-telefone",52)
                try await tap(160,168,"08-bluetooth",31)
                try await tap(566,304,"09-busca",62)
                XCTAssertEqual(e.devicePage,.search)
                try await tap(747,28,"volta-bt",31)
                try await tap(152,304,"pareados",62)
                XCTAssertEqual(e.devicePage,.paired)
                try await tap(746,29,"volta-pareados",31)
                try await tap(747,32,"volta-telefone",52)
                try await key("APP","app",27)
                try await tap(71,441,"10-app-connect",29)
                try await tap(746,33,"volta-app",27)
                try await key("RADIO","fm",19)
                if e.jetta23 {
                    try await tap(164,433,"emissoras",69)
                    try await tap(142,173,"fm-selecionado",19)
                    try await tap(313,445,"manual",75)
                    try await tap(745,27,"voltar-manual",19)
                }
                try await tap(724,435,"11-ajustes-fm",53)
                try await tap(141,e.jetta23 ? 95 : 155,"som-fm",54)
                try await tap(745,25,"volta-fm",53)
                try await key("MEDIA","midia",25)
                e.tap(x:63,y:437)
                try await Task.sleep(for:.milliseconds(700))
                try await wait("01-fonte",page:25)
                try await tap(129,365,"aux",25)
                try await tap(178,443,"02-fontes",30)
                try await tap(96,e.jetta23 ? 369 : 228,"audio-bt",25)
                try await tap(747,439,"03-ajustes-midia",51)
                try await tap(154,e.jetta23 ? 235 : 168,"subpastas",51)
                try await tap(745,30,"volta-midia",25)
                try await tap(65,438,"fontes-bt",25)
                try await tap(110,e.jetta23 ? 301 : 245,"usb",25)
                if ProcessInfo.processInfo.environment["VS_UI22_MEDIA"] == "1" {
                    let url = dir.appendingPathComponent("Silencio.caf")
                    defer { try? FileManager.default.removeItem(at:url) }
                    let format = try XCTUnwrap(AVAudioFormat(standardFormatWithSampleRate:44100,channels:2))
                    let buffer = try XCTUnwrap(AVAudioPCMBuffer(pcmFormat:format,frameCapacity:44100))
                    buffer.frameLength = buffer.frameCapacity
                    for ch in 0..<2 { buffer.floatChannelData?[ch].update(repeating:0,count:44100) }
                    do {
                        let track = try AVAudioFile(forWriting:url,settings:format.settings)
                        for _ in 0..<32 { try track.write(from:buffer) }
                    }
                    XCTAssertEqual(e.jettaPlayback.source,0)
                    e.jettaPlayback.openLocalFiles([url])
                    XCTAssertTrue(e.jettaPlayback.playing,e.jettaPlayback.message)
                    // Wait for the guest to draw the enabled transport, not just
                    // the log entry that announced the media page.
                    let deadline = Date().addingTimeInterval(8)
                    var ready = false
                    while Date() < deadline {
                        await e.refresh()
                        let bytes = try Data(contentsOf:dir.appendingPathComponent("frame.ppm"))
                        let left = 15 + 3 * (800 * 355 + 134)
                        // The progress fill follows the selected accent, including blue.
                        if bytes.count >= left + 18 && stride(from:left,to:left+18,by:3).contains(where: { i in
                            let rgb = bytes[i..<(i+3)]
                            return (rgb.max() ?? 0) > 150 && (rgb.min() ?? 0) < 130
                        }) { ready = true; break }
                        try await Task.sleep(for:.milliseconds(200))
                    }
                    XCTAssertTrue(ready,"No playback progress received from the ARM guest")
                    try await wait("reproduzindo",page:25)
                    try await tap(430,437,"pausado",25)
                    XCTAssertFalse(e.jettaPlayback.playing)
                    try await tap(401,355,"barra",25)
                    XCTAssertEqual(e.jettaPlayback.position,16.16,accuracy:0.25)
                    try await tap(428,445,"retomar",25)
                    XCTAssertTrue(e.jettaPlayback.playing)
                    XCTAssertGreaterThan(e.jettaPlayback.position,16.2)
                    try await tap(189,437,"fila",45)
                    try await tap(e.jetta23 ? 744 : 39,e.jetta23 ? 31 : 71,"volta-da-fila",25)
                    try await tap(65,437,"fonte-tocando",25)
                    if e.jetta23 { XCTAssertTrue(e.pickerOpen) }
                    try await tap(119,363,"aux-ativo",25)
                    if e.jetta23 { XCTAssertFalse(e.pickerOpen) }
                    XCTAssertEqual(e.jettaPlayback.source,1)
                    XCTAssertFalse(e.jettaPlayback.playing)
                }
                return
            }
            if e.jetta21 && ProcessInfo.processInfo.environment["VS_SPORT21"] == "1" {
                try await tap(747,450,"page-two",9)
                try await tap(492,135,"sport",3)
                func rail(_ name: String, y: Int = 40) throws -> Data {
                    let data = try Data(contentsOf:out.appendingPathComponent(name + ".ppm"))
                    let start = "P6\n800 480\n255\n".utf8.count + y*800*3
                    return data.subdata(in:start..<(start+800*3))
                }
                if ProcessInfo.processInfo.environment["VS_SPORT_CLIP"] == "1" {
                    try await recordSportFrames(dir: dir, out: out)
                }
                let theme = Array(try rail("sport",y:393).prefix(3))
                XCTAssertNotEqual(theme,[88,88,88])
                for (step,name,level) in [(1,"vol-up",70),(-1,"vol-down",65),(0,"vol-mute",0),(0,"vol-back",65)] {
                    e.volume(step)
                    let frame = try await settledVolumeFrame(in:dir,level:level,theme:theme)
                    try frame.write(to:out.appendingPathComponent(name + ".ppm"),options:.atomic)
                    XCTAssertEqual(e.b8Page,3)
                    XCTAssertEqual(try rail(name,y:65),try rail("sport",y:65),"Title must be visible")
                    let row = try rail(name)
                    // The two end masks have partially transparent pixels.
                    for x in 2..<798 where abs(x - level*8) > 3 {
                        let expected: [UInt8] = x < level*8 ? theme : [88,88,88]
                        XCTAssertEqual(Array(row[(x*3)..<(x*3+3)]),expected,"\(name) x=\(x)")
                    }
                    XCTAssertNotEqual(Array(row.prefix(3)),[0,0,0])
                    XCTAssertNotEqual(Array(row.suffix(3)),[0,0,0])
                }
                try await Task.sleep(nanoseconds:3_200_000_000)
                try await wait("vol-dismiss",page:3)
                XCTAssertEqual(try rail("vol-dismiss").prefix(310*3), try rail("sport").prefix(310*3))
                let events = String(decoding:try Data(contentsOf:dir.appendingPathComponent("boot.log")),as:UTF8.self)
                let levels = events.components(separatedBy:"VST-B8: MIX ").dropFirst().compactMap {
                    Int($0.prefix(while: { $0.isNumber }))
                }
                XCTAssertEqual(Array(levels.suffix(4)),[70,65,0,65])
                try await tap(660,223,"sport-choice",37)
                try await tap(660,223,"sport-face",3)
                try await tap(765,334,"sport-next",3)
                try await tap(765,111,"sport-prev",3)
                try await tap(755,70,"sport-timer",15)
                try await tap(755,70,"sport-return",3)
                return
            }
            if ProcessInfo.processInfo.environment["VS_BOOT_ONLY"] == "1" {
                try await tap(747,450,"boot-second",9)
                try await tap(300,310,"boot-maintenance",23)
                try await tap(115,222,"boot-tires",23)
                return
            }
        }
        try await Task.sleep(nanoseconds:2_700_000_000)
        try await wait("menu-mib",page:0)
        let switched = await e.selectBrazilianPortuguese()
        XCTAssertTrue(switched)
        try await wait("menu-pt",page:0)
        if ui18 {
            try await tap(747,450,"page-two",9)
            try await tap(300,310,"maintenance",23)
            if ui19 { try await tap(115,222,"tires",23) }
            if e.jetta20 {
                try await tap(115,271,"brakes",23)
                try await tap(115,318,"battery",23)
                try await tap(115,365,"oil",23)
                e.button("PHONE")
                try await wait("phone",page:26)
                try await tap(395,230,"search",31)
                XCTAssertEqual(e.devicePage,.search)
                e.devicePage = nil
                try await tap(40,68,"back-phone",26)
                e.button("SETUP")
                try await wait("system",page:22)
                try await tap(260,304,"bluetooth",31)
                try await tap(370,175,"paired",31)
                XCTAssertEqual(e.devicePage,.paired)
                e.devicePage = nil
                try await tap(370,249,"history",31)
                XCTAssertEqual(e.devicePage,.recent)
                e.devicePage = nil
                try await tap(40,68,"back-system",22)
                e.button("MENU")
                try await wait("home20",page:0)
                try await tap(747,450,"more20",9)
                try await tap(695,131,"modes",4)
            }
            e.button("MENU")
            try await wait("main",page:0)
            try await tap(747,450,"page-two-again",9)
            try await tap(700,315,"settings18",22)
            if ui19 {
                e.scrollSettings(36)
                try await wait("settings-scroll",page:22)
            } else { try await tap(747,72,"settings-more",22) }
            try await tap(390,247,"climate",18)
            try await tap(ui19 ? 560 : 740,452,"sync",18)
            if ui19 {
                try await tap(44,30,"back-settings",22)
                e.scrollSettings(-36)
                try await wait("settings-top",page:22)
            }
            try await tap(87,450,"menu18",0)
            try await tap(304,309,"state",1)
            try await tap(65,433,"selection18",39)
            try await tap(190,239,"think-blue",41)
            if ProcessInfo.processInfo.environment["VS_BAR18"] == "1" { return }
            e.button("MENU")
            try await wait("main18",page:0)
        }
        if ui16 {
            try await tap(747,450,"menu2",9)
            try await tap(492,135,"sport",3)
            try await tap(660,223,"faces",37)
            try await tap(660,223,"sport-fine",3)
            XCTAssertNotEqual(try Data(contentsOf:out.appendingPathComponent("sport.ppm")),try Data(contentsOf:out.appendingPathComponent("sport-fine.ppm")))
            try await tap(725,433,"settings",22)
            try await tap(380,183,"units",24)
            try await tap(652,147,"kw",24)
            try await tap(652,236,"kgfm",24)
            try await tap(652,325,"miles",24)
            try await tap(561,437,"return-setup",22)
            if !ui19 {
                try await tap(747,72,"setup-more",22)
                try await tap(747,72,"setup-last",22)
                try await tap(747,72,"setup-first",22)
            }
            try await tap(311,240,"equalizer",28)
            try await tap(208,140,"bass-1",28)
            try await tap(513,421,"balance",47)
            try await tap(308,202,"balance-pad",47)
            try await tap(706,429,"volume",48)
            try await tap(224,312,"volume-low",48)
            try await tap(86,433,"home-2",0)
            try await tap(747,450,"second",9)
            try await tap(492,135,"sport-kw",3)
            for i in 0..<4 { try await tap(664,370,"metric-\(i)",3) }
            try await tap(405,430,"trip-miles",2)
            try await tap(80,433,"home-again",0)
            try await tap(691,133,"app-connect",27)
            try await tap(408,303,"carplay-info",35)
            for (key,target) in [("MEDIA",25),("PHONE",26),("SOUND",28),("SETUP",22),("APP",27),("POWER",34),("POWER",27),("RADIO",19),("MENU",0)] {
                e.button(key)
                try await wait("key-"+key+"-"+String(target),page:target)
            }
            try await tap(745,449,"other",9)
            try await tap(490,319,"widgets",16)
            try await tap(264,190,"map",11)
            try await tap(223,424,"destinations",32)
            try await tap(264,246,"map-2",11)
            e.button("MENU")
            try await wait("menu-again",page:0)
            try await tap(304,309,"car",1)
            try await tap(ui17 ? 65 : 224,433,"selection",39)
            try await tap(175,151,"offroad",40)
            try await tap(34,66,"selection2",39)
            try await tap(190,239,"eco",41)
            try await tap(30,62,"selection3",39)
            try await tap(ui17 ? 158 : 580,ui17 ? 367 : 332,"parkpilot",42)
            return
        }
        if ProcessInfo.processInfo.environment["VS_PARTS"] == "1" {
            try await tap(302,330,"ea-vehicle",1)
            try await tap(162,255,"ea-inspect",23)
            try await tap(494,219,"ea-amber",23)
            try await tap(494,219,"ea-green",23)
            try await tap(130,177,"ea-transmission",23)
            try await tap(130,222,"ea-wheels",23)
            try await tap(200,438,"ea-return",1)
            return
        }
        try await tap(735,450,"tema-atalhos",9)
        try await tap(104,315,"tema-cores",13)
        try await tap(445,34,"tema-paleta",13)
        try await tap(492,281,"tema-azul",13)
        try await tap(58,436,"tema-menu",0)
        try await tap(735,450,"tema-voltar",9)
        try await tap(104,315,"tema-ajustes",13)
        try await tap(445,34,"tema-opcoes",13)
        try await tap(169,109,"tema-colorido",13)
        try await tap(58,436,"tema-padrao",0)
        try await tap(736,450,"segunda",9)
        try await tap(310,330,"ajustes-painel",22)
        try await tap(144,146,"clima",18)
        try await tap(74,91,"temp",18)
        if ProcessInfo.processInfo.environment["VS_ART"] == "1" {
            try await tap(710,250,"dual",18)
            try await tap(700,330,"pes",18)
            try await tap(700,330,"vidro",18)
            try await tap(75,330,"off",18)
            try await tap(50,436,"menu",0)
            try await tap(743,448,"home2",9)
            try await tap(100,305,"cores",13)
            try await tap(170,340,"vermelho",13)
            try await tap(520,170,"fraco",13)
            try await tap(754,175,"forte",13)
            try await tap(470,242,"auto",13)
            try await tap(46,430,"volta",0)
            try await tap(302,330,"car",1)
            try await tap(163,328,"modes",4)
            var scenes=Set<Data>()
            for i in 0..<5 {
                try await tap(105+147*i,170,"scene-\(i)",4)
                let f=try Data(contentsOf:out.appendingPathComponent("scene-\(i).ppm"))
                scenes.insert(f.subdata(in:(800*80*3)..<(800*99*3)))
            }
            XCTAssertEqual(scenes.count,5)
            try await tap(660,330,"individual",5)
            return
        }
        try await tap(51,421,"clima-retorno",0)
        try await tap(739,451,"editor-menu",9)
        try await tap(319,301,"editor-ajustes",22)
        try await tap(109,239,"editor",21)
        try await tap(94,225,"turbo",21)
        try await tap(283,220,"oleo",21)
        try await tap(662,429,"pagina",20)
        try await tap(51,432,"paginas-retorno",0)
        if ProcessInfo.processInfo.environment["VS_B8_SHORT"] == "1" {
            try await tap(740,451,"pg2-pt",9)
            e.tap(x:706,y:319)
            try await wait("pt-confirmado",native:238)
            e.tap(x:330,y:99)
            try await wait("28-som",native:230)
            e.tap(x:330,y:235)
            try await wait("32-equalizador",native:247)
            let eq = try Data(contentsOf:out.appendingPathComponent("32-equalizador.ppm"))
            // The slider rail must be continuous across the old row boundary.
            let rail = [120,130,160,212,224].map { Int(eq[15+(800*$0+48)*3]) }
            XCTAssertLessThan((rail.max() ?? 255) - (rail.min() ?? 0),80)
            e.showB8Menu()
            try await wait("menu-retorno-pt",page:0)
            return
        }
        try await tap(735,454,"41-segunda-pagina",9)
        try await tap(107,309,"42-cores",13)
        try await tap(602,338,"43-roxo",13)
        try await tap(615,177,"44-brilho",13)
        try await tap(478,249,"45-automatico",13)
        try await tap(43,66,"46-volta",9)
        try await tap(304,325,"47-painel",22)
        try await tap(385,140,"47-inicializacao",14)
        try await tap(723,217,"abertura-normal",14)
        try await tap(723,217,"48-gti",14)
        try await tap(599,313,"49-gticheia",17)
        try await tap(399,213,"50-volta",14)
        try await tap(498,220,"normal",14)
        try await tap(498,220,"51-demo",14)
        try await tap(599,313,"52-abertura",17)
        try await tap(401,198,"fechar",14)
        try await tap(49,68,"voltar",9)
        try await tap(512,328,"53-home",16)
        try await tap(393,375,"54-reordenar",16)
        try await tap(590,127,"55-potencia",3)
        try await tap(756,73,"56-laptimer",15)
        try await tap(407,139,"57-contando",15)
        try await tap(532,201,"58-volta",15)
        try await tap(406,140,"59-pausado",15)
        try await tap(755,83,"60-volta-sport",3)
        try await tap(390,195,"61-temperatura",3)
        try await tap(390,195,"62-oleo",3)
        try await tap(48,427,"63-inicio",0)
        try await tap(302,330,"02-veiculo",1)
        try await tap(162,255,"componentes",23)
        try await tap(494,219,"motor-alerta",23)
        try await tap(494,219,"motor-ok",23)
        try await tap(130,177,"transmissao",23)
        try await tap(130,222,"rodas",23)
        try await tap(200,438,"retorno-veiculo",1)
        try await tap(163,328,"03-modos",4)
        try await tap(108,177,"04-eco",4)
        try await tap(250,177,"05-comfort",4)
        try await tap(382,177,"06-normal",4)
        try await tap(543,177,"07-sport",4)
        try await tap(650,315,"08-individual",5)
        try await tap(469,151,"09-motor",5)
        try await tap(390,431,"10-viagem",2)
        try await tap(646,305,"11-zerar",2)
        try await tap(556,423,"12-painel",3)
        try await tap(129,218,"13-alternar",3)
        try await tap(713,429,"14-ajustes",6)
        try await tap(270,199,"15-cor",13)
        try await tap(744,434,"ajustes-retorno",6)
        try await tap(240,344,"16-simulacao",8)
        try await tap(694,142,"17-acelerar",8)
        try await tap(694,227,"18-carga",8)
        try await tap(99,348,"19-pausa",8)
        try await tap(99,348,"20-retomar",8)
        try await tap(54,433,"21-inicio",0)
        try await tap(500,134,"37-carnet",10)
        try await tap(750,34,"home-net",0)
        try await tap(492,322,"38-navegacao",11)
        try await tap(56,432,"home-nav",0)
        try await tap(691,322,"39-transito",12)
        try await tap(56,432,"home-traffic",0)
        try await tap(739,452,"40-menu-2",9)
        try await tap(492,135,"22-atalho-sport",3)
        e.showB8Menu();try await wait("23-menu",page:0)
        for (idx,key,x,y,id) in [(24,"radio",95,131,249),(25,"media",291,132,82),(26,"phone",100,322,99),(27,"app",701,132,4),(28,"som",102,132,230),(29,"config",705,313,238)] {
            if idx >= 28 { try await tap(739,451,"pg2-"+key,9) }
            if idx==24 {
                try await tap(x,y,"fm-mib",19)
                e.tap(x:731,y:435)
            } else { e.tap(x:x,y:y) }
            try await wait("\(idx)-\(key)",native:id)
            e.showB8Menu();try await wait("menu-after-"+key,page:0)
        }
        func nativeTouch(_ x:Int, _ y:Int, _ name:String, _ id:Int) async throws {
            e.tap(x:x,y:y)
            try await wait(name,native:id)
        }
        try await tap(740,451,"pg2-setup",9)
        try await nativeTouch(706,319,"setup-br",238)
        try await nativeTouch(330,99,"som-br",230)
        try await nativeTouch(330,99,"30-volume",254)
        e.button("SETUP"); try await wait("retorno-volume",native:238)
        try await nativeTouch(330,99,"som-br2",230)
        try await nativeTouch(330,166,"31-balanco",246)
        e.button("SETUP"); try await wait("retorno-balanco",native:238)
        try await nativeTouch(330,99,"som-br3",230)
        try await nativeTouch(330,235,"32-equalizador",247)
        e.button("SETUP"); try await wait("retorno-eq",native:238)
        try await nativeTouch(330,166,"33-display",239)
        e.button("PHONE"); try await wait("retorno-phone",native:99)
        try await nativeTouch(750,450,"34-telefone",102)
        try await nativeTouch(330,166,"35-bluetooth",93)
        e.button("APP"); try await wait("retorno-app",native:4)
        try await nativeTouch(70,450,"36-app-info",3)
        e.showB8Menu(); try await wait("retorno-final",page:0)
        let raw = String(decoding:try Data(contentsOf:dir.appendingPathComponent("boot.log")),as:UTF8.self)
        let trips = raw.components(separatedBy:.newlines).filter { $0.contains("VST-B8: TRIP ") }
            .compactMap { Double($0.components(separatedBy:"TRIP ").last?.split(separator:" ").first.map(String.init) ?? "") }
        XCTAssertTrue(raw.contains("VST-B8: SPLASH 6 HUE 0"))
        XCTAssertTrue(raw.contains("VST-B8: LAP 1"))
        XCTAssertTrue(raw.contains("VST-B8: VISUAL 614601"))
        XCTAssertTrue(trips.contains { $0 > 0.001 && $0 < 5.0 })
        XCTAssertFalse(trips.contains { $0 > 5.0 })
        for mode in 0...4 { XCTAssertTrue(raw.contains("MODE \(mode) SPEED")) }
        XCTAssertTrue(raw.contains("SPEED 75 LOAD 45"))
        XCTAssertTrue(raw.contains("VST-B8: RESET"))
        XCTAssertTrue(e.running)
    }
}
