import Foundation

/// Original executive-inspired preview; no stock firmware resources are changed.
public enum ExecutiveLayout {
    /// Relayout only known standard home widgets. Never discard custom actions.
    @discardableResult public static func apply(to project: inout StudioProject) -> Bool {
        guard let i = project.screens.firstIndex(where: { $0.id == project.home }) else { return false }
        var w = project.screens[i].widgets
        let tiles = w.indices.filter { w[$0].kind == .tile }
        let clocks = w.indices.filter { w[$0].kind == .clock }
        let values = w.indices.filter { w[$0].kind == .value && w[$0].signal == "outside" }
        guard tiles.count == 10, clocks.count == 1, values.count == 1, w.count == 12 else { return false }
        func place(_ j: Int, _ x: Double, _ y: Double, _ width: Double, _ height: Double, _ font: Double) {
            (w[j].x, w[j].y, w[j].width, w[j].height, w[j].fontSize) = (x,y,width,height,font)
        }
        place(clocks[0], 24, 12, 160, 48, 30)
        place(values[0], 620, 12, 156, 48, 24)
        // Put the seven factory functions first, then the performance view and utilities.
        let order = tiles.sorted { a, b in
            func rank(_ j: Int) -> Int {
                if case .stock(let f) = w[j].action { return StockFunction.allCases.firstIndex(of: f) ?? 7 }
                if case .toggleTheme = w[j].action { return 9 }
                return w[j].title == "Desempenho" ? 7 : 8
            }
            let ra = rank(a), rb = rank(b)
            return ra == rb ? a < b : ra < rb
        }
        for (n,j) in order.enumerated() {
            if n < 8 { place(j, 24 + Double(n % 4) * 192, 72 + Double(n / 4) * 161, 176, 145, 21) }
            else { place(j, 24 + Double(n - 8) * 384, 403, 368, 60, 19) }
        }
        project.screens[i].widgets = w
        ThemePreset.executivo.apply(to: &project.theme)
        project.theme.cornerRadius = 8
        return true
    }
}
