import SwiftUI

/// Launcher shown in the emulator viewport (not the guest binary). Every tile
/// uses an actual VIP faceplate action; it never displays a fake radio or app.
struct ExecutiveEmulatorLauncher: View {
    let onKey: (String) -> Void
    let onClose: () -> Void

    private let items: [(String,String,String)] = [
        ("Rádio", "radio", "RADIO"), ("Mídia", "music.note", "MEDIA"),
        ("Telefone", "phone.fill", "PHONE"), ("App-Connect", "rectangle.connected.to.line.below", "APP"),
        ("Ajustes", "gearshape.fill", "SETUP"), ("Comando de voz", "mic.fill", "VOICE")
    ]
    private let accent = Color(hex: "#8FC8DF")
    var body: some View {
        ZStack {
            LinearGradient(colors: [Color(hex: "#0A1018"), Color(hex: "#1B2734"), Color(hex: "#0C131A")],
                           startPoint: .topLeading, endPoint: .bottomTrailing)
            VStack(alignment: .leading, spacing: 18) {
                HStack(alignment: .center) {
                    VStack(alignment: .leading, spacing: 4) {
                        Text("Jetta").font(.system(size: 29, weight: .semibold)).foregroundStyle(.white)
                        Text("EXECUTIVO B8").font(.system(size: 12, weight: .medium)).tracking(2.4).foregroundStyle(accent)
                    }
                    Spacer()
                    Button(action: onClose) {
                        Label("Tela da central", systemImage: "arrow.up.right.square")
                            .font(.system(size: 14, weight: .semibold))
                            .padding(10).foregroundStyle(accent)
                            .background(.white.opacity(0.06), in: .rect(cornerRadius: 7))
                    }.buttonStyle(.plain)
                }
                Rectangle().fill(accent.opacity(0.35)).frame(height: 1)
                LazyVGrid(columns: Array(repeating: GridItem(.flexible(), spacing: 12), count: 3), spacing: 12) {
                    ForEach(items, id: \.2) { item in
                        Button {
                            onKey(item.2)
                        } label: {
                            VStack(spacing: 12) {
                                Image(systemName: item.1)
                                    .font(.system(size: 38, weight: .light))
                                    .symbolRenderingMode(.hierarchical)
                                    .foregroundStyle(accent)
                                    .frame(height: 42)
                                Text(item.0).font(.system(size: 19, weight: .medium)).foregroundStyle(.white)
                            }
                            .frame(maxWidth: .infinity).frame(height: 130)
                            .background(
                                LinearGradient(colors: [Color(hex: "#33414F"), Color(hex: "#17212B")],
                                               startPoint: .top, endPoint: .bottom),
                                in: .rect(cornerRadius: 11)
                            )
                            .overlay(RoundedRectangle(cornerRadius: 11).strokeBorder(.white.opacity(0.12)))
                        }.buttonStyle(.plain)
                    }
                }
                Spacer(minLength: 0)
                HStack {
                    Circle().fill(.green).frame(width: 7, height: 7)
                    Text("Atalhos do Studio · comandos reais do QEMU").font(.system(size: 12)).foregroundStyle(.white.opacity(0.72))
                    Spacer()
                    Text("800 × 480").font(.system(size: 12, design: .monospaced)).foregroundStyle(.white.opacity(0.5))
                }
            }.padding(26)
        }
        .frame(width: 800, height: 480)
    }
}
