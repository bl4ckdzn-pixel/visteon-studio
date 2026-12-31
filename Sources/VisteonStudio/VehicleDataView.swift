import AppKit
import SwiftUI
import StudioCore
import UniformTypeIdentifiers

/// VST-DATA23 contains only the presence bits defined by signals23.h.
/// The clock here measures loss of the emulator's report stream.
struct VehicleDataReport: Equatable {
    let mask: UInt32
    let received: Date

    init?(_ line: String, at date: Date = .now) {
        guard let start = line.range(of: "VST-DATA23 ") else { return nil }
        let parts = line[start.upperBound...].split(whereSeparator: \.isWhitespace)
        guard parts.count == 2, parts[1] == "END", parts[0].utf8.allSatisfy({ (48...57).contains($0) }),
              let value = UInt32(parts[0]) else { return nil }
        mask = value
        received = date
    }

    func current(at date: Date) -> UInt32? {
        (0..<2).contains(date.timeIntervalSince(received)) ? mask : nil
    }

    static let groups: [(title: String, bits: Range<Int>, labels: [String])] = [
        ("Painel", 0..<4, ["Velocidade", "Rotação", "Temp. externa", "Tensão"]),
        ("Motor", 4..<6, ["Óleo", "Consumo atual"]),
        ("Desde a partida", 6..<10, ["Distância", "Tempo", "Vel. média", "Consumo"]),
        ("Longo tempo", 10..<14, ["Distância", "Tempo", "Vel. média", "Consumo"]),
        ("Climatização¹", 14..<20, ["Temp. E", "Temp. D", "Fluxo E", "Fluxo D", "Geral", "SYNC"]),
        ("Bancos¹", 20..<24, ["4F", "50", "51", "52"]),
        ("Pedido de tela¹", 24..<25, ["Evento 4C"]),
        ("ParkPilot²", 25..<27, ["Dianteiro", "Traseiro"]),
        ("Central", 27..<31, ["Acessórios", "Ignição", "Luz do visor", "Relógio"]),
        ("Sensores²", 31..<32, ["Configuração 4 + 4"])
    ]
}

struct VehicleDataView: View {
    let report: VehicleDataReport?
    let combined: Bool
    @Binding var capture: ParkingCapture?
    @Binding var captureName: String
    @State private var examples: [URL] = []
    @State private var busy = false
    @State private var issue: String?

    var body: some View {
        VStack(alignment: .leading, spacing: 14) {
            Label("Dados do veículo", systemImage: "waveform.path.ecg").font(.title2.bold())
            if combined {
                TimelineView(.periodic(from: .now, by: 0.5)) { tick in
                    let mask = report?.current(at: tick.date)
                    VStack(alignment: .leading, spacing: 10) {
                        Text(mask == nil ? "Aguardando o leitor da 5532 em QEMU…" :
                            "VMF em QEMU  ·  Sinais recebidos em azul")
                            .foregroundStyle(.secondary)
                        Grid(alignment: .leading, horizontalSpacing: 14, verticalSpacing: 8) {
                            ForEach(VehicleDataReport.groups.indices, id: \.self) { index in
                                let group = VehicleDataReport.groups[index]
                                GridRow {
                                    Text(group.title).font(.callout.weight(.medium))
                                    HStack(spacing: 10) {
                                        ForEach(group.bits, id: \.self) { bit in
                                            let active = (mask ?? 0) & (1 << bit) != 0
                                            let name = group.labels[bit - group.bits.lowerBound]
                                            HStack(spacing: 3) {
                                                Image(systemName: active ? "checkmark.circle.fill" : "circle")
                                                Text(name)
                                            }
                                            .font(.caption)
                                            .foregroundStyle(active ? Color.blue : .secondary)
                                            .accessibilityElement(children: .ignore)
                                            .accessibilityLabel(name)
                                            .accessibilityValue(active ? "Recebido" : "Sem leitura")
                                        }
                                    }
                                }
                            }
                        }
                        Text("¹ Canais em análise. Os códigos dos bancos ainda não identificam o lado no Jetta.\n² Cada eixo indica recepção nesta sessão, mesmo sem obstáculo. A configuração 4 + 4 exige uma declaração da central.")
                            .font(.caption).foregroundStyle(.secondary)
                    }
                }
                Text("Em Veículo, abra Dados de condução. Em Sport, toque no relógio direito para alternar entre tensão e óleo.")
            } else {
                Text("Para acompanhar as leituras da 5532, gere e inicie a imagem combinada 5532 + UI23.")
            }
            Divider()
            HStack {
                Text("Registro CAN · offline").font(.headline)
                Spacer()
                if busy { ProgressView().controlSize(.small) }
                if !examples.isEmpty {
                    Menu("VAGbit · Polo") {
                        ForEach(examples, id: \.self) { url in
                            Button(url.deletingPathExtension().lastPathComponent) { loadCapture(url) }
                        }
                    }.fixedSize().disabled(busy)
                }
                Button("Abrir registro…") { chooseCapture() }.disabled(busy)
            }
            if let issue {
                Text(issue).foregroundStyle(.orange)
            } else if let capture {
                Text(captureName).font(.caption).foregroundStyle(.secondary)
                    .lineLimit(1).truncationMode(.middle)
                if let temperature = capture.outsideSummary { Text(temperature) }
                Text(capture.summary)
                if capture.front != nil || capture.rear != nil {
                    HStack(spacing: 22) {
                        axle("Dianteiro", capture.front)
                        axle("Traseiro", capture.rear)
                    }
                }
            }
            Text("CRTD, VAGbit PQ Event Logger ou PQCSV. Os códigos do ParkPilot são brutos. As capturas ficam separadas da emulação.")
                .font(.caption).foregroundStyle(.secondary)
        }
        .onAppear {
            let folder = URL(fileURLWithPath: EmulatorEngine.projectRoot).deletingLastPathComponent()
                .appendingPathComponent("VAGbit-MIBridge/Research/PQ25_InfotainmentBus_Logger/logs")
            let files = (try? FileManager.default.contentsOfDirectory(at: folder, includingPropertiesForKeys: nil)) ?? []
            examples = files.filter { $0.lastPathComponent.hasPrefix("VAGbit_PQ_") && $0.pathExtension == "log" }
                .sorted { $0.lastPathComponent < $1.lastPathComponent }
        }
        .fixedSize(horizontal: false, vertical: true)
        .frame(width: 536, alignment: .leading)
        .padding(20)
    }

    private func axle(_ title: String, _ values: [UInt8]?) -> some View {
        VStack(alignment: .leading, spacing: 4) {
            Text(title).font(.caption).foregroundStyle(.secondary)
            Text(values?.map { String(format: "%02X", $0) }.joined(separator: "  ") ?? "—")
                .monospaced()
        }
    }

    private func chooseCapture() {
        let panel = NSOpenPanel()
        panel.allowedContentTypes = ["crtd", "log", "csv"].compactMap { UTType(filenameExtension: $0) } + [.plainText]
        panel.message = "CRTD, VAGbit PQ Event Logger ou PQCSV de até 16 MB."
        panel.allowsMultipleSelection = false
        panel.canChooseDirectories = false
        guard panel.runModal() == .OK, let url = panel.url else { return }
        loadCapture(url)
    }

    private func loadCapture(_ url: URL) {
        busy = true
        issue = nil
        capture = nil
        captureName = url.lastPathComponent
        Task {
            defer { busy = false }
            do {
                capture = try await Task.detached(priority: .utility) { try ParkingCapture.read(url) }.value
            } catch { issue = error.localizedDescription }
        }
    }
}
