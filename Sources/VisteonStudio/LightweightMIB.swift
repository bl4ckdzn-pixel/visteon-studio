import SwiftUI
import WebKit
import UniformTypeIdentifiers
import CryptoKit

/// BR10 UI simulator with private local project storage. No QMP, CAN, USB or device handles.
struct LightweightMIB: View {
    let directory: URL
    var standalone = false
    var openQEMU: (() -> Void)? = nil
    @Environment(\.dismiss) private var dismiss
    @State private var browser: WKWebView?
    @State private var message = ""
    @State private var saving = false
    var body: some View {
        VStack(spacing: 0) {
            HStack {
                Text("MIB2 Studio").font(.headline)
                Text("Dados simulados").font(.subheadline).foregroundStyle(.secondary)
                Spacer()
                if !message.isEmpty { Text(message).lineLimit(2).font(.caption) }
                Button("Usar visual no QEMU") { save() }
                    .disabled(browser == nil || saving)
                    .help("Aplica idioma, cor, brilho, abertura e disposição da Home na próxima emulação BR10. As páginas personalizadas ficam salvas no Studio.")
                if standalone {
                    Button("Abrir emulador QEMU") { openQEMU?() }
                } else {
                    Button("Fechar") { dismiss() }.keyboardShortcut(.cancelAction)
                }
            }.padding(12)
            PreviewPanel(directory:directory, browser:$browser, message:$message)
        }
        .frame(width:standalone ? nil : 874, height:standalone ? nil : min(738, max(540, (NSScreen.main?.visibleFrame.height ?? 800) - 100)))
    }
    private func save() {
        guard let browser else { return }
        saving = true
        browser.evaluateJavaScript("typeof sticky === 'string' ? sticky : ''") { value,error in
            saving = false
            guard error == nil, let digits = value as? String, EmulatorEngine.validVisual(digits) else {
                message = "Aguarde a abertura do painel."
                return
            }
            UserDefaults.standard.set(digits,forKey:"mib2.visual")
            message = "Visual salvo para o QEMU."
        }
    }
}

private final class StudioPageStore: NSObject, WKScriptMessageHandler {
    func userContentController(_ controller: WKUserContentController, didReceive message: WKScriptMessage) {
        guard message.frameInfo.isMainFrame, message.name == "studioSave",
              let raw = message.body as? String, raw.utf8.count <= 32000,
              let data = raw.data(using: .utf8),
              let object = try? JSONSerialization.jsonObject(with: data) as? [String:Any],
              let pages = object["pages"] as? [Any], pages.count <= 30,
              let lang = object["lang"] as? Int, (0...2).contains(lang) else { return }
        UserDefaults.standard.set(data, forKey:"mib2.studio.v10")
        UserDefaults.standard.set(lang, forKey:"mib2.language")
    }
}
enum MIB2PreviewFile {
    static let expectedSHA256 = "bf45f72abf64795ea22857178fe9508ff0de9b5d270ae070bf03da809a85c3ba"

    static func page(url: URL, preferences: String, visual: String) throws -> String {
        let data = try Data(contentsOf: url)
        guard SHA256.hash(data:data).map({String(format:"%02x",$0)}).joined() == expectedSHA256 else {
            throw CocoaError(.fileReadCorruptFile)
        }
        return String(decoding:data,as:UTF8.self)
            .replacingOccurrences(of:"STUDIO_OPTIONS_BASE64",with:preferences)
            .replacingOccurrences(of:"let prefs='008610'", with:"let prefs='\(visual)'")
    }
}

private struct PreviewPanel: NSViewRepresentable {
    let directory: URL
    @Binding var browser: WKWebView?
    @Binding var message: String
    @MainActor final class Coordinator: NSObject, WKUIDelegate {
        func webView(_ webView: WKWebView, runOpenPanelWith parameters: WKOpenPanelParameters,
                     initiatedByFrame frame: WKFrameInfo,
                     completionHandler: @escaping @MainActor ([URL]?) -> Void) {
            guard frame.isMainFrame else { completionHandler(nil); return }
            let panel = NSOpenPanel()
            panel.title = "Escolha músicas para a prévia"
            panel.allowedContentTypes = [.audio]
            panel.canChooseDirectories = false
            panel.allowsMultipleSelection = parameters.allowsMultipleSelection
            panel.begin { status in
                completionHandler(status == .OK ? panel.urls : nil)
            }
        }
    }
    func makeCoordinator() -> Coordinator { Coordinator() }
    func makeNSView(context: Context) -> WKWebView {
        let configuration = WKWebViewConfiguration()
        configuration.websiteDataStore = .nonPersistent()
        configuration.userContentController.add(StudioPageStore(), name:"studioSave")
        let prefs=UserDefaults.standard.data(forKey:"mib2.studio.v10")?.base64EncodedString() ?? ""
        let saved=UserDefaults.standard.string(forKey:"mib2.visual") ?? "008610"
        let valid=EmulatorEngine.validVisual(saved) ? saved : "008610"
        let view=WKWebView(frame:.zero,configuration:configuration)
        view.uiDelegate=context.coordinator
        let embedded=Bundle.main.url(forResource:"MIB2-Jetta",withExtension:"html")
        let url = embedded ?? directory.appendingPathComponent("MIB2-Jetta.html")
        do {
            let page = try MIB2PreviewFile.page(url:url,preferences:prefs,visual:valid)
            view.loadHTMLString(page,baseURL:url.deletingLastPathComponent())
            DispatchQueue.main.async { browser=view }
        } catch {
            DispatchQueue.main.async { message="A prévia BR10 está ausente ou incompleta." }
        }
        return view
    }
    func updateNSView(_ nsView:WKWebView,context:Context) {}
    static func dismantleNSView(_ view:WKWebView,coordinator:Coordinator) {
        view.uiDelegate=nil
        view.configuration.userContentController.removeScriptMessageHandler(forName:"studioSave")
        view.stopLoading()
        view.loadHTMLString("",baseURL:nil)
    }
}
