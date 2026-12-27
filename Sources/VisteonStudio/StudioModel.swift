import AppKit
import Observation
import StudioCore
import UniformTypeIdentifiers

@MainActor @Observable
final class StudioModel {
    var section: Section = StudioEdition.name == "Visteon Studio MIB2" ? .mib2Studio : (StudioEdition.startsInMIB ? .emulator : .overview)
    private(set) var project = StudioProject.standard()
    var screenID: UUID
    var widgetID: UUID?
    var darkTheme = true
    var bus = SimulatedBus()

    var firmware: FirmwarePackage?
    var comparison: FirmwarePackage?
    var changes: [FileChange] = []
    // Edição gráfica da galeria. Tudo em memória; nada é gravado na central.
    struct GraphicEdit: Identifiable, Sendable {
        let id: String            // texture.name
        let rgba: [UInt8]
        let width: Int, height: Int
        let check: TextureReplacementCheck
        let image: CGImage
    }
    var graphicsEdits: [String: GraphicEdit] = [:]
    // Troca das telas de inicialização (Startscreen) do firmware: PNG 800×480 cru (.raw).
    // Não é o logo de boot do mtd5 (esse fica fora do pacote).
    var startupTarget: String?
    var startupEdits: [String: Data] = [:]
    var lastPackage: String?
    var busy = false
    var error: String?

    let store: VersionStore?
    private(set) var records: [VersionRecord] = []
    private var undoStack: [StudioProject] = []
    private var redoStack: [StudioProject] = []
    private var lastEditKey: String?
    private var lastEditTime = Date.distantPast
    @ObservationIgnored private var autosave: Task<Void, Never>?
    @ObservationIgnored private let currentURL: URL

    init() {
        let environment = ProcessInfo.processInfo.environment["VISTEON_STUDIO_HOME"]
        let root = environment.map { URL(fileURLWithPath: $0) }
            ?? URL.applicationSupportDirectory.appendingPathComponent("Visteon Studio")
        currentURL = root.appendingPathComponent("projeto-atual.json")
        store = try? VersionStore(root: root.appendingPathComponent("Versões"))
        screenID = UUID()
        if FileManager.default.fileExists(atPath: currentURL.path) {
            do { project = try StudioProject.decode(Data(contentsOf: currentURL)) } catch {
                // Keep the unreadable file: the next autosave would otherwise overwrite it.
                let kept = root.appendingPathComponent("projeto-ilegivel-\(Int(Date().timeIntervalSince1970)).json")
                try? FileManager.default.moveItem(at: currentURL, to: kept)
                self.error = "O projeto salvo não pôde ser lido e foi guardado em \(kept.path). \(error.localizedDescription)"
            }
        }
        if store == nil { error = "Não foi possível abrir a pasta de versões em \(root.path)." }
        screenID = project.home
        records = store?.records ?? []
        // Atalho de teste: abre a galeria já com um pacote importado. Só leitura; nada é gravado.
        if let fwPath = ProcessInfo.processInfo.environment["VISTEON_IMPORT_FIRMWARE"],
           FileManager.default.fileExists(atPath: fwPath),
           let fw = try? FirmwarePackage(url: URL(fileURLWithPath: fwPath)) {
            firmware = fw
            section = .resources
        }
        // Atalho de teste: pré-carrega a imagem de inicialização (800×480) e, se houver,
        // registra a troca no Startscreen alvo. Só preview/projeto; nada na central.
        if let bootPath = ProcessInfo.processInfo.environment["VISTEON_BOOT_IMAGE"],
           let data = try? Data(contentsOf: URL(fileURLWithPath: bootPath)),
           let png = ImageTools.resizedPNG(data, width: 800, height: 480) {
            project.boot.imagePNG = png
            if let t = ProcessInfo.processInfo.environment["VISTEON_STARTSCREEN_TARGET"] {
                startupTarget = t
                if (firmware?.archive.entry(t)) != nil { startupEdits[t] = png }
            }
            section = .boot
        }
    }

    // MARK: edição
    var canUndo: Bool { !undoStack.isEmpty }
    var canRedo: Bool { !redoStack.isEmpty }
    var screen: Screen? { project.screen(screenID) }
    var widget: PanelWidget? { screen?.widgets.first { $0.id == widgetID } }

    /// Edits that share a key and arrive close together become one undo step.
    func edit(_ key: String? = nil, _ change: (inout StudioProject) -> Void) {
        var next = project
        change(&next)
        guard next != project else { return }
        if key == nil || key != lastEditKey || Date().timeIntervalSince(lastEditTime) > 1 {
            undoStack.append(project)
            if undoStack.count > 100 { undoStack.removeFirst() }
        }
        (lastEditKey, lastEditTime) = (key, Date())
        redoStack.removeAll()
        project = next
        scheduleSave()
    }
    func undo() { step(from: &undoStack, to: &redoStack) }
    func redo() { step(from: &redoStack, to: &undoStack) }
    private func step(from: inout [StudioProject], to: inout [StudioProject]) {
        guard let p = from.popLast() else { return }
        to.append(project)
        project = p
        lastEditKey = nil
        if project.screen(screenID) == nil { screenID = project.home }
        scheduleSave()
    }
    func replaceProject(_ p: StudioProject) {
        edit { $0 = p }
        (screenID, widgetID) = (p.home, nil)
    }
    private func scheduleSave() {
        autosave?.cancel()
        autosave = Task { [weak self] in
            try? await Task.sleep(for: .milliseconds(400))
            guard !Task.isCancelled, let self else { return }
            do { try self.project.encoded().write(to: self.currentURL, options: .atomic) } catch { self.error = error.localizedDescription }
        }
    }

    func editWidget(_ key: String, _ change: (inout PanelWidget) -> Void) {
        guard let id = widgetID else { return }
        edit("\(id)-\(key)") { p in
            guard let s = p.screens.firstIndex(where: { $0.id == screenID }),
                  let w = p.screens[s].widgets.firstIndex(where: { $0.id == id }) else { return }
            change(&p.screens[s].widgets[w])
            p.screens[s].widgets[w].clamp()
        }
    }
    func editScreen(_ key: String? = nil, _ change: (inout Screen) -> Void) {
        edit(key) { p in
            guard let s = p.screens.firstIndex(where: { $0.id == screenID }) else { return }
            change(&p.screens[s])
        }
    }
    func addWidget(_ kind: WidgetKind) {
        let size: (Double, Double) = switch kind {
        case .gauge: (200, 200)
        case .panel: (300, 180)
        case .bar: (300, 90)
        default: (200, 70)
        }
        let w = PanelWidget(kind, 300, 200, size.0, size.1, title: kind == .panel || kind == .clock ? "" : kind.rawValue,
                       icon: kind == .tile ? "gauge" : "", signal: [.gauge, .bar, .value].contains(kind) ? "speed" : "", fontSize: 24)
        editScreen { $0.widgets.append(w) }
        widgetID = w.id
    }
    func deleteWidget() {
        guard let id = widgetID else { return }
        editScreen { $0.widgets.removeAll { $0.id == id } }
        widgetID = nil
    }
    func addScreen() {
        let s = Screen(name: "Nova tela", widgets: [
            PanelWidget(.tile, 32, 18, 120, 48, title: "Início", icon: "back", fontSize: 18, action: .screen(project.home)),
        ])
        edit { $0.screens.append(s) }
        (screenID, widgetID) = (s.id, nil)
    }
    func deleteScreen() {
        guard screenID != project.home else { return }
        let id = screenID
        (screenID, widgetID) = (project.home, nil)
        edit { p in
            p.screens.removeAll { $0.id == id }
            for s in p.screens.indices {
                for w in p.screens[s].widgets.indices where p.screens[s].widgets[w].action == .screen(id) { p.screens[s].widgets[w].action = .none }
            }
        }
    }

    // MARK: arquivos
    private func pick(_ types: [UTType]) -> URL? {
        let panel = NSOpenPanel()
        panel.allowedContentTypes = types
        return panel.runModal() == .OK ? panel.url : nil
    }
    func importFirmware() {
        guard let url = pick([UTType(filenameExtension: "tar") ?? .archive]) else { return }
        section = .firmware
        loadFirmware(url)
    }
    func loadFirmware(_ url: URL) {
        load(url) { self.firmware = $0; self.refreshChanges() }
    }
    /// Files dropped on the window or opened from Finder.
    func open(_ url: URL) {
        switch url.pathExtension.lowercased() {
        case "tar" where section == .compare && firmware != nil: loadComparison(url)
        case "tar": section = .firmware; loadFirmware(url)
        case "json": attempt { replaceProject(try StudioProject.decode(Data(contentsOf: url))); section = .editor }
        default: error = "O Studio abre pacotes .tar e projetos .json."
        }
    }
    /// Last extraction summary, shown to the user. Extraction only writes to the
    /// chosen folder; it never touches the package or any unit.
    var lastExport: String?
    func exportFirmware(pngToo: Bool) {
        guard let fw = firmware else { return }
        let panel = NSOpenPanel()
        panel.canChooseDirectories = true
        panel.canChooseFiles = false
        panel.canCreateDirectories = true
        panel.prompt = "Extrair aqui"
        panel.message = "Escolha uma pasta vazia para os arquivos extraídos."
        guard panel.runModal() == .OK, let base = panel.url else { return }
        let out = base.appendingPathComponent(fw.name.replacingOccurrences(of: ".tar", with: "") + "_extraido")
        attempt {
            let m = try FileExtractor.extract(fw, to: out)
            try FileExtractor.sha256sum(m).write(to: out.appendingPathComponent("SHA256SUMS.txt"), atomically: true, encoding: .utf8)
            let enc = JSONEncoder(); enc.outputFormatting = [.prettyPrinted, .sortedKeys]; enc.dateEncodingStrategy = .iso8601
            try enc.encode(m).write(to: out.appendingPathComponent("manifest.json"))
            var pngs = 0
            if pngToo {
                let dir = out.appendingPathComponent("_png"); try FileManager.default.createDirectory(at: dir, withIntermediateDirectories: true)
                for t in fw.textures {
                    guard let px = try? fw.pixels(t), let data = ImageTools.pngData(rgba: px, width: t.width, height: t.height) else { continue }
                    let name = (t.path as NSString).lastPathComponent.replacingOccurrences(of: "_ovg.bin", with: "") + ".png"
                    try? data.write(to: dir.appendingPathComponent(name)); pngs += 1
                }
            }
            lastExport = "\(m.files.count) arquivos\(pngToo ? ", \(pngs) PNG" : ""), com SHA256SUMS.txt, em \(out.lastPathComponent)"
            NSWorkspace.shared.activateFileViewerSelecting([out])
        }
    }
    func importComparison() {
        guard let url = pick([UTType(filenameExtension: "tar") ?? .archive]) else { return }
        loadComparison(url)
    }
    private func loadComparison(_ url: URL) {
        load(url) { self.comparison = $0; self.refreshChanges() }
    }
    private func load(_ url: URL, then: @escaping @MainActor (FirmwarePackage) -> Void) {
        busy = true
        Task {
            let result = await Task.detached { Result { try FirmwarePackage(url: url) } }.value
            busy = false
            switch result {
            case .success(let fw): then(fw)
            case .failure(let e): error = e.localizedDescription
            }
        }
    }
    private func refreshChanges() {
        guard let a = firmware?.archive, let b = comparison?.archive else { changes = []; return }
        busy = true
        Task {
            changes = await Task.detached { FirmwareDiff.compare(a, b) }.value
            busy = false
        }
    }
    func openProject() {
        guard let url = pick([.json]) else { return }
        attempt { replaceProject(try StudioProject.decode(Data(contentsOf: url))) }
    }
    func exportProject() {
        let panel = NSSavePanel()
        panel.allowedContentTypes = [.json]
        panel.nameFieldStringValue = "\(project.name).json"
        guard panel.runModal() == .OK, let url = panel.url else { return }
        attempt { try project.encoded().write(to: url, options: .atomic) }
    }
    func pickBootImage() {
        guard let url = pick([.png, .jpeg]) else { return }
        attempt {
            guard let png = ImageTools.resizedPNG(try Data(contentsOf: url), width: 800, height: 480) else {
                throw StudioError.invalidAsset("a imagem não pôde ser lida")
            }
            edit { $0.boot.imagePNG = png }
        }
    }
    func pickImage() -> CGImage? {
        guard let url = pick([.png, .jpeg]), let data = try? Data(contentsOf: url) else { return nil }
        let image = ImageTools.decode(data)
        if image == nil { error = "A imagem não pôde ser lida." }
        return image
    }

    // MARK: versões
    func saveVersion(note: String) {
        attempt {
            try store?.add(try project.encoded(), kind: .project, name: project.name, note: note)
            records = store?.records ?? []
        }
    }
    func backUpFirmware() {
        guard let fw = firmware else { return }
        attempt {
            try store?.add(fw.archive.source, kind: .firmware, name: fw.name, note: "Versão \(fw.customerVersion ?? "desconhecida")")
            records = store?.records ?? []
        }
    }
    func restore(_ r: VersionRecord) {
        attempt {
            guard let data = try store?.data(for: r) else { return }
            switch r.kind {
            case .project: replaceProject(try StudioProject.decode(data)); section = .editor
            case .firmware: firmware = try FirmwarePackage(name: r.name, data: data); refreshChanges(); section = .firmware
            }
        }
    }
    func remove(_ r: VersionRecord) {
        attempt { try store?.remove(r); records = store?.records ?? [] }
    }
    // MARK: galeria gráfica
    var fittingGraphicsEdits: [GraphicEdit] { graphicsEdits.values.filter { $0.check.fits }.sorted { $0.id < $1.id } }
    func editGraphic(_ t: TextureDescriptor) {
        guard let i = pickImage() else { return }
        let rgba = ImageTools.rgba(i)
        let check = TextureReplacementCheck(rgba: rgba, width: i.width, height: i.height, target: t)
        graphicsEdits[t.name] = GraphicEdit(id: t.name, rgba: rgba, width: i.width, height: i.height, check: check, image: i)
    }
    func clearGraphic(_ name: String) { graphicsEdits[name] = nil }
    func clearAllGraphics() { graphicsEdits.removeAll() }
    // MARK: telas de inicialização (Startscreen) do firmware
    /// Startscreen_*.png de 800×480 em opt/gresfiles/Startscreens_*. Alvos da troca .raw.
    var startupTargets: [String] {
        guard let fw = firmware else { return [] }
        return fw.archive.entries.filter {
            $0.kind == .file && $0.name.lowercased().hasPrefix("startscreen") && $0.name.lowercased().hasSuffix(".png")
        }.map(\.path).sorted()
    }
    /// Importa uma imagem, ajusta a 800×480 sem deformar, salva no projeto (preview) e,
    /// se há alvo escolhido, registra a troca .raw pro pacote. Nada é gravado na central.
    func importStartupImage() {
        guard let url = pick([.png, .jpeg]), let data = try? Data(contentsOf: url) else { return }
        guard let png = ImageTools.resizedPNG(data, width: 800, height: 480) else { error = "A imagem não pôde ser lida."; return }
        edit { $0.boot.imagePNG = png }
        if let t = startupTarget { startupEdits[t] = png }
    }
    /// Usa a imagem já salva no projeto como troca do Startscreen escolhido.
    func useBootImageForStartup() {
        guard let t = startupTarget else { error = "Escolha qual Startscreen trocar."; return }
        guard let png = project.boot.imagePNG else { error = "Importe uma imagem de inicialização primeiro."; return }
        startupEdits[t] = png
    }
    func clearStartup() { if let t = startupTarget { startupEdits[t] = nil } }
    var hasGraphicsToPackage: Bool { !fittingGraphicsEdits.isEmpty || !startupEdits.isEmpty }
    func applyThemePreset(_ p: ThemePreset) { edit("theme-preset") { p.apply(to: &$0.theme) } }
    /// Monta o pacote gráfico-only das trocas que cabem e grava numa pasta vazia. Nunca instala.
    func generateGraphicsPackage() {
        guard let fw = firmware else { return }
        let edits = fittingGraphicsEdits
        guard hasGraphicsToPackage else { error = "Nenhuma troca que caiba no espaço original para empacotar."; return }
        let panel = NSOpenPanel()
        panel.canChooseDirectories = true; panel.canChooseFiles = false; panel.canCreateDirectories = true
        panel.message = "Escolha uma pasta vazia para o pacote gráfico-only"
        guard panel.runModal() == .OK, let dir = panel.url else { return }
        attempt {
            let texReps = edits.map { GraphicsReplacement(target: $0.id, source: .texture(rgba: $0.rgba, width: $0.width, height: $0.height)) }
            let rawReps = startupEdits.map { GraphicsReplacement(target: $0.key, source: .raw($0.value)) }
            let plan = GraphicsPackagePlan(replacements: texReps + rawReps, note: "Gerado pela galeria do Visteon Studio")
            let m = try GraphicsPackageBuilder.write(base: fw, plan: plan, to: dir)
            lastPackage = "Pacote \(m.packageName) com \(m.items.count) recursos gravado em \(dir.path).\nSHA-256 \(m.packageSHA256). Nada foi gravado na central."
        }
    }
    private func attempt(_ work: () throws -> Void) {
        do { try work() } catch { self.error = error.localizedDescription }
    }
}

enum ImageTools {
    static func image(rgba: [UInt8], width: Int, height: Int) -> CGImage? {
        guard let provider = CGDataProvider(data: Data(rgba) as CFData) else { return nil }
        return CGImage(width: width, height: height, bitsPerComponent: 8, bitsPerPixel: 32, bytesPerRow: width * 4,
                       space: CGColorSpace(name: CGColorSpace.sRGB)!, bitmapInfo: CGBitmapInfo(rawValue: CGImageAlphaInfo.last.rawValue),
                       provider: provider, decode: nil, shouldInterpolate: false, intent: .defaultIntent)
    }
    static func decode(_ data: Data) -> CGImage? {
        CGImageSourceCreateWithData(data as CFData, nil).flatMap { CGImageSourceCreateImageAtIndex($0, 0, nil) }
    }
    static func rgba(_ image: CGImage) -> [UInt8] {
        var out = [UInt8](repeating: 0, count: image.width * image.height * 4)
        let context = CGContext(data: &out, width: image.width, height: image.height, bitsPerComponent: 8, bytesPerRow: image.width * 4,
                                space: CGColorSpace(name: CGColorSpace.sRGB)!, bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)
        context?.draw(image, in: CGRect(x: 0, y: 0, width: image.width, height: image.height))
        for i in stride(from: 0, to: out.count, by: 4) where out[i + 3] != 0 && out[i + 3] != 255 {
            for k in 0..<3 { out[i + k] = UInt8(min(255, Int(out[i + k]) * 255 / Int(out[i + 3]))) }
        }
        return out
    }
    /// Fills the target while keeping the aspect ratio.
    static func resizedPNG(_ data: Data, width: Int, height: Int) -> Data? {
        guard let image = decode(data),
              let c = CGContext(data: nil, width: width, height: height, bitsPerComponent: 8, bytesPerRow: 0,
                                space: CGColorSpace(name: CGColorSpace.sRGB)!, bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue) else { return nil }
        let scale = max(Double(width) / Double(image.width), Double(height) / Double(image.height))
        let (w, h) = (Double(image.width) * scale, Double(image.height) * scale)
        c.interpolationQuality = .high
        c.draw(image, in: CGRect(x: (Double(width) - w) / 2, y: (Double(height) - h) / 2, width: w, height: h))
        return c.makeImage().flatMap { NSBitmapImageRep(cgImage: $0).representation(using: .png, properties: [:]) }
    }
    static func pngData(rgba: [UInt8], width: Int, height: Int) -> Data? {
        image(rgba: rgba, width: width, height: height).flatMap { NSBitmapImageRep(cgImage: $0).representation(using: .png, properties: [:]) }
    }
}
