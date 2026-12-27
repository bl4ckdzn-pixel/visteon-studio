import SwiftUI
import StudioCore

@main
struct VisteonStudioApp: App {
    @State private var model = StudioModel()
    @NSApplicationDelegateAdaptor private var delegate: AppDelegate

    var body: some Scene {
        Window(StudioEdition.name, id: "main") {
            RootView()
                .environment(model)
                .frame(minWidth: 1180, minHeight: 740)
                .onOpenURL { model.open($0) }
                .dropDestination(for: URL.self) { urls, _ in urls.first.map(model.open) != nil }
        }
        .defaultSize(width: 1360, height: 840)
        .commands {
            CommandGroup(replacing: .newItem) {
                Button("Importar firmware…") { model.importFirmware() }.keyboardShortcut("i")
                Button("Abrir projeto…") { model.openProject() }.keyboardShortcut("o")
                Button("Exportar projeto…") { model.exportProject() }.keyboardShortcut("e")
            }
            CommandGroup(replacing: .saveItem) {
                Button("Salvar versão") { model.saveVersion(note: "") }.keyboardShortcut("s")
            }
            CommandGroup(replacing: .undoRedo) {
                Button("Desfazer") { model.undo() }.keyboardShortcut("z").disabled(!model.canUndo)
                Button("Refazer") { model.redo() }.keyboardShortcut("z", modifiers: [.command, .shift]).disabled(!model.canRedo)
            }
        }
    }
}

final class AppDelegate: NSObject, NSApplicationDelegate {
    func applicationDidFinishLaunching(_ notification: Notification) {
        NSApp.setActivationPolicy(.regular)
        NSApp.activate()
    }
    func applicationShouldTerminateAfterLastWindowClosed(_ sender: NSApplication) -> Bool { true }
}

enum Section: String, CaseIterable, Identifiable {
    case mib2Studio = "MIB2 Studio"
    case overview = "Central", customization = "Personalização", editor = "Editor", simulator = "Simulador", boot = "Inicialização"
    case firmware = "Firmware", resources = "Recursos", compare = "Comparação", emulator = "Emulador"
    case versions = "Versões", recovery = "Recuperação", findings = "Viabilidade"
    var id: String { rawValue }
    var symbol: String {
        switch self {
        case .mib2Studio: return "rectangle.on.rectangle"
        case .overview: return "car"
        case .customization: return "slider.horizontal.3"
        case .editor: return "square.on.square.dashed"
        case .simulator: return "play.display"
        case .boot: return "power"
        case .firmware: return "shippingbox"
        case .resources: return "photo.stack"
        case .compare: return "arrow.left.arrow.right"
        case .emulator: return "cpu"
        case .versions: return "clock.arrow.circlepath"
        case .recovery: return "lifepreserver"
        case .findings: return "checklist"
        }
    }
    static let groups: [(String, [Section])] = [
        ("Criação", [.mib2Studio, .overview, .customization, .editor, .simulator]),
        ("Teste real", [.emulator, .firmware, .resources, .compare]),
        ("Segurança", [.versions, .recovery, .findings]),
    ]
}

struct RootView: View {
    @Environment(StudioModel.self) private var model
    var body: some View {
        @Bindable var model = model
        NavigationSplitView {
            List(selection: $model.section) {
                ForEach(Section.groups, id: \.0) { group in
                    SwiftUI.Section(group.0) {
                        ForEach(group.1) { Label($0.rawValue, systemImage: $0.symbol).tag($0) }
                    }
                }
            }
            .navigationSplitViewColumnWidth(190)
        } detail: {
            Group {
                switch model.section {
                case .mib2Studio:
                    LightweightMIB(directory: URL(fileURLWithPath:FileManager.default.currentDirectoryPath)
                        .appendingPathComponent("dist"), standalone:true) {
                            model.section = .emulator
                        }
                case .overview: OverviewView()
                case .customization: CustomizationView()
                case .editor: EditorView()
                case .simulator: SimulatorView()
                case .boot: BootView()
                case .firmware: FirmwareView()
                case .resources: ResourcesView()
                case .compare: CompareView()
                case .emulator: EmulatorView()
                case .versions: VersionsView()
                case .recovery: RecoveryView()
                case .findings: FindingsView()
                }
            }
            .navigationTitle(model.section.rawValue)
            .navigationSubtitle(model.project.name)
            .toolbar {
                Menu("Ajustes", systemImage:"gearshape") {
                    Button("Inicialização do projeto") { model.section = .boot }
                    Button("Personalização") { model.section = .customization }
                }
            }
        }
        .overlay { if model.busy { ProgressView("Analisando o pacote…").padding(24).background(.regularMaterial, in: .rect(cornerRadius: 12)) } }
        .alert("Não foi possível concluir", isPresented: Binding(get: { model.error != nil }, set: { if !$0 { model.error = nil } })) {
            Button("OK") {}
        } message: { Text(model.error ?? "") }
    }
}

enum StudioEdition {
    static let name: String = {
        switch Bundle.main.bundleIdentifier {
        case "local.visteonstudio.b8.mib2": return "Visteon Studio MIB2"
        case "local.visteonstudio.b8.fiel": return "Visteon Studio B8 Fiel"
        case "local.visteonstudio.b8": return "Visteon Studio B8"
        default: return "Visteon Studio"
        }
    }()
    static let startsInMIB = name != "Visteon Studio"
}
