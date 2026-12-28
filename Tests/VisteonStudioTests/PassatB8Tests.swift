import XCTest
import SwiftUI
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
        if e.jetta21 { folder = "qemu21" }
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
            e.tap(x:x,y:y)
            try await wait(name,page:page)
        }
        try await wait("01-menu",page:0,maxTime:e.jetta20 ? 115 : 280)
        if e.jetta20 {
            XCTAssertEqual(initialDir,dir)
            let log = String(decoding:try Data(contentsOf:dir.appendingPathComponent("boot.log")), as:UTF8.self)
            let guest = e.jetta21 ? "JETTA21" : "JETTA20"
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
            print(e.jetta21 ? "UI21 MENU" : "UI20 MENU",Date().timeIntervalSince(e.bootStarted ?? Date()))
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
