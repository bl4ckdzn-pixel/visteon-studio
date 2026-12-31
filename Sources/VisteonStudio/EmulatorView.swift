import SwiftUI
import StudioCore
import AppKit

/// The same workbench selections drive both the comparison and the live ARM session.
struct EmulatorView: View {
    @Environment(FirmwareWorkspace.self) private var model
    @State private var engine = EmulatorEngine()
    @State private var selection: URL?
    @State private var preparing: EmulationImage?
    @State private var lastRun: EmulationImage?
    @State private var issue: String?
    @State private var compactBar = false
    @State private var showData = false
    @State private var capture: ParkingCapture?
    @State private var captureName = ""

    private var images: [EmulationImage] {
        EmulationImage.available(original: model.originalURL, ui23: model.ui23URL, built: model.builtURL)
    }
    private var selected: EmulationImage? {
        EmulationImage.preferred(images, requested: selection ?? model.requestedEmulationURL)
    }
    private var emulatorBase: URL {
        URL(fileURLWithPath: engine.forkDir).deletingLastPathComponent()
    }

    var body: some View {
        Group {
            if let image = selected {
                VStack(spacing: 12) {
                    toolbar(image)
                    screen(image)
                    if engine.running { controls }
                    status
                }
                .padding(20)
            } else {
                ContentUnavailableView {
                    Label("Escolha uma imagem para emular", systemImage: "cpu")
                } description: {
                    Text("Importe a 5532 original ou a UI23.1 para iniciar o QEMU.")
                } actions: {
                    HStack {
                        Button("Escolher arquivos TAR") { model.section = .firmware }
                            .buttonStyle(.borderedProminent)
                        dataButton(combined: false)
                    }
                }
            }
        }
        .onChange(of: model.requestedEmulationURL, initial: true) { _, url in selection = url }
        .onChange(of: selected) { _, _ in
            stop()
            issue = nil
        }
        .task(id: preparing) {
            guard let image = preparing else { return }
            do {
                let file = try await image.snapshot()
                guard !Task.isCancelled, selected == image else { return }
                lastRun = image
                engine.firmwareTar = file.path
                engine.start()
            } catch {
                guard !Task.isCancelled else { return }
                issue = error.localizedDescription
            }
            preparing = nil
        }
        .onDisappear { stop() }
        .onReceive(NotificationCenter.default.publisher(for: NSApplication.willTerminateNotification)) { _ in stop() }
    }

    private func stop() {
        preparing = nil
        engine.stop()
        compactBar = false
    }

    private func dataButton(combined: Bool) -> some View {
        Button { showData.toggle() } label: {
            Label("Dados", systemImage: "waveform.path.ecg")
        }
        .help("Sinais da UI23 e registros CAN do VAGbit ou CRTD")
        .popover(isPresented: $showData, arrowEdge: .bottom) {
            VehicleDataView(report: combined && engine.running && lastRun == selected ? engine.dataReport : nil,
                            combined: combined, capture: $capture, captureName: $captureName)
        }
    }

    private func toolbar(_ image: EmulationImage) -> some View {
        HStack(spacing: 12) {
            if images.count == 1 {
                Label(image.profile.rawValue, systemImage: "cpu").font(.headline)
            } else {
                Picker("Imagem", selection: Binding(get: { image }, set: { selection = $0.url })) {
                    ForEach(images, id: \.self) { Text($0.profile.rawValue).tag($0) }
                }
                .labelsHidden().pickerStyle(.segmented).frame(maxWidth: 400)
                .disabled(engine.running || engine.stopping || preparing != nil)
                .help("Pare a emulação antes de mudar de imagem.")
            }
            Spacer()
            dataButton(combined: image.profile == .built)
            if engine.running {
                Button { Task { await engine.refresh() } } label: {
                    Label("Atualizar visor", systemImage: "arrow.clockwise")
                }
                Button(role: .destructive) { stop() } label: { Label("Parar", systemImage: "stop.fill") }
            } else if preparing != nil {
                Button("Cancelar") { stop() }
            } else {
                Button {
                    issue = nil
                    preparing = image
                } label: { Label("Iniciar emulação", systemImage: "play.fill") }
                .buttonStyle(.borderedProminent)
                .disabled(engine.stopping)
            }
        }
    }

    private var status: some View {
        HStack(spacing: 10) {
            Label("ARM • QEMU", systemImage: "cpu").font(.callout.weight(.medium))
            if let warning = issue ?? (lastRun == selected ? engine.inputWarning : nil) {
                Label(warning, systemImage: "exclamationmark.triangle")
                    .foregroundStyle(.orange).lineLimit(2).help(warning)
            } else if preparing == nil, lastRun == selected {
                Text(engine.log).foregroundStyle(.secondary).lineLimit(2).help(engine.log)
            }
            Spacer()
            if lastRun == selected, let url = engine.logFile {
                Button { NSWorkspace.shared.activateFileViewerSelecting([url]) } label: {
                    Label("Ver log", systemImage: "doc.text")
                }.help(url.path)
            }
        }.font(.callout)
    }

    private func screen(_ image: EmulationImage) -> some View {
        GeometryReader { geo in
            let scale = min(geo.size.width / 800, geo.size.height / 480)
            ZStack {
                RoundedRectangle(cornerRadius: 10).fill(.black)
                if preparing != nil || (engine.running && !engine.guestUIVisible) {
                    VStack(spacing: 14) {
                        ProgressView()
                        Text(preparing != nil ? "Verificando o TAR…" : "Iniciando a multimídia")
                            .font(.headline)
                        if preparing == nil {
                            Text(engine.bootStage).foregroundStyle(.secondary)
                            if let start = engine.bootStarted { Text(start, style: .timer).monospacedDigit() }
                        }
                    }
                } else if engine.running, let img = engine.frame {
                    MIBScreen(frame: img, ui22: engine.jetta22, discover: engine.jetta23,
                              pickerOpen: engine.pickerOpen, gestures: engine.discoverGestures,
                              autoBar: engine.discoverBar, feedback: engine.discoverFeedback,
                              page: engine.vehiclePanelOpen && engine.jetta23 ? engine.b8Page : nil,
                              scale: scale, compact: $compactBar, scroll: engine.scrollSettings) {
                        engine.tap(x: $0, y: $1)
                    }
                    .onChange(of: compactBar) { _, small in engine.setSportCompact(small) }
                    if engine.jetta23, engine.b8Page == 62, let request = engine.devicePage {
                        Jetta22Search(page: request, emulator: emulatorBase)
                            .id(request).scaleEffect(scale).frame(width: 800 * scale, height: 480 * scale)
                    }
                    if engine.jetta23 && engine.vehiclePanelOpen && (engine.b8Page == 25 || engine.b8Page == 16) {
                        DiscoverLocalMedia(playback: engine.jettaPlayback, home: engine.b8Page == 16,
                                           slot: engine.homeAudioSlot, picker: engine.pickerOpen, emulator: emulatorBase)
                            .frame(width: 800, height: 480).scaleEffect(scale).allowsHitTesting(false)
                    }
                } else {
                    VStack(spacing: 10) {
                        Image(systemName: "display").font(.system(size: 40)).foregroundStyle(.secondary)
                        Text(image.profile.rawValue).font(.title2.weight(.semibold))
                        Text(image.url.lastPathComponent).font(.callout.monospaced())
                            .lineLimit(1).truncationMode(.middle).foregroundStyle(.secondary).help(image.url.path)
                        if image.profile == .built {
                            Text("Aguarde o rádio FM para testar a UI23. O ParkPilot pode ser acionado pela ré, pelo botão ou por aproximação.")
                                .multilineTextAlignment(.center).frame(maxWidth: 440).padding(.top, 6)
                        }
                    }.padding(24)
                }
            }
            .environment(\.colorScheme, .dark)
            .frame(width: geo.size.width, height: geo.size.height)
            .clipped()
        }
        .frame(minHeight: 265)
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

    // MARK: Faceplate and parking module
    private var keys: [String] {
        if engine.jetta23 { return ["HOME", "MENU", "RADIO", "MEDIA", "PHONE", "APP", "SETUP", "SOUND", "POWER"] }
        return EmulatorEngine.buttons.filter { !engine.arm23 || $0 != "MUTE" }
    }

    private var controls: some View {
        VStack(spacing: 8) {
            HStack(spacing: 8) {
                ForEach(keys, id: \.self) { key in
                    Button(key) {
                        if key == "MENU" { engine.showB8Menu() }
                        else { engine.button(key) }
                    }
                    .buttonStyle(.bordered).controlSize(.small)
                    .disabled(engine.jetta23 && !engine.vehiclePanelOpen && key != "MENU")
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
                if engine.jetta23 || engine.arm23 {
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
                    Text("TUNE").font(.caption).foregroundStyle(.secondary)
                    Button { engine.knob(-1) } label: { Image(systemName: "minus") }.controlSize(.small)
                    Button { engine.knob(1) } label: { Image(systemName: "plus") }.controlSize(.small)
                }
            }
            if engine.jetta23 { climatePanel }
        }
        .padding(8)
        .background(.quaternary, in: .rect(cornerRadius: 8))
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
