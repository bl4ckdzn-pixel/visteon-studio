import Foundation

/// Local, deterministic demonstration only. This model never transmits CAN,
/// diagnostic requests, or driving-mode commands to a car or guest VIP.
public struct VehicleLab: Sendable {
    public enum Profile: String, CaseIterable, Sendable {
        case eco = "Eco", normal = "Normal", sport = "Esporte"
        public var response: Double {
            switch self { case .eco: 0.72; case .normal: 1; case .sport: 1.27 }
        }
        public var description: String {
            switch self {
            case .eco: "Resposta suave e menor consumo no cenário de teste."
            case .normal: "Equilíbrio entre resposta e consumo no cenário de teste."
            case .sport: "Resposta mais rápida e rotação maior no cenário de teste."
            }
        }
    }

    public var profile: Profile = .normal
    public var targetSpeed = 65.0
    public var load = 0.35
    public var running = true
    public private(set) var bus = SimulatedBus()
    public private(set) var distance = 0.0
    public private(set) var fuel = 0.0
    public private(set) var elapsed = 0.0
    public private(set) var instantaneous = 0.0
    public var average: Double? { distance > 0.01 ? fuel / distance * 100 : nil }
    public var economy: Double? { average.flatMap { $0 > 0 ? 100 / $0 : nil } }
    public func value(_ id: String) -> Double { bus.value(id) ?? 0 }

    public init() {}
    public mutating func resetTrip() { distance = 0; fuel = 0; elapsed = 0 }
    public mutating func advance(seconds: Double) {
        guard running, seconds.isFinite, seconds > 0 else { return }
        let dt = min(seconds, 2)
        let response = profile.response
        let demand = max(0, min(load, 1))
        let speedGoal = max(0, min(targetSpeed, 160))
        func blend(_ start: Double, _ goal: Double, _ tau: Double) -> Double {
            start + (goal - start) * (1 - exp(-dt / tau))
        }
        let speed = blend(value("speed"), speedGoal, 2.8 / response)
        let rpm = blend(value("rpm"), min(6400, 800 + speed * (14 + response * 4) + demand * 2500 * response), 0.7)
        let boost = blend(value("boost"), min(2.4, demand * 1.65 * response + speed / 360), 0.5)
        let oil = blend(value("oil"), 86 + demand * 23 * response, 30)
        let coolant = blend(value("coolant"), 88 + demand * 10, 36)
        let litersPerHour = 0.75 + speed * (0.045 + demand * 0.07 * response)
        instantaneous = speed > 2 ? min(30, litersPerHour * 100 / speed) : 0
        distance += speed * dt / 3600
        fuel += litersPerHour * dt / 3600
        elapsed += dt
        bus.set("speed", speed)
        bus.set("rpm", rpm)
        bus.set("boost", boost)
        bus.set("oil", oil)
        bus.set("coolant", coolant)
        if let average { bus.set("consumption", min(30, average)) }
    }
}
