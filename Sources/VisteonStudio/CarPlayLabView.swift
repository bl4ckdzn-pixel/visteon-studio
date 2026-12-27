import SwiftUI
import AppKit

/// Separates the ARM network test from Apple's simulator and a live iPhone session.
struct CarPlayLabView: View {
    @Environment(\.dismiss) private var dismiss
    let base: URL
    let chooseWindow: () -> Void
    @State private var testing = false
    @State private var error: String?
    @State private var result = ""
    @State private var usb = "Verificando USB…"
    private var lab: URL { base.appendingPathComponent("redux-lab") }
    private var log: URL { lab.appendingPathComponent("wcpd-network-final.log") }
    private var hub: URL? {
        if let app = NSWorkspace.shared.urlForApplication(withBundleIdentifier:"com.apple.dt.Devices") { return app }
        let app = URL(fileURLWithPath:"/Applications/Xcode.app/Contents/Applications/DeviceHub.app")
        return FileManager.default.fileExists(atPath:app.path) ? app : nil
    }
    private func refresh() {
        let output = (try? Data(contentsOf: log)) ?? Data()
        result = Self.summary(String(decoding: output, as: UTF8.self))
    }
    static func summary(_ raw: String) -> String {
        let lines = raw.components(separatedBy: .newlines)
        guard let line = lines.last(where: { $0.hasPrefix("test result:") }),
              let range = line.range(of: #"(\d+) passed; (\d+) failed; (\d+) ignored"#,options:.regularExpression)
        else { return "Sem resultado completo" }
        let ns = line[range].split(separator: " ").compactMap { Int($0) }
        guard ns.count == 3, lines.contains("REDUX_WCPD_RESULT=0"),
              lines.contains(where: { $0.contains("urgent_mark_sets_the_ipv6_traffic_class ... ok") }) else {
            return "Verifique o registro da execução"
        }
        return "\(ns[0]) aprovados · \(ns[1]) falhas · \(ns[2]) ignorados · IPv6 OK"
    }
    private func readUSB() {
        Task {
            let status = await Task.detached(priority:.utility) { () -> String in
                let job = Process(), pipe = Pipe()
                job.executableURL = URL(fileURLWithPath: "/usr/sbin/ioreg")
                job.arguments = ["-p", "IOUSB", "-w0"]
                job.standardOutput = pipe
                do { try job.run() } catch { return "USB indisponível" }
                let text = String(decoding: pipe.fileHandleForReading.readDataToEndOfFile(), as:UTF8.self)
                job.waitUntilExit()
                if job.terminationStatus != 0 { return "USB indisponível" }
                return text.localizedCaseInsensitiveContains("iPhone") ? "iPhone visível no USB do Mac" : "Nenhum iPhone identificado no USB"
            }.value
            usb = status
        }
    }
    private func run() {
        guard !testing else { return }
        testing = true
        error = nil
        let script = lab.appendingPathComponent("run-wcpd.py").path
        Task {
            let ok = await Task.detached(priority:.utility) { () -> Bool in
                let p = Process()
                p.executableURL = URL(fileURLWithPath:"/usr/bin/env")
                p.arguments = ["python3",script]
                var env = ProcessInfo.processInfo.environment
                env["PATH"] = "/Library/Frameworks/Python.framework/Versions/3.12/bin:/opt/homebrew/bin:/usr/local/bin:/usr/bin:/bin:/usr/sbin:/sbin"
                p.environment = env
                p.standardOutput = FileHandle.nullDevice
                p.standardError = FileHandle.nullDevice
                do { try p.run() } catch { return false }
                p.waitUntilExit()
                return p.terminationStatus == 0
            }.value
            testing = false
            refresh()
            if !ok { error = "O teste não terminou com sucesso. Confira o log e os arquivos do laboratório." }
        }
    }
    var body: some View {
        VStack(alignment: .leading, spacing: 11) {
            HStack {
                Label("CarPlay",systemImage:"car.fill").font(.title2.bold())
                Spacer()
                Button("Fechar") { dismiss() }.disabled(testing)
            }
            Label("Sem sessão sem fio com o iPhone",systemImage:"wifi.slash").foregroundStyle(.orange)
            Text("O QEMU 5532 permite testar o serviço de rede. O chip de autenticação Apple e a ligação com o iPhone não estão disponíveis nesta máquina virtual.").fixedSize(horizontal:false, vertical:true)
            Divider()
            Text("Serviço Redux no QEMU").font(.headline)
            if testing {
                ProgressView("Executando a suíte ARM…")
            } else {
                Text(result).monospacedDigit()
            }
            HStack {
                Button("Testar rede") { run() }.disabled(testing)
                Button("Mostrar log") { NSWorkspace.shared.activateFileViewerSelecting([log]) }
                    .disabled(!FileManager.default.fileExists(atPath:log.path))
            }
            if let error { Text(error).foregroundStyle(.red) }
            Divider()
            Text("CarPlay Simulator da Apple").font(.headline)
            Text("Conecte o iPhone por USB e selecione-o no Device Hub. Abra Device → CarPlay Simulator. Para ver a imagem aqui, escolha apenas essa janela no seletor do Mac.").fixedSize(horizontal:false,vertical:true)
            Text(usb).foregroundStyle(.secondary)
            HStack {
                Button("Verificar USB") { readUSB() }
                Button("Abrir Device Hub") {
                    if let hub, !NSWorkspace.shared.open(hub) { error = "Não foi possível abrir o Device Hub." }
                }.disabled(hub == nil)
                Button("Ver janela no Studio") { chooseWindow() }
                    .buttonStyle(.borderedProminent).disabled(hub == nil || testing)
            }
            Group {
                Text("Somente imagem, sem gravação. Os comandos e o áudio ficam no simulador da Apple.")
                    .font(.caption).foregroundStyle(.secondary).fixedSize(horizontal:false,vertical:true)
            }
        }.padding(20).frame(width:565).interactiveDismissDisabled(testing)
            .onAppear { refresh(); readUSB() }
    }
}
