import Foundation

/// Agrupa os recursos gráficos do firmware por área da interface, a partir do nome
/// do arquivo em `opt/gresfiles/` e `opt/data/sysupdate_source/`. É uma leitura dos
/// nomes reais do 5532, não uma suposição de layout.
public enum TextureCategory: String, CaseIterable, Codable, Sendable {
    case menu = "Menu principal"
    case radio = "Rádio"
    case media = "Mídia"
    case phone = "Telefone"
    case appConnect = "App-Connect"
    case vehicle = "Veículo"
    case settings = "Configurações"
    case boot = "Inicialização"
    case animation = "Animações"
    case icon = "Ícones"
    case font = "Fontes"
    case other = "Outros"

    /// Pasta segura (sem espaços/acentos) para exportar a categoria.
    public var folder: String {
        switch self {
        case .menu: return "01-menu-principal"
        case .radio: return "02-radio"
        case .media: return "03-midia"
        case .phone: return "04-telefone"
        case .appConnect: return "05-appconnect"
        case .vehicle: return "06-veiculo"
        case .settings: return "07-configuracoes"
        case .boot: return "08-inicializacao"
        case .animation: return "09-animacoes"
        case .icon: return "10-icones"
        case .font: return "11-fontes"
        case .other: return "99-outros"
        }
    }
}

public enum TextureClassifier {
    /// Classifica pelo nome do recurso (com ou sem caminho e sufixo `_ovg.bin`).
    public static func category(_ rawName: String) -> TextureCategory {
        let base = (rawName as NSString).lastPathComponent
        let n = base.replacingOccurrences(of: "_ovg.bin", with: "").lowercased()

        if n.hasSuffix(".ttf") { return .font }
        // Telas de inicialização: os PNG "Startscreen_*".
        if n.hasPrefix("startscreen") || n.contains("start_screen") { return .boot }
        // Animações: quadros numerados (_anim_NN) ou passos (_stepN).
        if n.range(of: #"_anim(_|$)"#, options: .regularExpression) != nil
            || n.range(of: #"_step[0-9]"#, options: .regularExpression) != nil { return .animation }

        // Áreas, por palavra-chave no nome. Ordem importa (mais específico primeiro).
        if n.contains("appconnect") || n.contains("carplay") || n.contains("carlife")
            || n.contains("mirrorlink") || n.contains("androidauto") || n.contains("_aa_") { return .appConnect }
        if n.contains("phone") || n.contains("_call") || n.contains("callstack")
            || n.contains("contact") || n.contains("dial") || n.contains("bt_main") { return .phone }
        if n.contains("tuner") || n.contains("etm") || n.contains("_radio") || n.contains("_dab")
            || n.contains("_fm") || n.contains("_am_") || n.contains("preset") { return .radio }
        if n.contains("media") || n.contains("player") || n.contains("_usb") || n.contains("ipod")
            || n.contains("_disc") || n.contains("miniplayer") || n.contains("album") { return .media }
        // Veículo antes de Configurações: "car_setup_*" é ajuste do veículo, não Ajustes gerais.
        if n.contains("climate") || n.contains("pureair") || n.contains("_car_") || n.hasPrefix("image_car")
            || n.hasPrefix("image_button_car") || n.hasPrefix("img_car") || n.contains("_ops_")
            || n.contains("driving") || n.contains("tire") || n.contains("vehicle")
            || n.contains("seatheater") || n.contains("fpa_") { return .vehicle }
        if n.contains("swdl") || n.contains("setup") || n.contains("_system")
            || n.contains("service") || n.contains("personal") || n.contains("time_date")
            || n.contains("_unit") || n.contains("factoryset") { return .settings }
        if n.contains("main_page") || n.contains("main_menu") || n.contains("homepage")
            || n.contains("carousel") || n.contains("_home") { return .menu }

        if n.contains("_icon") || n.contains("_ind") || n.contains("_arrow") || n.contains("_glow") { return .icon }
        return .other
    }

    /// Nomes que provavelmente mostram o carro/veículo em destaque — candidatos à
    /// troca pela arte do Jetta TSI preto. Verdadeiros recursos do firmware.
    public static func looksLikeCarArt(_ rawName: String) -> Bool {
        let n = (rawName as NSString).lastPathComponent.lowercased()
        return n.hasPrefix("startscreen") || n.contains("pureair_car") || n.contains("silhouette")
            || n.contains("_car_top") || n.contains("car_body") || n.contains("vehicle_pic")
    }
}
