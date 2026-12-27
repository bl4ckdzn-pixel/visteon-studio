import SwiftUI
import StudioCore

// Tema SIMULADO inspirado na MIB2 (preto/grafite, ladrilhos metálicos, brilho discreto,
// ícones grandes). Layout próprio, não é cópia do HMI do Passat. Nada disto vai no
// pacote gráfico: é a aparência do simulador, não textura do firmware.

/// Fundo preto→grafite do tema.
struct MIB2Background: View {
    var body: some View {
        LinearGradient(colors: [Color(hex: "#0A0C10"), Color(hex: "#15181E"), Color(hex: "#0A0C10")],
                       startPoint: .top, endPoint: .bottom)
    }
}

/// Ladrilho metálico grande com ícone e brilho discreto na cor de destaque.
struct MetalTile: View {
    let title: String
    let icon: String
    let accent: Color
    let action: () -> Void
    var body: some View {
        Button(action: action) {
            VStack(spacing: 8) {
                IconView(name: icon, size: 40).foregroundStyle(
                    LinearGradient(colors: [.white, Color(hex: "#B6BDC8")], startPoint: .top, endPoint: .bottom))
                    .frame(height: 46)
                Text(title).font(.system(size: 15, weight: .medium)).foregroundStyle(.white).lineLimit(1)
                RoundedRectangle(cornerRadius: 1).fill(accent).frame(width: 34, height: 2)
                    .shadow(color: accent.opacity(0.7), radius: 3)
            }
            .frame(maxWidth: .infinity)
            .padding(.vertical, 12)
            .background(
                RoundedRectangle(cornerRadius: 10)
                    .fill(LinearGradient(colors: [Color(hex: "#1C2026"), Color(hex: "#111419")], startPoint: .top, endPoint: .bottom))
                    .overlay(RoundedRectangle(cornerRadius: 10).strokeBorder(.white.opacity(0.06), lineWidth: 1))
            )
            .contentShape(.rect)
        }.buttonStyle(PressStyle())
    }
}

/// Trilha lateral do MIB2: rótulos verticais com divisória no lado interno.
struct MIB2Rail: View {
    let labels: [String]
    var dividerLeading = false
    private var divider: some View { Rectangle().fill(.white.opacity(0.08)).frame(width: 1).padding(.vertical, 8) }
    private var stack: some View {
        VStack(spacing: 0) {
            ForEach(labels, id: \.self) { l in
                Text(l).font(.system(size: 11, weight: .semibold)).foregroundStyle(.white.opacity(0.55))
                    .frame(maxWidth: .infinity, maxHeight: .infinity)
            }
        }.padding(.vertical, 10)
    }
    var body: some View {
        HStack(spacing: 0) {
            if dividerLeading { divider; stack } else { stack; divider }
        }.frame(width: 58)
    }
}

/// Carro estilizado (SIMULADO/placeholder) — sedan preto com vidros bege.
/// Não é render 3D nem recurso do firmware.
struct CarArt: View {
    var accent: Color = .cyan
    var body: some View {
        GeometryReader { geo in
            let w = geo.size.width, h = geo.size.height
            ZStack {
                // corpo
                RoundedRectangle(cornerRadius: h * 0.28)
                    .fill(LinearGradient(colors: [Color(hex: "#2A2E34"), Color(hex: "#050607")], startPoint: .top, endPoint: .bottom))
                    .frame(width: w * 0.92, height: h * 0.5)
                    .overlay(RoundedRectangle(cornerRadius: h * 0.28).strokeBorder(.white.opacity(0.12), lineWidth: 1))
                    .offset(y: h * 0.12)
                // cabine + vidros bege
                RoundedRectangle(cornerRadius: h * 0.22)
                    .fill(LinearGradient(colors: [Color(hex: "#1A1C20"), Color(hex: "#0A0B0D")], startPoint: .top, endPoint: .bottom))
                    .frame(width: w * 0.5, height: h * 0.4)
                    .overlay(
                        RoundedRectangle(cornerRadius: h * 0.16)
                            .fill(LinearGradient(colors: [Color(hex: "#E7D7B0"), Color(hex: "#C9B486")], startPoint: .top, endPoint: .bottom))
                            .frame(width: w * 0.42, height: h * 0.22))
                    .offset(y: -h * 0.06)
                // rodas
                HStack(spacing: w * 0.4) {
                    ForEach(0..<2) { _ in Circle().fill(.black).overlay(Circle().strokeBorder(Color(hex: "#9AA3AD"), lineWidth: 3)).frame(width: h * 0.26, height: h * 0.26) }
                }.offset(y: h * 0.3)
                // brilho da linha
                Capsule().fill(accent.opacity(0.5)).frame(width: w * 0.8, height: 2).blur(radius: 1).offset(y: h * 0.42)
            }.frame(width: w, height: h)
        }
    }
}

/// Home estilo MIB2: trilhas laterais, barra de status e grade 2×4.
struct MIB2Home: View {
    let functions: [StockFunction]
    let accent: Color
    let carImage: CGImage?
    var onTap: (StockFunction) -> Void
    private let cols = [GridItem(.flexible()), GridItem(.flexible()), GridItem(.flexible()), GridItem(.flexible())]
    var body: some View {
        ZStack {
            MIB2Background()
            HStack(spacing: 0) {
                MIB2Rail(labels: ["RÁDIO", "MÍDIA", "TELEFONE", "VOZ"])
                VStack(spacing: 10) {
                    HStack {
                        Text("JETTA").font(.system(size: 16, weight: .bold)).foregroundStyle(.white.opacity(0.85))
                        Spacer()
                        Text("24°C").foregroundStyle(.white.opacity(0.7))
                        Text("12:48").foregroundStyle(.white.opacity(0.7))
                    }.font(.system(size: 14, weight: .medium)).padding(.horizontal, 10).padding(.top, 12)
                    LazyVGrid(columns: cols, spacing: 10) {
                        ForEach(functions, id: \.self) { f in
                            MetalTile(title: f.rawValue, icon: f.iconName, accent: accent) { onTap(f) }
                        }
                    }
                    Spacer(minLength: 0)
                    HStack(spacing: 6) {
                        Circle().fill(accent).frame(width: 6, height: 6)
                        Circle().fill(.white.opacity(0.25)).frame(width: 6, height: 6)
                    }.padding(.bottom, 10)
                }.frame(maxWidth: .infinity)
                MIB2Rail(labels: ["NAV", "APP", "CAR", "MENU"], dividerLeading: true)
            }
        }.frame(width: Screen.width, height: Screen.height)
    }
}

/// Tela de um app no mesmo estilo (cabeçalho metálico + botão Início).
struct MIB2AppScreen: View {
    let title: String
    let icon: String
    let accent: Color
    var onHome: () -> Void
    var body: some View {
        ZStack {
            MIB2Background()
            VStack(spacing: 18) {
                HStack(spacing: 12) {
                    IconView(name: icon, size: 30).foregroundStyle(accent)
                    Text(title).font(.system(size: 26, weight: .semibold)).foregroundStyle(.white)
                    Spacer()
                    Button(action: onHome) {
                        Image(systemName: "house.fill").font(.system(size: 18)).foregroundStyle(.white.opacity(0.85))
                            .padding(10).background(Circle().fill(Color(hex: "#20242B")).overlay(Circle().strokeBorder(.white.opacity(0.1))))
                    }.buttonStyle(PressStyle())
                }.padding(.horizontal, 24).padding(.top, 18)
                Spacer()
                IconView(name: icon, size: 110).foregroundStyle(
                    LinearGradient(colors: [.white, Color(hex: "#9AA3AD")], startPoint: .top, endPoint: .bottom))
                    .shadow(color: accent.opacity(0.4), radius: 16)
                Text("Função original da central — aqui só marca o destino do botão.")
                    .font(.system(size: 15)).foregroundStyle(.white.opacity(0.55))
                Spacer()
            }
        }.frame(width: Screen.width, height: Screen.height)
    }
}

/// Cabeçalho MIB2: ícone + título com sublinhado + botão Início.
struct MIB2Header: View {
    let title: String
    let icon: String
    let accent: Color
    var onHome: () -> Void
    var body: some View {
        HStack(spacing: 12) {
            IconView(name: icon, size: 26).foregroundStyle(accent)
            VStack(alignment: .leading, spacing: 3) {
                Text(title).font(.system(size: 22, weight: .semibold)).foregroundStyle(.white)
                RoundedRectangle(cornerRadius: 1).fill(accent).frame(width: 40, height: 2).shadow(color: accent.opacity(0.7), radius: 3)
            }
            Spacer()
            Button(action: onHome) {
                Image(systemName: "house.fill").font(.system(size: 16)).foregroundStyle(.white.opacity(0.85))
                    .padding(9).background(Circle().fill(Color(hex: "#20242B")).overlay(Circle().strokeBorder(.white.opacity(0.1))))
            }.buttonStyle(PressStyle())
        }.padding(.horizontal, 22).padding(.top, 16)
    }
}

/// Pílula/chip de fonte ou preset.
struct MIB2Chip: View {
    let text: String
    var active = false
    var accent: Color = .cyan
    var body: some View {
        Text(text).font(.system(size: 14, weight: .medium))
            .foregroundStyle(active ? .black : .white.opacity(0.85))
            .padding(.horizontal, 14).padding(.vertical, 7)
            .background(active ? accent : Color(hex: "#1C2026"), in: .capsule)
            .overlay(Capsule().strokeBorder(.white.opacity(active ? 0 : 0.08)))
    }
}

/// Tela Rádio estilo MIB2 (SIMULADA).
struct MIB2RadioScreen: View {
    let accent: Color
    var onHome: () -> Void
    var body: some View {
        ZStack {
            MIB2Background()
            VStack(spacing: 16) {
                MIB2Header(title: "Rádio", icon: "radio", accent: accent, onHome: onHome)
                VStack(spacing: 4) {
                    Text("Transamérica").font(.system(size: 18, weight: .medium)).foregroundStyle(.white.opacity(0.8))
                    Text("97.9").font(.system(size: 64, weight: .bold)).foregroundStyle(.white)
                        .shadow(color: accent.opacity(0.4), radius: 12)
                    Text("FM · RDS").font(.system(size: 14)).foregroundStyle(.white.opacity(0.5))
                }
                HStack(spacing: 10) {
                    ForEach(["87.9", "90.3", "94.1", "97.9", "100.1", "104.3"], id: \.self) { p in
                        MIB2Chip(text: p, active: p == "97.9", accent: accent)
                    }
                }
                Spacer()
            }
        }.frame(width: Screen.width, height: Screen.height)
    }
}

/// Tela Mídia estilo MIB2 (SIMULADA).
struct MIB2MediaScreen: View {
    let accent: Color
    var onHome: () -> Void
    var body: some View {
        ZStack {
            MIB2Background()
            VStack(spacing: 16) {
                MIB2Header(title: "Mídia", icon: "media", accent: accent, onHome: onHome)
                HStack(spacing: 8) {
                    MIB2Chip(text: "Bluetooth", active: true, accent: accent)
                    MIB2Chip(text: "USB", accent: accent); MIB2Chip(text: "SD", accent: accent); MIB2Chip(text: "AUX", accent: accent)
                }
                HStack(spacing: 18) {
                    RoundedRectangle(cornerRadius: 10).fill(LinearGradient(colors: [Color(hex: "#2A2E34"), Color(hex: "#12151A")], startPoint: .top, endPoint: .bottom))
                        .frame(width: 120, height: 120)
                        .overlay(IconView(name: "media", size: 52).foregroundStyle(.white.opacity(0.4)))
                    VStack(alignment: .leading, spacing: 6) {
                        Text("Faixa 1").font(.system(size: 24, weight: .semibold)).foregroundStyle(.white)
                        Text("Artista desconhecido").font(.system(size: 16)).foregroundStyle(.white.opacity(0.6))
                        Capsule().fill(.white.opacity(0.15)).frame(height: 4).frame(width: 300)
                            .overlay(alignment: .leading) { Capsule().fill(accent).frame(width: 120, height: 4) }
                    }
                }
                Spacer()
            }
        }.frame(width: Screen.width, height: Screen.height)
    }
}

/// Tela Veículo estilo MIB2: usa as texturas reais do firmware como base.
/// O render sob medida do Jetta (preto/bege) é SIMULADO e ainda pendente.
struct MIB2VehicleScreen: View {
    let fw: FirmwarePackage
    let accent: Color
    var onHome: () -> Void
    private func tex(_ name: String) -> TextureDescriptor? { fw.textures.first { $0.name == name } }
    var body: some View {
        ZStack {
            MIB2Background()
            VStack(spacing: 12) {
                MIB2Header(title: "Veículo", icon: "car", accent: accent, onHome: onHome)
                if let sedan = tex("img_car_entry_main_vs_vw313_0cs_k_4k") {
                    TextureImage(fw: fw, texture: sedan).frame(height: 180)
                }
                HStack(spacing: 12) {
                    if let interior = tex("img_car_climate_main_vw370_0cn_k_4k") {
                        TextureImage(fw: fw, texture: interior).frame(height: 96)
                    }
                    VStack(alignment: .leading, spacing: 4) {
                        Text("Base: texturas reais do firmware (vw313 + vw370).").font(.system(size: 13)).foregroundStyle(.white.opacity(0.7))
                        Text("Alvo (render IA pendente): corpo preto, interior bege, volante GTI, rodas Passat B8, LED/DRL e parachoque MK6.5.")
                            .font(.system(size: 12)).foregroundStyle(accent.opacity(0.85))
                    }
                }.padding(.horizontal, 22)
                Spacer()
            }
        }.frame(width: Screen.width, height: Screen.height)
    }
}

/// Encaminha cada função para a tela MIB2 correspondente.
struct MIB2StockRouter: View {
    let f: StockFunction
    let fw: FirmwarePackage?
    let accent: Color
    var onHome: () -> Void
    var body: some View {
        switch f {
        case .radio: MIB2RadioScreen(accent: accent, onHome: onHome)
        case .media: MIB2MediaScreen(accent: accent, onHome: onHome)
        case .car:
            if let fw { MIB2VehicleScreen(fw: fw, accent: accent, onHome: onHome) }
            else { MIB2AppScreen(title: f.rawValue, icon: f.iconName, accent: accent, onHome: onHome) }
        default: MIB2AppScreen(title: f.rawValue, icon: f.iconName, accent: accent, onHome: onHome)
        }
    }
}
