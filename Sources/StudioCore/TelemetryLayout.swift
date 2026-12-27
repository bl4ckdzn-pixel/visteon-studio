import Foundation

/// Original 800×480 dashboard design for simulated telemetry. No vehicle writes.
public enum TelemetryLayout {
    public static let defaults = ["boost", "oil", "rpm", "speed", "coolant", "consumption"]
    public static func make(signals: [String], home: UUID, id: UUID = UUID()) -> Screen {
        var used = Set<String>()
        let selected = signals.compactMap(CANSignal.find).filter { used.insert($0.id).inserted }
        let gauges = Array(selected.prefix(3)), others = Array(selected.dropFirst(3).prefix(4))
        let titles = ["boost":"Turbo", "oil":"Óleo", "rpm":"Rotação", "speed":"Velocidade", "outside":"Temp. externa", "coolant":"Arrefecimento", "consumption":"Consumo"]
        var result = Screen(name: "Desempenho", widgets: [
            PanelWidget(.tile, 24, 16, 116, 48, title: "Início", icon: "back", fontSize: 18, action: .screen(home)),
            PanelWidget(.label, 156, 16, 560, 48, title: "Desempenho", fontSize: 26)
        ])
        result.id = id
        let gap = 12.0, width = 752.0
        if !gauges.isEmpty {
            let w = (width - Double(gauges.count - 1) * gap) / Double(gauges.count)
            for (i,s) in gauges.enumerated() {
                result.widgets.append(PanelWidget(.gauge, 24 + Double(i) * (w + gap), 80, w, 260,
                                                  title: titles[s.id] ?? s.name, signal: s.id, fontSize: 36))
            }
        }
        if !others.isEmpty {
            let w = (width - Double(others.count - 1) * gap) / Double(others.count)
            for (i,s) in others.enumerated() {
                // Vertical compact gauges avoid labels and values competing for horizontal space.
                result.widgets.append(PanelWidget(.bar, 24 + Double(i) * (w + gap), 356, w, 100,
                                                  title: titles[s.id] ?? s.name, signal: s.id, fontSize: 22))
            }
        }
        return result
    }
}
