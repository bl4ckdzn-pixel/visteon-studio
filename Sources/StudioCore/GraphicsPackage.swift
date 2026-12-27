import Foundation

// Gerador EXPERIMENTAL de pacotes de atualização contendo SOMENTE recursos
// gráficos (texturas OVG, fontes e PNGs sob opt/gresfiles). Tudo é construído em
// memória e gravado apenas numa pasta escolhida pelo usuário: nada é instalado na
// central, e nada fora de `opt/gresfiles/` entra no pacote. Kernel, bootloader,
// VIP, Bluetooth, codificação e a versão (stdplus.ini) nunca são tocados.

/// Um recurso gráfico a trocar no pacote.
public struct GraphicsReplacement: Sendable {
    public enum Source: Sendable {
        /// Imagem RGBA que será reencodada para o descriptor OVG original (mesmo
        /// formato e dimensões), respeitando o orçamento de bytes.
        case texture(rgba: [UInt8], width: Int, height: Int)
        /// Bytes copiados tal e qual (fonte .ttf, PNG, fundo) para o caminho dado.
        case raw(Data)
    }
    /// Nome do descriptor (ex.: `image_btn_appconnect_view_info_back_icon`) para
    /// `.texture`, ou caminho sob `opt/gresfiles/` para `.raw`.
    public let target: String
    public let source: Source
    public init(target: String, source: Source) { (self.target, self.source) = (target, source) }
}

public struct GraphicsPackagePlan: Sendable {
    public var replacements: [GraphicsReplacement]
    public var note: String
    public init(replacements: [GraphicsReplacement], note: String = "") {
        (self.replacements, self.note) = (replacements, note)
    }
}

public struct GraphicsPackageItem: Codable, Hashable, Sendable {
    public let path: String
    public let size: Int
    public let sha256: String
    public let format: String?
    public let width: Int?
    public let height: Int?
    public let encodedBytes: Int?
    public let budget: Int?
}

public struct GraphicsPackageManifest: Codable, Sendable {
    public let basePackage: String
    public let baseSHA256: String
    public let packageName: String
    public let packageSHA256: String
    public let packageBytes: Int
    public let date: Date
    public let items: [GraphicsPackageItem]
    public let configText: String
    public let warnings: [String]
}

public enum GraphicsPackageBuilder {
    /// Único prefixo que o pacote pode conter. Qualquer outro caminho é recusado.
    public static let allowedPrefix = "opt/gresfiles/"

    /// `config.txt` que desliga toda gravação de componente e declara apenas a
    /// árvore de gráficos. Omitimos de propósito `opt/stdplus.ini`, `kernelImage`,
    /// `u-boot.bin`, `vipImage.bin`, `bt_ac_firm/` e `script/`.
    public static let configText = """
    # EXPERIMENTAL: somente recursos graficos (opt/gresfiles).
    # NAO instalar sem dump do 5516 e recuperacao validada.
    kernel_update:0
    bootloader_update:0
    vip_update:0
    bt_update:0
    middleware_update:0
    [file]:[opt/gresfiles]
    """

    /// Monta o pacote. Lança antes de produzir qualquer byte se uma troca não
    /// couber no original ou mirar um arquivo fora de `opt/gresfiles/`.
    public static func build(base: FirmwarePackage,
                             plan: GraphicsPackagePlan,
                             packageName: String = "graphics_only_experimental.tar") throws
        -> (data: Data, manifest: GraphicsPackageManifest) {

        let byName = Dictionary(base.textures.map { ($0.name, $0) }, uniquingKeysWith: { a, _ in a })
        var items: [GraphicsPackageItem] = []
        var staged: [(path: String, body: Data)] = []

        for r in plan.replacements {
            let path: String
            let body: Data
            var fmt: String?, w: Int?, h: Int?, enc: Int?, budget: Int?

            switch r.source {
            case .texture(let rgba, let width, let height):
                guard rgba.count == width * height * 4 else {
                    throw StudioError.invalidAsset("\(r.target): RGBA com \(rgba.count) bytes ≠ \(width*height*4)")
                }
                guard let d = byName[r.target] else {
                    throw StudioError.notFound("textura \(r.target) não existe no pacote base")
                }
                let check = TextureReplacementCheck(rgba: rgba, width: width, height: height, target: d)
                guard check.sizeMatches else {
                    throw StudioError.invalidAsset("\(r.target): \(width)×\(height) ≠ \(d.width)×\(d.height) do original")
                }
                guard check.fits else {
                    throw StudioError.invalidAsset("\(r.target): \(check.encodedSize) bytes passam do orçamento \(check.budget)")
                }
                body = d.compressed ? OVG.encodeRLE(rgba: rgba, format: d.format)
                                    : Data(OVG.fromRGBA(rgba, d.format))
                path = "opt/" + d.path   // d.path = "gresfiles/<nome>_ovg.bin"
                (fmt, w, h, enc, budget) = (d.format.label, width, height, check.encodedSize, check.budget)

            case .raw(let data):
                let rel = r.target.hasPrefix(allowedPrefix) ? r.target : allowedPrefix + r.target
                path = rel
                body = data
            }

            // Barreiras de segurança: só opt/gresfiles, nunca arquivo crítico.
            guard path.hasPrefix(allowedPrefix) else {
                throw StudioError.invalidAsset("fora de opt/gresfiles: \(path)")
            }
            guard !FileChange(path: path, kind: .modified, oldSize: nil, newSize: nil).isCritical else {
                throw StudioError.invalidAsset("arquivo crítico recusado: \(path)")
            }
            guard path.split(separator: "/").allSatisfy({ $0 != ".." }), !path.hasPrefix("/") else {
                throw StudioError.invalidAsset("caminho inseguro: \(path)")
            }
            staged.append((path, body))
            items.append(GraphicsPackageItem(path: path, size: body.count, sha256: sha256Hex(body),
                                             format: fmt, width: w, height: h, encodedBytes: enc, budget: budget))
        }
        guard !staged.isEmpty else { throw StudioError.invalidArchive("nenhum recurso gráfico para empacotar") }

        var writer = TarFixtureWriter()
        writer.add("config.txt", Data(configText.utf8))
        for s in staged.sorted(by: { $0.path < $1.path }) { writer.add(s.path, s.body) }
        let data = writer.finish()

        let warnings = [
            "Pacote EXPERIMENTAL de teste offline. A aceitação de um pacote só-gráfico pelo atualizador OEM da 5516 NÃO está verificada.",
            "Não substitui o executável opt/hmi: os descriptors vêm do 5532 e podem não casar com os do 5516. Confirme a compatibilidade antes.",
            "Não instalar sem dump completo do 5516 e procedimento de recuperação validado.",
        ]
        let manifest = GraphicsPackageManifest(
            basePackage: base.name, baseSHA256: base.sha256,
            packageName: packageName, packageSHA256: sha256Hex(data), packageBytes: data.count,
            date: Date(), items: items.sorted { $0.path < $1.path }, configText: configText, warnings: warnings)
        return (data, manifest)
    }

    /// Grava o pacote e o manifesto numa pasta vazia. Nunca instala nada.
    @discardableResult
    public static func write(base: FirmwarePackage, plan: GraphicsPackagePlan, to dir: URL,
                             packageName: String = "graphics_only_experimental.tar") throws -> GraphicsPackageManifest {
        let fm = FileManager.default
        var isDir: ObjCBool = false
        if fm.fileExists(atPath: dir.path, isDirectory: &isDir) {
            guard isDir.boolValue else { throw StudioError.invalidArchive("o destino não é uma pasta: \(dir.path)") }
            let existing = try fm.contentsOfDirectory(atPath: dir.path).filter { !$0.hasPrefix(".") }
            guard existing.isEmpty else { throw StudioError.invalidArchive("a pasta de destino não está vazia: \(dir.path)") }
        } else {
            try fm.createDirectory(at: dir, withIntermediateDirectories: true)
        }
        let (data, manifest) = try build(base: base, plan: plan, packageName: packageName)
        try data.write(to: dir.appendingPathComponent(packageName))
        let enc = JSONEncoder(); enc.outputFormatting = [.prettyPrinted, .sortedKeys]; enc.dateEncodingStrategy = .iso8601
        try enc.encode(manifest).write(to: dir.appendingPathComponent("manifest.json"))
        let sums = manifest.items.map { "\($0.sha256)  \($0.path)" }.joined(separator: "\n") + "\n"
        try sums.write(to: dir.appendingPathComponent("SHA256SUMS.txt"), atomically: true, encoding: .utf8)
        return manifest
    }
}

/// Compara as tabelas de descriptors de duas versões (ex.: 5516 e 5532) para dizer
/// quais texturas podem ser trocadas 1:1 e quais mudaram de formato/dimensão.
public enum TextureTable {
    public struct Entry: Codable, Hashable, Sendable {
        public enum State: String, Codable, Sendable {
            case identical = "igual", resized = "mudou dimensão/formato", onlyInA = "só na A", onlyInB = "só na B"
        }
        public let name: String
        public let state: State
        public let a: String?   // "WxH FMT" na versão A
        public let b: String?
    }
    public static func compare(_ a: FirmwarePackage, _ b: FirmwarePackage) -> [Entry] {
        func table(_ fw: FirmwarePackage) -> [String: TextureDescriptor] {
            Dictionary(fw.textures.map { ($0.name, $0) }, uniquingKeysWith: { x, _ in x })
        }
        func desc(_ d: TextureDescriptor) -> String { "\(d.width)×\(d.height) \(d.format.label)\(d.compressed ? " RLE" : "")" }
        let (ta, tb) = (table(a), table(b))
        return Set(ta.keys).union(tb.keys).sorted().map { name in
            switch (ta[name], tb[name]) {
            case (let x?, nil): return Entry(name: name, state: .onlyInA, a: desc(x), b: nil)
            case (nil, let y?): return Entry(name: name, state: .onlyInB, a: nil, b: desc(y))
            case (let x?, let y?):
                let same = x.width == y.width && x.height == y.height && x.format == y.format && x.compressed == y.compressed
                return Entry(name: name, state: same ? .identical : .resized, a: desc(x), b: desc(y))
            default: return Entry(name: name, state: .onlyInB, a: nil, b: nil)
            }
        }
    }
    public struct Summary: Sendable {
        public let identical: Int, resized: Int, onlyInA: Int, onlyInB: Int
        public var swappable: Int { identical }
    }
    public static func summary(_ entries: [Entry]) -> Summary {
        Summary(identical: entries.filter { $0.state == .identical }.count,
                resized: entries.filter { $0.state == .resized }.count,
                onlyInA: entries.filter { $0.state == .onlyInA }.count,
                onlyInB: entries.filter { $0.state == .onlyInB }.count)
    }
}
