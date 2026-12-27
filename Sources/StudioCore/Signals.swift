import Foundation

/// How far a signal is known to travel inside a stock PQ unit.
public enum SignalReach: String, Codable, Sendable {
    case hmi = "Chega à interface"
    case linux = "Chega ao Linux, não à interface"
    case processor = "Só no processador veicular"
}

public struct CANSignal: Identifiable, Hashable, Sendable {
    public let id: String
    public let name: String
    public let unit: String
    public let range: ClosedRange<Double>
    public let frame: UInt32
    public let message: String
    public let startBit: Int
    public let length: Int
    public let scale: Double
    public let offset: Double
    public let reach: SignalReach
    public let note: String

    public var frameLabel: String { String(format: "0x%03X", frame) }

    public func decode(_ bytes: [UInt8]) -> Double? {
        guard startBit + length <= bytes.count * 8 else { return nil }
        var raw = 0
        for bit in 0..<length where bytes[(startBit + bit) / 8] >> UInt8((startBit + bit) % 8) & 1 == 1 { raw |= 1 << bit }
        return Double(raw) * scale + offset
    }

    public func encode(_ value: Double, into bytes: inout [UInt8]) {
        let top = Double((1 << length) - 1)
        let raw = Int(min(max(((value - offset) / scale).rounded(), 0), top))
        for bit in 0..<length {
            let (byte, mask) = ((startBit + bit) / 8, UInt8(1) << UInt8((startBit + bit) % 8))
            if raw >> bit & 1 == 1 { bytes[byte] |= mask } else { bytes[byte] &= ~mask }
        }
    }

    public static let all: [CANSignal] = [
        .init(id: "speed", name: "Velocidade", unit: "km/h", range: 0...260, frame: 0x359, message: "mGW_Bremse_Getriebe",
              startBit: 9, length: 15, scale: 0.01, offset: 0, reach: .hmi, note: "Entregue pelo grupo VMF 0xA2:0x00."),
        .init(id: "rpm", name: "Rotação", unit: "rpm", range: 0...7000, frame: 0x35B, message: "mGW_Motor",
              startBit: 8, length: 16, scale: 0.25, offset: 0, reach: .hmi, note: "Entregue pelo grupo VMF 0xA2:0x00."),
        .init(id: "outside", name: "Temperatura externa", unit: "°C", range: -20...50, frame: 0x527, message: "mGW_Kombi",
              startBit: 40, length: 8, scale: 0.5, offset: -50, reach: .hmi, note: "Entregue pelo grupo VMF 0xA2:0x05."),
        .init(id: "oil", name: "Temperatura do óleo", unit: "°C", range: 0...160, frame: 0x555, message: "mMotor7",
              startBit: 56, length: 8, scale: 1, offset: -60, reach: .linux,
              note: "O quadro segue para o serviço Exlap. Falta provar que o byte 7 é repassado e que o gateway do Jetta o preenche."),
        .init(id: "boost", name: "Pressão do turbo", unit: "bar", range: 0...3, frame: 0x555, message: "mMotor7",
              startBit: 32, length: 8, scale: 0.02, offset: 0, reach: .linux,
              note: "Mesmo caminho do óleo. O DBC não diz se o valor é absoluto ou relativo à atmosfera."),
        .init(id: "consumption", name: "Consumo médio", unit: "l/100 km", range: 0...30, frame: 0x62B, message: "mMFA_2",
              startBit: 0, length: 12, scale: 0.1, offset: 0, reach: .linux,
              note: "Computador de bordo do painel. A unidade depende dos bits 12 a 14 do mesmo quadro."),
        .init(id: "coolant", name: "Líquido de arrefecimento", unit: "°C", range: 0...140, frame: 0x35B, message: "mGW_Motor",
              startBit: 24, length: 8, scale: 0.75, offset: -48, reach: .processor,
              note: "O processador recebe o quadro; não há registro de que repasse este valor ao Linux."),
    ]
    public static func find(_ id: String) -> CANSignal? { all.first { $0.id == id } }
}

/// Simulated bus: values are packed into real frame layouts and decoded back,
/// so widgets always see the resolution and limits of the documented signal.
public struct SimulatedBus: Sendable {
    public private(set) var frames: [UInt32: [UInt8]] = [:]
    public init() {
        for (id, v) in ["speed": 0, "rpm": 820, "outside": 24, "oil": 92, "boost": 1, "consumption": 9.4, "coolant": 90] { set(id, v) }
    }
    public mutating func set(_ id: String, _ value: Double) {
        guard let s = CANSignal.find(id) else { return }
        var bytes = frames[s.frame] ?? [UInt8](repeating: 0, count: 8)
        s.encode(value, into: &bytes)
        frames[s.frame] = bytes
    }
    public func value(_ id: String) -> Double? {
        guard let s = CANSignal.find(id), let bytes = frames[s.frame] else { return nil }
        return s.decode(bytes)
    }
}
