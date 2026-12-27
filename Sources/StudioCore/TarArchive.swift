import Foundation

public enum StudioError: LocalizedError, Equatable {
    case invalidArchive(String)
    case invalidAsset(String)
    case integrity(String)
    case notFound(String)

    public var errorDescription: String? {
        switch self {
        case .invalidArchive(let m): return "Pacote inválido: \(m)"
        case .invalidAsset(let m): return "Recurso gráfico inválido: \(m)"
        case .integrity(let m): return "Falha de integridade: \(m)"
        case .notFound(let m): return "Não encontrado: \(m)"
        }
    }
}

public struct TarEntry: Hashable, Identifiable, Sendable {
    public enum Kind: String, Sendable { case file, directory, symlink, hardlink, other }
    public let path: String
    public let kind: Kind
    public let mode: Int
    public let modified: Date
    public let linkName: String
    let range: Range<Int>

    public var id: String { path }
    public var size: Int { range.count }
    public var name: String { (path as NSString).lastPathComponent }
    /// Absolute paths and `..` never occur in a legitimate update package.
    public var isSuspicious: Bool {
        path.hasPrefix("/") || path.split(separator: "/").contains("..")
    }
}

/// Read-only tar index. Contents are read from memory and never extracted to entry paths.
public struct TarArchive: Sendable {
    public let entries: [TarEntry]
    let data: Data
    public var source: Data { data }
    private let index: [String: Int]

    public init(data source: Data) throws {
        data = source.startIndex == 0 ? source : Data(source)
        var parsed: [TarEntry] = []
        var offset = 0
        var longName: String?
        var longLink: String?
        var paxPath: String?
        var paxLink: String?

        var ended = false
        while offset + 512 <= data.count {
            let header = data[offset..<offset + 512]
            if header.allSatisfy({ $0 == 0 }) { ended = true; break }
            guard Self.checksumMatches(header) else {
                throw StudioError.invalidArchive("checksum do cabeçalho tar não confere no offset \(offset)")
            }
            let size = Self.number(header, 124, 12)
            let start = offset + 512
            guard size >= 0, size <= data.count - start else {
                throw StudioError.invalidArchive("arquivo truncado no offset \(offset)")
            }
            let body = start..<start + size
            let type = header[offset + 156]
            offset = start + (size + 511) / 512 * 512

            switch type {
            case UInt8(ascii: "L"): longName = Self.text(data[body]); continue
            case UInt8(ascii: "K"): longLink = Self.text(data[body]); continue
            case UInt8(ascii: "x"):
                let records = Self.pax(data[body])
                paxPath = records["path"]
                paxLink = records["linkpath"]
                continue
            case UInt8(ascii: "g"): continue
            default: break
            }

            var name = Self.text(Self.field(header, 0, 100))
            if Self.text(Self.field(header, 257, 6)) == "ustar" {
                let prefix = Self.text(Self.field(header, 345, 155))
                // GNU tar writes "ustar  " and uses this area for other fields.
                if !prefix.isEmpty, Self.field(header, 262, 1).first == 0 { name = prefix + "/" + name }
            }
            name = paxPath ?? longName ?? name
            let link = paxLink ?? longLink ?? Self.text(Self.field(header, 157, 100))
            (longName, longLink, paxPath, paxLink) = (nil, nil, nil, nil)

            while name.hasPrefix("./") { name.removeFirst(2) }
            while name.count > 1, name.hasSuffix("/") { name.removeLast() }
            if name.isEmpty || name == "." { continue }

            let kind: TarEntry.Kind
            switch type {
            case 0, UInt8(ascii: "0"), UInt8(ascii: "7"): kind = .file
            case UInt8(ascii: "5"): kind = .directory
            case UInt8(ascii: "2"): kind = .symlink
            case UInt8(ascii: "1"): kind = .hardlink
            default: kind = .other
            }
            parsed.append(TarEntry(
                path: name, kind: kind, mode: Self.number(header, 100, 8),
                modified: Date(timeIntervalSince1970: TimeInterval(Self.number(header, 136, 12))),
                linkName: link, range: body))
        }
        guard ended else { throw StudioError.invalidArchive("o arquivo termina sem a marca de fim; pode estar incompleto") }
        guard !parsed.isEmpty else { throw StudioError.invalidArchive("nenhuma entrada tar encontrada") }
        entries = parsed
        index = Dictionary(parsed.enumerated().map { ($1.path, $0) }, uniquingKeysWith: { $1 })
    }

    public func entry(_ path: String) -> TarEntry? { index[path].map { entries[$0] } }
    public func contents(of entry: TarEntry) -> Data { data.subdata(in: entry.range) }
    public func contents(_ path: String) -> Data? {
        guard let e = entry(path), e.kind == .file else { return nil }
        return contents(of: e)
    }

    private static func field(_ h: Data, _ at: Int, _ length: Int) -> Data {
        h[h.startIndex + at..<h.startIndex + at + length]
    }
    private static func text(_ d: Data) -> String {
        let raw = d.prefix { $0 != 0 }
        return String(data: raw, encoding: .utf8) ?? String(decoding: raw, as: UTF8.self)
    }
    private static func number(_ h: Data, _ at: Int, _ length: Int) -> Int {
        let bytes = field(h, at, length)
        if let first = bytes.first, first & 0x80 != 0 {
            return bytes.dropFirst(max(1, length - 7)).reduce(0) { $0 << 8 | Int($1) }
        }
        let digits = text(bytes).trimmingCharacters(in: .whitespaces)
        return digits.isEmpty ? 0 : Int(digits, radix: 8) ?? -1
    }
    private static func checksumMatches(_ h: Data) -> Bool {
        var sum = 0
        for (i, byte) in h.enumerated() { sum += (148..<156).contains(i) ? 32 : Int(byte) }
        return sum == number(h, 148, 8)
    }
    private static func pax(_ d: Data) -> [String: String] {
        var out: [String: String] = [:]
        var rest = d
        while let space = rest.firstIndex(of: 32),
              let length = Int(String(decoding: rest[rest.startIndex..<space], as: UTF8.self)),
              length > space - rest.startIndex + 1, length <= rest.count {
            let end = rest.startIndex + length
            let record = String(decoding: rest[(space + 1)..<(end - 1)], as: UTF8.self)
            if let eq = record.firstIndex(of: "=") {
                out[String(record[..<eq])] = String(record[record.index(after: eq)...])
            }
            rest = rest[end...]
        }
        return out
    }
}

/// Writes test fixtures only. The app deliberately has no path that calls this for a head unit package.
public struct TarFixtureWriter {
    private var out = Data()
    public init() {}
    public mutating func add(_ path: String, _ body: Data) {
        var header = [UInt8](repeating: 0, count: 512)
        func put(_ s: String, _ at: Int) { for (i, b) in s.utf8.enumerated() { header[at + i] = b } }
        if path.utf8.count > 99 {
            add("././@LongLink", Data(path.utf8) + [0], type: "L")
        }
        put(String(path.prefix(99)), 0)
        put("0000644", 100); put("0000000", 108); put("0000000", 116)
        put(String(format: "%011o", body.count), 124)
        put("00000000000", 136); put("0", 156)
        seal(&header)
        append(header, body)
    }
    private mutating func add(_ path: String, _ body: Data, type: String) {
        var header = [UInt8](repeating: 0, count: 512)
        for (i, b) in path.utf8.enumerated() { header[i] = b }
        for (i, b) in String(format: "%011o", body.count).utf8.enumerated() { header[124 + i] = b }
        header[156] = Array(type.utf8)[0]
        seal(&header)
        append(header, body)
    }
    private func seal(_ header: inout [UInt8]) {
        for i in 148..<156 { header[i] = 32 }
        let sum = header.reduce(0) { $0 + Int($1) }
        for (i, b) in String(format: "%06o", sum).utf8.enumerated() { header[148 + i] = b }
        header[154] = 0
    }
    private mutating func append(_ header: [UInt8], _ body: Data) {
        out.append(contentsOf: header)
        out.append(body)
        out.append(Data(count: (512 - body.count % 512) % 512))
    }
    public func finish() -> Data { out + Data(count: 1024) }
}
