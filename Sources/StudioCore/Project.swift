import Foundation

public struct Palette: Codable, Hashable, Sendable {
    public var background: String
    public var surface: String
    public var text: String
    public var muted: String
    public var accent: String
    public var alert: String
}

public struct Theme: Codable, Hashable, Sendable {
    public var dark = Palette(background: "#070B12", surface: "#121A26", text: "#F2F6FA", muted: "#8A9BB0", accent: "#2FB8E6", alert: "#FF6A3D")
    public var light = Palette(background: "#E6EBF0", surface: "#FFFFFF", text: "#0E1722", muted: "#56677A", accent: "#0077A8", alert: "#C73E12")
    public var fontFamily = ""
    public var fontScale = 1.0
    public var cornerRadius = 14.0
    public var transition = ScreenTransition.slide
    public var transitionSeconds = 0.28
    public init() {}
    public func palette(dark isDark: Bool) -> Palette { isDark ? dark : light }
}

public enum ScreenTransition: String, Codable, CaseIterable, Sendable {
    case none = "Nenhuma", fade = "Dissolver", slide = "Deslizar", zoom = "Aproximar"
}

/// Presets de aparência do editor. São **design do Studio (simulado)**: mudam só
/// as cores do tema do projeto, não são cores lidas do firmware 5532. Aplicar um
/// preset não altera nenhuma textura original.
public enum ThemePreset: String, CaseIterable, Codable, Sendable {
    case executivo = "Executivo B8"
    case grafite = "Grafite premium", azul = "Azul", vermelho = "Vermelho", branco = "Branco", laranja = "Laranja"
    case amarelo = "Amarelo", ciano = "Ciano", roxo = "Roxo", rosa = "Rosa", cinza = "Cinza", lilas = "Lilás"
    // Além destes atalhos, o seletor de cor (ColorPicker) aceita qualquer cor.

    public var accent: String {
        switch self {
        case .executivo: return "#8FC8DF"
        case .grafite: return "#C7CED6"
        case .azul: return "#2FB8E6"
        case .vermelho: return "#E6482F"
        case .branco: return "#F2F6FA"
        case .laranja: return "#FF9A2E"
        case .amarelo: return "#FFD21E"
        case .ciano: return "#2EE6E6"
        case .roxo: return "#8B5CF6"
        case .rosa: return "#FF4FA3"
        case .cinza: return "#9AA3AD"
        case .lilas: return "#C9A7FF"
        }
    }
    /// Fundo escuro do preset (grafite premium puxa para o cinza-chumbo).
    public var darkBackground: String { self == .executivo ? "#10151B" : (self == .grafite ? "#15181C" : "#070B12") }
    public var darkSurface: String { self == .executivo ? "#29313B" : (self == .grafite ? "#232830" : "#121A26") }

    /// Aplica o preset ao tema, mexendo só em cores. Mantém fonte, raio e transição.
    public func apply(to theme: inout Theme) {
        theme.dark.accent = accent
        theme.dark.background = darkBackground
        theme.dark.surface = darkSurface
        theme.light.accent = accent
    }
    public func theme(from base: Theme = Theme()) -> Theme { var t = base; apply(to: &t); return t }
}

public enum WidgetKind: String, Codable, CaseIterable, Sendable {
    case label = "Texto", tile = "Botão", gauge = "Mostrador", bar = "Barra", value = "Valor", panel = "Painel", clock = "Relógio"
}

public enum StockFunction: String, Codable, CaseIterable, Sendable {
    case radio = "Rádio", media = "Mídia", phone = "Telefone", appConnect = "App-Connect", car = "Veículo", sound = "Som", setup = "Ajustes"
    public var iconName: String {
        switch self {
        case .radio: return "radio"
        case .media: return "media"
        case .phone: return "phone"
        case .appConnect: return "link"
        case .car: return "car"
        case .sound: return "sound"
        case .setup: return "settings"
        }
    }
}

public enum WidgetAction: Codable, Hashable, Sendable {
    case none
    case screen(UUID)
    case stock(StockFunction)
    case toggleTheme
}

public struct PanelWidget: Codable, Hashable, Identifiable, Sendable {
    public var id = UUID()
    public var kind: WidgetKind
    public var x: Double
    public var y: Double
    public var width: Double
    public var height: Double
    public var title = ""
    public var icon = ""
    public var signal = ""
    public var fontSize = 20.0
    public var alertAbove: Double?
    public var action = WidgetAction.none

    public init(_ kind: WidgetKind, _ x: Double, _ y: Double, _ width: Double, _ height: Double, title: String = "",
                icon: String = "", signal: String = "", fontSize: Double = 20, alertAbove: Double? = nil, action: WidgetAction = .none) {
        self.kind = kind
        (self.x, self.y, self.width, self.height) = (x, y, width, height)
        (self.title, self.icon, self.signal, self.fontSize) = (title, icon, signal, fontSize)
        (self.alertAbove, self.action) = (alertAbove, action)
    }

    /// Keeps the widget inside the 800×480 panel.
    public mutating func clamp() {
        width = min(max(width, 16), Screen.width)
        height = min(max(height, 16), Screen.height)
        x = min(max(x, 0), Screen.width - width)
        y = min(max(y, 0), Screen.height - height)
    }
}

public struct Screen: Codable, Hashable, Identifiable, Sendable {
    public static let width = 800.0, height = 480.0
    public var id = UUID()
    public var name: String
    public var widgets: [PanelWidget]
    public init(name: String, widgets: [PanelWidget] = []) { (self.name, self.widgets) = (name, widgets) }
}

public struct BootScreen: Codable, Hashable, Sendable {
    public var title = "JETTA"
    public var subtitle = "TSI"
    public var background = "#05080D"
    public var foreground = "#E8F1F8"
    public var seconds = 2.4
    public var imagePNG: Data?
    public init() {}
}

public struct StudioProject: Codable, Hashable, Sendable {
    public static let formatVersion = 1
    public var format = formatVersion
    public var name: String
    public var unit = UnitProfile()
    public var theme = Theme()
    public var boot = BootScreen()
    public var screens: [Screen]
    public var home: UUID
    public var recovery = RecoveryPlan()

    public func screen(_ id: UUID) -> Screen? { screens.first { $0.id == id } }

    public func encoded() throws -> Data {
        let e = JSONEncoder()
        e.outputFormatting = [.prettyPrinted, .sortedKeys]
        return try e.encode(self)
    }
    public static func decode(_ data: Data) throws -> StudioProject {
        let p = try JSONDecoder().decode(StudioProject.self, from: data)
        guard p.format <= formatVersion else { throw StudioError.integrity("projeto criado por uma versão mais nova do Studio") }
        guard p.screen(p.home) != nil else { throw StudioError.integrity("a tela inicial do projeto não existe") }
        return p
    }

    public static func standard() -> StudioProject {
        var home = Screen(name: "Início")
        var performance = Screen(name: "Desempenho")
        var vehicle = Screen(name: "Resumo do veículo")
        let back = WidgetAction.screen(home.id)

        home.widgets = [
            PanelWidget(.clock, 32, 18, 160, 44, fontSize: 32),
            PanelWidget(.value, 628, 18, 140, 44, signal: "outside", fontSize: 24),
            PanelWidget(.tile, 32, 84, 236, 168, title: "Desempenho", icon: "gauge", fontSize: 24, action: .screen(performance.id)),
            PanelWidget(.tile, 282, 84, 236, 168, title: "App-Connect", icon: "link", fontSize: 24, action: .stock(.appConnect)),
            PanelWidget(.tile, 532, 84, 236, 168, title: "Mídia", icon: "media", fontSize: 24, action: .stock(.media)),
            PanelWidget(.tile, 32, 266, 138, 116, title: "Rádio", icon: "radio", fontSize: 18, action: .stock(.radio)),
            PanelWidget(.tile, 181, 266, 138, 116, title: "Telefone", icon: "phone", fontSize: 18, action: .stock(.phone)),
            PanelWidget(.tile, 330, 266, 138, 116, title: "Veículo", icon: "car", fontSize: 18, action: .stock(.car)),
            PanelWidget(.tile, 479, 266, 138, 116, title: "Som", icon: "sound", fontSize: 18, action: .stock(.sound)),
            PanelWidget(.tile, 628, 266, 140, 116, title: "Ajustes", icon: "settings", fontSize: 18, action: .stock(.setup)),
            PanelWidget(.tile, 32, 400, 362, 56, title: "Resumo do veículo", icon: "trip", fontSize: 18, action: .screen(vehicle.id)),
            PanelWidget(.tile, 406, 400, 362, 56, title: "Tema claro ou escuro", icon: "theme", fontSize: 18, action: .toggleTheme),
        ]
        performance.widgets = [
            PanelWidget(.tile, 32, 18, 120, 48, title: "Início", icon: "back", fontSize: 18, action: back),
            PanelWidget(.label, 172, 18, 456, 48, title: "Desempenho", fontSize: 26),
            PanelWidget(.gauge, 32, 88, 236, 236, title: "Óleo", signal: "oil", fontSize: 40, alertAbove: 130),
            PanelWidget(.gauge, 282, 88, 236, 236, title: "Turbo", signal: "boost", fontSize: 40, alertAbove: 2.6),
            PanelWidget(.gauge, 532, 88, 236, 236, title: "Rotação", signal: "rpm", fontSize: 40, alertAbove: 6200),
            PanelWidget(.bar, 32, 348, 362, 104, title: "Consumo médio", signal: "consumption", fontSize: 28),
            PanelWidget(.bar, 406, 348, 362, 104, title: "Arrefecimento", signal: "coolant", fontSize: 28, alertAbove: 115),
        ]
        vehicle.widgets = [
            PanelWidget(.tile, 32, 18, 120, 48, title: "Início", icon: "back", fontSize: 18, action: back),
            PanelWidget(.label, 172, 18, 456, 48, title: "Resumo do veículo", fontSize: 26),
            PanelWidget(.gauge, 32, 88, 364, 364, title: "Velocidade", signal: "speed", fontSize: 72),
            PanelWidget(.value, 420, 88, 348, 82, title: "Consumo médio", signal: "consumption", fontSize: 30),
            PanelWidget(.value, 420, 182, 348, 82, title: "Temperatura externa", signal: "outside", fontSize: 30),
            PanelWidget(.value, 420, 276, 348, 82, title: "Óleo", signal: "oil", fontSize: 30, alertAbove: 130),
            PanelWidget(.value, 420, 370, 348, 82, title: "Arrefecimento", signal: "coolant", fontSize: 30, alertAbove: 115),
        ]
        return StudioProject(name: "Jetta TSI", screens: [home, performance, vehicle], home: home.id)
    }

    public init(name: String, screens: [Screen], home: UUID) { (self.name, self.screens, self.home) = (name, screens, home) }

    /// Rules that keep a design honest about the original unit.
    public func audit() -> [CheckResult] {
        var out: [CheckResult] = []
        var reachable: Set<UUID> = []
        var queue = [home]
        var stock: Set<StockFunction> = []
        while let id = queue.popLast() {
            guard reachable.insert(id).inserted, let s = screen(id) else { continue }
            for w in s.widgets {
                switch w.action {
                case .screen(let next): queue.append(next)
                case .stock(let f): stock.insert(f)
                default: break
                }
            }
        }
        let lost = StockFunction.allCases.filter { !stock.contains($0) }
        out.append(.init(title: "Funções originais", status: lost.isEmpty ? .pass : .fail,
                         detail: lost.isEmpty ? "Todas continuam acessíveis a partir do início." : "Sem acesso: \(lost.map(\.rawValue).joined(separator: ", ")).", evidence: .verified))

        let broken = screens.flatMap { s in s.widgets.filter { if case .screen(let t) = $0.action { return screen(t) == nil } else { return false } } }
        out.append(.init(title: "Navegação", status: broken.isEmpty ? .pass : .fail,
                         detail: broken.isEmpty ? "Nenhum botão aponta para uma tela apagada." : "\(broken.count) botão(ões) sem destino.", evidence: .verified))

        let orphan = screens.filter { !reachable.contains($0.id) }
        if !orphan.isEmpty {
            out.append(.init(title: "Telas isoladas", status: .warning, detail: orphan.map(\.name).joined(separator: ", "), evidence: .verified))
        }
        let small = screens.flatMap(\.widgets).filter { $0.action != .none && min($0.width, $0.height) < 44 }
        out.append(.init(title: "Área de toque", status: small.isEmpty ? .pass : .warning,
                         detail: small.isEmpty ? "Todos os botões têm ao menos 44 px." : "\(small.count) botão(ões) com menos de 44 px.", evidence: .verified))

        let unproven = Set(screens.flatMap(\.widgets).map(\.signal)).compactMap(CANSignal.find).filter { $0.reach != .hmi }
        out.append(.init(title: "Dados do veículo", status: unproven.isEmpty ? .pass : .unknown,
                         detail: unproven.isEmpty ? "Todos chegam à interface original." : "Ainda não comprovados na central: \(unproven.map(\.name).sorted().joined(separator: ", ")).", evidence: .documented))
        return out
    }
}
