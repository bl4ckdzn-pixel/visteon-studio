import SwiftUI
import StudioCore
import AppKit

/// Real-firmware emulator panel: boots the rcd330-fw QEMU fork with the local
/// firmware, shows the live 800×480 framebuffer and forwards touch, faceplate
/// buttons and the TUNE knob. This is emulation of the actual firmware —
/// distinct from the "Simulador" (SwiftUI). Customizable: Coding, Arquivos,
/// Vídeo and Controles.
struct EmulatorView: View {
    @State private var engine = EmulatorEngine()
    @StateObject private var appleWindow = CarPlayWindowPreview()
    @State private var wirelessLab = false
    @State private var showLightMIB = false
    @State private var ptFailed = false
    @AppStorage("emulator.passatB8") private var preferPassat = (StudioEdition.startsInMIB)
    private let passatRelative = "variants/5532-passat-b8-UI21-JETTA-BR10-QEMU-APENAS.tar"
    @State private var showConfig = false
    @State private var vehicleMode = false
    @State private var vehicleLab = VehicleLab()
    @State private var showExecutiveMenu = false
    @AppStorage("emulator.liveExecutiveLayout") private var liveExecutiveLayout = true
    @AppStorage("emulator.executiveB8") private var preferExecutive = false
    @AppStorage("emulator.guestVehicle") private var preferGuestVehicle = false
    @AppStorage("emulator.redesignNative") private var preferRedesign = false
    @AppStorage("emulator.performanceNative") private var preferPerformance = false
    private let performanceRelative = "variants/5532-performance-nativa-BR-QEMU-APENAS.tar"
    private var performanceActive: Bool {
        engine.firmwareTar == emulatorBase.appendingPathComponent(performanceRelative).path
    }
    private let redesignRelative = "variants/5532-redesign-nativo-QEMU-APENAS.tar"
    private let guestRelative = "variants/5532-executivo-veiculo-GUEST-QEMU-APENAS.tar"
    private let originalRelative = "firmware/std_plus_pss-6.5inch_5532_VW_PQ_ROW_LS.tar"
    private let executiveRelative = "variants/5532-executivo-b8-QEMU-APENAS.tar"
    private var executiveActive: Bool {
        engine.firmwareTar == emulatorBase.appendingPathComponent(executiveRelative).path
    }

    @State private var interactive = false
    @State private var compactBar = false
    var body: some View {
        VStack(spacing: 8) {
            Picker("Modo", selection: $interactive) {
                Text("Jetta UI17 · HTML interativo").tag(true)
                Text("Jetta UI21 · ARM / QEMU").tag(false)
            }.labelsHidden().pickerStyle(.segmented).frame(maxWidth:480).disabled(engine.running)
            if interactive {
                JettaInteractivePanel(directory: emulatorBase.deletingLastPathComponent().appendingPathComponent("dist"))
            } else {
                if engine.running { Text("Pare a emulação para trocar de modo.").font(.caption) }
                firmwarePanel
            }
        }
    }

    private var firmwarePanel: some View {
        VStack(spacing: 12) {
            HStack(spacing: 10) {
                Image(systemName: "cpu")
                Text(engine.jetta21 ? "Jetta UI21 · bancada ARM independente" : "Emulador QEMU · firmware da central")
                    .font(.callout).foregroundStyle(.orange)
                Spacer()
                Button { showLightMIB = true } label: {
                    Label("Prévia HTML", systemImage:"rectangle.on.rectangle")
                }
                 .help("Personalize a prévia independente. As opções visuais salvas serão aplicadas na próxima inicialização do QEMU.")
                Button { wirelessLab = true } label: {
                    Label("CarPlay", systemImage: "car.fill")
                }
                Button {
                    withAnimation { showConfig.toggle() }
                } label: { Label("Personalizar", systemImage: "slider.horizontal.3") }
            }

            HStack(spacing: 10) {
                preset("Jetta UI21 • ARM", relative: passatRelative)
                preset("Original", relative: originalRelative)
                preset("Executivo B8", relative: executiveRelative)
                preset("Redesign nativo", relative: redesignRelative)
                preset("Desempenho", relative: performanceRelative)
                Spacer()
                if executiveActive && engine.running && engine.guestUIVisible {
                    Toggle("Layout executivo", isOn: $liveExecutiveLayout)
                        .toggleStyle(.switch).controlSize(.small)
                        .help("Reorganiza a imagem real do QEMU, com os toques encaminhados ao firmware. Desligue para ver o HMI sem composição.")

                    Button {
                        showExecutiveMenu.toggle()
                    } label: {
                        Label(showExecutiveMenu ? "Abrir tela ao vivo" : "Menu Executivo", systemImage: showExecutiveMenu ? "display" : "square.grid.2x2")
                    }.buttonStyle(.borderedProminent)
                }
                if engine.running {
                    if engine.b8Selected {
                        Button("MENU") { engine.showB8Menu() }
                            .buttonStyle(.borderedProminent).disabled(!engine.guestUIVisible || engine.languageProgress)
                    }
                }
            }
            .padding(8).background(.quaternary, in: .rect(cornerRadius: 8))
            if engine.b8Selected {
                HStack(spacing: 12) {
                    if engine.running {
                        Button(engine.languageProgress ? "Mudando idioma…" : "Português (BR)") {
                            ptFailed = false
                            Task { ptFailed = !(await engine.selectBrazilianPortuguese()) }
                        }.controlSize(.small).disabled(engine.b8Page != 0 || engine.languageProgress)
                        .help("Na grade inicial, seleciona português nas configurações da central emulada.")
                    }
                    Text(ptFailed && engine.running ? "Volte ao MENU e tente novamente." : engine.running ? "MENU volta ao início. Em Ajustes, toque em Idioma para trocar a língua. Leituras simuladas." : "Jetta MK6.5 · Cores da tela, Climatronic e páginas personalizadas. O QEMU abre o menu após iniciar.")
                    .font(.caption).foregroundStyle(.secondary).frame(maxWidth: .infinity, alignment: .leading)
                }
            }
            if performanceActive {
                HStack(spacing: 12) {
                    Label("Rádio › Veículo", systemImage: "gauge.with.dots.needle.67percent")
                        .font(.callout.weight(.medium))
                    Text("Turbo, óleo, consumo e modos de condução com dados simulados.")
                        .font(.caption).foregroundStyle(.secondary)
                    Spacer()
                    if engine.guestUIVisible && engine.currentPage == 249 {
                        Button(engine.vehiclePanelOpen ? "Voltar ao rádio" : "Abrir veículo") {
                            if engine.vehiclePanelOpen { engine.tap(x: 733, y: 30) }
                            else { engine.tap(x: 510, y: 440) }
                        }.buttonStyle(.borderedProminent)
                    }
                }
            }
            if executiveActive {
                Text("Tema nativo + layout interativo do Studio sobre os frames reais do QEMU. Não modifica o layout interno do HMI; todas as ações vão para o firmware. Somente emulação.")
                    .font(.caption).foregroundStyle(.secondary).frame(maxWidth: .infinity, alignment: .leading)
            }
            if engine.firmwareTar == emulatorBase.appendingPathComponent(redesignRelative).path {
                Text("Recursos OVG redesenhados + pictogramas de referência, renderizados pelo firmware e extensão ARM. Somente QEMU; menus originais preservam funções e toque.")
                    .font(.caption).foregroundStyle(.secondary).frame(maxWidth: .infinity, alignment: .leading)
            }
            if engine.firmwareTar == emulatorBase.appendingPathComponent(guestRelative).path || engine.firmwareTar == emulatorBase.appendingPathComponent(redesignRelative).path {
                Text("Extensão ARM no firmware emulado. Abra Rádio e toque VEICULO no rodapé (interface em inglês). Desempenho, consumo e perfis de demonstração; dados simulados, sem comandos ao carro.")
                    .font(.caption).foregroundStyle(.secondary).frame(maxWidth: .infinity, alignment: .leading)
            }
            if showConfig { ScrollView { config }.frame(maxHeight: 340) }

            if let frame = appleWindow.image {
                VStack(spacing:6) {
                    HStack {
                        Text("CarPlay Simulator · USB no Mac").font(.headline)
                        Spacer()
                        Button("Controlar no Device Hub") { activateHub() }
                        Button("Voltar à central") { appleWindow.stop() }
                    }
                    Image(decorative:frame,scale:1)
                        .resizable().scaledToFit().frame(maxWidth:.infinity,maxHeight:.infinity).background(.black)
                    Text("Prévia ao vivo da janela da Apple. Use o Device Hub para controlar.").font(.caption)
                }
            } else {
                if appleWindow.choosing {
                    HStack {
                        Text("Escolha CarPlay Simulator no seletor do macOS.")
                        Button("Cancelar") { appleWindow.stop() }
                    }
                }
                if let issue = appleWindow.issue { Text(issue).foregroundStyle(.orange).font(.caption) }
                screen
            }

            if engine.running && appleWindow.image == nil { controls }
            if let warning = engine.inputWarning {
                Label(warning, systemImage: "exclamationmark.triangle").font(.caption).foregroundStyle(.orange)
            }

            HStack(spacing: 12) {
                if engine.running {
                    Button(role: .destructive) { engine.stop() } label: { Label("Parar", systemImage: "stop.fill") }
                    Button { Task { await engine.refresh() } } label: { Label("Atualizar frame", systemImage: "camera") }
                } else {
                    Button {
                        showExecutiveMenu = false
                        vehicleMode = false
                        ptFailed = false
                        engine.start()
                    } label: { Label("Iniciar emulação", systemImage: "play.fill") }
                        .buttonStyle(.borderedProminent)
                }
                Spacer()
                if let url = engine.logFile {
                    Button { NSWorkspace.shared.activateFileViewerSelecting([url]) } label: {
                        Label("Ver log", systemImage: "doc.text")
                    }
                    .help(url.path)
                }
                Text(engine.log).font(.footnote).foregroundStyle(.secondary).lineLimit(2)
                    .help(engine.log)
            }
        }
        .padding(20)
        .onAppear {
            if preferPassat || StudioEdition.name == "Visteon Studio MIB2" {
                engine.firmwareTar = emulatorBase.appendingPathComponent(passatRelative).path
            } else if preferPerformance && FileManager.default.fileExists(atPath: emulatorBase.appendingPathComponent(performanceRelative).path) {
                engine.firmwareTar = emulatorBase.appendingPathComponent(performanceRelative).path
            } else if preferRedesign && FileManager.default.fileExists(atPath: emulatorBase.appendingPathComponent(redesignRelative).path) {
                engine.firmwareTar = emulatorBase.appendingPathComponent(redesignRelative).path
            } else if preferGuestVehicle && FileManager.default.fileExists(atPath: emulatorBase.appendingPathComponent(guestRelative).path) {
                engine.firmwareTar = emulatorBase.appendingPathComponent(guestRelative).path
            } else if preferExecutive && FileManager.default.fileExists(atPath: emulatorBase.appendingPathComponent(executiveRelative).path) {
                engine.firmwareTar = emulatorBase.appendingPathComponent(executiveRelative).path
            }
        }
        .sheet(isPresented: $showLightMIB) {
            LightweightMIB(directory: emulatorBase.deletingLastPathComponent().appendingPathComponent("dist"))
        }
        .sheet(isPresented: $wirelessLab) {
            CarPlayLabView(base: emulatorBase) {
                wirelessLab = false
                Task { @MainActor in
                    try? await Task.sleep(nanoseconds:350_000_000)
                    if !Task.isCancelled {appleWindow.select()}
                }
            }
        }
        .onDisappear { appleWindow.stop();engine.stop() }
        .onReceive(NotificationCenter.default.publisher(for: NSApplication.willTerminateNotification)) { _ in
            engine.stop()
        }
    }

    private func activateHub() {
        if let app = NSWorkspace.shared.urlForApplication(withBundleIdentifier:"com.apple.dt.Devices") {
            NSWorkspace.shared.open(app)
        }
    }

    // MARK: Live screen
    private var screen: some View {
        GeometryReader { geo in
            let scale = engine.fillScreen && !engine.firmwareTar.hasSuffix(passatRelative)
                ? max(geo.size.width / 800, geo.size.height / 480)
                : min(geo.size.width / 800, geo.size.height / 480)
            let w = 800 * scale, h = 480 * scale
            ZStack {
                RoundedRectangle(cornerRadius: 10).fill(.black)
                if engine.running && !engine.guestUIVisible {
                    VStack(spacing: 14) {
                        ProgressView().controlSize(.regular)
                        Text("Iniciando a multimídia").font(.headline).foregroundStyle(.white)
                        Text(engine.bootStage).font(.callout).foregroundStyle(.secondary)
                        if let start = engine.bootStarted {
                            Text(start, style: .timer).monospacedDigit().foregroundStyle(.white)
                        }
                    }.environment(\.colorScheme, .dark)
                } else if engine.guestUIVisible, executiveActive, showExecutiveMenu {
                    ExecutiveEmulatorLauncher { key in
                        showExecutiveMenu = false
                        vehicleMode = false
                        engine.button(key)
                    } onClose: {
                        showExecutiveMenu = false
                    }
                    .frame(width: 800, height: 480)
                    .scaleEffect(scale)
                    .frame(width: w, height: h)
                    .clipShape(RoundedRectangle(cornerRadius: 8))
                } else if let img = engine.frame, executiveActive, liveExecutiveLayout, engine.guestUIVisible {
                    ExecutiveLiveMenu(image: img, page: engine.currentPage, vehicleMode: $vehicleMode, lab: $vehicleLab, onTouch: { x, y in
                        engine.tap(x: x, y: y)
                    }, onButton: { key in
                        engine.button(key)
                    })
                    .scaleEffect(scale)
                    .frame(width: w, height: h)
                    .clipShape(RoundedRectangle(cornerRadius: 8))
                } else if let img = engine.frame {
                    MIBScreen(frame:img, page:engine.vehiclePanelOpen && !engine.languageProgress &&
                              engine.firmwareTar.hasSuffix(passatRelative) ? engine.b8Page : nil, scale:scale, compact:$compactBar, scroll:engine.scrollSettings) {
                        engine.tap(x:$0,y:$1)
                    }
                    .clipShape(RoundedRectangle(cornerRadius:8))
                    .allowsHitTesting(!engine.languageProgress)
                    if engine.jetta20, engine.b8Page == 31, let request = engine.devicePage {
                        JettaDevices(page: request, emulator: emulatorBase) { engine.devicePage = nil }
                            .id(request).scaleEffect(scale)
                            .frame(width: w, height: 351 * scale).offset(y: -22.5 * scale)
                    }
                    if engine.jetta16 && engine.vehiclePanelOpen && (engine.b8Page == 25 || engine.b8Page == 45) {
                        JettaLocalAudio(playback:engine.jettaPlayback,compact:compactBar,queue:engine.b8Page == 45) {
                            engine.button("MEDIA")
                        }.frame(width:800,height:480).foregroundStyle(.white)
                         .scaleEffect(scale).frame(width:w,height:h).clipped()
                    }
                } else {
                    VStack(spacing: 8) {
                        Image(systemName: engine.running ? "hourglass" : "display").font(.system(size: 40)).foregroundStyle(.secondary)
                        Text(engine.running ? "Aguardando o primeiro frame…" : "Pressione Iniciar para executar a variante selecionada.")
                            .foregroundStyle(.secondary)
                    }
                }
            }
            .frame(width: geo.size.width, height: geo.size.height)
            .clipped()
        }
        .frame(minHeight: 340)
    }

    // MARK: Controles
    private var controls: some View {
        VStack(spacing: 8) {
            HStack(spacing: 8) {
                ForEach(engine.jetta16 ? Array(EmulatorEngine.jettaKeys.prefix(8)) : EmulatorEngine.buttons, id: \.self) { b in
                    Button(b.capitalized) {
                        showExecutiveMenu = false
                        vehicleMode = false
                        engine.button(b)
                    }
                        .buttonStyle(.bordered).controlSize(.small)
                        .disabled(engine.languageProgress || (engine.jetta16 ? !engine.vehiclePanelOpen : ((performanceActive || engine.b8Selected) && engine.vehiclePanelOpen)))
                }
            }
            HStack(spacing: 10) {
                if engine.jetta21 {
                    Text("Volume").font(.caption).foregroundStyle(.secondary)
                    Button { engine.volume(-1) } label: { Image(systemName: "minus") }
                        .controlSize(.small).help("Diminuir o volume da mídia")
                    Button("Mudo") { engine.volume(0) }.controlSize(.small).help("Silenciar ou restaurar")
                    Button { engine.volume(1) } label: { Image(systemName: "plus") }
                        .controlSize(.small).help("Aumentar o volume da mídia")
                    Divider().frame(height: 14)
                }
                Text("Knob TUNE").font(.caption).foregroundStyle(.secondary)
                Button { engine.knob(-1) } label: { Image(systemName: "minus") }.controlSize(.small)
                Button { engine.knob(1) } label: { Image(systemName: "plus") }.controlSize(.small)
            }
        }
        .padding(8)
        .background(.quaternary, in: .rect(cornerRadius: 8))
    }

    // MARK: Personalizar
    private var config: some View {
        VStack(alignment: .leading, spacing: 12) {
            group("Versões de teste") {
                HStack {
                    preset("5532 de laboratório", relative: originalRelative)
                    preset("Executivo B8", relative: executiveRelative)
                    preset("Veículo nativo", relative: guestRelative)
                    preset("Redesign nativo", relative: redesignRelative)
                    preset("5532 + RDS", relative: "variants/5532-rds-emulador-apenas.tar")
                    preset("5532 + mídia/RDS", relative: "variants/5532-mods-emulador-apenas.tar")
                    Button("USB de teste") {
                        engine.usbImage = emulatorBase.appendingPathComponent("media/usb-test.img").path
                    }.disabled(engine.running || !FileManager.default.fileExists(atPath: emulatorBase.appendingPathComponent("media/usb-test.img").path))
                }
                preset("Desempenho · painel em português", relative: performanceRelative)
                Text("Executivo B8: tema de laboratório com recursos gráficos nativos. RDS passou no boot e mídia USB; mídia/RDS falhou no teste USB. Variantes exclusivamente para QEMU.")
                    .font(.caption2).foregroundStyle(.secondary)
                Text("CarPlay sem fio: não ativo. O Redux mira 5614/187B e requer hardware Wi-Fi compatível; não foi aplicado ao 5532.")
                    .font(.caption2).foregroundStyle(.orange)
            }
            group("Coding") {
                HStack {
                    pick("Plataforma", $engine.platform, ["PQ", "MQB"])
                    pick("Marca", $engine.brand, ["VW", "Skoda", "SEAT", "Audi"])
                    pick("CAN", $engine.canSpeed, ["HS", "LS"])
                }
                HStack {
                    Text("Coding hex").frame(width: 130, alignment: .leading).foregroundStyle(.secondary)
                    TextField("0E000440040013", text: $engine.codingHex)
                        .textFieldStyle(.roundedBorder).font(.system(.caption, design: .monospaced))
                        .disabled(!engine.codingFileOverride.isEmpty)
                }
                Text("7 bytes. byte[6]=0x13 → VW370 (Golf/Jetta). Vazio o arquivo abaixo para usar estes campos.")
                    .font(.caption2).foregroundStyle(.tertiary)
            }
            group("Arquivos") {
                fileRow("Firmware (.tar)", $engine.firmwareTar, directory: false)
                fileRow("VIP (.bin/.tar)", $engine.vipImage, directory: false)
                fileRow("Rootfs original", $engine.baseRootfs, directory: true)
                Text("Opcional: pasta do sistema de arquivos original da sua central, com Qt 4.7.4. Sem ela, o QEMU usa dependências de substituição.")
                    .font(.caption2).foregroundStyle(.tertiary)
                fileRow("Coding (.json)", $engine.codingFileOverride, directory: false)
                fileRow("Pasta rcd330-fw", $engine.forkDir, directory: true)
                fileRow("USB virtual (.img)", $engine.usbImage, directory: false)
                fileRow("SD virtual (.img)", $engine.sdImage, directory: false)
                Text("Imagens de disco locais; o emulador cria cópias temporárias para não alterar os arquivos de origem.")
                    .font(.caption2).foregroundStyle(.tertiary)
            }
            group("Vídeo") {
                HStack {
                    Text("Atualização").frame(width: 130, alignment: .leading).foregroundStyle(.secondary)
                    Slider(value: $engine.refreshSeconds, in: 0.3...4.0)
                    Text(String(format: "%.1fs", engine.refreshSeconds)).font(.caption.monospaced()).frame(width: 40)
                }
                if engine.firmwareTar.hasSuffix(passatRelative) {
                    Text("MIB2 · 800 × 480 · Proporção original 5∶3").font(.caption)
                    if engine.jetta20 {
                        Toggle("Simular pressão dos pneus (PSI)", isOn: $engine.demoTires)
                            .disabled(engine.running)
                            .help("Ative antes de iniciar para ver quatro valores fictícios em Manutenção › Pneus.")
                    }
                } else {
                    Toggle("Preencher a área (em vez de ajustar com bordas)", isOn: $engine.fillScreen)
                        .font(.caption)
                }
            }
            group("Antifurto") {
                Toggle("Pular SAFE — estado de fábrica não armado (só no emulador)", isOn: $engine.skipSafe)
                    .font(.caption)
                Text("Usa o SAFECODE 0 embutido no VIP do QEMU. Não altera firmware nem a central física; aplique antes de Iniciar.")
                    .font(.caption2).foregroundStyle(.tertiary)
            }
        }
        .font(.caption)
        .padding(12)
        .background(.quaternary, in: .rect(cornerRadius: 8))
    }

    private var emulatorBase: URL { URL(fileURLWithPath: engine.forkDir).deletingLastPathComponent() }
    private func preset(_ title: String, relative: String) -> some View {
        let path = emulatorBase.appendingPathComponent(relative).path
        return Button {
            engine.firmwareTar = path
            showExecutiveMenu = relative == executiveRelative
            preferExecutive = relative == executiveRelative
            preferGuestVehicle = relative == guestRelative
            preferRedesign = relative == redesignRelative
            preferPassat = relative == passatRelative
            preferPerformance = relative == performanceRelative
        } label: {
            Label(title, systemImage: engine.firmwareTar == path ? "checkmark.circle.fill" : "shippingbox")
        }
        .disabled(engine.running || !FileManager.default.fileExists(atPath: path))
    }

    // MARK: Builders
    private func group(_ title: String, @ViewBuilder _ content: () -> some View) -> some View {
        VStack(alignment: .leading, spacing: 6) {
            Text(title).font(.caption.weight(.semibold)).foregroundStyle(.secondary)
            content()
        }
    }

    private func pick(_ label: String, _ bind: Binding<String>, _ options: [String]) -> some View {
        HStack(spacing: 4) {
            Text(label).foregroundStyle(.secondary)
            Picker("", selection: bind) { ForEach(options, id: \.self) { Text($0).tag($0) } }
                .labelsHidden().fixedSize()
        }
    }

    private func fileRow(_ label: String, _ bind: Binding<String>, directory: Bool) -> some View {
        HStack {
            Text(label).frame(width: 130, alignment: .leading).foregroundStyle(.secondary)
            TextField("", text: bind).textFieldStyle(.roundedBorder).font(.system(.caption, design: .monospaced))
            #if canImport(AppKit)
            Button("Escolher…") { engine.pickPath(directory: directory) { bind.wrappedValue = $0 } }
                .controlSize(.small)
            #endif
        }
    }
}

// A display-only idle strip for the virtual MIB2. Keep the original screen,
// 800x480 touch grid and firmware's saved image in sync at every scale.
struct MIBBarLayout {
    static let delay: TimeInterval = 3
    let home: Bool
    init?(page: Int?) {
        // Palette, opening, standby, readings and ParkPilot have no navigation dock.
        guard let page, (0...49).contains(page), ![13,17,34,36,42].contains(page) else { return nil }
        home = page == 0 || page == 9
    }
    var full: CGFloat { home ? 60 : 87 }
    var rest: CGFloat { home ? 44 : 64 }
    var cut: CGFloat { 480 - full }
    var travel: CGFloat { full - rest }
    func hit(_ y: CGFloat) -> CGFloat? {
        if y < cut { return y }
        guard y >= cut + travel else { return nil }
        return home ? y - travel / 2 : y
    }
}

/// A vertical drag and a wheel event both send relative movement to the guest.
/// Keep ordinary taps on the existing 800 x 480 coordinate path.
private struct SettingsScroll: NSViewRepresentable {
    let scroll: (Int) -> Void
    let tap: (Int,Int) -> Void
    func makeNSView(context:Context) -> Surface { Surface() }
    func updateNSView(_ view:Surface,context:Context) {
        view.moveList = scroll
        view.selectRow = tap
    }
    final class Surface: NSView {
        override var isFlipped: Bool { true }
        var moveList: ((Int)->Void)?
        var selectRow: ((Int,Int)->Void)?
        private var down = CGPoint.zero
        private var dragging = false
        private var pending: CGFloat = 0
        private var flush: Task<Void,Never>?
        private var scale: CGFloat { max(bounds.width/800,0.01) }
        private func enqueue(_ pixels:CGFloat) {
            pending += pixels
            guard flush == nil else { return }
            flush = Task { [weak self] in
                defer { self?.flush = nil }
                while let self, self.window != nil {
                    try? await Task.sleep(for:.milliseconds(105))
                    guard self.window != nil, abs(self.pending)>=4 else { break }
                    let steps = max(-39,min(39,Int((self.pending/8).rounded())))
                    self.pending -= CGFloat(steps*8)
                    self.moveList?(steps)
                }
            }
        }
        override func scrollWheel(with e:NSEvent) {
            enqueue(-e.scrollingDeltaY * (e.hasPreciseScrollingDeltas ? 1/scale : 58))
        }
        override func mouseDown(with e:NSEvent) {
            down = convert(e.locationInWindow,from:nil)
            dragging = false
        }
        override func mouseDragged(with e:NSEvent) {
            let pos = convert(e.locationInWindow,from:nil)
            guard dragging || abs(down.y-pos.y)>4 else { return }
            dragging = true
            enqueue((down.y-pos.y)/scale)
            down = pos
        }
        override func mouseUp(with e:NSEvent) {
            let pos = convert(e.locationInWindow,from:nil)
            if !dragging && bounds.contains(pos) && abs(pending)<4 {
                selectRow?(Int(pos.x/scale),104+Int(pos.y/scale))
            }
        }
    }
}

enum MIBSwipe {
    static func target(page: Int?, x: CGFloat, y: CGFloat, dx: CGFloat, dy: CGFloat) -> (Int,Int)? {
        guard (0..<800).contains(x), y >= 42, y < 393 else { return nil }
        if page == 3, abs(dy) >= 48, abs(dy) > 1.4 * abs(dx), y >= 106 {
            return (min(799,Int(x)),dy < 0 ? 108 : 375)
        }
        guard abs(dx) >= 68, abs(dx) > 1.4 * abs(dy) else { return nil }
        switch (page, dx < 0) {
        case (0, true): return (747,450)
        case (9, false): return (40,450)
        case (2, let forward): return (forward ? 750 : 45,72)
        default: return nil
        }
    }
}

struct MIBScreen: View {
    let frame: CGImage
    let page: Int?
    let scale: CGFloat
    @Binding var compact: Bool
    var scroll: ((Int) -> Void)? = nil
    let tap: (Int, Int) -> Void
    @Environment(\.accessibilityReduceMotion) private var reduce
    // A single, non-spring transition in the desktop compositor. This is
    // a preview timing only. Never change timing tables in an OEM image.
    private var panelMotion: Animation? { reduce ? nil : .easeInOut(duration: 0.30) }
    @State private var lastInput: TimeInterval = 0
    private func interact() {
        lastInput = ProcessInfo.processInfo.systemUptime
        compact = false
    }
    var body: some View {
        let layout = MIBBarLayout(page:page)
        let width = 800 * scale
        let height = 480 * scale
        let picture = Image(decorative:frame,scale:1)
            .resizable().interpolation(.high).frame(width:width,height:height)
        ZStack(alignment:.bottom) {
            if let bar = layout {
                let delta = compact ? bar.travel : 0
                ZStack(alignment:.top) {
                    // Only the vehicle has a continuous floor. Other screens can
                    // end in text, a map or separators that must never stretch.
                    if page == 1, let floor = frame.cropping(to:CGRect(x:0,y:bar.cut-1,width:800,height:1)) {
                        Image(decorative:floor,scale:1).resizable().interpolation(.none)
                            .frame(width:width,height:(bar.travel+2)*scale)
                            .offset(y:(bar.cut-1)*scale)
                    } else {
                        (bar.home ? Color.black : Color(red:0.024,green:0.028,blue:0.04))
                            .frame(width:width,height:height)
                    }
                    if bar.home {
                        ZStack {
                            picture.frame(width:width,height:bar.cut*scale,alignment:.top)
                                .clipped().id(page)
                                .transition(.move(edge:page == 9 ? .trailing : .leading))
                        }
                        .clipped()
                        .animation(panelMotion,value:page)
                    } else {
                        picture.frame(width:width,height:bar.cut*scale,alignment:.top).clipped()
                    }
                    let inset: CGFloat = compact && !bar.home ? 10 : 0
                    let margin: CGFloat = compact && !bar.home ? 6 : 0
                    ZStack(alignment:.top) {
                        Color(red:0.024,green:0.028,blue:0.04)
                        picture.offset(y:bar.home ? delta*scale/2 : 0)
                            .frame(width:width,height:(bar.full-delta-inset-margin)*scale,alignment:.bottom)
                            .clipped().offset(y:inset*scale)
                        if !bar.home, let edge = frame.cropping(to:CGRect(x:0,y:bar.cut,width:800,height:1)) {
                            Image(decorative:edge,scale:1).resizable()
                                .frame(width:width,height:scale)
                        }
                    }
                    .frame(width:width,height:(bar.full-delta)*scale)
                    .clipped().offset(y:(bar.cut+delta)*scale)
                }
                .frame(width:width,height:height,alignment:.top)
                .clipped()
                .animation(panelMotion,value:compact)
            } else { picture }
        }
        .frame(width:width,height:height)
        .contentShape(.rect)
        .onContinuousHover { if case .active = $0, layout != nil { interact() } }
        .simultaneousGesture(DragGesture(minimumDistance: 16).onEnded { gesture in
            guard let target = MIBSwipe.target(page: page,
                x: gesture.startLocation.x/scale, y: gesture.startLocation.y/scale,
                dx: gesture.translation.width/scale, dy: gesture.translation.height/scale) else { return }
            interact()
            tap(target.0, target.1)
        })
        .onTapGesture { loc in
            var y=loc.y/scale
            if let bar=layout, compact {
                guard let mapped = bar.hit(y) else { interact(); return }
                y = mapped
            }
            interact()
            tap(min(799,max(0,Int(loc.x/scale))),min(479,max(0,Int(y))))
        }
        .overlay(alignment:.top) {
            if page == 22, let scroll {
                SettingsScroll(scroll:{ interact(); scroll($0) },tap:{ interact(); tap($0,$1) })
                    .frame(width:width,height:289*scale)
                    .offset(y:104*scale)
            }
        }
        .task(id:page) {
            interact()
            guard layout != nil else { return }
            while !Task.isCancelled {
                let left = MIBBarLayout.delay - (ProcessInfo.processInfo.systemUptime-lastInput)
                if left<=0 { compact = true }
                do { try await Task.sleep(for:.seconds(left>0 ? left : MIBBarLayout.delay)) }
                catch { return }
            }
        }
    }
}

/// Only the Mac knows local track names and playback time. Never forward paths to QEMU.
private struct JettaLocalAudio: View {
    let playback: JettaPlayback
    let compact: Bool
    let queue: Bool
    let showMedia: () -> Void
    private func stamp(_ seconds:Double) -> String {
        String(format:"%d:%02d",Int(seconds)/60,Int(seconds)%60)
    }
    var body: some View {
        if queue && !playback.files.isEmpty {
            ScrollView {
                VStack(spacing:0) {
                    ForEach(playback.files.indices,id: \.self) { i in
                        Button {
                            playback.select(i)
                            showMedia()
                        } label: {
                            Text(playback.files[i].lastPathComponent).lineLimit(1)
                                .font(.system(size:22)).padding(.horizontal,20)
                                .frame(maxWidth:.infinity,minHeight:55,alignment:.leading)
                                .background(i==playback.index ? Color.blue.opacity(0.36) : Color(white:0.09))
                        }.buttonStyle(.plain)
                        Divider()
                    }
                }
            }.frame(width:764,height:278).background(Color.black).position(x:400,y:251)
        } else if let title=playback.track, !queue {
            TimelineView(.periodic(from:.now,by:0.5)) { _ in
                let pos=playback.position
                let dur=playback.duration
                ZStack(alignment:.topLeading) {
                    Text(playback.message.isEmpty ? title : playback.message)
                        .lineLimit(1).truncationMode(.middle).font(.system(size:27))
                        .frame(width:498,height:56).background(Color(white:0.055)).position(x:278,y:160)
                    Text(playback.playing ? "Pausar" : "Reproduzir").font(.system(size:17))
                        .frame(width:112,height:27).background(Color(white:0.055)).position(x:514,y:418).opacity(compact ? 0 : 1)
                    HStack(spacing:9) {
                        Text(stamp(pos)).frame(width:68)
                        ProgressView(value:min(1,pos/max(0.001,dur))).tint(.blue).frame(width:466)
                        Text(stamp(dur)).frame(width:68)
                    }.font(.system(size:19)).frame(width:625,height:46).background(Color.black).position(x:475,y:348)
                }.frame(width:800,height:480)
            }.allowsHitTesting(false)
        }
    }
}
