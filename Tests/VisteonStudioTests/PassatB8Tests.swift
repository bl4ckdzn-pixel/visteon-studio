import XCTest
import Foundation
@testable import VisteonStudio

final class PassatB8Tests: XCTestCase {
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
            .appendingPathComponent("variants/5532-passat-b8-UI14-JETTA-BR10-QEMU-APENAS.tar").path
        // Reproduce a slow launch (e.g. macOS file access dialog) without
        // changing the actual runner or granting any system permissions.
        let originalFork = e.forkDir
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
        let out = URL(fileURLWithPath:e.forkDir).deletingLastPathComponent().deletingLastPathComponent()
            .appendingPathComponent(ProcessInfo.processInfo.environment["VS_ART"] == "1" ? "docs/b8-lab/br11/guest" : delayed ? "docs/b8-lab/qemu10-delayed" : (ProcessInfo.processInfo.environment["VS_B8_SHORT"] == "1" ? "docs/b8-lab/qemu10-startup" : "docs/b8-lab/qemu14"))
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
        try await wait("01-menu",page:0,maxTime:280)
        try await Task.sleep(nanoseconds:2_700_000_000)
        try await wait("menu-mib",page:0)
        let switched = await e.selectBrazilianPortuguese()
        XCTAssertTrue(switched)
        try await wait("menu-pt",page:0)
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
        try await tap(498,220,"51-gabriel",14)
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
