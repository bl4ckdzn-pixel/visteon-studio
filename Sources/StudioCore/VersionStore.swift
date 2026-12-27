import Foundation

public struct VersionRecord: Codable, Identifiable, Hashable, Sendable {
    public enum Kind: String, Codable, Sendable { case project = "Projeto", firmware = "Firmware" }
    public let id: UUID
    public let kind: Kind
    public let name: String
    public let note: String
    public let created: Date
    public let sha256: String
    public let size: Int
}

/// Content-addressed store. Every read is checked against the recorded hash.
public final class VersionStore {
    public let root: URL
    public private(set) var records: [VersionRecord] = []
    private var indexURL: URL { root.appendingPathComponent("index.json") }

    public init(root: URL) throws {
        self.root = root
        try FileManager.default.createDirectory(at: root.appendingPathComponent("blobs"), withIntermediateDirectories: true)
        if FileManager.default.fileExists(atPath: indexURL.path) {
            records = try JSONDecoder().decode([VersionRecord].self, from: Data(contentsOf: indexURL))
        }
    }

    private func blob(_ hash: String) -> URL { root.appendingPathComponent("blobs/\(hash)") }

    @discardableResult
    public func add(_ data: Data, kind: VersionRecord.Kind, name: String, note: String) throws -> VersionRecord {
        let hash = sha256Hex(data)
        let url = blob(hash)
        if !FileManager.default.fileExists(atPath: url.path) { try data.write(to: url, options: .atomic) }
        guard sha256Hex(try Data(contentsOf: url, options: .mappedIfSafe)) == hash else {
            throw StudioError.integrity("a cópia gravada não confere com o original")
        }
        let record = VersionRecord(id: UUID(), kind: kind, name: name, note: note, created: Date(), sha256: hash, size: data.count)
        try save([record] + records)
        return record
    }

    public func data(for record: VersionRecord) throws -> Data {
        guard FileManager.default.fileExists(atPath: blob(record.sha256).path) else {
            throw StudioError.notFound("cópia de \(record.name)")
        }
        let data = try Data(contentsOf: blob(record.sha256), options: .mappedIfSafe)
        guard sha256Hex(data) == record.sha256 else { throw StudioError.integrity("\(record.name) foi alterado depois de salvo") }
        return data
    }

    public func remove(_ record: VersionRecord) throws {
        try save(records.filter { $0.id != record.id })
        if !records.contains(where: { $0.sha256 == record.sha256 }) { try? FileManager.default.removeItem(at: blob(record.sha256)) }
    }

    private func save(_ next: [VersionRecord]) throws {
        try JSONEncoder().encode(next).write(to: indexURL, options: .atomic)
        records = next
    }
}
