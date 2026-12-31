import SwiftUI
import StudioCore

@main
struct VisteonStudioApp: App {
    @State private var model = FirmwareWorkspace()
    @NSApplicationDelegateAdaptor private var delegate: AppDelegate

    var body: some Scene {
        Window(StudioEdition.name, id: "main") {
            RootView()
                .environment(model)
                .frame(minWidth: 990, minHeight: 640)
                .onOpenURL { model.openFromFinder($0) }
                .task { model.restore() }
        }
        .defaultSize(width: 1160, height: 740)
        .commands {
            CommandGroup(replacing: .newItem) {
                Button("Abrir pacotes TAR…") { model.choose() }.keyboardShortcut("o").disabled(model.progress != nil)
                Button("Abrir 5532 LS…") { model.choose(.original) }.disabled(model.progress != nil)
                Button("Abrir UI23.1…") { model.choose(.ui23) }.disabled(model.progress != nil)
                Divider()
                Button("Exportar comparação…") { model.exportReport() }
                    .keyboardShortcut("e")
                    .disabled(model.pair.comparison == nil || model.progress != nil)
            }
            CommandGroup(replacing: .saveItem) {
                Button("Gerar TAR para o emulador…") {
                    model.target = .guest
                    model.section = .generate
                    model.chooseDestination()
                }.keyboardShortcut("s").disabled(!model.pair.verified || !model.hasAdapter || model.progress != nil)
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

struct RootView: View {
    @Environment(FirmwareWorkspace.self) private var model
    @State private var targeted = false
    var body: some View {
        @Bindable var model = model
        NavigationSplitView {
            List(FirmwareWorkspace.Page.allCases, selection: $model.section) { page in
                Label(page.rawValue, systemImage: page.symbol)
                    .padding(.vertical, 5)
                    .tag(page)
            }
            .navigationSplitViewColumnWidth(min: 176, ideal: 198, max: 240)
            .safeAreaInset(edge: .bottom) {
                HStack(spacing: 9) {
                    Image(systemName: "car.fill").font(.title2)
                    VStack(alignment: .leading, spacing: 3) {
                        Text("Jetta TSI").font(.headline)
                        Text("6RF 035 187 C").font(.caption.monospaced())
                    }
                    Spacer()
                }.foregroundStyle(.secondary).padding(18)
            }
        } detail: {
            Group {
                switch model.section {
                case .firmware: PackagesView()
                case .compare: DifferencesView()
                case .generate: BuildFirmwareView()
                case .emulator: EmulatorView()
                }
            }
            .frame(maxWidth: .infinity, maxHeight: .infinity)
            .navigationTitle(model.section.rawValue)
            .navigationSubtitle("Visteon Studio  ·  5532 LS + UI23.1")
            .overlay {
                if targeted {
                    RoundedRectangle(cornerRadius: 14)
                        .strokeBorder(.tint, style: StrokeStyle(lineWidth: 3, dash: [8, 6]))
                        .padding(6).allowsHitTesting(false)
                }
            }
            .dropDestination(for: URL.self) { urls, _ in
                guard !urls.isEmpty, model.progress == nil else { return false }
                model.load(urls)
                return true
            } isTargeted: { targeted = $0 }
        }
        .disabled(model.progress != nil)
        .overlay {
            if let label = model.progress {
                HStack(spacing: 16) {
                    ProgressView().controlSize(.small)
                    Text(label).font(.headline)
                }
                .padding(24).background(.regularMaterial, in: .rect(cornerRadius: 14))
                .shadow(color: .black.opacity(0.18), radius: 14, y: 4)
            }
        }
        .alert("Não foi possível concluir", isPresented: Binding(
            get: { model.error != nil }, set: { if !$0 { model.error = nil } }
        )) {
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
