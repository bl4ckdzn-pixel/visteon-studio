import SwiftUI

/// Only used by the dedicated dual-QEMU bench. Every image comes from the
/// ARM renderer. The OEM framebuffer continues to be sampled independently.
@MainActor @Observable
final class VMFPanel {
    enum Page: Int, CaseIterable {
        case sport, status, home, menu, more, vehicle, audio
        var command: String { "page " + String(describing: self) }
    }

    struct Report {
        let power, reverse, exReverse, parking, volume, mute, revision: Int
        let page: Page
        let connected: Bool

        init?(_ line: String) {
            guard let prefix = line.range(of: "VST-VMF23 ") else { return nil }
            let items = line[prefix.upperBound...].split(separator: " ")
            guard items.count == 10, items.last == "END" else { return nil }
            let n = items.dropLast().compactMap { Int($0) }
            guard n.count == 9, (0...1).contains(n[0]), (-1...255).contains(n[1]),
                  (-1...1).contains(n[2]), (-1...1).contains(n[3]), (0...1).contains(n[4]),
                  (-1...255).contains(n[5]), (-1...1).contains(n[6]),
                  let view = Page(rawValue: n[7]), n[8] >= 0 else { return nil }
            connected = n[0] == 1
            power = n[1]; reverse = n[2]; exReverse = n[3]; parking = n[4]
            volume = n[5]; mute = n[6]; page = view; revision = n[8]
        }

        var available: Bool {
            connected && (power == 3 || power == 6) && reverse == 0 && exReverse == 0 && parking == 0 && revision > 0
        }
    }

    // The 5532 FM footer markers also used by the existing ARM vehicle module.
    static func radio(_ data: Data) -> Bool {
        let header = "P6\n800 480\n255\n".utf8
        guard data.count == header.count + 800*480*3, data.starts(with: header) else { return false }
        let samples = [(300,408),(240,408),(224,408),(182,408),(88,408),(48,408),
                       (322,446),(302,446),(206,442),(184,442),(80,448),(50,444),
                       (68,444),(146,408),(312,446),(296,414),(218,414),(200,414)]
        return samples.filter { x,y in
            let i = header.count + (800*y + x)*3
            return data[i] > 210 && data[i+1] > 210 && data[i+2] > 210
        }.count >= 14
    }

    private(set) var report: Report?
    private(set) var image: CGImage?
    private(set) var visiblePage: Page?
    private(set) var ready = false
    private(set) var busy = false
    private(set) var warning: String?
    private(set) var reversing = false
    private var rvc = false
    private var fm: Data?
    private var popupSince: Double?
    private var rvcEnded = false
    private var received = -Double.infinity
    private var radioSeen = -Double.infinity
    private var lastDrawn = -1
    private var task: Task<Void,Never>?
    private var queued: String?
    private var refreshing = false
    private var now: Double { ProcessInfo.processInfo.systemUptime }
    var active: Bool { image != nil || busy }
    private var fresh: Bool { now - received < 2.5 && now - radioSeen < 2.5 }

    func receive(_ line: String) {
        if line.contains("vcar_rvc Page Start") || line.contains("HandleCameraRvc 1") {
            rvc = true
            rvcEnded = false
            hide()
        }
        if line.contains("vcar_rvc Page End") { rvc = false; rvcEnded = true }
        guard let message = Report(line) else { return }
        report = message
        received = now
        if !message.available { hide() }
    }

    func setReverse(_ enabled: Bool) {
        reversing = enabled
        hide()
        // A release is not confirmation that reverse has disengaged.
        received = -Double.infinity
    }

    func hide() {
        task?.cancel()
        task = nil
        ready = false
        busy = false
        image = nil
        visiblePage = nil
        queued = nil
        lastDrawn = -1
    }

    // Closing a native popup often restores the previous pixels with no
    // second ShowPage. Only accept an exact match with this session's radio
    // after the camera reports End or a known transient has disappeared.
    func restoredFM(page: Int?, raw: Data) -> Bool {
        guard let page, [199, 222, 223].contains(page) else {
            if page != 249 { fm = nil }
            popupSince = nil
            return false
        }
        if popupSince == nil { popupSince = now }
        guard !rvc, !reversing, report?.available == true,
              now - received < 2.5, let fm, raw == fm,
              page == 223 ? rvcEnded : now - (popupSince ?? now) > 1.8 else { return false }
        popupSince = nil
        rvcEnded = false
        return true
    }

    func sample(page: Int?, raw: Data, bridge: EmuBridge, root: URL) {
        guard page == 249, !reversing, !rvc, report?.available == true, Self.radio(raw) else {
            hide()
            return
        }
        fm = raw
        radioSeen = now
        guard fresh else { hide(); return }
        ready = true
        if image != nil, !busy, lastDrawn != report?.revision {
            request("capture", bridge: bridge, root: root)
        }
    }

    // Never send touches through a panel to the FM controls underneath it.
    // A tap during a background read waits for that read. Avoid duplicate toggles.
    func tap(x: Int, y: Int, bridge: EmuBridge, root: URL) -> String? {
        guard let page = visiblePage, ready, fresh, !busy || refreshing else { return nil }
        switch Self.input(page: page, x: x, y: y) {
        case .native(let key): return key
        case .panel: request("tap \(x) \(y)", bridge: bridge, root: root)
        case nil: break
        }
        return nil
    }

    func request(_ command: String, bridge: EmuBridge, root: URL) {
        guard ready, fresh, let start = report else { hide(); return }
        if busy {
            if refreshing && command != "capture", queued == nil { queued = command }
            return
        }
        refreshing = command == "capture"
        warning = nil
        busy = true
        task = Task { [weak self] in
            let answer = await bridge.command("panel23 " + command)
            guard let self, !Task.isCancelled else { return }
            if let answer, answer.hasPrefix("TICKET "), let id = Int(answer.dropFirst(7)), id > 0 {
                let path = root.appendingPathComponent("vmf-\(id)")
                let error = path.appendingPathExtension("error").path
                let file = path.appendingPathExtension("ppm").path
                for _ in 0..<480 {
                    guard !Task.isCancelled else { return }
                    guard self.ready, self.fresh else { self.hide(); return }
                    if FileManager.default.fileExists(atPath: error) { break }
                    if let data = FileManager.default.contents(atPath: file),
                       data.count == 1152015, data.starts(with: "P6\n800 480\n255\n".utf8),
                       let frame = EmulatorEngine.decodePPM(data) {
                        self.image = frame
                        self.visiblePage = self.report?.page
                        self.lastDrawn = self.report?.page == start.page ? start.revision : (self.report?.revision ?? -1)
                        self.busy = false
                        if let next = self.queued {
                            self.queued = nil
                            self.request(next, bridge: bridge, root: root)
                        }
                        return
                    }
                    try? await Task.sleep(nanoseconds: 100_000_000)
                }
            }
            self.hide()
            self.warning = "Falha ao receber a imagem ARM. Visor original ativo."
        }
    }

    // Match only the private hit targets in views23.h. A blank tile must
    // neither cause an ARM transport error nor send a tap to the OEM page.
    enum Input: Equatable { case native(String), panel }
    static func input(page visiblePage: Page, x: Int, y: Int) -> Input? {
        guard (0..<800).contains(x), (0..<480).contains(y) else { return nil }
        if visiblePage == .home, y >= 42 { return .panel }
        if visiblePage == .vehicle, x < 320, (100..<380).contains(y) { return .panel }
        guard visiblePage == .menu || visiblePage == .more else { return nil }
        if y >= 420, (350..<450).contains(x) { return .panel }
        if (245..<395).contains(y),
           (visiblePage == .more ? 55..<205 : 235..<385).contains(x) { return .panel }
        if (51..<201).contains(y) {
            if visiblePage == .menu {
                switch x {
                case 55..<205: return .native("RADIO")
                case 235..<385: return .native("MEDIA")
                case 595..<745: return .native("APP")
                default: break
                }
            } else if visiblePage == .more, (415..<565).contains(x) { return .native("SETUP") }
        }
        if visiblePage == .menu, (245..<395).contains(y), (55..<205).contains(x) { return .native("PHONE") }
        return nil
    }
}
