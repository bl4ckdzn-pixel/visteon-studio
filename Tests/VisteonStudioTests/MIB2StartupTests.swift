import XCTest
import AppKit
import WebKit
@testable import VisteonStudio

final class MIB2StartupTests: XCTestCase {
    func testRefusesUnverifiedPreview() throws {
        let file = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        defer { try? FileManager.default.removeItem(at:file) }
        try Data("<html>invalid</html>".utf8).write(to:file)
        XCTAssertThrowsError(try MIB2PreviewFile.page(url:file, preferences:"", visual:"008610"))
    }

    @MainActor
    func testPackagedPreviewWelcomeToGrid() async throws {
        guard ProcessInfo.processInfo.environment["VS_PREVIEW_BOOT"] == "1" else {
            throw XCTSkip("Run with VS_PREVIEW_BOOT=1 after building the macOS bundle")
        }
        let root = URL(fileURLWithPath:#filePath).deletingLastPathComponent()
            .deletingLastPathComponent().deletingLastPathComponent()
        let url = root.appendingPathComponent("dist/Visteon Studio MIB2.app/Contents/Resources/MIB2-Jetta.html")
        let html = try MIB2PreviewFile.page(url:url,preferences:"",visual:"008610")
        _ = NSApplication.shared
        let box = NSRect(x:0, y:0, width:874, height:677)
        let config = WKWebViewConfiguration()
        config.websiteDataStore = .nonPersistent()
        let web = WKWebView(frame:box,configuration:config)
        let window = NSWindow(contentRect:box, styleMask:[.titled],backing:.buffered,defer:false)
        window.isReleasedWhenClosed = false
        window.title = "Teste de abertura MIB2"
        window.contentView = web
        window.orderBack(nil)
        defer { web.stopLoading(); window.close() }
        web.loadHTMLString(html, baseURL:url.deletingLastPathComponent())
        // Observe only. Do not navigate to page 0 or simulate any user input.
        let probe = """
        (() => {
            if(typeof engine==='undefined'||!engine||!document.querySelector('#cover').hidden) return 'loading';
            if(booting && engine.page()===17) return 'welcome';
            if(booting || engine.page()!==0 || view || native || canvas.clientWidth===0) return 'pending';
            let tiles = 0;
            for(const y of [51,245]) for(const x of [109,303,497,691]){
                const c=ctx.getImageData(x,y,1,1).data;
                if(c[0]===120 && c[1]===121 && c[2]===126) tiles++;
            }
            return 'home:'+tiles;
        })()
        """
        let start = ProcessInfo.processInfo.systemUptime
        var welcome:Double?
        var last = ""
        while ProcessInfo.processInfo.systemUptime - start < 15 {
            try await Task.sleep(nanoseconds:125_000_000)
            let value = try await web.evaluateJavaScript(probe) as? String ?? "?"
            let now = ProcessInfo.processInfo.systemUptime - start
            if last != value { print("PREVIEW",value,now); last = value }
            if value == "welcome", welcome == nil { welcome = now }
            if value == "home:8" {
                let began = try XCTUnwrap(welcome)
                XCTAssertLessThan(now-began, 6)
                let nav = try await web.evaluateJavaScript("""
                (() => {
                    const r=canvas.getBoundingClientRect();
                    canvas.dispatchEvent(new MouseEvent('click',{clientX:r.left+r.width*0.37,clientY:r.top+r.height*0.64}));
                    if (view !== 'stateVW' || !document.querySelector('.frontVW')) return false;
                    document.querySelector('[data-do="openHealth"]').click();
                    return view === 'health' && !glass.hidden && document.querySelectorAll('.parts12 button').length === 6 && !!document.querySelector('.zone12')
                })()
                """) as? Bool
                XCTAssertEqual(nav,true)
                return
            }
        }
        XCTFail("Preview did not reach home, last state \(last)")
    }
}
