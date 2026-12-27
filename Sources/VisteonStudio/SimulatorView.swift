import SwiftUI
import StudioCore

struct BootCanvas: View {
    let boot: BootScreen
    var progress = 1.0
    var body: some View {
        ZStack {
            Color(hex: boot.background)
            if let data = boot.imagePNG, let image = ImageTools.decode(data) {
                Image(decorative: image, scale: 1).resizable()
            } else {
                VStack(spacing: 10) {
                    Text(boot.title).font(.system(size: 76, weight: .semibold)).lineLimit(1).minimumScaleFactor(0.3)
                    Rectangle().frame(width: 220 * progress, height: 2)
                    Text(boot.subtitle).font(.system(size: 26, weight: .regular)).lineLimit(1)
                }.foregroundStyle(Color(hex: boot.foreground)).padding(.horizontal, 40)
            }
        }.frame(width: Screen.width, height: Screen.height).clipped()
    }
}

struct SimulatorView: View {
    enum Page: Hashable { case off, boot, screen(UUID), stock(StockFunction) }
    @Environment(StudioModel.self) private var model
    @Environment(\.accessibilityReduceMotion) private var reduceMotion
    @State private var page = Page.boot
    @State private var progress = 0.0
    @State private var dark = true
    @State private var driving = false
    @State private var bootRun = 0

    var body: some View {
        HSplitView {
            VStack(spacing: 16) {
                SimulatedBadge()
                HStack(spacing: 14) {
                    VStack(spacing: 12) {
                        key(page == .off ? "Ligar" : "Desligar", "power") { page == .off ? start() : go(.off) }
                        key("Rádio", "radio") { go(.stock(.radio)) }
                        key("Mídia", "music.note") { go(.stock(.media)) }
                        key("Telefone", "phone") { go(.stock(.phone)) }
                        key("Menu", "square.grid.2x2") { go(.screen(model.project.home)) }
                    }
                    Fitted { _ in display }
                }
                .padding(18)
                .background(Color(white: 0.09), in: .rect(cornerRadius: 18))
                .aspectRatio(1.85, contentMode: .fit)
            }
            .padding(24).frame(minWidth: 640, maxWidth: .infinity, maxHeight: .infinity)
            .background(Color(nsColor: .underPageBackgroundColor))
            controls.frame(minWidth: 280, idealWidth: 300, maxWidth: 360)
        }
        .onAppear { dark = model.darkTheme }
        .task(id: bootRun) { await runBoot() }
        .task(id: driving) { await drive() }
    }

    private func key(_ title: String, _ symbol: String, _ action: @escaping () -> Void) -> some View {
        Button(action: action) {
            VStack(spacing: 4) { Image(systemName: symbol).font(.title3); Text(title).font(.caption) }
                .frame(width: 62, height: 46).contentShape(.rect)
        }
        .buttonStyle(PressStyle()).foregroundStyle(.white.opacity(0.85))
        .disabled(page == .off && symbol != "power")
    }

    private var display: some View {
        ZStack {
            // Each page owns its value, so the outgoing one keeps drawing while it leaves.
            ForEach([page], id: \.self) { content($0).transition(transition) }
        }
        .frame(width: Screen.width, height: Screen.height)
        // As a sibling, black would cover the outgoing page, which the stack moves to the back.
        .background(.black).clipped()
    }

    @ViewBuilder private func content(_ page: Page) -> some View {
        switch page {
        case .off: Color.black
        case .boot: BootCanvas(boot: model.project.boot, progress: progress)
        case .screen(let id):
            if let s = model.project.screen(id) ?? model.project.screen(model.project.home) {
                ScreenCanvas(screen: s, theme: model.project.theme, dark: dark, bus: model.bus, onTap: tap)
            }
        case .stock(let f):
            MIB2StockRouter(f: f, fw: model.firmware, accent: accentColor) { go(.screen(model.project.home)) }
        }
    }
    private var accentColor: Color { Color(hex: model.project.theme.palette(dark: dark).accent) }

    private var transition: AnyTransition {
        if reduceMotion { return .opacity }
        switch model.project.theme.transition {
        case .none: return .identity
        case .fade: return .opacity
        case .slide: return .asymmetric(insertion: .move(edge: .trailing), removal: .move(edge: .leading))
        case .zoom: return .scale(scale: 0.92).combined(with: .opacity)
        }
    }

    private var controls: some View {
        Form {
            SwiftUI.Section("Sinais simulados") {
                ForEach(CANSignal.all) { s in
                    VStack(alignment: .leading, spacing: 2) {
                        LabeledContent(s.name) {
                            Text("\((model.bus.value(s.id) ?? 0).formatted(.number.precision(.fractionLength(0...2)))) \(s.unit)").monospacedDigit()
                        }
                        Slider(value: Binding(get: { model.bus.value(s.id) ?? 0 }, set: { model.bus.set(s.id, $0) }), in: s.range) { Text(s.name) }
                            .labelsHidden()
                    }
                }
                Toggle("Percurso automático", isOn: $driving)
            }
            SwiftUI.Section("Exibição") {
                Menu("Ir diretamente para uma tela") {
                    ForEach(model.project.screens) { screen in
                        Button(screen.name) { go(.screen(screen.id)) }
                    }
                }
                Toggle("Tema escuro", isOn: $dark)
                Button("Repetir inicialização") { start() }
            }
            if let fw = model.firmware, let cat = realCategory {
                let names = fw.textures.filter { TextureClassifier.category($0.name) == cat }.map(\.name)
                SwiftUI.Section("Recursos reais do 5532 nesta tela") {
                    LabeledContent("Categoria", value: cat.rawValue)
                    LabeledContent("Texturas correspondentes", value: "\(names.count)")
                    ForEach(names.prefix(5), id: \.self) { Text($0).font(.system(.caption, design: .monospaced)).foregroundStyle(.secondary).lineLimit(1).truncationMode(.middle) }
                    Text("O simulador desenha uma versão estilizada (SF Symbols), não as texturas do firmware. Estes são os recursos reais correspondentes — a galeria pode trocá-los no pacote.")
                        .font(.callout).foregroundStyle(.secondary)
                }
            }
            SwiftUI.Section("Simulado × exportável") {
                Label("Cores e layout: simulados (não vão no pacote).", systemImage: "paintpalette").font(.callout)
                Label("Texturas e Startscreen: exportáveis no pacote gráfico.", systemImage: "square.and.arrow.up").font(.callout)
            }
            SwiftUI.Section("Quadros CAN gerados") {
                ForEach(model.bus.frames.keys.sorted(), id: \.self) { id in
                    LabeledContent(String(format: "0x%03X", id)) {
                        Text((model.bus.frames[id] ?? []).map { String(format: "%02X", $0) }.joined(separator: " ")).font(.system(.caption, design: .monospaced))
                    }
                }
            }
        }.formStyle(.grouped)
    }

    private var realCategory: TextureCategory? {
        switch page {
        case .boot: return .boot
        case .screen: return .menu
        case .stock(let f):
            switch f {
            case .radio: return .radio
            case .media, .sound: return .media
            case .phone: return .phone
            case .appConnect: return .appConnect
            case .car: return .vehicle
            case .setup: return .settings
            }
        case .off: return nil
        }
    }
    private func tap(_ w: PanelWidget) {
        switch w.action {
        case .none: break
        case .screen(let id): go(.screen(id))
        case .stock(let f): go(.stock(f))
        case .toggleTheme: withAnimation(.easeOut(duration: model.project.theme.transitionSeconds)) { dark.toggle() }
        }
    }
    private func go(_ next: Page) {
        withAnimation(.easeOut(duration: model.project.theme.transitionSeconds)) { page = next }
    }
    private func start() { bootRun += 1 }
    private func runBoot() async {
        page = .boot
        progress = 0
        withAnimation(.easeInOut(duration: model.project.boot.seconds)) { progress = 1 }
        try? await Task.sleep(for: .seconds(model.project.boot.seconds))
        if !Task.isCancelled, page == .boot { go(.screen(model.project.home)) }
    }
    private func drive() async {
        var t = 0.0
        while driving, !Task.isCancelled {
            let push = max(0, sin(t * 0.7))
            model.bus.set("speed", 60 + 45 * sin(t * 0.22))
            model.bus.set("rpm", 1500 + 2600 * push)
            model.bus.set("boost", 0.9 + 1.2 * push)
            model.bus.set("oil", 94 + 8 * sin(t * 0.08))
            model.bus.set("consumption", 9 + 3 * push)
            t += 0.1
            try? await Task.sleep(for: .milliseconds(100))
        }
    }
}

struct BootView: View {
    @Environment(StudioModel.self) private var model
    private func bind<T>(_ key: String, _ path: WritableKeyPath<BootScreen, T>) -> Binding<T> {
        Binding(get: { model.project.boot[keyPath: path] }, set: { v in model.edit("boot-\(key)") { $0.boot[keyPath: path] = v } })
    }
    private func color(_ name: String, _ path: WritableKeyPath<BootScreen, String>) -> some View {
        let b = bind(name, path)
        return ColorPicker(name, selection: Binding(get: { Color(hex: b.wrappedValue) }, set: { b.wrappedValue = $0.hex }), supportsOpacity: false)
    }
    private func shortName(_ path: String) -> String { path.split(separator: "/").suffix(2).joined(separator: "/") }
    var body: some View {
        @Bindable var model = model
        HSplitView {
            Fitted { _ in BootCanvas(boot: model.project.boot) }.padding(24).frame(minWidth: 640, maxWidth: .infinity, maxHeight: .infinity)
                .background(Color(nsColor: .underPageBackgroundColor))
            Form {
                SwiftUI.Section("Imagem de inicialização") {
                    Button("Importar imagem…") { model.importStartupImage() }
                    if model.project.boot.imagePNG != nil {
                        Button("Restaurar original (remover imagem)", role: .destructive) {
                            model.edit { $0.boot.imagePNG = nil }; model.clearStartup()
                        }
                    }
                    Text("Ajustada para 800 × 480 sem deformar o logotipo e salva no projeto.").font(.callout).foregroundStyle(.secondary)
                }
                if model.firmware != nil {
                    SwiftUI.Section("Trocar no firmware (Startscreen)") {
                        Picker("Tela", selection: $model.startupTarget) {
                            Text("escolher…").tag(String?.none)
                            ForEach(model.startupTargets, id: \.self) { Text(shortName($0)).tag(String?.some($0)) }
                        }
                        Button("Usar a imagem nesta tela") { model.useBootImageForStartup() }
                            .disabled(model.startupTarget == nil || model.project.boot.imagePNG == nil)
                        if let t = model.startupTarget, model.startupEdits[t] != nil {
                            Label("Incluída no pacote (.raw 800 × 480)", systemImage: "checkmark.seal.fill").foregroundStyle(.green)
                            Button("Restaurar original", role: .destructive) { model.clearStartup() }
                        }
                        Button("Gerar pacote gráfico-only…") { model.generateGraphicsPackage() }.disabled(!model.hasGraphicsToPackage)
                        Text("Startscreen é a tela de boas-vindas do HMI (800 × 480, opt/gresfiles/Startscreens_*). NÃO é o logo de boot do mtd5, que fica numa partição própria e não vai no pacote.")
                            .font(.callout).foregroundStyle(.secondary)
                    }
                } else {
                    SwiftUI.Section { Text("Importe o firmware 5532 para escolher qual Startscreen trocar e gerar o pacote.").font(.callout).foregroundStyle(.secondary) }
                }
                if model.project.boot.imagePNG == nil {
                    SwiftUI.Section("Texto (sem imagem)") {
                        TextField("Título", text: bind("title", \.title))
                        TextField("Subtítulo", text: bind("subtitle", \.subtitle))
                        color("Fundo", \.background); color("Texto", \.foreground)
                    }
                }
                SwiftUI.Section("Simulação") {
                    LabeledContent("Duração") { Slider(value: bind("seconds", \.seconds), in: 1...6) }
                }
            }.formStyle(.grouped).frame(minWidth: 300, idealWidth: 320, maxWidth: 380)
            .alert("Pacote gráfico-only gerado", isPresented: Binding(get: { model.lastPackage != nil }, set: { if !$0 { model.lastPackage = nil } })) {
                Button("OK") { model.lastPackage = nil }
            } message: { Text(model.lastPackage ?? "") }
        }
    }
}
