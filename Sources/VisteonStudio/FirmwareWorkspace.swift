import AppKit
import Observation
import StudioCore
import UniformTypeIdentifiers

@MainActor @Observable
final class FirmwareWorkspace {
    enum Page: String, CaseIterable, Identifiable {
        case firmware = "Pacotes TAR"
        case compare = "Comparação"
        case generate = "Gerar firmware"
        case emulator = "Emulador"
        var id: Self { self }
        var symbol: String {
            switch self {
            case .firmware: return "archivebox"
            case .compare: return "arrow.left.arrow.right"
            case .generate: return "shippingbox"
            case .emulator: return "cpu"
            }
        }
    }

    enum Target: String, CaseIterable { case headUnit = "UI23 · Bancada ARM", guest = "Emulador · QEMU" }
    var target: Target = .headUnit
    var section: Page = .firmware
    private(set) var pair = PackagePair()
    private(set) var output: WorkbenchBuilder.Output?
    private(set) var progress: String?
    private(set) var requestedEmulationURL: URL?
    var error: String?
    private let defaults: UserDefaults
    private let root: URL
    let adapter: URL
    let nativeModules: URL?
    private(set) var nativeFolder: URL?
    private var started = false
    private var finderQueue: [URL] = []
    private static let preference = "firmware.workspace.paths.v1"
    private static let tarType = UTType(filenameExtension: "tar") ?? .archive

    init(defaults: UserDefaults = .standard, base: URL? = nil, adapter: URL? = nil, nativeModules: URL? = nil) {
        self.defaults = defaults
        let root = base ?? URL(fileURLWithPath: EmulatorEngine.projectRoot).appendingPathComponent("emulator")
        self.root = root
        self.nativeModules = nativeModules ?? Bundle.main.url(forResource: "Native23", withExtension: nil)
        self.adapter = adapter ?? Bundle.main.url(forResource: "ARM23", withExtension: nil)
            ?? root.appendingPathComponent("variants/5532-ARM23-pq28-QEMU-APENAS.tar")
    }

    var hasAdapter: Bool { FileManager.default.isReadableFile(atPath: adapter.path) }
    var originalURL: URL? { confirmed(.original) }
    var ui23URL: URL? { confirmed(.ui23) }
    var builtURL: URL? { output?.url }
    var projectURLs: [URL] {
        PackageRole.allCases.map { root.appendingPathComponent($0.examplePath) }
            .filter { FileManager.default.isReadableFile(atPath: $0.path) }
    }
    private func confirmed(_ role: PackageRole) -> URL? {
        guard let input = pair.inputs[role], input.verified else { return nil }
        return input.url
    }

    // Only file paths go into preferences. Recheck the actual bytes on every open.
    private func remember() {
        var paths = pair.inputs.values.reduce(into: [String: String]()) { $0[$1.role.rawValue] = $1.url.path }
        paths["built"] = builtURL?.path
        defaults.set(paths, forKey: Self.preference)
    }

    func restore() {
        guard !started else { return }
        started = true
        guard let paths = defaults.dictionary(forKey: Self.preference) as? [String: String] else { return }
        func existing(_ name: String) -> URL? {
            guard let path = paths[name], FileManager.default.isReadableFile(atPath: path) else { return nil }
            return URL(fileURLWithPath: path)
        }
        let urls = PackageRole.allCases.compactMap { existing($0.rawValue) }
        if !urls.isEmpty { load(urls, restoring: existing("built")) }
    }

    func openFromFinder(_ url: URL) {
        started = true
        if progress != nil { finderQueue.append(url) }
        else { load([url]) }
    }

    func choose(_ role: PackageRole? = nil) {
        let panel = NSOpenPanel()
        panel.allowedContentTypes = [Self.tarType]
        panel.message = role.map { "Escolha o TAR da \($0.rawValue)." }
            ?? "Escolha a 5532 LS, a UI23.1 ou os dois TARs juntos."
        panel.allowsMultipleSelection = role == nil
        panel.prompt = "Importar"
        if panel.runModal() == .OK { load(panel.urls, expecting: role) }
    }

    func load(_ urls: [URL], expecting role: PackageRole? = nil, restoring saved: URL? = nil) {
        guard progress == nil else { return }
        started = true
        if let file = urls.first, urls.count == 1, role == nil, saved == nil, pair.verified,
           WorkbenchBuilder.validFilename(file.lastPathComponent) {
            target = .guest
            section = .generate
            generate(at: file, reopen: true)
            return
        }
        let current = pair
        progress = "Verificando os TARs e comparando os arquivos…"
        Task {
            defer { finish() }
            do {
                let next = try await Task.detached(priority: .userInitiated) {
                    try current.importing(urls, expecting: role)
                }.value
                pair = next
                output = nil
                target = .headUnit
                nativeFolder = nil
                requestedEmulationURL = nil
                section = .firmware
                remember()
                if let saved, next.verified {
                    try await create(next, at: saved, reopen: true)
                }
            } catch { self.error = error.localizedDescription }
        }
    }

    private func finish() {
        progress = nil
        if !finderQueue.isEmpty { openFromFinder(finderQueue.removeFirst()) }
    }

    func remove(_ role: PackageRole) {
        guard progress == nil else { return }
        pair.remove(role)
        requestedEmulationURL = nil
        output = nil
        nativeFolder = nil
        remember()
    }

    func showEmulator(_ url: URL) {
        requestedEmulationURL = url
        section = .emulator
    }

    func chooseNativeFolder() {
        guard nativeModules != nil, pair.verified, progress == nil else { return }
        let panel = NSOpenPanel()
        panel.canChooseDirectories = true
        panel.canChooseFiles = false
        panel.canCreateDirectories = true
        panel.message = "Escolha um local onde a pasta UI23 ainda não exista. O Studio criará essa pasta com o aplicativo ARM, as bibliotecas, os recursos e o manifesto integracao.json para testes de bancada."
        panel.prompt = "Exportar UI23"
        if panel.runModal() == .OK, let folder = panel.url { prepareNative(in: folder) }
    }

    func prepareNative(in folder: URL) {
        guard let nativeModules, pair.verified, progress == nil else { return }
        let inputs = pair
        nativeFolder = nil
        error = nil
        progress = "Verificando o aplicativo ARM e reunindo as bibliotecas e os recursos da UI23…"
        Task {
            defer { finish() }
            do {
                nativeFolder = try await Task.detached(priority: .userInitiated) {
                    try inputs.prepareNative(modules: nativeModules, in: folder)
                }.value
            } catch { self.error = error.localizedDescription }
        }
    }

    func chooseDestination() {
        guard pair.verified, progress == nil else { return }
        let panel = NSOpenPanel()
        panel.canChooseDirectories = true
        panel.canChooseFiles = false
        panel.canCreateDirectories = true
        panel.message = "Escolha onde guardar o TAR do emulador. Os arquivos existentes serão mantidos."
        panel.prompt = "Gerar TAR aqui"
        guard panel.runModal() == .OK, let folder = panel.url else { return }
        generate(at: Self.freeDestination(in: folder))
    }

    static func freeDestination(in folder: URL) -> URL {
        var file = folder.appendingPathComponent(WorkbenchBuilder.suggestedFilename)
        var number = 1
        while FileManager.default.fileExists(atPath: file.path) {
            number += 1
            file = folder.appendingPathComponent("5532-ARM23-UI23-\(number)-QEMU-APENAS.tar")
        }
        return file
    }

    func openBuilt() {
        let panel = NSOpenPanel()
        panel.allowedContentTypes = [Self.tarType]
        panel.message = "Selecione um TAR combinado gerado para o QEMU."
        if panel.runModal() == .OK, let url = panel.url { generate(at: url, reopen: true) }
    }

    func generate(at url: URL, reopen: Bool = false) {
        guard progress == nil, pair.verified else { return }
        progress = reopen ? "Verificando a imagem do emulador…" : "Gerando o TAR e conferindo a integridade…"
        Task {
            defer { finish() }
            do { try await create(pair, at: url, reopen: reopen) }
            catch { self.error = error.localizedDescription }
        }
    }

    private func create(_ inputs: PackagePair, at url: URL, reopen: Bool) async throws {
        let adapter = self.adapter
        let result = try await Task.detached(priority: .userInitiated) {
            try inputs.generate(adapter: adapter, destination: url, reopen: reopen)
        }.value
        output = result
        requestedEmulationURL = result.url
        remember()
    }

    func exportReport() {
        guard progress == nil, pair.comparison != nil else { return }
        let panel = NSSavePanel()
        panel.nameFieldStringValue = "Comparacao-5532-UI23.json"
        panel.allowedContentTypes = [.json]
        guard panel.runModal() == .OK, let url = panel.url else { return }
        let inputs = pair
        progress = "Exportando a comparação…"
        Task {
            defer { finish() }
            do {
                try await Task.detached {
                    try inputs.report().write(to: url, options: .atomic)
                }.value
                NSWorkspace.shared.activateFileViewerSelecting([url])
            } catch { self.error = error.localizedDescription }
        }
    }
}
