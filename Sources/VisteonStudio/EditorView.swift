import SwiftUI
import StudioCore

struct EditorView: View {
    @Environment(StudioModel.self) private var model
    @State private var tab = 0
    @State private var dragStart: CGPoint?

    var body: some View {
        HSplitView {
            VStack(spacing: 0) {
                screenBar
                Divider()
                Fitted { scale in canvas(scale) }.padding(24)
                    .background(Color(nsColor: .underPageBackgroundColor))
                Divider()
                HStack {
                    let issues = model.project.audit().filter { $0.status == .fail || $0.status == .warning }
                    if let first = issues.max(by: { $0.status < $1.status }) {
                        StatusMark(status: first.status).labelStyle(.iconOnly)
                        Text("\(first.title): \(first.detail)").lineLimit(1)
                    } else {
                        Label("As funções originais continuam acessíveis", systemImage: "checkmark.circle").foregroundStyle(.secondary)
                    }
                    Spacer()
                    Text("800 × 480").monospacedDigit().foregroundStyle(.secondary)
                }.font(.callout).padding(.horizontal, 16).frame(height: 34)
            }.frame(minWidth: 640, maxWidth: .infinity, maxHeight: .infinity)
            inspector.frame(minWidth: 280, idealWidth: 300, maxWidth: 360, maxHeight: .infinity, alignment: .top)
        }
        .toolbar {
            Button { model.undo() } label: { Label("Desfazer", systemImage: "arrow.uturn.backward") }.disabled(!model.canUndo)
            Button { model.redo() } label: { Label("Refazer", systemImage: "arrow.uturn.forward") }.disabled(!model.canRedo)
            Menu {
                ForEach(WidgetKind.allCases, id: \.self) { k in Button(k.rawValue) { model.addWidget(k); tab = 0 } }
            } label: { Label("Adicionar elemento", systemImage: "plus") }
            Button { model.darkTheme.toggle() } label: { Label(model.darkTheme ? "Ver tema claro" : "Ver tema escuro", systemImage: model.darkTheme ? "sun.max" : "moon") }
        }
    }

    private var screenBar: some View {
        HStack(spacing: 8) {
            Picker("Tela", selection: Binding(get: { model.screenID }, set: { model.screenID = $0; model.widgetID = nil })) {
                ForEach(model.project.screens) { Text($0.name).tag($0.id) }
            }.frame(maxWidth: 260)
            TextField("Nome da tela", text: Binding(get: { model.screen?.name ?? "" }, set: { v in model.editScreen("name") { $0.name = v } }))
                .textFieldStyle(.roundedBorder).frame(maxWidth: 200)
            Spacer()
            Button("Nova tela") { model.addScreen() }
            Button("Apagar tela", role: .destructive) { model.deleteScreen() }.disabled(model.screenID == model.project.home)
        }.padding(12)
    }

    @ViewBuilder private func canvas(_ scale: Double) -> some View {
        if let screen = model.screen {
            ZStack(alignment: .topLeading) {
                ScreenCanvas(screen: screen, theme: model.project.theme, dark: model.darkTheme, bus: model.bus)
                    .onTapGesture { model.widgetID = nil }
                ForEach(screen.widgets) { w in
                    Rectangle().fill(.clear).contentShape(.rect)
                        .overlay { if w.id == model.widgetID { Rectangle().strokeBorder(Color.accentColor, lineWidth: 2 / scale) } }
                        .frame(width: w.width, height: w.height)
                        .offset(x: w.x, y: w.y)
                        .onTapGesture { model.widgetID = w.id; tab = 0 }
                        .gesture(move(w))
                        .accessibilityLabel("\(w.kind.rawValue) \(w.title)")
                        .accessibilityAddTraits(.isButton) .accessibilityAction { model.widgetID = w.id; tab = 0 }
                }
            }.frame(width: Screen.width, height: Screen.height)
        }
    }

    private func move(_ w: PanelWidget) -> some Gesture {
        DragGesture(minimumDistance: 3, coordinateSpace: .local)
            .onChanged { g in
                if dragStart == nil { dragStart = CGPoint(x: w.x, y: w.y); model.widgetID = w.id; tab = 0 }
                guard let s = dragStart else { return }
                let step = NSEvent.modifierFlags.contains(.option) ? 1.0 : 4.0
                model.editWidget("move") {
                    $0.x = ((s.x + g.translation.width) / step).rounded() * step
                    $0.y = ((s.y + g.translation.height) / step).rounded() * step
                }
            }
            .onEnded { _ in dragStart = nil }
    }

    private var inspector: some View {
        VStack(spacing: 0) {
            Picker("", selection: $tab) { Text("Elemento").tag(0); Text("Tema").tag(1) }
                .pickerStyle(.segmented).labelsHidden().padding(12)
            if tab == 0 { WidgetInspector() } else { ThemeInspector() }
        }
    }
}

struct WidgetInspector: View {
    @Environment(StudioModel.self) private var model

    private func bind<T>(_ key: String, _ path: WritableKeyPath<PanelWidget, T>, _ fallback: T) -> Binding<T> {
        Binding(get: { model.widget?[keyPath: path] ?? fallback }, set: { v in model.editWidget(key) { $0[keyPath: path] = v } })
    }

    var body: some View {
        if let w = model.widget {
            Form {
                SwiftUI.Section(w.kind.rawValue) {
                    if w.kind != .panel && w.kind != .clock { TextField("Título", text: bind("title", \.title, "")) }
                    if w.kind == .tile {
                        Picker("Ícone", selection: bind("icon", \.icon, "")) {
                            Text("Nenhum").tag("")
                            ForEach(IconShape.names, id: \.self) { Text($0).tag($0) }
                        }
                    }
                    if w.kind != .panel { TextField("Tamanho do texto", value: bind("font", \.fontSize, 20), format: .number) }
                }
                if [.gauge, .bar, .value].contains(w.kind) {
                    SwiftUI.Section("Dado do veículo") {
                        Picker("Sinal", selection: bind("signal", \.signal, "")) { ForEach(CANSignal.all) { Text($0.name).tag($0.id) } }
                        TextField("Alerta acima de", value: bind("alert", \.alertAbove, nil), format: .number, prompt: Text("Sem alerta"))
                        if let s = CANSignal.find(w.signal) {
                            LabeledContent("Na central", value: s.reach.rawValue)
                            Text(s.note).font(.callout).foregroundStyle(.secondary)
                        }
                    }
                }
                if w.kind == .tile {
                    SwiftUI.Section("Ao tocar") {
                        Picker("Ação", selection: bind("action", \.action, .none)) {
                            Text("Nada").tag(WidgetAction.none)
                            Text("Alternar tema").tag(WidgetAction.toggleTheme)
                            Divider()
                            ForEach(model.project.screens) { Text("Tela: \($0.name)").tag(WidgetAction.screen($0.id)) }
                            Divider()
                            ForEach(StockFunction.allCases, id: \.self) { Text("Original: \($0.rawValue)").tag(WidgetAction.stock($0)) }
                        }
                    }
                }
                SwiftUI.Section("Posição e tamanho") {
                    TextField("X", value: bind("x", \.x, 0), format: .number)
                    TextField("Y", value: bind("y", \.y, 0), format: .number)
                    TextField("Largura", value: bind("w", \.width, 0), format: .number)
                    TextField("Altura", value: bind("h", \.height, 0), format: .number)
                }
                Button("Apagar elemento", role: .destructive) { model.deleteWidget() }
            }.formStyle(.grouped).id(w.id)
        } else {
            ContentUnavailableView("Nenhum elemento selecionado", systemImage: "cursorarrow.click", description: Text("Clique em um elemento da tela para editá-lo ou arraste-o para mover."))
        }
    }
}

struct ThemeInspector: View {
    @Environment(StudioModel.self) private var model
    private static let families = NSFontManager.shared.availableFontFamilies

    private func bind<T>(_ key: String, _ path: WritableKeyPath<Theme, T>) -> Binding<T> {
        Binding(get: { model.project.theme[keyPath: path] }, set: { v in model.edit("theme-\(key)") { $0.theme[keyPath: path] = v } })
    }
    private func color(_ name: String, _ path: WritableKeyPath<Palette, String>) -> some View {
        let full: WritableKeyPath<Theme, Palette> = model.darkTheme ? \.dark : \.light
        let hex = bind("\(name)-\(model.darkTheme)", full.appending(path: path))
        return ColorPicker(name, selection: Binding(get: { Color(hex: hex.wrappedValue) }, set: { hex.wrappedValue = $0.hex }), supportsOpacity: false)
    }

    var body: some View {
        @Bindable var model = model
        Form {
            SwiftUI.Section("Cores") {
                Picker("Tema", selection: $model.darkTheme) { Text("Escuro").tag(true); Text("Claro").tag(false) }.pickerStyle(.segmented)
                LabeledContent("Presets") {
                    HStack(spacing: 6) {
                        ForEach(ThemePreset.allCases, id: \.self) { p in
                            Button { model.applyThemePreset(p) } label: {
                                Circle().fill(Color(hex: p.accent)).frame(width: 18, height: 18).overlay(Circle().strokeBorder(.secondary.opacity(0.4)))
                            }.buttonStyle(.plain).help(p.rawValue)
                        }
                    }
                }
                color("Fundo", \.background); color("Superfície", \.surface); color("Texto", \.text)
                color("Texto secundário", \.muted); color("Destaque", \.accent); color("Alerta", \.alert)
            }
            SwiftUI.Section("Tipografia") {
                Picker("Fonte", selection: bind("family", \.fontFamily)) {
                    Text("Padrão do sistema").tag("")
                    ForEach(Self.families, id: \.self) { Text($0).tag($0) }
                }
                LabeledContent("Escala") { Slider(value: bind("scale", \.fontScale), in: 0.8...1.3) }
            }
            SwiftUI.Section("Forma e movimento") {
                LabeledContent("Cantos") { Slider(value: bind("radius", \.cornerRadius), in: 0...32) }
                Picker("Transição", selection: bind("transition", \.transition)) { ForEach(ScreenTransition.allCases, id: \.self) { Text($0.rawValue) } }
                LabeledContent("Duração") { Slider(value: bind("seconds", \.transitionSeconds), in: 0.1...0.8) }
            }
        }.formStyle(.grouped)
    }
}
