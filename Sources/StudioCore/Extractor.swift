import Foundation

/// One file written out of a package, with the hash of exactly those bytes.
public struct ExtractedFile: Codable, Sendable, Hashable {
    public let path: String
    public let size: Int
    public let sha256: String
}

/// A record of one extraction: enough to prove later that the files on disk
/// are the ones that came out of this package, and that the package was this one.
public struct ExtractionManifest: Codable, Sendable {
    public let packageName: String
    public let packageSHA256: String
    public let packageMD5: String
    public let packageBytes: Int
    public let date: Date
    public let files: [ExtractedFile]
    /// Entries skipped because their path was unsafe (absolute or contained "..").
    public let skipped: [String]
}

/// Writes the contents of a package to a directory. It only ever writes under
/// `destination`; it never touches the package or the internal memory of any unit.
public enum FileExtractor {
    /// Extract every regular file to `destination`, preserving the tree, and
    /// return a manifest listing each file's SHA-256. Unsafe paths are skipped,
    /// never written. Throws before writing anything if `destination` is not an
    /// empty, writable directory we can create.
    @discardableResult
    public static func extract(_ fw: FirmwarePackage, to destination: URL) throws -> ExtractionManifest {
        let fm = FileManager.default
        var isDir: ObjCBool = false
        if fm.fileExists(atPath: destination.path, isDirectory: &isDir) {
            guard isDir.boolValue else { throw StudioError.invalidArchive("o destino não é uma pasta: \(destination.path)") }
            let existing = try fm.contentsOfDirectory(atPath: destination.path).filter { !$0.hasPrefix(".") }
            guard existing.isEmpty else { throw StudioError.invalidArchive("a pasta de destino não está vazia: \(destination.path)") }
        } else {
            try fm.createDirectory(at: destination, withIntermediateDirectories: true)
        }
        let root = destination.standardizedFileURL
        var files: [ExtractedFile] = []
        var skipped: [String] = []
        for entry in fw.archive.entries where entry.kind == .file {
            guard !entry.isSuspicious else { skipped.append(entry.path); continue }
            let target = root.appendingPathComponent(entry.path).standardizedFileURL
            // Defence in depth: never write outside the destination tree.
            guard target.path == root.path || target.path.hasPrefix(root.path + "/") else {
                skipped.append(entry.path); continue
            }
            let bytes = fw.archive.contents(of: entry)
            try fm.createDirectory(at: target.deletingLastPathComponent(), withIntermediateDirectories: true)
            try bytes.write(to: target)
            files.append(ExtractedFile(path: entry.path, size: bytes.count, sha256: sha256Hex(bytes)))
        }
        return ExtractionManifest(packageName: fw.name, packageSHA256: fw.sha256, packageMD5: fw.md5,
                                  packageBytes: fw.byteCount, date: Date(),
                                  files: files.sorted { $0.path < $1.path }, skipped: skipped.sorted())
    }

    /// `sha256sum`-style text so the extraction can be checked with standard tools.
    public static func sha256sum(_ m: ExtractionManifest) -> String {
        m.files.map { "\($0.sha256)  \($0.path)" }.joined(separator: "\n") + "\n"
    }
}
