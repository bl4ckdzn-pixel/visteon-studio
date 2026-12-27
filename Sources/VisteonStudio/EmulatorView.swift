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
    private let passatRelative = "variants/5532-passat-b8-UI14-JETTA-BR10-QEMU-APENAS.tar"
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

    var body: some View {
        VStack(spacing: 12) {
            HStack(spacing: 10) {
                Image(systemName: "cpu")
                Text("Emulador QEMU · firmware da central")
                    .font(.callout).foregroundStyle(.orange)
                Spacer()
                Button { showLightMIB = true } label: {
                    Label("MIB2 Studio", systemImage:"rectangle.on.rectangle")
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
                preset("MIB2 • B8 / Golf / Jetta", relative: passatRelative)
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
                    Text(ptFailed && engine.running ? "Volte ao MENU e tente novamente." : engine.running ? "MENU volta ao início. Toque em PT-BR para trocar o idioma dos novos menus. Leituras simuladas." : "Jetta MK6.5 · Cores da tela, Climatronic e páginas personalizadas. O QEMU abre o menu após iniciar.")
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
            if preferPassat && FileManager.default.fileExists(atPath: emulatorBase.appendingPathComponent(passatRelative).path) {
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
                              engine.firmwareTar.hasSuffix(passatRelative) ? engine.b8Page : nil, scale:scale) {
                        engine.tap(x:$0,y:$1)
                    }
                    .clipShape(RoundedRectangle(cornerRadius:8))
                    .allowsHitTesting(!engine.languageProgress)
                } else {
                    VStack(spacing: 8) {
                        Image(systemName: engine.running ? "hourglass" : "display").font(.system(size: 40)).foregroundStyle(.secondary)
                        Text(engine.running ? "Aguardando o primeiro frame…" : "Pressione Iniciar para bootar o firmware real.")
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
                ForEach(EmulatorEngine.buttons, id: \.self) { b in
                    Button(b.capitalized) {
                        showExecutiveMenu = false
                        vehicleMode = false
                        engine.button(b)
                    }
                        .buttonStyle(.bordered).controlSize(.small)
                        .disabled(engine.languageProgress || ((performanceActive || engine.b8Selected) && engine.vehiclePanelOpen))
                }
            }
            HStack(spacing: 10) {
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
        guard let page, (0...23).contains(page), page != 17 else { return nil }
        home = page == 0 || page == 9
    }
    var full: CGFloat { home ? 60 : 87 }
    var rest: CGFloat { home ? 44 : 52 }
}

private struct MIBScreen: View {
    let frame: CGImage
    let page: Int?
    let scale: CGFloat
    let tap: (Int, Int) -> Void
    @Environment(\.accessibilityReduceMotion) private var reduce
    @State private var compact = false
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
                let short = compact ? bar.rest : bar.full
                picture
                    .scaleEffect(x: 1, y: (480-short)/(480-bar.full), anchor: .top)
                    .frame(width:width,height:height).clipped()
                    .animation(reduce ? nil : .easeInOut(duration:0.23),value:compact)
                picture.offset(y:bar.home ? (bar.full-short)*0.5*scale : 0)
                    .frame(width:width,height:short * scale,alignment:.bottom)
                    .clipped()
                    .overlay(alignment:.top) {
                        if compact { Color.white.opacity(0.27).frame(height:max(1,scale)) }
                    }
                    .animation(reduce ? nil : .easeInOut(duration:0.23),value:compact)
            } else { picture }
        }
        .frame(width:width,height:height)
        .contentShape(.rect)
        .onContinuousHover { if case .active = $0, layout != nil { interact() } }
        .onTapGesture { loc in
            var y=loc.y/scale
            if let bar=layout, compact {
                if y < 480-bar.rest { y *= (480-bar.full)/(480-bar.rest) }
                else if bar.home { y -= (bar.full-bar.rest)/2 }
            }
            interact()
            tap(min(799,max(0,Int(loc.x/scale))),min(479,max(0,Int(y))))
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
