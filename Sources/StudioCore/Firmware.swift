import CryptoKit
import Foundation

public func sha256Hex(_ data: Data) -> String {
    SHA256.hash(data: data).map { String(format: "%02x", $0) }.joined()
}

public struct IniFile: Sendable {
    public private(set) var sections: [String: [String: String]] = [:]
    public init(_ data: Data) {
        var section = ""
        for raw in String(decoding: data, as: UTF8.self).split(whereSeparator: \.isNewline) {
            let line = raw.trimmingCharacters(in: .whitespaces)
            if line.isEmpty || line.hasPrefix("#") || line.hasPrefix(";") { continue }
            if line.hasPrefix("["), line.hasSuffix("]") {
                section = String(line.dropFirst().dropLast())
            } else if let eq = line.firstIndex(of: "=") {
                let key = line[..<eq].trimmingCharacters(in: .whitespaces)
                sections[section, default: [:]][key] = line[line.index(after: eq)...].trimmingCharacters(in: .whitespaces)
            }
        }
    }
    public subscript(_ section: String, _ key: String) -> String? { sections[section]?[key] }
}

public struct KnownBuild: Sendable {
    public let label: String
    public let md5: String?
    public let sha256: String?
    /// Published in the reference repository at the analyzed commit.
    public static let all: [KnownBuild] = [
        .init(label: "SW5515 (7.4.8.2) VW MQB ROW — oficial", md5: "a0f1a03658b38a676bb69ecd7a834eed", sha256: nil),
        .init(label: "SW5515 (7.4.8.2) VW PQ ROW HS — oficial", md5: "6cb0d7e264d324be509dd542a7ce7589", sha256: nil),
        .init(label: "SW5515 (7.4.8.2) VW PQ ROW LS — oficial", md5: "adaceace2080547f37da133e2115aab2", sha256: nil),
        .init(label: "5624 (8.8.9.1) VW PQ ROW — referência", md5: nil,
              sha256: "a96e60b30ab473ad0c9cce8f5a9b4a08ee3f6c8c2efe66eb2e451ff57d3e0f82"),
        // Pacote real 187C std_plus_pss-6.5inch_5532_VW_PQ_ROW_LS.tar (interno do .rar
        // fornecido pelo dono). É referência técnica e um pacote de GRAVAÇÃO completo
        // (kernel 3.0.35, u-boot 1.4.1, VIP, BT C210, rootfs) — não instalar.
        .init(label: "SW5532 (7.5.0.3) VW PQ ROW LS 6.5in — referência (pacote de gravação, não instalar)",
              md5: "8a16bc189004e904409e1bee9ccee1ec",
              sha256: "7789c68eba844d10aab929fb7919bd3db0d2a48509e824e9f2d080044c9a6b6f"),
        // Mod de comunidade para 6RF035187E / SW5516 (não é firmware oficial).
        // Gatilho de backup: só camada de aplicativos e /pss, via atualizador OEM.
        .init(label: "backup5516 (mod de comunidade 187E, não oficial)",
              md5: "028d114fcf15d5cf98d9bb364e5b2a05",
              sha256: "808d208ca5a28def44bb3ce6aaf3fa90ebed848eee1a3e2931bdde1c4679ad6b"),
    ]
}

public struct FirmwarePackage: Sendable {
    public let name: String
    public let archive: TarArchive
    public let byteCount: Int
    public let sha256: String
    public let md5: String
    public let ini: IniFile
    public let updateFlags: [String: Bool]
    public let installTrees: [String]
    public let kernel: String?
    public let textures: [TextureDescriptor]
    public let textureScanError: String?
    public let companionSignature: Bool

    public init(url: URL, scanTextures: Bool = true) throws {
        let data = try Data(contentsOf: url, options: .mappedIfSafe)
        let signature = FileManager.default.fileExists(atPath: url.path + ".sig")
            || FileManager.default.fileExists(atPath: url.deletingPathExtension().appendingPathExtension("sig").path)
        try self.init(name: url.lastPathComponent, data: data, companionSignature: signature, scanTextures: scanTextures)
    }

    public init(name: String, data: Data, companionSignature: Bool = false, scanTextures: Bool = true) throws {
        self.name = name
        self.companionSignature = companionSignature
        archive = try TarArchive(data: data)
        byteCount = data.count
        sha256 = sha256Hex(data)
        md5 = Insecure.MD5.hash(data: data).map { String(format: "%02x", $0) }.joined()
        ini = IniFile(archive.contents("opt/stdplus.ini") ?? Data())

        var flags: [String: Bool] = [:]
        var trees: [String] = []
        for line in String(decoding: archive.contents("config.txt") ?? Data(), as: UTF8.self).split(whereSeparator: \.isNewline) {
            let parts = line.split(separator: ":", maxSplits: 1).map { $0.trimmingCharacters(in: .whitespaces) }
            guard parts.count == 2 else { continue }
            if parts[0] == "[file]" { trees.append(parts[1].trimmingCharacters(in: CharacterSet(charactersIn: "[]"))) }
            else { flags[parts[0]] = parts[1] == "1" }
        }
        updateFlags = flags
        installTrees = trees

        if let k = archive.contents("kernelImage"), k.count >= 64, [UInt8](k.prefix(4)) == [0x27, 0x05, 0x19, 0x56] {
            kernel = String(decoding: k[32..<64].prefix { $0 != 0 }, as: UTF8.self)
        } else { kernel = nil }

        do {
            textures = scanTextures ? try archive.contents("opt/hmi").map(HMIAssetTable.scan) ?? [] : []
            textureScanError = nil
        } catch {
            textures = []
            textureScanError = error.localizedDescription
        }
    }

    public var customerVersion: String? {
        let version = ini.sections["Version"] ?? [:]
        return version["CUSTM_PQ"] ?? version.sorted { $0.key < $1.key }.first { $0.key.hasPrefix("CUSTM") }?.value
    }
    public var internalVersion: String? { ini["Version", "AP_VER"] }
    public var packType: String? { ini["Upgrade", "PACK_TYPE"] }
    public var knownBuild: KnownBuild? { KnownBuild.all.first { $0.sha256 == sha256 || $0.md5 == md5 } }

    /// `gresfiles/x` is opened relative to `/opt`.
    public func textureFile(_ d: TextureDescriptor) -> Data? { archive.contents("opt/" + d.path) }
    public func pixels(_ d: TextureDescriptor) throws -> [UInt8] {
        guard let file = textureFile(d) else { throw StudioError.notFound("opt/" + d.path) }
        return try OVG.decode(file, as: d)
    }
}

public struct TextureReplacementCheck: Sendable {
    public let encodedSize: Int
    public let budget: Int
    public let sizeMatches: Bool
    public var fits: Bool { sizeMatches && encodedSize <= budget }

    public init(rgba: [UInt8], width: Int, height: Int, target: TextureDescriptor) {
        sizeMatches = width == target.width && height == target.height
        encodedSize = target.compressed
            ? OVG.encodeRLE(rgba: rgba, format: target.format).count
            : width * height * target.format.bytesPerPixel
        budget = target.byteBudget
    }
}

public struct FileChange: Identifiable, Hashable, Sendable {
    public enum Kind: String, CaseIterable, Sendable { case added = "Adicionado", removed = "Removido", modified = "Modificado" }
    public let path: String
    public let kind: Kind
    public let oldSize: Int?
    public let newSize: Int?
    public var id: String { path }
    /// Parts whose change can leave the unit unbootable or affect the vehicle bus; stdplus.ini sets PACK_TYPE and CANSPEED.
    public var isCritical: Bool {
        ["u-boot.bin", "kernelImage", "vipImage.bin", "config.txt", "opt/stdplus.ini"].contains(path)
            || path.hasPrefix("script/") || path.hasPrefix("bt_ac_firm/") || path.hasPrefix("etc/rc.d/")
            || path == "opt/hmi" || path == "opt/launch.sh" || path == "opt/pwr_agent"
    }
}

public enum FirmwareDiff {
    public static func compare(_ old: TarArchive, _ new: TarArchive) -> [FileChange] {
        func files(_ a: TarArchive) -> [String: TarEntry] {
            Dictionary(a.entries.filter { $0.kind != .directory }.map { ($0.path, $0) }, uniquingKeysWith: { $1 })
        }
        let (a, b) = (files(old), files(new))
        return Set(a.keys).union(b.keys).sorted().compactMap { path in
            switch (a[path], b[path]) {
            case (let x?, nil): return FileChange(path: path, kind: .removed, oldSize: x.size, newSize: nil)
            case (nil, let y?): return FileChange(path: path, kind: .added, oldSize: nil, newSize: y.size)
            case (let x?, let y?):
                let same = x.kind == y.kind && x.linkName == y.linkName && x.size == y.size
                    // Some GNU TARs also encode the file type in the mode.
                    && (x.mode & 0o7777) == (y.mode & 0o7777)
                    && old.data[x.range] == new.data[y.range]
                return same ? nil : FileChange(path: path, kind: .modified, oldSize: x.size, newSize: y.size)
            default: return nil
            }
        }
    }
}
