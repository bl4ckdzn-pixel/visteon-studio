import Darwin
import Foundation

/// Reproduces tools/jetta_live/prepare23.py --compact --display for the tested
/// ARM23 guest. The reference digests apply only to this specific pair of TARs.
public enum WorkbenchBuilder {
    public static let stockSHA256 = "7789c68eba844d10aab929fb7919bd3db0d2a48509e824e9f2d080044c9a6b6f"
    public static let ui23SHA256 = "3e1127ae2cf8c8ca06ea748500578bbc7c48b87988dacae868adec515844a07f"
    public static let outputSHA256 = "7d032fd46ba11788188c93261dffdddcd96be7238255ca957c254d9a193205a6"
    public static let suggestedFilename = "5532-ARM23-UI23-QEMU-APENAS.tar"

    public struct Output: Equatable, Sendable {
        public let url: URL
        public let sha256: String
        public let byteCount: Int
        public let fileCount: Int
    }

    private static let launch = "opt/launch.sh"
    private static let atlas = "opt/vstudio/b8.raw"
    private static let font = "opt/vstudio/font.raw"
    private static let sprites = "opt/vstudio/discover.raw"
    // UI23.1 ui_assets.h, dpFront.offset ..< B8_BYTES
    private static let discoverRange = 90_948_418..<107_446_686
    private static let modules = [
        ("jetta23-vmf", 96_132, "4cd06c5791a2b32ab226df6d35f0f6dcf6335c3172dbcc83fd7058d232487d1e"),
        ("arm23-display", 14_408, "e58012f101bbb5666d6eb0e30610f4067c086c873e822c0e4d45c244720bf025")
    ]
    // Append the existing lab adapter after OEM startup. Only the QEMU guest
    // with the matching kernel flag starts the virtual display.
    private static let armStartup = Data("""

    (
        umask 077
        mkdir /tmp/jetta-panel || exit 0
        /opt/vstudio/jetta23-vmf </dev/null >/dev/null 2>/dev/console &
        reader=$!
        case " $(cat /proc/cmdline) " in
            *" vst.arm23=1 "*) /opt/vstudio/arm23-display </dev/null >/dev/console 2>&1 & ;;
        esac
        wait "$reader"
    ) &

    """.utf8)

    public static func validate(stock: FirmwarePackage, ui23: FirmwarePackage) throws {
        guard stock.sha256 == stockSHA256 else {
            throw StudioError.integrity("Escolha o TAR original da 5532 LS do projeto.")
        }
        guard ui23.sha256 == ui23SHA256 else {
            throw StudioError.integrity("Escolha o TAR da UI23.1 para QEMU do projeto.")
        }
    }

    public static func validate(adapter: URL) throws {
        _ = try programs(at: adapter)
    }

    public static func validFilename(_ name: String) -> Bool {
        let prefix = "5532-ARM23-", suffix = "-QEMU-APENAS.tar"
        return name.hasPrefix(prefix) && name.hasSuffix(suffix) &&
            name.count > prefix.count + suffix.count && !name.contains("/")
    }

    /// All operations are local. Build and verify in a private directory on
    /// the destination volume, then publish exclusively without replacing files.
    public static func build(stock: FirmwarePackage, ui23: FirmwarePackage,
                             adapter: URL, to url: URL) throws -> Output {
        try validate(stock: stock, ui23: ui23)
        try validateDestination(url)
        let fm = FileManager.default
        guard !fm.fileExists(atPath: url.path) else {
            throw StudioError.integrity("O arquivo já existe. Escolha um novo nome para a saída.")
        }
        let binaries = try programs(at: adapter)
        let dir = url.deletingLastPathComponent().appendingPathComponent(".arm23-\(UUID().uuidString)")
        try fm.createDirectory(at: dir, withIntermediateDirectories: false, attributes: [.posixPermissions: 0o700])
        defer { try? fm.removeItem(at: dir) }
        let pending = dir.appendingPathComponent(url.lastPathComponent)
        guard fm.createFile(atPath: pending.path, contents: nil, attributes: [.posixPermissions: 0o600]) else {
            throw StudioError.integrity("Não foi possível criar o arquivo temporário nesta pasta.")
        }
        let file = try FileHandle(forWritingTo: pending)
        do {
            try write(stock.archive, ui23.archive, binaries, to: file)
            try file.synchronize()
            try file.close()
        } catch {
            try? file.close()
            throw error
        }
        let result = try inspect(pending, destination: url)
        try Task.checkCancellation()
        guard renamex_np(pending.path, url.path, UInt32(RENAME_EXCL)) == 0 else {
            throw NSError(domain: NSPOSIXErrorDomain, code: Int(errno))
        }
        return result
    }

    public static func verify(stock: FirmwarePackage, ui23: FirmwarePackage,
                              adapter: URL, at url: URL) throws -> Output {
        try validate(stock: stock, ui23: ui23)
        try validateDestination(url)
        try validate(adapter: adapter)
        return try inspect(url, destination: url)
    }

    private static func validateDestination(_ url: URL) throws {
        guard url.isFileURL, !url.hasDirectoryPath, validFilename(url.lastPathComponent) else {
            throw StudioError.invalidArchive("Use um nome no formato 5532-ARM23-…-QEMU-APENAS.tar.")
        }
    }

    private static func inspect(_ path: URL, destination: URL) throws -> Output {
        let attributes = try path.resourceValues(forKeys: [.fileSizeKey, .isRegularFileKey, .isSymbolicLinkKey])
        guard attributes.isRegularFile == true, attributes.isSymbolicLink != true,
              attributes.fileSize == 243_496_960 else {
            throw StudioError.invalidArchive("A imagem ARM23 está incompleta ou tem formato diferente.")
        }
        let bytes = try Data(contentsOf: path, options: .mappedIfSafe)
        let digest = sha256Hex(bytes)
        // This checks every header, mode, link and byte against the image
        // produced by the independent Python builder, including the OEM HMI.
        guard digest == outputSHA256 else {
            throw StudioError.integrity("O TAR gerado difere da imagem ARM23 de referência.")
        }
        let archive = try TarArchive(data: bytes)
        guard archive.entries.count == 3_748, archive.entries.allSatisfy({ included($0.path) }),
              archive.entry("opt/hmi")?.kind == .file, archive.entry(sprites)?.size == discoverRange.count else {
            throw StudioError.integrity("Manifesto ARM23 inesperado.")
        }
        return Output(url: destination, sha256: digest, byteCount: bytes.count, fileCount: archive.entries.count)
    }

    /// The app ships the two project-built clients. In a source checkout
    /// they can also be read individually from the existing lab TAR.
    private static func programs(at url: URL) throws -> [(String, Data)] {
        var isDir: ObjCBool = false
        guard url.isFileURL, FileManager.default.fileExists(atPath: url.path, isDirectory: &isDir) else {
            throw StudioError.notFound("Faltam os módulos ARM23 do emulador.")
        }
        let source = isDir.boolValue ? nil : try TarArchive(data: Data(contentsOf: url, options: .mappedIfSafe))
        return try modules.map { name, size, sha in
            let target = "opt/vstudio/\(name)"
            let data: Data
            if let source {
                guard source.entry(target)?.size == size, let program = source.contents(target) else {
                    throw StudioError.integrity("Módulo \(name) ausente ou incompatível no TAR de bancada.")
                }
                data = program
            } else {
                let file = url.appendingPathComponent(name)
                let attrs = try file.resourceValues(forKeys: [.fileSizeKey, .isRegularFileKey])
                guard attrs.isRegularFile == true, attrs.fileSize == size else {
                    throw StudioError.integrity("Tamanho incorreto do módulo \(name).")
                }
                data = try Data(contentsOf: file)
            }
            guard sha256Hex(data) == sha else {
                throw StudioError.integrity("O módulo \(name) difere da versão ARM23 testada.")
            }
            return (target, data)
        }
    }

    private static func included(_ path: String) -> Bool {
        !["script", "config.txt", "u-boot.bin"].contains(path) && !path.hasPrefix("script/")
    }

    private static func write(_ stock: TarArchive, _ ui23: TarArchive, _ binaries: [(String, Data)],
                              to file: FileHandle) throws {
        let tar = ARM23TarWriter(file: file)
        for entry in stock.entries where included(entry.path) {
            try Task.checkCancellation()
            let type: UInt8
            switch entry.kind {
            case .file: type = UInt8(ascii: "0")
            case .directory: type = UInt8(ascii: "5")
            case .symlink: type = UInt8(ascii: "2")
            default: throw StudioError.invalidArchive("Tipo de entrada inesperado em \(entry.path).")
            }
            let path = entry.kind == .directory ? entry.path + "/" : entry.path
            let body = entry.path == launch ? stock.contents(of: entry) + armStartup : stock.data[entry.range]
            try tar.append(path, body, type: type, mode: entry.mode & 0o7777,
                           timestamp: Int(entry.modified.timeIntervalSince1970), link: entry.linkName)
        }
        for (path, data) in binaries {
            try tar.append(path, data, mode: 0o555)
        }
        guard let glyphs = ui23.contents(font), let art = ui23.entry(atlas),
              art.kind == .file, art.size == discoverRange.upperBound else {
            throw StudioError.invalidArchive("Fonte ou atlas da UI23.1 ausente.")
        }
        try tar.append(font, glyphs, mode: 0o444)
        let start = art.range.lowerBound + discoverRange.lowerBound
        try tar.append(sprites, ui23.data[start..<art.range.upperBound], mode: 0o444)
        try tar.finish()
    }
}

/// Small, streaming PAX emitter for the fixed ASCII ARM23 manifest. Match the
/// reference tarfile implementation, including the one long graphics path.
private struct ARM23TarWriter {
    let file: FileHandle

    func append(_ path: String, _ body: Data, type: UInt8 = UInt8(ascii: "0"), mode: Int,
                timestamp: Int = 0, link: String = "") throws {
        if path.utf8.count > 100 {
            let record = " path=\(path)\n"
            var length = record.utf8.count + 1
            while String(length).utf8.count + record.utf8.count != length {
                length = String(length).utf8.count + record.utf8.count
            }
            try append("././@PaxHeader", Data("\(length)\(record)".utf8), type: UInt8(ascii: "x"), mode: 0)
        }

        var header = [UInt8](repeating: 0, count: 512)
        func put(_ text: String, at offset: Int) {
            for (index, byte) in text.utf8.enumerated() { header[offset + index] = byte }
        }
        put(String(path.prefix(100)), at: 0)
        put(String(format: "%07o", mode), at: 100)
        put("0000000", at: 108)
        put("0000000", at: 116)
        put(String(format: "%011o", body.count), at: 124)
        put(String(format: "%011o", timestamp), at: 136)
        put("        ", at: 148)
        header[156] = type
        put(link, at: 157)
        put("ustar\u{0}00", at: 257)
        let sum = header.reduce(0) { $0 + Int($1) }
        put(String(format: "%06o", sum) + "\u{0} ", at: 148)
        try file.write(contentsOf: Data(header))
        if !body.isEmpty { try file.write(contentsOf: body) }
        if body.count % 512 != 0 { try file.write(contentsOf: Data(count: 512 - body.count % 512)) }
    }

    func finish() throws {
        let end = Int(try file.offset()) + 1024
        try file.write(contentsOf: Data(count: 1024 + (10240 - end % 10240) % 10240))
    }
}
