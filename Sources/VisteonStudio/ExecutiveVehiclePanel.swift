import SwiftUI
import StudioCore

/// Studio's new vehicle screens inside the QEMU display, not firmware code.
/// Values are produced by a local simulation and are never sent to the ECU.
struct ExecutiveVehiclePanel: View {
    @Binding var lab: VehicleLab
    @State private var tab: String
    init(lab: Binding<VehicleLab>, initialTab: String = "Desempenho") {
        self._lab = lab
        self._tab = State(initialValue: initialTab)
    }
    private let tabs = ["Desempenho", "Consumo", "Perfis", "Informações"]
    private let accent = Color(red: 0.47, green: 0.72, blue: 0.92)
    private let cardColor = Color(red: 0.08, green: 0.115, blue: 0.16)

    var body: some View {
        VStack(alignment: .leading, spacing: 12) {
            HStack(spacing: 6) {
                ForEach(tabs, id: \.self) { name in
                    Button { tab = name } label: {
                        Text(name).font(.system(size: 14, weight: .semibold))
                            .frame(maxWidth: .infinity).frame(height: 37)
                            .foregroundStyle(tab == name ? accent : .white.opacity(0.74))
                            .background(tab == name ? accent.opacity(0.17) : cardColor, in: RoundedRectangle(cornerRadius: 7))
                            .overlay { RoundedRectangle(cornerRadius: 7).strokeBorder(tab == name ? accent.opacity(0.7) : .white.opacity(0.08)) }
                    }.buttonStyle(.plain)
                }
            }
            HStack {
                Label("Dados simulados", systemImage: "waveform.path")
                    .font(.system(size: 11, weight: .semibold)).foregroundStyle(accent)
                Spacer()
                Text(lab.profile.rawValue).font(.system(size: 12, weight: .semibold)).foregroundStyle(.secondary)
                Button { lab.running.toggle() } label: {
                    Image(systemName: lab.running ? "pause.circle.fill" : "play.circle.fill").font(.system(size: 21))
                }.buttonStyle(.plain).foregroundStyle(accent).help(lab.running ? "Pausar dados de teste" : "Retomar dados de teste")
            }
            switch tab {
            case "Consumo": consumption
            case "Perfis": profiles
            case "Informações": info
            default: performance
            }
            Spacer(minLength: 0)
        }
        .frame(width: 626, height: 398, alignment: .topLeading)
        .foregroundStyle(.white)
        .onReceive(Timer.publish(every: 0.25, on: .main, in: .common).autoconnect()) { _ in
            lab.advance(seconds: 0.25)
        }
    }

    private var performance: some View {
        VStack(spacing: 10) {
            HStack(spacing: 10) {
                gauge("Turbo", value: lab.value("boost"), maximum: 2.5, format: "%.2f", unit: "bar · demo")
                gauge("Óleo", value: lab.value("oil"), maximum: 140, format: "%.0f", unit: "°C")
                gauge("Rotação", value: lab.value("rpm"), maximum: 7000, format: "%.0f", unit: "rpm")
            }
            HStack(spacing: 10) {
                datum("Velocidade", String(format: "%.0f", lab.value("speed")), "km/h")
                datum("Arrefecimento", String(format: "%.0f", lab.value("coolant")), "°C")
                datum("Consumo atual", lab.value("speed") > 2 ? String(format: "%.1f", lab.instantaneous) : "—", "L/100 km")
            }
            VStack(spacing: 8) {
                HStack { Text("Velocidade de teste"); Slider(value: $lab.targetSpeed, in: 0...160, step: 5); Text("\(Int(lab.targetSpeed)) km/h").frame(width: 65, alignment: .trailing) }
                HStack { Text("Carga do motor"); Slider(value: $lab.load, in: 0...1, step: 0.05); Text("\(Int(lab.load * 100))%").frame(width: 65, alignment: .trailing) }
            }.font(.system(size: 12)).tint(accent).padding(8)
                .background(cardColor, in: RoundedRectangle(cornerRadius: 8))
        }
    }

    private var consumption: some View {
        VStack(spacing: 12) {
            HStack(spacing: 10) {
                gauge("Consumo médio", value: lab.average ?? 0, maximum: 30, format: "%.1f", unit: lab.average == nil ? "aguardando" : "L/100 km")
                VStack(spacing: 9) {
                    datum("Eficiência média", lab.economy.map { String(format: "%.1f", $0) } ?? "—", "km/L")
                    datum("Distância", String(format: "%.2f", lab.distance), "km")
                    datum("Combustível usado", String(format: "%.3f", lab.fuel), "L")
                }
            }
            HStack {
                Text("Viagem de teste · \(Int(lab.elapsed)) s").font(.system(size: 14))
                Spacer()
                Button { lab.resetTrip() } label: { Label("Zerar viagem", systemImage: "arrow.counterclockwise") }
                    .buttonStyle(.bordered).tint(accent)
            }
            Text("Consumo calculado a partir do deslocamento e do combustível do cenário simulado.").font(.system(size: 12)).foregroundStyle(.secondary)
        }
    }

    private var profiles: some View {
        VStack(spacing: 10) {
            ForEach(VehicleLab.Profile.allCases, id: \.self) { p in
                Button { lab.profile = p } label: {
                    HStack(spacing: 16) {
                        Image(systemName: p == .eco ? "leaf" : p == .sport ? "speedometer" : "steeringwheel")
                            .font(.system(size: 30, weight: .medium)).frame(width: 44)
                        VStack(alignment: .leading, spacing: 5) {
                            Text(p.rawValue).font(.system(size: 20, weight: .semibold))
                            Text(p.description).font(.system(size: 12)).foregroundStyle(.secondary)
                        }
                        Spacer()
                        Image(systemName: p == lab.profile ? "checkmark.circle.fill" : "circle").font(.system(size: 22))
                    }
                    .foregroundStyle(p == lab.profile ? accent : .white)
                    .padding(14).frame(maxWidth: .infinity)
                    .background(p == lab.profile ? accent.opacity(0.12) : cardColor, in: RoundedRectangle(cornerRadius: 9))
                    .overlay { RoundedRectangle(cornerRadius: 9).strokeBorder(p == lab.profile ? accent.opacity(0.7) : .white.opacity(0.08)) }
                }.buttonStyle(.plain)
            }
            Text("Somente na demonstração. Não altera motor, câmbio, direção ou sistemas de segurança.")
                .font(.system(size: 12)).foregroundStyle(.secondary)
        }
    }

    private var info: some View {
        VStack(alignment: .leading, spacing: 10) {
            Text("Jetta · bancada virtual").font(.system(size: 23, weight: .semibold))
            HStack(spacing: 10) {
                datum("Temperatura externa", String(format: "%.0f", lab.value("outside")), "°C")
                datum("Óleo", String(format: "%.0f", lab.value("oil")), "°C")
                datum("Arrefecimento", String(format: "%.0f", lab.value("coolant")), "°C")
            }
            VStack(alignment: .leading, spacing: 12) {
                Label("Firmware 5532 executado no QEMU", systemImage: "cpu")
                Label("Telemetria: barramento simulado do Studio", systemImage: "waveform.path")
                Label("Não conectado a um veículo", systemImage: "car")
                Label("Turbo e consumo reais: integração pendente", systemImage: "exclamationmark.circle")
            }.font(.system(size: 14)).frame(maxWidth: .infinity, alignment: .leading)
                .padding(16).background(cardColor, in: RoundedRectangle(cornerRadius: 8))
        }
    }

    private func datum(_ title: String, _ value: String, _ unit: String) -> some View {
        VStack(alignment: .leading, spacing: 4) {
            Text(title).font(.system(size: 11, weight: .medium)).foregroundStyle(.secondary)
            HStack(alignment: .firstTextBaseline, spacing: 4) {
                Text(value).font(.system(size: 25, weight: .medium, design: .rounded)).monospacedDigit()
                Text(unit).font(.system(size: 10)).foregroundStyle(.secondary)
            }
        }.frame(maxWidth: .infinity, alignment: .leading).padding(10)
            .background(cardColor, in: RoundedRectangle(cornerRadius: 8))
    }

    private func gauge(_ title: String, value: Double, maximum: Double, format: String, unit: String) -> some View {
        let progress = min(1, max(0, value / maximum))
        return VStack(spacing: 2) {
            Text(title).font(.system(size: 13, weight: .medium)).foregroundStyle(.secondary)
            ZStack {
                Circle().trim(from: 0, to: 0.75).stroke(.white.opacity(0.11), style: StrokeStyle(lineWidth: 7, lineCap: .round)).rotationEffect(.degrees(135))
                Circle().trim(from: 0, to: 0.75 * progress).stroke(accent, style: StrokeStyle(lineWidth: 7, lineCap: .round)).rotationEffect(.degrees(135))
                VStack(spacing: 2) {
                    Text(String(format: format, value)).font(.system(size: 30, weight: .medium, design: .rounded)).monospacedDigit()
                    Text(unit).font(.system(size: 11)).foregroundStyle(.secondary)
                }
            }.frame(width: 108, height: 108).padding(.vertical, 3)
            HStack { Text("0"); Spacer(); Text(String(format: maximum < 10 ? "%.1f" : "%.0f", maximum)) }
                .font(.system(size: 10)).foregroundStyle(.secondary).padding(.horizontal, 12)
        }.frame(maxWidth: .infinity).padding(8)
            .background(cardColor, in: RoundedRectangle(cornerRadius: 9))
    }
}
