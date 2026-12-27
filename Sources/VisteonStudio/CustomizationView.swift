import SwiftUI
import StudioCore

/// A single workspace to design, test, and inspect changes before using the emulator.
struct CustomizationView: View {
    @Environment(StudioModel.self) private var model
    @State private var selected = TelemetryLayout.defaults
    @State private var showingPerformance = true
    @State private var autoplay = false
    @State private var executiveUnavailable = false
    @State private var demoTime = 0.0
    private var preview: Screen? {
        showingPerformance ? TelemetryLayout.make(signals: selected, home: model.project.home)
                           : model.project.screen(model.project.home)
    }
    var body: some View {
        HSplitView {
            VStack(alignment: .leading, spacing: 16) {
                HStack {
                    VStack(alignment: .leading, spacing: 4) {
                        Text("Laboratório do Jetta").font(.system(size: 26, weight: .semibold))
                        Text("Crie, visualize e teste antes de instalar.").foregroundStyle(.secondary)
                    }
                    Spacer()
                    Button { model.section = .emulator } label: { Label("Emulador real", systemImage: "cpu") }
                        .buttonStyle(.borderedProminent)
                }
                Picker("Prévia", selection: $showingPerformance) {
                    Text("Menu principal").tag(false)
                    Text("Desempenho").tag(true)
                }.pickerStyle(.segmented).labelsHidden().frame(maxWidth: 380)
                if let preview {
                    Fitted { _ in ScreenCanvas(screen: preview, theme: model.project.theme, dark: model.darkTheme, bus: model.bus) }
                        .frame(minHeight: 320)
                        .background(Color.black, in: .rect(cornerRadius: 14))
                }
                HStack {
                    SimulatedBadge()
                    Spacer()
                    Text("800 × 480").font(.caption.monospacedDigit()).foregroundStyle(.secondary)
                }
                HStack(spacing: 10) {
                    Button { model.section = .simulator } label: { Label("Navegar pelo projeto", systemImage: "play.display") }
                    Button { model.section = .editor } label: { Label("Editar layout", systemImage: "square.and.pencil") }
                    Button { model.section = .resources } label: { Label("Trocar gráficos reais", systemImage: "photo.stack") }
                }.buttonStyle(.bordered)
            }
            .padding(24).frame(minWidth: 590, maxWidth: .infinity, maxHeight: .infinity)
            .background(Color(nsColor: .underPageBackgroundColor))
            ScrollView {
                VStack(alignment: .leading, spacing: 18) {
                    Text("Aparência").font(.headline)
                    Button {
                        var design = model.project
                        if ExecutiveLayout.apply(to: &design) {
                            model.edit("executive-layout") { $0 = design }
                            showingPerformance = false
                            model.darkTheme = true
                            executiveUnavailable = false
                        } else { executiveUnavailable = true }
                    } label: { Label("Aplicar menu Executivo B8", systemImage: "square.grid.2x2") }
                    .buttonStyle(.borderedProminent)
                    Text("Tema original inspirado em centrais executivas: grade de ícones grandes, grafite e detalhes azul-prata. Prévia editável, não firmware.")
                        .font(.caption).foregroundStyle(.secondary)
                    if executiveUnavailable {
                        Text("O menu inicial foi personalizado. Para preservar seus botões, aplique apenas a cor ou use um projeto padrão.")
                            .font(.caption).foregroundStyle(.orange)
                    }
                    LazyVGrid(columns: [GridItem(.adaptive(minimum: 94), spacing: 8)], spacing: 8) {
                        ForEach(ThemePreset.allCases, id: \.self) { preset in
                            Button { model.applyThemePreset(preset) } label: {
                                VStack(spacing: 5) {
                                    RoundedRectangle(cornerRadius: 5).fill(Color(hex: preset.accent)).frame(height: 20)
                                    Text(preset.rawValue).font(.caption).lineLimit(1)
                                }.padding(7).frame(maxWidth: .infinity)
                                    .background(.quaternary, in: .rect(cornerRadius: 8))
                            }.buttonStyle(.plain)
                        }
                    }
                    ColorPicker("Cor personalizada", selection: Binding(get: { Color(hex: model.project.theme.dark.accent) }, set: { c in model.edit("custom-accent") { $0.theme.dark.accent = c.hex; $0.theme.light.accent = c.hex } }), supportsOpacity: false)
                    Toggle("Tema escuro", isOn: Binding(get: { model.darkTheme }, set: { model.darkTheme = $0 }))
                    Divider()
                    HStack { Text("Instrumentos").font(.headline); Spacer(); Button("Restaurar") { selected = TelemetryLayout.defaults } }
                    Text("Escolha até sete sinais. Os três primeiros viram mostradores grandes.").font(.caption).foregroundStyle(.secondary)
                    ForEach(CANSignal.all) { signal in
                        VStack(alignment: .leading, spacing: 6) {
                            Toggle(signal.name, isOn: Binding(get: { selected.contains(signal.id) }, set: { on in
                                if on { if !selected.contains(signal.id) { selected.append(signal.id) } }
                                else { selected.removeAll { $0 == signal.id } }
                                showingPerformance = true
                            })).toggleStyle(.checkbox)
                            if selected.contains(signal.id) {
                                HStack {
                                    Slider(value: Binding(get: { model.bus.value(signal.id) ?? 0 }, set: { model.bus.set(signal.id, $0) }), in: signal.range)
                                    Text("\((model.bus.value(signal.id) ?? 0).formatted(.number.precision(.fractionLength(0...2)))) \(signal.unit)")
                                        .monospacedDigit().font(.caption).frame(minWidth: 66, alignment: .trailing)
                                }
                                if signal.reach != .hmi { Text("Disponibilidade na central original não comprovada.").font(.caption2).foregroundStyle(.secondary) }
                            }
                        }
                    }
                    Toggle("Percurso de demonstração", isOn: $autoplay)
                    Button { applyDashboard() } label: { Label("Aplicar painel ao projeto", systemImage: "checkmark.circle") }
                        .buttonStyle(.borderedProminent).disabled(selected.isEmpty)
                    Divider()
                    Text("Extensões da comunidade").font(.headline)
                    Label("Noname Mods · fontes locais", systemImage: "checkmark.circle.fill").foregroundStyle(.green)
                    Text("RDS: boot e leitura de mídia USB testados no QEMU. Mídia/RDS: teste USB falhou. Variantes na aba Emulador, não instalar no carro.").font(.caption).foregroundStyle(.secondary)
                    Link("Repositório Noname Mods", destination: URL(string: "https://github.com/ergosteur/rcd330-noname-mods")!)
                    Label("Redux · fontes locais", systemImage: "checkmark.circle.fill").foregroundStyle(.green)
                    Text("CarPlay experimental 5532: ABI compatível (12 símbolos), 75 verificações de lógica e 289 testes do serviço aprovados; 1 falha IPv6 e 4 testes ignorados. Wi-Fi/iPhone real não validado. Instalação bloqueada.").font(.caption).foregroundStyle(.secondary)
                    Link("Repositório Redux", destination: URL(string: "https://github.com/DinTonic/rcd330-noname-redux")!)
                    Divider()
                    Text("Pressão do turbo: unidade de referência ainda não confirmada na central; valores apenas simulados. O tema e o painel não são graváveis como texturas 1:1.")
                        .font(.caption).foregroundStyle(.secondary)
                }.padding(18)
            }.frame(minWidth: 300, idealWidth: 330, maxWidth: 420)
        }
        .task(id: autoplay) {
            while autoplay && !Task.isCancelled {
                let t = demoTime
                let push = max(0, sin(t * 0.7))
                model.bus.set("speed", 60 + 35 * sin(t * 0.22))
                model.bus.set("rpm", 1500 + 2600 * push)
                model.bus.set("boost", 0.8 + 1.2 * push)
                model.bus.set("oil", 94 + 6 * sin(t * 0.1))
                model.bus.set("coolant", 90 + 3 * sin(t * 0.15))
                model.bus.set("consumption", 8 + 4 * push)
                demoTime += 0.12
                try? await Task.sleep(for: .milliseconds(120))
            }
        }
    }
    private func applyDashboard() {
        let id = model.project.screens.first(where: { $0.name == "Desempenho" && $0.id != model.project.home })?.id ?? UUID()
        let screen = TelemetryLayout.make(signals: selected, home: model.project.home, id: id)
        model.edit { p in
            if let index = p.screens.firstIndex(where: { $0.id == id }) { p.screens[index] = screen }
            else { p.screens.append(screen) }
        }
        model.screenID = id
        model.widgetID = nil
        model.section = .editor
    }
}
