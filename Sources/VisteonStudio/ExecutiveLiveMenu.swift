import SwiftUI
import StudioCore

/// Live, reversible presentation of a real QEMU framebuffer. It rearranges
/// regions from the guest and sends touches to the exact original guest pixels.
struct ExecutiveLiveMenu: View {
    let image: CGImage
    let page: Int?
    @Binding var vehicleMode: Bool
    @Binding var lab: VehicleLab
    let onTouch: (Int, Int) -> Void
    let onButton: (String) -> Void
    var initialVehicleTab = "Desempenho"

    private let accent = Color(red: 0.47, green: 0.72, blue: 0.92)
    private let panel = Color(red: 0.09, green: 0.12, blue: 0.16)
    private let items: [(String, String, String)] = [
        ("RADIO", "Rádio", "radio"),
        ("MEDIA", "Mídia", "music.note"),
        ("PHONE", "Telefone", "phone"),
        ("APP", "App-Connect", "apps.iphone"),
        ("VEHICLE", "Veículo", "car"),
        ("SETUP", "Ajustes", "gearshape")
    ]

    var body: some View {
        let layout = LiveMenuLayout.forPage(page)
        ZStack(alignment: .topLeading) {
            LinearGradient(colors: [Color(red: 0.10, green: 0.14, blue: 0.19), Color(red: 0.025, green: 0.038, blue: 0.054)],
                           startPoint: .topLeading, endPoint: .bottomTrailing)
            HStack {
                Text(vehicleMode ? "Veículo" : layout.title).font(.system(size: 26, weight: .semibold, design: .default))
                    .foregroundStyle(.white)
                Spacer()
                Circle().fill(accent).frame(width: 6, height: 6)
                Text(vehicleMode ? "LABORATÓRIO" : "QEMU").font(.system(size: 12, weight: .medium, design: .monospaced)).foregroundStyle(accent)
            }
            .frame(width: 620, height: 42)
            .position(x: 332, y: 28)
            if vehicleMode {
                ExecutiveVehiclePanel(lab: $lab, initialTab: initialVehicleTab)
                    .position(x: 332, y: 254)
            } else {
            ForEach(Array(layout.regions.enumerated()), id: \.offset) { _, region in
                let d = region.destination
                RoundedRectangle(cornerRadius: 9)
                    .fill(panel)
                    .overlay { RoundedRectangle(cornerRadius: 9).strokeBorder(.white.opacity(0.10), lineWidth: 1) }
                    .frame(width: region.card.width + 4, height: region.card.height + 4)
                    .position(x: region.card.midX, y: region.card.midY)
                    .allowsHitTesting(false)
                if let slice = image.cropping(to: region.source) {
                    Image(decorative: slice, scale: 1)
                        .resizable().interpolation(.high)
                        .frame(width: d.width, height: d.height)
                        .clipShape(RoundedRectangle(cornerRadius: 5))
                        .contentShape(Rectangle())
                        .onTapGesture { loc in
                            if let point = region.originalPoint(at: CGPoint(x: d.minX + loc.x, y: d.minY + loc.y)) {
                                onTouch(Int(point.x), Int(point.y))
                            }
                        }
                        .position(x: d.midX, y: d.midY)
                }
            }
            }
            VStack(spacing: 5) {
                ForEach(items, id: \.0) { entry in
                    let active = vehicleMode ? entry.0 == "VEHICLE" : layout.selectedButton == entry.0
                    Button {
                        if entry.0 == "VEHICLE" { vehicleMode = true }
                        else { vehicleMode = false; onButton(entry.0) }
                    } label: {
                        VStack(spacing: 7) {
                            Image(systemName: entry.2).font(.system(size: 23, weight: .medium))
                            Text(entry.1).font(.system(size: 13, weight: .medium))
                        }
                        .frame(width: 116, height: 72)
                        .foregroundStyle(active ? accent : .white.opacity(0.75))
                        .background(active ? accent.opacity(0.13) : .white.opacity(0.035), in: RoundedRectangle(cornerRadius: 9))
                        .overlay { RoundedRectangle(cornerRadius: 9).strokeBorder(active ? accent.opacity(0.7) : .white.opacity(0.07), lineWidth: 1) }
                    }.buttonStyle(.plain)
                }
            }
            .frame(width: 134, height: 480)
            .background(.black.opacity(0.29))
            .position(x: 733, y: 240)
        }
        .frame(width: 800, height: 480)
        .clipped()
        .environment(\.colorScheme, .dark)
    }
}
