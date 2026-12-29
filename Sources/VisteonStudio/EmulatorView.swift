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
    private let armRelative = "variants/5532-ARM23-guest-QEMU-APENAS.tar"
    private let vmfRelative = "variants/5532-VMF-UI23-QEMU-APENAS.tar"
    private let passatRelative = "variants/5532-passat-b8-r1-UI23-JETTA-BR10-QEMU-APENAS.tar"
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
                Text("MIB2.5 Discover Pro · ARM / QEMU").tag(false)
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
                Text(engine.arm23 ? "UI23 no ARM · bancada QEMU" : engine.vmf23 ? "UI23 + 5532 · bancada QEMU" : engine.jetta23 ? "Discover Pro · UI23.1 · simulação ARM" : engine.jetta22 ? "Jetta UI22 · bancada ARM independente" : "Emulador QEMU · firmware da central")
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
                preset("Discover Pro • UI23.1", relative: passatRelative)
                if FileManager.default.fileExists(atPath: emulatorBase.appendingPathComponent(armRelative).path) {
                    preset("5532 · UI23 no ARM", relative: armRelative)
                }
                if FileManager.default.fileExists(atPath: emulatorBase.appendingPathComponent(vmfRelative).path) {
                    preset("UI23 + 5532", relative: vmfRelative)
                }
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
            if engine.arm23 {
                Text("Visor e toque no ARM emulado. No FM de teste, aguarde a abertura da UI23. A ré volta à tela original, sem fonte de vídeo.")
                    .font(.caption).foregroundStyle(.secondary).frame(maxWidth: .infinity, alignment: .leading)
            } else if engine.vmf23 {
                Text("Abra o rádio FM para acessar a UI23. O ParkPilot original tem prioridade durante a manobra. O emulador repete os mesmos valores nos sensores dianteiros e traseiros.")
                    .font(.caption).foregroundStyle(.secondary).frame(maxWidth: .infinity, alignment: .leading)
            }
            if engine.b8Selected {
                HStack(spacing: 12) {
                    if engine.running {
                        Button(engine.languageProgress ? "Mudando idioma…" : "Português (BR)") {
                            ptFailed = false
                            Task { ptFailed = !(await engine.selectBrazilianPortuguese()) }
                        }.controlSize(.small).disabled(engine.b8Page != 0 || engine.languageProgress)
                        .help("Na grade inicial, seleciona português nas configurações da central emulada.")
                    }
                    Text(ptFailed && engine.running ? "Volte ao MENU e tente novamente." : engine.running ? "HOME abre o mapa. Segure um painel para personalizar. MENU abre os aplicativos. Dados simulados." : "Jetta MK6.5 · Cores da tela, Climatronic e páginas personalizadas. O QEMU abre o menu após iniciar.")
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
            guard !engine.running, !engine.vmf23, !engine.arm23 else { return }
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
                    MIBScreen(frame:img, ui22:engine.jetta22, discover:engine.jetta23,
                              pickerOpen:engine.pickerOpen, gestures:engine.discoverGestures, autoBar:engine.discoverBar,
                              feedback:engine.discoverFeedback, page:engine.vehiclePanelOpen && !engine.languageProgress &&
                              engine.jetta21 ? engine.b8Page : nil, scale:scale, compact:$compactBar, scroll:engine.scrollSettings) {
                        engine.tap(x:$0,y:$1)
                    }
                    .clipShape(RoundedRectangle(cornerRadius:8))
                    .allowsHitTesting(!engine.languageProgress)
                    .onChange(of: compactBar) { _, small in engine.setSportCompact(small) }
                    if engine.jetta22, engine.b8Page == 62, let request = engine.devicePage {
                        Jetta22Search(page: request, emulator: emulatorBase)
                            .id(request).scaleEffect(scale).frame(width: w, height: h)
                    }
                    if engine.jetta20 && !engine.jetta22, engine.b8Page == 31, let request = engine.devicePage {
                        JettaDevices(page: request, emulator: emulatorBase) { engine.devicePage = nil }
                            .id(request).scaleEffect(scale)
                            .frame(width: w, height: 351 * scale).offset(y: -22.5 * scale)
                    }
                    if engine.jetta23 && engine.vehiclePanelOpen && (engine.b8Page == 25 || engine.b8Page == 16) {
                        DiscoverLocalMedia(playback:engine.jettaPlayback,home:engine.b8Page == 16,
                            slot:engine.homeAudioSlot,picker:engine.pickerOpen,emulator:emulatorBase)
                            .frame(width:800,height:480).scaleEffect(scale).allowsHitTesting(false)
                    } else if engine.jetta16 && engine.vehiclePanelOpen && (engine.b8Page == 25 || engine.b8Page == 45) {
                        JettaLocalAudio(playback:engine.jettaPlayback,ui22:engine.jetta22,emulator:emulatorBase,compact:compactBar,queue:engine.b8Page == 45) {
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

    // The Climatronic panel is physically separate from the radio glass.
    private func climateRow(_ keys: [(String, String)]) -> some View {
        HStack(spacing: 6) {
            ForEach(keys, id: \.0) { key, title in
                Button(title) { engine.button(key) }
            }
        }.controlSize(.small)
    }

    private var climatePanel: some View {
        VStack(spacing: 6) {
            climateRow([("CLIMATE","Clima"), ("FACE","Difusores"), ("FEET","Pés"), ("GLASS","Para-brisa"),
                        ("RECIRC","Recircular"), ("REAR_DEFOG","Vidro traseiro"), ("AUTO","AUTO"), ("AC","A/C"), ("HVAC_POWER","ON/OFF")])
            climateRow([("LEFT_DOWN","Esq. −"), ("LEFT_UP","Esq. +"), ("SYNC","SYNC"),
                        ("FAN_DOWN","Vent. −"), ("FAN_UP","Vent. +"), ("RIGHT_DOWN","Dir. −"), ("RIGHT_UP","Dir. +")])
        }.disabled(!engine.vehiclePanelOpen || engine.languageProgress)
    }

    // MARK: Controles
    private var controls: some View {
        VStack(spacing: 8) {
            HStack(spacing: 8) {
                ForEach(engine.jetta23 ? ["HOME","MENU","RADIO","MEDIA","PHONE","APP","SETUP","SOUND","POWER"] : engine.jetta16 ? Array(EmulatorEngine.jettaKeys.prefix(8)) : EmulatorEngine.buttons, id: \.self) { b in
                    Button(engine.jetta23 ? b : b.capitalized) {
                        showExecutiveMenu = false
                        vehicleMode = false
                        engine.button(b)
                    }
                        .buttonStyle(.bordered).controlSize(.small)
                        .disabled(engine.languageProgress || (engine.jetta16 ? !engine.vehiclePanelOpen : ((performanceActive || engine.b8Selected) && engine.vehiclePanelOpen)))
                }
            }
            if engine.vmf23 {
                HStack(spacing: 8) {
                    Group {
                        Button("MENU") { engine.openVMF(.menu) }
                        Button("HOME") { engine.openVMF(.home) }
                        Button("Desempenho") { engine.openVMF(.sport) }
                        Button("Som") { engine.openVMF(.audio) }
                    }.disabled(!engine.panel23.ready)
                    if engine.panel23.busy { ProgressView().controlSize(.small) }
                    Divider().frame(height: 14)
                    Button(engine.panel23.reversing ? "Desengatar ré" : "Engatar ré") {
                        engine.virtualReverse(!engine.panel23.reversing)
                    }
                    if let report = engine.panel23.report, report.reverse == 1 {
                        Text("Ré engatada").foregroundStyle(.orange)
                    }
                }.controlSize(.small)
                if let warning = engine.panel23.warning {
                    Text(warning).font(.caption).foregroundStyle(.orange)
                }
            }
            HStack(spacing: 10) {
                if engine.arm23 {
                    Picker("Sensores", selection: Binding(
                        get: { engine.parkingPreset },
                        set: { engine.virtualParking($0) }
                    )) {
                        Text("Automático").tag(0)
                        Text("Botão").tag(1)
                        Text("Aproximação").tag(2)
                    }.frame(width: 207).controlSize(.small)
                        .help("Automático acompanha a ré. Botão e Aproximação acionam o ParkPilot sem a ré.")
                    Button(engine.panel23.reversing ? "Desengatar ré" : "Engatar ré") {
                        engine.virtualReverse(!engine.panel23.reversing)
                    }.controlSize(.small)
                }
                if engine.jetta21 || engine.vmf23 || engine.arm23 {
                    Text("Volume").font(.caption).foregroundStyle(.secondary)
                    Button { engine.volume(-1) } label: { Image(systemName: "minus") }
                        .controlSize(.small).help("Diminuir o volume da mídia")
                    Button("Mudo") { engine.volume(0) }.controlSize(.small).help("Silenciar ou restaurar")
                    Button { engine.volume(1) } label: { Image(systemName: "plus") }
                        .controlSize(.small).help("Aumentar o volume da mídia")
                    Divider().frame(height: 14)
                }
                if engine.jetta23 {
                    Text("Aquecimento dos bancos").font(.caption).foregroundStyle(.secondary)
                    Group {
                        Button("Motorista") { engine.button("HEAT_LEFT") }
                        Button("Passageiro") { engine.button("HEAT_RIGHT") }
                    }
                    .controlSize(.small)
                    .disabled(!engine.vehiclePanelOpen || engine.languageProgress)
                    .help("Simula o botão físico. Pressione para passar do nível 3 ao 2, ao 1 e depois desligar.")
                } else {
                    Text("Knob TUNE").font(.caption).foregroundStyle(.secondary)
                    Button { engine.knob(-1) } label: { Image(systemName: "minus") }.controlSize(.small)
                    Button { engine.knob(1) } label: { Image(systemName: "plus") }.controlSize(.small)
                }
            }
            if engine.jetta23 { climatePanel }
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
    // Only pages with the 87 px function bar may collapse. The source sheet
    // anchors to the expanded bar. HOME has live panels down to the last pixel.
    static func discover(page: Int?, pickerOpen: Bool) -> MIBBarLayout? {
        guard let page, !pickerOpen,
              [0, 9, 1, 2, 3, 11, 12, 15, 19, 20, 21, 23, 25, 26, 27, 40, 41, 70, 72].contains(page)
        else { return nil }
        return MIBBarLayout(page:page)
    }
    init?(page: Int?) {
        // Palette, opening, standby, readings and ParkPilot have no navigation dock.
        guard let page, ((0...49).contains(page) || page == 70 || page == 72), ![13,17,34,36,42].contains(page) else { return nil }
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

enum MIBSwipe {
    static func target(page: Int?, x: CGFloat, y: CGFloat, dx: CGFloat, dy: CGFloat) -> (Int,Int)? {
        guard (0..<800).contains(x), y >= 42, y < 393 else { return nil }
        if (page == 3 || page == 40), abs(dy) >= 48, abs(dy) > 1.4 * abs(dx), y >= 106 {
            return (min(799,Int(x)),dy < 0 ? 108 : 375)
        }
        guard abs(dx) >= 68, abs(dx) > 1.4 * abs(dy) else { return nil }
        switch (page, dx < 0) {
        case (0, true): return (747,450)
        case (9, false): return (40,450)
        case (70, let forward): return (forward ? 604 : 125,235)
        case (1, let forward): return (forward ? 752 : 48,73)
        case (19, let forward): return (forward ? 571 : 250,355)
        case (2, let forward): return (forward ? 750 : 45,72)
        default: return nil
        }
    }
}

struct MIBScreen: View {
    let frame: CGImage
    var ui22: Bool = false
    var discover: Bool = false
    var pickerOpen: Bool = false
    var gestures: Bool = true
    var autoBar: Bool = true
    var feedback: Bool = true
    let page: Int?
    let scale: CGFloat
    @Binding var compact: Bool
    var scroll: ((Int) -> Void)? = nil
    let tap: (Int, Int) -> Void
    @Environment(\.accessibilityReduceMotion) private var reduce
    // A single, non-spring transition in the desktop compositor. This is
    // a preview timing only. Never change timing tables in an OEM image.
    private var panelMotion: Animation? { (reduce || !feedback) ? nil : .easeInOut(duration: 0.30) }
    @State private var lastInput: TimeInterval = 0
    private func interact() {
        lastInput = ProcessInfo.processInfo.systemUptime
        compact = false
    }
    var body: some View {
        let legacyBar = ui22 && [22,25,26,29,30,31,46].contains(page ?? -1) ? nil : MIBBarLayout(page:page)
        let layout = autoBar ? (discover ? MIBBarLayout.discover(page:page,pickerOpen:pickerOpen) : legacyBar) : nil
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
                .animation(reduce ? nil : .easeInOut(duration:0.30),value:compact)
            } else { picture }
        }
        .frame(width:width,height:height)
        .allowsHitTesting(false)
        .overlay {
            let list = page == 22 || (discover && [30,51,55,56,69].contains(page ?? -1))
            MIBInput(page:page, discover:discover, gestures:gestures, compact:compact,
                     bar:layout, scrollOrigin:list ? (ui22 ? 63 : 104) : nil,
                     interact:interact, scroll:scroll, tap:tap)
                .frame(width:width,height:height)
                .onContinuousHover { if case .active = $0, layout != nil { interact() } }
        }
        .task(id:layout == nil ? nil : page) {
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

/// Only the Mac knows local track names. Never forward paths to QEMU.
private struct JettaLocalAudio: View {
    let playback: JettaPlayback
    let ui22: Bool
    let emulator: URL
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
                                .font(JettaFont.face(22,emulator)).padding(.horizontal,20)
                                .frame(maxWidth:.infinity,minHeight:55,alignment:.leading)
                                .background(i==playback.index ? Color.blue.opacity(0.36) : Color(white:0.09))
                        }.buttonStyle(.plain)
                        Divider()
                    }
                }
            }.frame(width:764,height:278).background(Color.black).position(x:400,y:251)
        } else if ui22 {
            if playback.source == 0, let title = playback.track, !queue {
                Text(playback.message.isEmpty ? title : playback.message)
                    .font(JettaFont.face(26,emulator)).lineLimit(1).truncationMode(.middle)
                    .frame(width:460,height:42,alignment:.leading).background(Color.black)
                    .position(x:262,y:130).allowsHitTesting(false)
            }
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
