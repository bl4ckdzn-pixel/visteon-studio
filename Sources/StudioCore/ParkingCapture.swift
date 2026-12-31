import Foundation

/// Offline CRTD and VAGbit PQ inspection. Values are the last four raw codes on each
/// axle, not calibrated distances or evidence that the head unit saw them.
public struct ParkingCapture: Codable, Equatable, Sendable {
    public private(set) var frameCount = 0
    public private(set) var dataFormat: String?
    public private(set) var frontCount = 0
    public private(set) var rearCount = 0
    public private(set) var unclassifiedCount = 0
    public private(set) var front: [UInt8]?
    public private(set) var rear: [UInt8]?
    public private(set) var outsideCount = 0
    public private(set) var outsideCelsius: Double?

    public var outsideSummary: String? {
        guard outsideCount > 0 else { return nil }
        let value = outsideCelsius.map {
            String(format: "%.1f", $0).replacingOccurrences(of: ".", with: ",") + " °C"
        } ?? "indisponível"
        let samples = outsideCount == 1 ? "1 amostra válida" : "\(outsideCount) amostras válidas"
        return "Temperatura externa PQ · 0x527 · \(value) · \(samples)"
    }

    // MIGINC/BAP_RE, docs/catalogue/lsg0A-ops-df{3.3,4.1}.md, FCT 0x12/13.
    private var payloadLength: Int? {
        switch dataFormat {
        case "3.3": return 4
        case "4.1": return 6
        default: return nil
        }
    }

    public var isSupported: Bool { payloadLength != nil }

    public var summary: String {
        guard frameCount > 0 else { return "Sem mensagens recebidas em 0x6DA." }
        var parts = ["\(frameCount) quadros em 0x6DA", dataFormat.map { "DF \($0)" } ?? "DF não informado"]
        if isSupported {
            parts.append("\(frontCount) leituras dianteiras e \(rearCount) traseiras")
        } else if dataFormat != nil {
            parts.append("formato sem mapeamento")
        }
        if unclassifiedCount > 0 { parts.append("\(unclassifiedCount) sem classificação") }
        return parts.joined(separator: " · ")
    }

    public static func read(_ url: URL) throws -> ParkingCapture {
        let limit = 16 * 1024 * 1024
        guard url.isFileURL, try url.resourceValues(forKeys: [.isRegularFileKey]).isRegularFile == true else {
            throw StudioError.notFound("Selecione um registro CRTD ou VAGbit local.")
        }
        let file = try FileHandle(forReadingFrom: url)
        defer { try? file.close() }
        guard let bytes = try file.read(upToCount: limit + 1), bytes.count <= limit else {
            throw StudioError.invalidArchive("Use um registro CRTD ou VAGbit de até 16 MB.")
        }
        // VAGbit's PQ25 sample logs include serial startup noise before the
        // logger banner. Only skip a bounded binary prefix, never repair rows.
        var start = bytes.startIndex
        if let banner = bytes.prefix(4096).range(of: Data("# VAGbit PQ Event Logger ".utf8)),
           bytes[..<banner.lowerBound].contains(0) || String(data: bytes[..<banner.lowerBound], encoding: .utf8) == nil {
            start = banner.lowerBound
        }
        guard let text = String(data: bytes[start...], encoding: .utf8) else {
            throw StudioError.invalidArchive("Use um registro CRTD ou VAGbit em UTF-8.")
        }
        return try parse(text)
    }

    private enum Source: Equatable {
        case crtd(UInt8)
        case eventLogger
        case pqCSV
    }

    public static func parse(_ text: String) throws -> ParkingCapture {
        var result = ParkingCapture()
        var lastTime = 0.0
        var source: Source?
        var hasLoggerHeader = false
        var remaining = text[...]
        while !remaining.isEmpty {
            let end = remaining.firstIndex(where: \.isNewline) ?? remaining.endIndex
            let line = remaining[..<end]
            remaining = remaining[end...].dropFirst()
            if line == "# FORMAT,timestamp_ms,can_id,extended,dlc,data" {
                guard !hasLoggerHeader else {
                    throw StudioError.invalidArchive("Abra somente uma sessão do gravador VAGbit por vez.")
                }
                hasLoggerHeader = true
                continue
            }

            let current: Source
            let time: Double
            let words: ArraySlice<Substring>
            let outside: Bool
            let pqCSV = line.hasPrefix("PQCSV,")
            if pqCSV || (hasLoggerHeader && line.first != "#" && line.contains(",")) {
                // PQCSV,ms,id,dlc,data or ms,id,extended,dlc,data. Ignore
                // unrelated serial output and 29-bit frames from the logger.
                let fields = line.split(separator: ",", maxSplits: 5, omittingEmptySubsequences: false)
                guard fields.count >= 3, let id = UInt16(fields[pqCSV ? 2 : 1], radix: 16),
                      id == 0x6DA || id == 0x527 else { continue }
                outside = id == 0x527
                if !pqCSV && fields[2] == "1" { continue }
                guard fields.count == 5, pqCSV || fields[2] == "0",
                      let ms = UInt32(fields[pqCSV ? 1 : 0]), let dlc = UInt8(fields[3]) else {
                    throw StudioError.invalidArchive("Quadro VAGbit inválido.")
                }
                words = fields[4].split(maxSplits: 8, whereSeparator: \.isWhitespace)[...]
                guard words.count == Int(dlc) else {
                    throw StudioError.invalidArchive("O tamanho do quadro VAGbit difere do DLC.")
                }
                current = pqCSV ? .pqCSV : .eventLogger
                time = Double(ms) / 1000
            } else {
                let fields = line.split(maxSplits: 11, whereSeparator: \.isWhitespace)
                guard fields.count >= 3, fields[1].hasSuffix("R11"),
                      UInt16(fields[2], radix: 16) == 0x6DA else { continue }
                let bus: Substring = fields[1] == "R11" ? "1" : fields[1].dropLast(3)
                guard bus.count == 1, let number = UInt8(bus), (1...9).contains(number),
                      let seconds = Double(fields[0]), seconds.isFinite else {
                    throw StudioError.invalidArchive("Verifique o canal e o horário dos quadros CRTD em 0x6DA.")
                }
                current = .crtd(number)
                outside = false
                time = seconds
                words = fields.dropFirst(3)
            }
            let bytes = words.compactMap { hex -> UInt8? in
                guard hex.count == 2, hex.allSatisfy(\.isHexDigit) else { return nil }
                return UInt8(hex, radix: 16)
            }
            guard source == nil || source == current, time >= lastTime,
                  bytes.count >= (outside ? 6 : 2), bytes.count <= 8, bytes.count == words.count else {
                throw StudioError.invalidArchive("Verifique a origem, a ordem e os bytes dos quadros CAN.")
            }
            source = current
            lastTime = time
            if outside {
                // VAGbit-MIBridge PQ monitor, 0x527[5]. A missing or invalid
                // last sample must not perpetuate an earlier temperature.
                let celsius = (Double(bytes[5]) - 100) / 2
                result.outsideCelsius = (-50.0...75.0).contains(celsius) ? celsius : nil
                if result.outsideCelsius != nil { result.outsideCount += 1 }
            } else {
                try result.receive(bytes)
            }
        }
        return result
    }

    private mutating func receive(_ bytes: [UInt8]) throws {
        frameCount += 1
        // Accept only single-frame announcements for OPS (LSG 0x0A).
        // Config includes protocol version and DF separately. A periodic
        // distance report by itself cannot identify the DF.
        if bytes[1] == 0x82, [0x02, 0x32, 0x42].contains(bytes[0]) {
            guard bytes.count == 8, bytes[2] == 3, bytes[3] <= 1, bytes[4] == 0x0A, bytes[5] == 0 else {
                throw StudioError.invalidArchive("Configuração BAP de estacionamento inválida ou incompatível.")
            }
            let version = "\(bytes[6]).\(bytes[7])"
            guard dataFormat == nil || dataFormat == version else {
                throw StudioError.invalidArchive("O registro mistura versões DF do ParkPilot.")
            }
            dataFormat = version
            return
        }
        guard bytes[0] == 0x32 || bytes[0] == 0x42, bytes[1] == 0x92 || bytes[1] == 0x93 else { return }
        guard let length = payloadLength, bytes.count == length + 2 else {
            unclassifiedCount += 1
            return
        }
        // The two additional bytes in DF 4.1 are not additional sensors.
        let codes = Array(bytes[2..<6])
        if bytes[1] == 0x92 {
            frontCount += 1
            front = codes
        } else {
            rearCount += 1
            rear = codes
        }
    }
}
