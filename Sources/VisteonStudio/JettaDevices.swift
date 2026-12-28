import SwiftUI
import IOBluetooth

// The ARM guest sends only the requested view index. Never send names,
// addresses or the host pairing database through the serial log or QMP.
enum DevicePage: Int, Identifiable {
    case search, paired, recent
    var id: Int { rawValue }
    var title: String { ["Buscar aparelhos", "Aparelhos pareados", "Histórico de conexões"][id] }
}

@MainActor
private final class DeviceDirectory: NSObject, ObservableObject, IOBluetoothDeviceInquiryDelegate {
    @Published var rows: [(name: String, state: String)] = []
    @Published var result = ""
    @Published private var inquiry: IOBluetoothDeviceInquiry?
    private var timeout: Task<Void, Never>?

    var searching: Bool { inquiry != nil }

    func cancel() {
        timeout?.cancel()
        timeout = nil
        let old = inquiry
        inquiry = nil
        old?.delegate = nil
        old?.stop()
        rows.removeAll()
    }

    private func show(_ objects: [Any]?) {
        rows = (objects as? [IOBluetoothDevice] ?? []).map { device in
            let label = device.name?.trimmingCharacters(in: .whitespacesAndNewlines) ?? ""
            return (label.isEmpty ? "Aparelho sem nome" : label,
                    device.isConnected() ? "Conectado" : device.isPaired() ? "Pareado" : "Disponível")
        }
    }

    func load(_ page: DevicePage) {
        cancel()
        switch page {
        case .paired:
            show(IOBluetoothDevice.pairedDevices())
            result = rows.isEmpty ? "Nenhum aparelho pareado disponível." : ""
        case .recent:
            show(IOBluetoothDevice.recentDevices(20))
            result = rows.isEmpty ? "Nenhum aparelho recente disponível." : ""
        case .search:
            guard let request = IOBluetoothDeviceInquiry(delegate: self) else {
                result = "Bluetooth indisponível no Mac."
                return
            }
            inquiry = request
            request.inquiryLength = 10
            result = "Procurando aparelhos visíveis…"
            guard request.start() == kIOReturnSuccess else {
                cancel()
                result = "Confira o Bluetooth e a permissão do aplicativo no Mac."
                return
            }
            timeout = Task { [weak self] in
                try? await Task.sleep(for: .seconds(35))
                guard !Task.isCancelled, let self, self.inquiry != nil else { return }
                self.cancel()
                self.result = "Tempo esgotado. Confira o Bluetooth do Mac."
            }
        }
    }

    nonisolated func deviceInquiryDeviceFound(_ sender: IOBluetoothDeviceInquiry!, device: IOBluetoothDevice!) {
        guard let sender else { return }
        let token = ObjectIdentifier(sender)
        Task { @MainActor [weak self] in
            guard let self, let current = self.inquiry, ObjectIdentifier(current) == token else { return }
            self.show(current.foundDevices())
        }
    }

    nonisolated func deviceInquiryComplete(_ sender: IOBluetoothDeviceInquiry!, error: IOReturn, aborted: Bool) {
        guard let sender else { return }
        let token = ObjectIdentifier(sender)
        Task { @MainActor [weak self] in
            guard let self, let current = self.inquiry, ObjectIdentifier(current) == token else { return }
            self.timeout?.cancel()
            self.show(current.foundDevices())
            self.inquiry = nil
            self.result = error != kIOReturnSuccess || aborted ? "Busca interrompida." :
                self.rows.isEmpty ? "Nenhum aparelho encontrado." : ""
        }
    }
}

// Read the original frames only from the local 5532 gallery. Do not
// re-encode, invent missing frames, or bundle them for distribution.
enum PhoneSequence5532 {
    static func load(emulator: URL) -> [NSImage] {
        let folder = emulator.appendingPathComponent("redux-lab/gallery-5532/09-animacoes")
        var frames: [NSImage] = []
        for index in 0..<23 {
            let name = String(format: "img_phone_main_leftactive_connection_anim_%02d.png", index)
            guard let frame = NSImage(contentsOf: folder.appendingPathComponent(name)),
                  frame.representations.first?.pixelsWide == 129,
                  frame.representations.first?.pixelsHigh == 24 else { return [] }
            frames.append(frame)
        }
        return frames
    }
}

private struct PhoneActivity5532: View {
    let emulator: URL
    @Environment(\.accessibilityReduceMotion) private var reduce
    @State private var frames: [NSImage] = []
    @State private var index = 0

    var body: some View {
        ZStack {
            if frames.indices.contains(index) {
                Image(nsImage: frames[index]).resizable().frame(width: 129, height: 24)
                    .accessibilityHidden(true)
            }
        }
        .frame(width: 129, height: frames.isEmpty ? 0 : 24)
        .task(id: reduce) {
            index = 0
            if frames.isEmpty { frames = PhoneSequence5532.load(emulator: emulator) }
            guard !reduce, !frames.isEmpty else { return }
            // Preview cadence only, independent of the radio's animation clock.
            while !Task.isCancelled {
                do { try await Task.sleep(for: .milliseconds(50)) } catch { return }
                index = (index + 1) % frames.count
            }
        }
    }
}

struct JettaDevices: View {
    let page: DevicePage
    let emulator: URL
    let close: () -> Void
    @StateObject private var directory = DeviceDirectory()
    var body: some View {
        VStack(spacing: 0) {
            HStack {
                Button(action: close) {
                    Image(systemName: "chevron.left").frame(width: 60, height: 46)
                        .border(Color.white.opacity(0.4))
                }.accessibilityLabel("Voltar")
                Spacer()
                Text(page.title).font(.system(size: 30, weight: .medium))
                Spacer()
                Button { directory.load(page) } label: {
                    Image(systemName: "arrow.clockwise").frame(width: 60, height: 46)
                        .border(Color.white.opacity(0.4))
                }.accessibilityLabel("Atualizar")
            }.padding(.horizontal, 16).frame(height: 62)
            Divider().overlay(Color.gray)
            if directory.searching {
                PhoneActivity5532(emulator: emulator).padding(.top, 12)
            }
            ScrollView {
                VStack(spacing: 0) {
                    ForEach(directory.rows.indices, id: \.self) { index in
                        let row = directory.rows[index]
                        HStack {
                            Text(row.name).lineLimit(1)
                            Spacer()
                            Text(row.state).foregroundStyle(.secondary)
                        }.padding(.horizontal, 26).frame(height: 54)
                        Divider()
                    }
                    if !directory.result.isEmpty {
                        Text(directory.result).multilineTextAlignment(.center).padding(28)
                    }
                }
            }
            Text("Bluetooth do Mac · somente consulta").font(.system(size: 17))
                .foregroundColor(.gray).frame(height: 40)
        }
        .buttonStyle(.plain).font(.system(size: 23)).foregroundStyle(.white)
        .frame(width: 800, height: 351).background(Color(white: 0.045))
        .environment(\.colorScheme, .dark)
        .onAppear { directory.load(page) }
        .onDisappear { directory.cancel() }
    }
}
