import Foundation
import StudioCore

enum PackageRole: String, CaseIterable, Sendable {
    case original = "5532 LS"
    case ui23 = "UI23.1"

    var hash: String {
        self == .original ? WorkbenchBuilder.stockSHA256 : WorkbenchBuilder.ui23SHA256
    }
    var examplePath: String {
        switch self {
        case .original: return "firmware/std_plus_pss-6.5inch_5532_VW_PQ_ROW_LS.tar"
        case .ui23: return "variants/5532-passat-b8-r1-UI23-JETTA-BR10-QEMU-APENAS.tar"
        }
    }
}

struct ImportedTAR: Sendable {
    let url: URL
    let package: FirmwarePackage
    let role: PackageRole
    var verified: Bool { package.sha256 == role.hash }

    init(_ url: URL) throws {
        guard url.isFileURL, url.pathExtension.lowercased() == "tar",
              try url.resourceValues(forKeys: [.isRegularFileKey]).isRegularFile == true else {
            throw StudioError.invalidArchive("selecione um arquivo .tar descompactado.")
        }
        self.url = url.standardizedFileURL
        package = try FirmwarePackage(url: self.url, scanTextures: false)
        let entries = package.archive.entries
        guard !entries.contains(where: \.isSuspicious), entries.allSatisfy({ $0.mode >= 0 }),
              Set(entries.map(\.path)).count == entries.count else {
            throw StudioError.invalidArchive("há caminhos inseguros, repetidos ou permissões inválidas.")
        }

        let archive = package.archive
        func file(_ name: String) -> Bool {
            guard let entry = archive.entry(name) else { return false }
            return entry.kind == .file && entry.size > 0
        }
        if package.sha256 == WorkbenchBuilder.outputSHA256 {
            throw StudioError.invalidArchive("este é o resultado combinado. Abra-o em Gerar firmware → Abrir TAR gerado.")
        }
        guard package.customerVersion == "5532", package.packType == "VW_PQ_PSS" else {
            throw StudioError.invalidArchive("o pacote não corresponde à plataforma VW PQ 5532 deste projeto.")
        }
        if file("config.txt"), file("opt/hmi"), !file("opt/vstudio/jetta23") {
            role = .original
        } else if ["jetta23", "b8.raw", "font.raw", "media5532.raw", "volume5532.raw"]
                    .allSatisfy({ file("opt/vstudio/" + $0) }),
                  archive.entry("config.txt") == nil, archive.entry("opt/hmi") == nil {
            role = .ui23
        } else {
            throw StudioError.invalidArchive("esperava o firmware 5532 com a interface de fábrica ou a imagem UI23 com o programa jetta23.")
        }
    }
}

struct PackageComparison: Sendable {
    let changes: [FileChange]
    let identical: Int
    let counts: [FileChange.Kind: Int]
    let critical: Int

    init(_ stock: TarArchive, _ ui: TarArchive) {
        let diff = FirmwareDiff.compare(stock, ui)
        counts = Dictionary(grouping: diff, by: \.kind).mapValues(\.count)
        critical = diff.filter(\.isCritical).count
        identical = stock.entries.filter { $0.kind != .directory }.count
            - counts[.modified, default: 0] - counts[.removed, default: 0]
        // Keep the two changed startup files and the small, unique UI payload visible first.
        func order(_ change: FileChange) -> Int {
            if change.kind == .modified { return 0 }
            if change.kind == .added { return 1 }
            return change.isCritical ? 2 : 3
        }
        changes = diff.sorted { (order($0), $0.path) < (order($1), $1.path) }
    }
}

struct PackagePair: Sendable {
    private(set) var inputs: [PackageRole: ImportedTAR] = [:]
    private(set) var comparison: PackageComparison?
    private(set) var nativeInspection: NativeIntegration.Inspection?
    var verified: Bool { comparison != nil && inputs.values.allSatisfy(\.verified) }

    /// Assign by contents, including a two-file drop in reverse order. Never apply half a pair.
    func importing(_ urls: [URL], expecting requested: PackageRole? = nil) throws -> Self {
        guard (1...2).contains(urls.count), requested == nil || urls.count == 1 else {
            throw StudioError.invalidArchive("escolha um TAR por posição ou selecione os dois juntos.")
        }
        var result = self
        var seen = Set<PackageRole>()
        for url in urls {
            let input = try ImportedTAR(url)
            if let requested, requested != input.role {
                throw StudioError.invalidArchive("este TAR é da \(input.role.rawValue). Selecione o da \(requested.rawValue).")
            }
            guard seen.insert(input.role).inserted else {
                throw StudioError.invalidArchive("os dois arquivos são da \(input.role.rawValue). Selecione um de cada versão.")
            }
            result.inputs[input.role] = input
        }
        if let a = result.inputs[.original], let b = result.inputs[.ui23] {
            guard a.url.resolvingSymlinksInPath() != b.url.resolvingSymlinksInPath() else {
                throw StudioError.invalidArchive("escolha arquivos distintos.")
            }
            let comparison = PackageComparison(a.package.archive, b.package.archive)
            result.comparison = comparison
            result.nativeInspection = result.verified
                ? try NativeIntegration.inspect(stock: a.package, ui23: b.package, changes: comparison.changes)
                : nil
        }
        return result
    }

    mutating func remove(_ role: PackageRole) {
        inputs.removeValue(forKey: role)
        comparison = nil
        nativeInspection = nil
    }

    private func confirmedPackages() throws -> (FirmwarePackage, FirmwarePackage) {
        guard verified, let stock = inputs[.original], let ui23 = inputs[.ui23] else {
            throw StudioError.integrity("a geração exige os dois TARs de referência.")
        }
        // Re-read at the boundary. The selected path may have changed since comparison.
        let base = try FirmwarePackage(url: stock.url, scanTextures: false)
        let ui = try FirmwarePackage(url: ui23.url, scanTextures: false)
        guard base.sha256 == stock.package.sha256, ui.sha256 == ui23.package.sha256 else {
            throw StudioError.integrity("um TAR mudou no disco. Importe os dois novamente.")
        }
        return (base, ui)
    }

    func prepareNative(modules: URL, in folder: URL) throws -> URL {
        let (base, ui) = try confirmedPackages()
        return try NativeIntegration(stock: base, ui23: ui, modules: modules).save(in: folder)
    }

    func generate(adapter: URL, destination: URL, reopen: Bool = false) throws -> WorkbenchBuilder.Output {
        let (base, ui) = try confirmedPackages()
        if reopen {
            return try WorkbenchBuilder.verify(stock: base, ui23: ui, adapter: adapter, at: destination)
        }
        return try WorkbenchBuilder.build(stock: base, ui23: ui, adapter: adapter, to: destination)
    }

    func report() throws -> Data {
        guard let comparison, let stock = inputs[.original], let ui = inputs[.ui23] else {
            throw StudioError.notFound("importe os dois TARs antes de exportar a comparação.")
        }
        func metadata(_ input: ImportedTAR) -> [String: Any] {
            ["arquivo": input.package.name, "sha256": input.package.sha256,
             "referenciaConfirmada": input.verified, "bytes": input.package.byteCount]
        }
        let rows = comparison.changes.map { change -> [String: Any] in
            var row: [String: Any] = ["caminho": change.path, "estado": change.kind.rawValue, "critico": change.isCritical]
            for (label, input) in [("5532", stock), ("UI23", ui)] {
                if let e = input.package.archive.entry(change.path) {
                    row[label] = ["bytes": e.size, "tipo": e.kind.rawValue, "modo": String(e.mode & 0o7777, radix: 8)]
                }
            }
            return row
        }
        var object: [String: Any] = ["5532": metadata(stock), "UI23": metadata(ui),
                                     "iguais": comparison.identical, "diferencas": rows]
        if let nativeInspection {
            object["central"] = [
                "dependenciasHMI": nativeInspection.hmiLibraries,
                "sha256HMI": nativeInspection.hmiSHA256,
                "dependenciaDiretaUI23": nativeInspection.hmiNeedsPage,
                "aplicativoNoTarUI23": nativeInspection.ui23ProvidesHMI,
                "inicializacaoDiferente": nativeInspection.changedStartup,
                "atualizadorExclusivo5532": nativeInspection.stockOnlyUpdater,
                "integracaoFisicaValidada": false
            ] as [String: Any]
        }
        return try JSONSerialization.data(withJSONObject: object, options: [.prettyPrinted, .sortedKeys, .withoutEscapingSlashes])
    }
}
