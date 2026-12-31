import Darwin
import Foundation

/// Single-application ARM bench tree, built from a pinned file recipe and a verified TAR pair.
public struct NativeIntegration: Sendable {
    public static let folderName = "UI23"
    private struct Recipe: Decodable {
        struct Item: Decodable {
            let kind, source, sha256: String
            let size: Int
        }
        let files: [String: Item]
        let stock_sha256, entrypoint: String
        let installable, stock_hmi_included: Bool
        let missing_needed: [String]
    }

    public struct Inspection: Codable, Equatable, Sendable {
        public let hmiSHA256: String
        public let hmiLibraries: [String]
        public let stockOnlyUpdater: [String]
        public let changedStartup: [String]
        public let ui23ProvidesHMI: Bool
        public var hmiNeedsPage: Bool { hmiLibraries.contains("libui23page.so") }

        init(stock: TarArchive, ui23: TarArchive, changes: [FileChange]) throws {
            guard let data = stock.contents("opt/hmi") else {
                throw StudioError.notFound("opt/hmi da 5532.")
            }
            let host = try NativeELF(data)
            guard !host.isSharedObject else {
                throw StudioError.invalidArchive("opt/hmi não é um aplicativo ARM.")
            }
            hmiSHA256 = sha256Hex(data)
            hmiLibraries = host.needed.sorted()
            ui23ProvidesHMI = ui23.entry("opt/hmi") != nil
            let startup: Set<String> = ["etc/rc.d/rcS", "opt/launch.sh"]
            changedStartup = changes.filter { $0.kind == .modified && startup.contains($0.path) }.map(\.path).sorted()
            stockOnlyUpdater = changes.filter {
                $0.kind == .removed && ($0.path == "config.txt" || $0.path == "u-boot.bin" || $0.path.hasPrefix("script/"))
            }.map(\.path).sorted()
        }
    }

    public static func inspect(stock: FirmwarePackage, ui23: FirmwarePackage, changes: [FileChange]) throws -> Inspection {
        try WorkbenchBuilder.validate(stock: stock, ui23: ui23)
        return try Inspection(stock: stock.archive, ui23: ui23.archive, changes: changes)
    }

    private let files: [String: Data]

    /// Compare entire payloads independently of names, including duplicate TAR paths.
    /// Only inspect equal-length candidates, without unpacking the original firmware.
    static func rejectReferenceCopies(_ files: [String: Data], stock: TarArchive) throws {
        for (name, bytes) in files {
            if stock.data == bytes || stock.entries.contains(where: {
                $0.kind == .file && $0.size == bytes.count && stock.data[$0.range] == bytes
            }) {
                throw StudioError.integrity("O conteúdo de \(name) coincide com a referência 5532.")
            }
        }
    }

    private static func component(_ filename: String, in folder: URL, limit: Int) throws -> Data {
        let url = folder.appendingPathComponent(filename)
        let info = try url.resourceValues(forKeys: [.isRegularFileKey, .isSymbolicLinkKey, .fileSizeKey])
        guard info.isRegularFile == true, info.isSymbolicLink != true,
              (1...limit).contains(info.fileSize ?? 0) else {
            throw StudioError.integrity("Componente de bancada inválido em \(filename).")
        }
        return try Data(contentsOf: url)
    }

    /// Recreate the exact tree vetted by assemble_ui23.py. All destinations come
    /// from the pinned recipe. Never extract paths or symlinks from a user TAR.
    public init(stock: FirmwarePackage, ui23: FirmwarePackage, modules: URL) throws {
        let inspection = try Self.inspect(stock: stock, ui23: ui23,
                                          changes: FirmwareDiff.compare(stock.archive, ui23.archive))
        guard inspection.changedStartup.count == 2, inspection.stockOnlyUpdater.count == 4,
              !inspection.ui23ProvidesHMI,
              let font = ui23.archive.contents("opt/vstudio/font.raw"),
              let atlas = ui23.archive.entry("opt/vstudio/b8.raw"), atlas.size == 107_446_686,
              sha256Hex(font) == "177debb485264541363928823bac39a6d6aad73564436e9639e6c8b092f35524",
              sha256Hex(ui23.archive.data[(atlas.range.lowerBound + 90_908_238)..<atlas.range.upperBound])
                == "9f680196597ed5837da2c9e9d808512e5019a59e9ab4182882fbcc6a3d92a9a9" else {
            throw StudioError.integrity("A comparação ou os recursos da página ARM mudaram.")
        }

        let directory = try modules.resourceValues(forKeys: [.isDirectoryKey, .isSymbolicLinkKey])
        guard modules.isFileURL, directory.isDirectory == true, directory.isSymbolicLink != true else {
            throw StudioError.integrity("Escolha a pasta original dos componentes ARM.")
        }
        let manifest = try Self.component("assembly.json", in: modules, limit: 1 << 20)
        guard sha256Hex(manifest) == "db18140eac087361e3fe1c7ed732d6887ee944c9bf060b00819e8094c26f9cc4" else {
            throw StudioError.integrity("A lista de arquivos da UI23 foi modificada.")
        }
        let recipe = try JSONDecoder().decode(Recipe.self, from: manifest)
        guard recipe.stock_sha256 == stock.sha256, recipe.entrypoint == "opt/hmi",
              !recipe.installable, !recipe.stock_hmi_included, recipe.missing_needed.isEmpty,
              recipe.files["opt/hmi"]?.kind == "hmi",
              recipe.files["usr/lib/libQtCore.so.4"]?.kind == "bench_qt_only" else {
            throw StudioError.integrity("A montagem difere da bancada UI23 verificada.")
        }
        var result: [String: Data] = ["integracao.json": manifest]
        for (path, item) in recipe.files {
            let bytes: Data
            switch (path, item.kind) {
            case ("opt/hmi", "hmi"):
                bytes = try Self.component("ui23.arm", in: modules, limit: 32 << 20)
                try Self.rejectReferenceCopies([path: bytes], stock: stock.archive)
                let host = try NativeELF(bytes)
                guard !host.isSharedObject, host.needed.allSatisfy({ name in
                    ["lib/", "usr/lib/", "opt/lib/"].contains { recipe.files[$0 + name] != nil }
                }) else { throw StudioError.integrity("Dependências incompletas no aplicativo da UI23.") }
            case ("usr/lib/libQtCore.so.4", "bench_qt_only"):
                bytes = try Self.component("qt-bench.arm", in: modules, limit: 4 << 20)
            default:
                guard ["asset", "font", "library", "loader"].contains(item.kind),
                      item.source != "opt/hmi", let entry = stock.archive.entry(item.source),
                      entry.kind == .file, !entry.isSuspicious else {
                    throw StudioError.integrity("Origem incompatível para \(path).")
                }
                bytes = stock.archive.contents(of: entry)
            }
            guard bytes.count == item.size, sha256Hex(bytes) == item.sha256,
                  item.sha256 != inspection.hmiSHA256 else {
                throw StudioError.integrity("Conteúdo incompatível em \(path).")
            }
            result[path] = bytes
        }
        files = result
    }

    /// Publish atomically, including on volumes with case-insensitive filenames.
    public func save(in parent: URL) throws -> URL {
        let fm = FileManager.default
        guard parent.isFileURL else { throw StudioError.notFound("Escolha uma pasta local.") }
        let parentInfo = try parent.resourceValues(forKeys: [.isDirectoryKey, .isSymbolicLinkKey])
        guard parentInfo.isDirectory == true, parentInfo.isSymbolicLink != true else {
            throw StudioError.notFound("Escolha uma pasta para os componentes ARM.")
        }
        let dest = parent.appendingPathComponent(Self.folderName, isDirectory: true)
        let work = parent.appendingPathComponent(".native23-\(UUID().uuidString)", isDirectory: true)
        try fm.createDirectory(at: work, withIntermediateDirectories: false, attributes: [.posixPermissions: 0o700])
        defer { try? fm.removeItem(at: work) }
        for (name, bytes) in files {
            let file = work.appendingPathComponent(name)
            try fm.createDirectory(at: file.deletingLastPathComponent(), withIntermediateDirectories: true,
                                   attributes: [.posixPermissions: 0o700])
            try bytes.write(to: file, options: .withoutOverwriting)
            let executable = name == "opt/hmi" || name == "lib/ld-linux.so.3"
            try fm.setAttributes([.posixPermissions: executable ? 0o700 : 0o600], ofItemAtPath: file.path)
            let info = try file.resourceValues(forKeys: [.isRegularFileKey, .isSymbolicLinkKey])
            guard info.isRegularFile == true, info.isSymbolicLink != true, try Data(contentsOf: file) == bytes else {
                throw StudioError.integrity("A gravação de \(name) falhou.")
            }
        }
        let entries = try fm.subpathsOfDirectory(atPath: work.path)
        let directories = Set(files.keys.flatMap { name -> [String] in
            let parts = name.split(separator: "/")
            return (1..<parts.count).map { parts.prefix($0).joined(separator: "/") }
        })
        guard Set(entries) == Set(files.keys).union(directories) else {
            throw StudioError.integrity("A pasta UI23 contém arquivos inesperados.")
        }
        guard renamex_np(work.path, dest.path, UInt32(RENAME_EXCL)) == 0 else {
            if errno == EEXIST { throw StudioError.integrity("A pasta \(Self.folderName) já existe. Escolha outra pasta.") }
            throw NSError(domain: NSPOSIXErrorDomain, code: Int(errno))
        }
        return dest
    }
}
