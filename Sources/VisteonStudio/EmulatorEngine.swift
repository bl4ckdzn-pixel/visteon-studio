import SwiftUI
import StudioCore
import Darwin
#if canImport(AppKit)
import AppKit
#endif

/// The QEMU launcher, rootfs builder and touch driver use these basenames to
/// agree on one profile. Use the verified role even when a TAR was renamed.
struct EmulationImage: Hashable, Sendable {
    enum Profile: String, Sendable {
        case original = "5532 original"
        case ui23 = "UI23.1"
        case built = "5532 + UI23"

        var filename: String {
            switch self {
            case .original: return "std_plus_pss-6.5inch_5532_VW_PQ_ROW_LS.tar"
            case .ui23: return "5532-passat-b8-r1-UI23-JETTA-BR10-QEMU-APENAS.tar"
            case .built: return WorkbenchBuilder.suggestedFilename
            }
        }

        var digest: String {
            switch self {
            case .original: return WorkbenchBuilder.stockSHA256
            case .ui23: return WorkbenchBuilder.ui23SHA256
            case .built: return WorkbenchBuilder.outputSHA256
            }
        }
    }

    let profile: Profile
    let url: URL

    static func available(original: URL?, ui23: URL?, built: URL?) -> [EmulationImage] {
        [original.map { Self(profile: .original, url: $0) },
         ui23.map { Self(profile: .ui23, url: $0) },
         built.map { Self(profile: .built, url: $0) }].compactMap { $0 }
    }

    static func preferred(_ images: [Self], requested: URL?) -> Self? {
        images.first { $0.url == requested } ?? images.last
    }

    /// Clone first, then hash the actual bytes that will reach QEMU. The stable
    /// cache path prevents the launcher from creating a new rootfs on every run.
    func snapshot(in root: URL = URL.cachesDirectory.appendingPathComponent("Visteon Studio/Emulador")) async throws -> URL {
        try Task.checkCancellation()
        let fm = FileManager.default
        let source = url.resolvingSymlinksInPath()
        let info = try source.resourceValues(forKeys: [.isRegularFileKey, .fileSizeKey])
        guard source.isFileURL, info.isRegularFile == true, let size = info.fileSize, size > 0, size < 300 * 1024 * 1024 else {
            throw StudioError.invalidArchive("Selecione novamente o TAR de \(profile.rawValue).")
        }
        let directory = root.appendingPathComponent(profile.digest)
        try fm.createDirectory(at: directory, withIntermediateDirectories: true, attributes: [.posixPermissions: 0o700])
        let file = directory.appendingPathComponent(profile.filename)
        let temporary = directory.appendingPathComponent(UUID().uuidString)
        try fm.copyItem(at: source, to: temporary)
        defer { try? fm.removeItem(at: temporary) }
        try fm.setAttributes([.posixPermissions: 0o600], ofItemAtPath: temporary.path)
        guard sha256Hex(try Data(contentsOf: temporary, options: .mappedIfSafe)) == profile.digest else {
            throw StudioError.integrity("O TAR de \(profile.rawValue) mudou. Importe o arquivo novamente antes de iniciar.")
        }
        try Task.checkCancellation()
        if source == file.resolvingSymlinksInPath() { return source }
        guard rename(temporary.path, file.path) == 0 else {
            throw POSIXError(POSIXErrorCode(rawValue: errno) ?? .EIO)
        }
        return file
    }
}

/// Drives the REAL firmware emulator (dmaniaa/rcd330-fw QEMU fork) from the app.
/// It launches `tools/run_rcd330.sh` headless with a QMP socket, grabs the live
/// 800×480 framebuffer and injects touch, faceplate buttons and the TUNE knob —
/// all over QMP (touch) and the RH850 VIP control port (buttons/knob). This runs
/// the actual firmware binaries; it is emulation, not the SwiftUI simulation. It
/// performs no anti-theft/SAFE bypass: it shows whatever screen the firmware
/// renders.
@MainActor @Observable
final class EmulatorEngine {
    // MARK: Paths (Arquivos) — durable copies bundled under the project's emulator/.
    static let projectRoot: String = {
        let files = FileManager.default
        let adjacent = Bundle.main.bundleURL.deletingLastPathComponent().deletingLastPathComponent()
        let candidates = [adjacent, URL(fileURLWithPath: files.currentDirectoryPath),
                          files.homeDirectoryForCurrentUser.appendingPathComponent("Documents/CODE/visteon-studio")]
        return (candidates.first { files.isReadableFile(atPath: $0.appendingPathComponent("tools/emu_daemon.py").path) } ?? adjacent).path
    }()
    var forkDir = EmulatorEngine.projectRoot + "/emulator/rcd330-fw"
    var firmwareTar = EmulatorEngine.projectRoot + "/emulator/firmware/std_plus_pss-6.5inch_5532_VW_PQ_ROW_LS.tar"
    /// Optional VIP (RH850) firmware override; empty = the firmware's own vipImage.bin.
    var vipImage = ""
    /// Optional original guest root filesystem; supplied by the owner.
    var baseRootfs = ""
    /// Optional disk images. The guest receives private copies, never host disks.
    var usbImage = ""
    var sdImage = ""
    /// Optional external coding JSON; empty = build one from the Coding fields below.
    var codingFileOverride = ""
    var daemon = EmulatorEngine.projectRoot + "/tools/emu_daemon.py"
    var brewPath = "/opt/homebrew/bin"

    // MARK: Coding
    var platform = "PQ"            // PQ | MQB
    var brand = "VW"               // VW | Skoda | SEAT | Audi
    var canSpeed = "HS"            // HS | LS
    // Only the virtual Jetta ARM profile defaults to front/rear OPS without RVC.
    // Always keep an explicit coding override and other vehicles intact.
    private var customCodingHex: String?
    private var jettaSensors: Bool {
        arm23 && platform == "PQ" && brand == "VW" && codingFileOverride.isEmpty && codingHex == "0E000400040013"
    }
    var codingHex: String {
        get { customCodingHex ?? (arm23 && platform == "PQ" && brand == "VW" ? "0E000400040013" : "0E000440040013") }
        set { customCodingHex = newValue }
    }

    // MARK: Vídeo
    var refreshSeconds = StudioEdition.startsInMIB ? 0.55 : 1.2       // live-frame interval (lower = more fps)
    var fillScreen = false         // false = fit (letterbox), true = fill

    // MARK: Antifurto (SÓ emulador)
    /// Factory "not armed" SAFE state in the emulator — the VIP's built-in
    /// SAFECODE 0 (assembly-line unlock). Emulator only; no firmware patch, no
    /// physical unit touched. Lets you test the menus without a SAFE code.
    var skipSafe = true
    private var safeTicks = 0

    // MARK: Controles — faceplate buttons the VIP accepts
    static let buttons = ["RADIO", "MEDIA", "PHONE", "APP", "SETUP", "VOICE", "MUTE", "EJECT", "TUNE_OK", "POWER"]

    private var ppmOut = ""
    private(set) var logFile: URL?
    private var refreshing = false
    private(set) var stopping = false
    // Older B8 and MIB2 sessions can still be open on 4444 and 4479.
    var vipPort = 4483

    private(set) var running = false
    private var oemFrame: CGImage?
    private(set) var panel23 = VMFPanel()
    private(set) var dataReport: VehicleDataReport?
    private(set) var parkingPreset = 0
    var frame: CGImage? { panel23.image ?? oemFrame }
    var arm23: Bool {
        let name = URL(fileURLWithPath: firmwareTar).lastPathComponent
        return name.hasPrefix("5532-ARM23-") && name.hasSuffix("-QEMU-APENAS.tar")
    }
    var vmf23: Bool {
        let name = URL(fileURLWithPath: firmwareTar).lastPathComponent
        return name.hasPrefix("5532-VMF-UI23-") && name.hasSuffix("-QEMU-APENAS.tar")
    }
    private(set) var guestUIVisible = false
    private(set) var currentPage: Int?
    private(set) var bootStarted: Date?
    private(set) var bootStage = "Preparando o ambiente…"
    private(set) var vehiclePanelOpen = false
    private(set) var b8Page: Int?
    nonisolated static func validVisual(_ s:String) -> Bool {
        s.utf8.count == 6 && s.range(of: #"^[0-9][01][0-9][0-6][01][0-2]$"#,options:.regularExpression) != nil
    }
    nonisolated static func validDiscoverPanels(_ value: String) -> Bool {
        let bytes = Array(value.utf8)
        return (4...20).contains(bytes.count) && bytes[1] != bytes[2] &&
            value.range(of: #"\A[0-3][0-6]{3}[A-Z0-9_-]{0,16}\z"#, options: .regularExpression) != nil
    }
    private var hmiBegan: Date?
    private var audioBootPending = 0
    private var lastRadioTry: Date?
    private var b8MenuPending = false
    // UI17 unpacks its graphics asynchronously. A stationary FM screen can
    // stop swapping buffers before the guest has had a chance to bind them.
    struct RadioRefresh {
        private var since: TimeInterval?
        private var attempts = 0
        private let deadlines: [TimeInterval] = [8, 20, 40, 65, 95, 130]
        mutating func step(now: TimeInterval, page: Int?, pending: Bool, ready: Bool) -> Int? {
            guard pending, !ready, page == 249 else { since = nil; return nil }
            guard let since else { self.since = now; return nil }
            guard attempts < deadlines.count, now - since >= deadlines[attempts] else { return nil }
            attempts += 1
            return attempts.isMultiple(of: 2) ? -1 : 1
        }
    }
    private var radioRefresh = RadioRefresh()
    private var b8SoundRequested: Date?
    private var b8IsRadio = false
    // BR10 presents the FM screen briefly during a native transition. Wait
    // for a stable badge and keep the request alive until the guest confirms.
    struct MenuReturn {
        enum Action { case tapBadge, radio, cancel }
        private var visibleSince: TimeInterval?
        private var sentAt: TimeInterval?
        private var attempts = 0
        mutating func observe(_ now: TimeInterval, badge: Bool, page: Int?) -> Action? {
            if !badge { visibleSince = nil }
            if let sentAt {
                guard now - sentAt >= 3.6 else { return nil }
                if attempts >= 2 { return .cancel }
                if !badge && page == 250 {
                    self.sentAt = nil
                    return .radio
                }
                guard badge else { return .cancel }
                self.sentAt = nil
                visibleSince = now
            }
            guard badge else { return nil }
            guard let visibleSince else { self.visibleSince = now; return nil }
            guard now - visibleSince >= 1.15 else { return nil }
            self.sentAt = now
            attempts += 1
            return .tapBadge
        }
    }
    // The guest reports PAGE 0 before drawing the splash. While the radio
    // is idle it may never swap buffers again. Only the BR10 first launch
    // may request a redraw, and only until the first real home grid arrives.
    struct WelcomeTransition {
        enum Action: Equatable { case wait, redrawHome, ready, manual }
        private var deadline: TimeInterval
        private var retries = 0
        init(now: TimeInterval) { deadline = now + 2.8 }
        mutating func observe(now: TimeInterval, grid: Bool) -> Action {
            if grid { return .ready }
            guard now >= deadline else { return .wait }
            guard retries < 2 else { return .manual }
            retries += 1
            deadline = now + 2
            return .redrawHome
        }
    }
    private var welcome: WelcomeTransition?
    private var menuReturn = MenuReturn()
    private var br10: Bool { firmwareTar.hasSuffix("-BR10-QEMU-APENAS.tar") }
    var b8Selected: Bool { URL(fileURLWithPath: firmwareTar).lastPathComponent.hasPrefix("5532-passat-b8-") }

    private var supportsVisualOptions: Bool {
        ["BR6","BR7","BR8","BR9","BR10"].contains { firmwareTar.hasSuffix("-\($0)-QEMU-APENAS.tar") }
    }

    @ObservationIgnored lazy var jettaPlayback = JettaPlayback()
    var devicePage: DevicePage?
    private(set) var pickerOpen = false
    private(set) var homeAudioSlot = 0
    private(set) var discoverGestures = true
    private(set) var discoverBar = true
    private(set) var discoverFeedback = true
    // Volatile and opt-in. The simulated values only go to the QEMU test guest.
    var demoTires = false
    @ObservationIgnored private var lastMediaRecord = Data()
    @ObservationIgnored private var lastMediaSent: TimeInterval = 0
    @ObservationIgnored private var mediaPipe: Pipe?
    var jetta23: Bool { firmwareTar.hasSuffix("UI23-JETTA-BR10-QEMU-APENAS.tar") }
    var jetta22: Bool { jetta23 || firmwareTar.hasSuffix("UI22-JETTA-BR10-QEMU-APENAS.tar") }
    var jetta21: Bool { jetta22 || firmwareTar.hasSuffix("UI21-JETTA-BR10-QEMU-APENAS.tar") }
    var jetta20: Bool { jetta21 || firmwareTar.hasSuffix("UI20-JETTA-BR10-QEMU-APENAS.tar") }
    var jetta19: Bool { jetta20 || firmwareTar.hasSuffix("UI19-JETTA-BR10-QEMU-APENAS.tar") }
    var delayedAtlas: Bool { jetta19 || firmwareTar.hasSuffix("UI18-JETTA-BR10-QEMU-APENAS.tar") || firmwareTar.hasSuffix("UI17-JETTA-BR10-QEMU-APENAS.tar") }
    var jetta16: Bool { delayedAtlas || firmwareTar.hasSuffix("UI16-JETTA-BR10-QEMU-APENAS.tar") }
    static let jettaKeys = ["RADIO","MEDIA","PHONE","APP","SETUP","MENU","SOUND","POWER","PT"]
    private static let climateKeys = [
        "CLIMATE":20, "FACE":60, "FEET":80, "GLASS":100,
        "RECIRC":140, "AUTO":160, "AC":180, "HVAC_POWER":220, "REAR_DEFOG":240,
        "HEAT_LEFT":255, "HEAT_RIGHT":305, "FAN_DOWN":275, "FAN_UP":330,
        "SYNC":380, "LEFT_DOWN":405, "LEFT_UP":465, "RIGHT_DOWN":500, "RIGHT_UP":540
    ]
    private func jettaKey(_ key: String) {
        guard vehiclePanelOpen, welcome == nil else { return }
        // The faceplate uses a reserved input row. Normal glass touches start at y = 8.
        if jetta23, let x = Self.climateKeys[key] {
            forwardInput("tap \(x) 2")
            return
        }
        if jetta23 && key == "HOME" { forwardInput("tap 565 2"); return }
        guard let i = Self.jettaKeys.firstIndex(of:key) else { return }
        forwardInput("tap \(40 + i*80) 2")
    }

    func showB8Menu() {
        guard b8Selected, running, guestUIVisible else { return }
        b8SoundRequested = nil
        if vehiclePanelOpen {
            if jetta16 { jettaKey("MENU"); return }
            if b8Page != 0 { tap(x: 62, y: 432) }
        } else if br10 {
            menuReturn = MenuReturn()
            b8MenuPending = true
            if !b8IsRadio { button("RADIO") }
        } else if b8IsRadio {
            tap(x: 512, y: 443)
        } else {
            b8MenuPending = true
            button("RADIO")
        }
    }
    private(set) var languageProgress = false
    // This shortcut is only valid on the known 5532 guest and the home grid.
    // Stop if the guest changes pages, the user stops it, or a new run begins.
    @discardableResult
    func selectBrazilianPortuguese() async -> Bool {
        guard b8Selected, b8Page == 0, running, !languageProgress, let session = logFile else { return false }
        if jetta16 { jettaKey("PT"); return true }
        languageProgress = true
        defer { languageProgress = false }
        func valid() -> Bool { running && !Task.isCancelled && session == logFile }
        func settled(_ target:Int, home:Bool = false) async -> Bool {
            let limit = Date().addingTimeInterval(18)
            func ready() -> Bool {
                if home { return b8Page == 0 && vehiclePanelOpen }
                return currentPage == target && !vehiclePanelOpen
            }
            while valid() && Date() < limit {
                if ready() {
                    try? await Task.sleep(nanoseconds: 1_800_000_000)
                    if valid() && ready() { return true }
                }
                try? await Task.sleep(nanoseconds: 200_000_000)
            }
            return false
        }
        if firmwareTar.hasSuffix("BR5-QEMU-APENAS.tar") || supportsVisualOptions {
            tap(x:746,y:451)
            let deadline=Date().addingTimeInterval(9)
            while valid() && b8Page != 9 && Date() < deadline {
                try? await Task.sleep(nanoseconds: 180_000_000)
            }
            guard valid(), b8Page == 9 else { return false }
            try? await Task.sleep(nanoseconds: 600_000_000)
            guard valid(), b8Page == 9 else { return false }
        }
        tap(x:701,y:322)
        guard await settled(238) else { return false }
        tap(x:330,y:235)
        guard await settled(237) else { return false }
        tap(x:330,y:302)
        try? await Task.sleep(nanoseconds: 4_500_000_000)
        guard valid() else { return false }
        showB8Menu()
        // With a busy RH850 the language service may hold the faceplate
        // key lock longer than the first RADIO press. Retry only the pending
        // transition from the two known language pages, never a blind touch.
        for _ in 0..<2 {
            for _ in 0..<36 {
                guard valid() else { return false }
                if vehiclePanelOpen && b8Page == 0 { return await settled(0,home:true) }
                try? await Task.sleep(nanoseconds: 250_000_000)
            }
            guard valid() else { return false }
            if b8MenuPending && !vehiclePanelOpen && (currentPage == 237 || currentPage == 238) {
                button("RADIO")
            }
        }
        return await settled(0,home:true)
    }
    private var pageLogOffset: UInt64 = 0
    private var pageLogRemainder = Data()
    private(set) var log = "Parado."
    private(set) var inputWarning: String?
    private var proc: Process?
    private var pollTask: Task<Void, Never>?
    private var bridge: EmuBridge?
    // macOS can suspend the runner at the Documents permission dialog.
    // Don't start the command timeout until QEMU creates its private socket.
    private struct PendingBridge {
        let socket: String
        let connect: () throws -> EmuBridge
    }
    private var pendingBridge: PendingBridge?

    private func env() -> [String: String] {
        var e = ProcessInfo.processInfo.environment
        e["PATH"] = brewPath + ":" + (e["PATH"] ?? "/usr/bin:/bin")
        e["QEMU_VIP_PORT"] = String(vipPort)
        if jetta20 && demoTires { e["VST_TIRE_PSI"] = "32,33,31,32" }
        if supportsVisualOptions {
            let saved = UserDefaults.standard.string(forKey:"mib2.visual") ?? "008600"
            let value = e["VS_B8"] == "1" ? "008600" : saved
            e["VST_LANG"] = e["VS_B8"] == "1" ? "0" : String(min(2,max(0,UserDefaults.standard.integer(forKey:"mib2.language"))))
            let unitsKey = jetta23 ? "mib2.discoverUnits" : "mib2.units"
            let defaults = jetta23 ? 1 : 0
            let flags = UserDefaults.standard.object(forKey:unitsKey) as? Int ?? defaults
            e["VST_UNITS"] = String(e["VS_B8"] == "1" ? defaults : flags & 7)
            if jetta19 {
                let tone = UserDefaults.standard.object(forKey:"mib2.theme") as? Int ?? -1
                e["VST_THEME"] = String(e["VS_B8"] == "1" ? -1 : min(23,max(-2,tone)))
            }
            e["VST_VISUAL"] = Self.validVisual(value) ? value : "008600"
            if jetta23, e["VS_B8"] != "1",
               let prefs = UserDefaults.standard.string(forKey:"mib2.discoverPanels"),
               Self.validDiscoverPanels(prefs) {
                e["VST_PERSONAL"] = prefs
            }
        }
        return e
    }

    /// Writes the Coding fields to a temp JSON and returns its path (or the override).
    private func resolveCodingFile() throws -> String {
        if !codingFileOverride.isEmpty { return codingFileOverride }
        let path = NSTemporaryDirectory() + "vs_emu_coding.json"
        let json = """
        {"platform":"\(platform)","brand":"\(brand)","can_speed":"\(canSpeed)","coding_hex":"\(codingHex)"}
        """
        if (try? String(contentsOfFile: path, encoding: .utf8)) != json {
            try json.write(toFile: path, atomically: true, encoding: .utf8)
        }
        return path
    }

    /// Launch QEMU with a dedicated short socket path and a real on-disk log.
    /// Never give a verbose VM a pipe whose reader is not actively draining it.
    func start() { startSession(isRecovery: false) }

    private var bootRetried = false
    private var restartOnExit = false
    private var darkSince: Date?
    private var wakeAttempted = false
    private var lastVisitToDarkScreen: Date?
    private var seenReady = false

    // Only the virtual BR10 runner can be retried. Never restart an interactive
    // session or send a key to a page with visible content.
    nonisolated static func startupAction(darkSeconds: Double, page: Int?, ready: Bool,
                                         woke: Bool, retried: Bool, sinceStart: Double) -> String? {
        if page == 38 && ready && !woke && darkSeconds >= 10 { return "wake" }
        if !retried && sinceStart >= 120 && darkSeconds >= 40 { return "restart" }
        return nil
    }

    private func startSession(isRecovery: Bool) {
        guard !running, proc == nil else { return }
        bootRetried = isRecovery
        restartOnExit = false
        darkSince = nil
        wakeAttempted = false
        seenReady = false
        lastVisitToDarkScreen = nil
        oemFrame = nil
        panel23 = VMFPanel()
        dataReport = nil
        parkingPreset = 0
        guestUIVisible = false
        radioRefresh = RadioRefresh()
        bootStarted = Date()
        bootStage = "Preparando os arquivos da emulação…"
        devicePage = nil
        vehiclePanelOpen = false
        currentPage = nil
        welcome = nil
        b8Page = nil
        hmiBegan = nil
        audioBootPending = 0
        lastRadioTry = nil
        menuReturn = MenuReturn()
        b8MenuPending = b8Selected && !jetta20
        b8IsRadio = false
        b8SoundRequested = nil
        pageLogOffset = 0
        pageLogRemainder = Data()
        inputWarning = nil
        stopping = false
        refreshing = false
        do {
            let fm = FileManager.default
            let runner = URL(fileURLWithPath: forkDir).appendingPathComponent("tools/run_rcd330.sh").path
            for path in [runner, firmwareTar, daemon] + (vipImage.isEmpty ? [] : [vipImage]) {
                guard fm.isReadableFile(atPath: path) else {
                    throw NSError(domain: "VisteonEmulator", code: 1, userInfo: [NSLocalizedDescriptionKey: "Arquivo indisponível: \(path)"])
                }
            }
            if !baseRootfs.isEmpty {
                let qt = URL(fileURLWithPath: baseRootfs).appendingPathComponent("usr/local/qte4.7.4/lib/libQtCore.so.4.7.4").path
                guard fm.isReadableFile(atPath: qt) else {
                    throw NSError(domain: "VisteonEmulator", code: 4, userInfo: [NSLocalizedDescriptionKey: "Rootfs original incompleto: libQtCore.so.4.7.4 não encontrada."])
                }
            }
            let coding = try resolveCodingFile()
            guard fm.isReadableFile(atPath: coding) else {
                throw NSError(domain: "VisteonEmulator", code: 2, userInfo: [NSLocalizedDescriptionKey: "Coding indisponível: \(coding)"])
            }
            // macOS AF_UNIX paths are limited to 104 bytes.
            let session = URL(fileURLWithPath: "/tmp/vs-emu-\(UUID().uuidString)", isDirectory: true)
            try fm.createDirectory(at: session, withIntermediateDirectories: false, attributes: [.posixPermissions: 0o700])
            let qmpSock = session.appendingPathComponent("qmp.sock").path
            ppmOut = session.appendingPathComponent("frame.ppm").path
            let destination = session.appendingPathComponent("boot.log")
            let daemonLog = session.appendingPathComponent("bridge.log")
            guard fm.createFile(atPath: destination.path, contents: nil),
                  fm.createFile(atPath: daemonLog.path, contents: nil) else {
                throw NSError(domain: "VisteonEmulator", code: 3, userInfo: [NSLocalizedDescriptionKey: "Não foi possível criar os logs."])
            }
            logFile = destination
            var args = [runner, "--fw", firmwareTar, "--coding-file", coding, "--headless", "--qmp", qmpSock]
            if vmf23 { args += ["--cmd-sock", session.appendingPathComponent("vmf.sock").path] }
            if !vipImage.isEmpty { args += ["--vip-image", vipImage] }
            if !baseRootfs.isEmpty { args += ["--base-rootfs", baseRootfs] }
            for (flag, source, name) in [("--usb", usbImage, "usb.img"), ("--sd", sdImage, "sd.img")] where !source.isEmpty {
                let src = URL(fileURLWithPath: source)
                let values = try src.resourceValues(forKeys: [.isRegularFileKey, .fileSizeKey])
                guard values.isRegularFile == true, let size = values.fileSize, size >= 512 else {
                    throw NSError(domain: "VisteonEmulator", code: 5, userInfo: [NSLocalizedDescriptionKey: "Imagem virtual inválida: \(source)"])
                }
                let copy = session.appendingPathComponent(name)
                try fm.copyItem(at: src, to: copy)
                args += [flag, copy.path]
            }
            let p = Process()
            p.executableURL = URL(fileURLWithPath: "/bin/bash")
            p.currentDirectoryURL = URL(fileURLWithPath: forkDir)
            p.environment = env()
            p.arguments = args
            if jetta22 {
                let pipe = Pipe()
                let fd = pipe.fileHandleForWriting.fileDescriptor
                _ = fcntl(fd, F_SETNOSIGPIPE, 1)
                _ = fcntl(fd, F_SETFL, O_NONBLOCK)
                mediaPipe = pipe
                p.standardInput = pipe
            } else {
                p.standardInput = FileHandle.nullDevice
            }
            let output = try FileHandle(forWritingTo: destination)
            defer { try? output.close() }
            p.standardOutput = output
            p.standardError = output
            p.terminationHandler = { [weak self] finished in
                let status = finished.terminationStatus
                Task { @MainActor [weak self] in
                    guard let self, self.proc === finished else { return }
                    let wasStopping = self.stopping
                    let retry = self.restartOnExit && !wasStopping
                    self.restartOnExit = false
                    self.finishSession()
                    self.proc = nil
                    self.stopping = false
                    if retry {
                        self.startSession(isRecovery: true)
                        if self.running { self.bootStage = "Reiniciando a central virtual (2 de 2)…" }
                        return
                    }
                    self.log = wasStopping ? "Parado." : "QEMU encerrou (código \(status)). Consulte o log."
                }
            }
            try p.run()
            proc = p
            running = true
            safeTicks = 0
            log = "Subindo QEMU; acompanhe o log durante o boot."
            let script = daemon, port = vipPort
            let environment = env().merging(["VS_EMU_PANEL23": vmf23 ? "1" : (arm23 ? "guest" : "0")]) { _, value in value }
            pendingBridge = PendingBridge(socket:qmpSock) {
                try EmuBridge(python: "/usr/bin/env", env: environment,
                              daemon: script, qmpSock: qmpSock,
                              vipTarget: "127.0.0.1:\(port)", logURL: daemonLog)
            }
            startPolling()
        } catch {
            if let proc, proc.isRunning { proc.terminate() }
            finishSession()
            log = "Falha ao iniciar: \(error.localizedDescription)"
        }
    }

    private func finishSession() {
        panel23.hide()
        try? mediaPipe?.fileHandleForWriting.close()
        mediaPipe = nil
        pickerOpen = false
        homeAudioSlot = 0
        discoverGestures = true
        discoverBar = true
        discoverFeedback = true
        lastMediaRecord = Data()
        lastMediaSent = 0
        devicePage = nil
        if jetta16 { jettaPlayback.stop() }
        pollTask?.cancel()
        pollTask = nil
        pendingBridge = nil
        let b = bridge
        bridge = nil
        Task.detached { await b?.stop() }
        running = false
        vehiclePanelOpen = false
        welcome = nil
        b8Page = nil
        bootStarted = nil
        refreshing = false
    }

    func stop() {
        restartOnExit = false
        guard running || proc != nil else { return }
        stopping = true
        finishSession()
        // The runner's EXIT trap terminates its own ARM and RH850 children.
        // Never use pkill to stop unrelated emulators.
        if let proc, proc.isRunning { proc.terminate() }
        oemFrame = nil
        guestUIVisible = false
        currentPage = nil
        log = "Encerrando QEMU…"
    }

    private func startPolling() {
        pollTask?.cancel()
        pollTask = Task { [weak self] in
            while let self, self.running, !Task.isCancelled {
                await self.refresh()
                if Task.isCancelled { break }
                // Avoid unnecessary frame transfers until the 5532 HMI is ready.
                let s = !self.guestUIVisible && self.currentPage == nil ? max(1.25,self.refreshSeconds) : self.refreshSeconds
                // Sample only the visible ARM instruments at high frequency.
                // The guest generates the values, pointers and dial artwork.
                let interval = self.jetta21 && self.b8Page == 3 ? 0.032 :
                    self.jetta23 && (self.b8Page == 49 || self.b8Page == 18) ? 0.065 :
                    self.jetta22 && self.b8Page == 25 ? 0.14 : max(0.3, s)
                try? await Task.sleep(nanoseconds: UInt64(interval * 1_000_000_000))
            }
        }
    }

    /// Grab a frame via the daemon; no concurrent grabs or stale session updates.
    func refresh() async {
        guard running, !restartOnExit, !refreshing else { return }
        if let pending = pendingBridge {
            guard FileManager.default.fileExists(atPath: pending.socket) else {
                if let start = bootStarted, Date().timeIntervalSince(start) >= 8 {
                    bootStage = "Aguardando o QEMU. Se o Mac pedir acesso a Documentos, confira o aviso."
                    log = bootStage
                }
                return
            }
            pendingBridge = nil
            do {
                bridge = try pending.connect()
                bootStage = "Inicializando o QEMU…"
            } catch {
                stop()
                log = "Falha ao iniciar a ponte do emulador: \(error.localizedDescription)"
                return
            }
        }
        guard let active = bridge else { return }
        refreshing = true
        defer { if bridge === active { refreshing = false } }
        let path = ppmOut
        if !jetta20, skipSafe, safeTicks < 60 {
            safeTicks += 1
            _ = await active.command("safe 0")
            guard running, bridge === active, !Task.isCancelled else { return }
        }
        let reply = await active.command("shot \(path)")
        guard running, bridge === active, !Task.isCancelled else { return }
        if vmf23 && reply != "OK" { panel23.hide() }
        let previousPage = currentPage
        updatePageFromLog()
        if let mediaPipe, vehiclePanelOpen, jetta22, b8Page == 25 || (jetta23 && b8Page == 16) {
            // The emulated UART is slower than QMP. Give state changes priority
            // and avoid queueing duplicate timestamps when paused.
            let now = ProcessInfo.processInfo.systemUptime
            let packet = jettaPlayback.record22
            if lastMediaRecord.prefix(2) != packet.prefix(2) ||
                lastMediaRecord.suffix(15) != packet.suffix(15) ||
                (packet != lastMediaRecord && now-lastMediaSent >= 0.45) || now-lastMediaSent >= 3 {
                do {
                    try mediaPipe.fileHandleForWriting.write(contentsOf:packet)
                    lastMediaRecord = packet
                    lastMediaSent = now
                } catch { /* Retry with the latest position at the next poll. */ }
            }
        }
        if !jetta20 && b8Selected && b8MenuPending && (currentPage == nil || (wakeAttempted && currentPage == 38 && !guestUIVisible)) && !vehiclePanelOpen,
           let began = hmiBegan, audioBootPending < 2 {
            let now = Date()
            let delay = now.timeIntervalSince(began)
            if delay > 14 && (lastRadioTry.map { now.timeIntervalSince($0) > 18 } ?? true) {
                audioBootPending += 1
                lastRadioTry = now
                bootStage = "Retomando o rádio virtual…"
                button("RADIO")
            }
        }
        if reply == "OK", let raw = FileManager.default.contents(atPath: path),
           let img = Self.decodePPM(raw) {
            oemFrame = img
            if vmf23, let root = logFile?.deletingLastPathComponent() {
                if panel23.restoredFM(page: currentPage, raw: raw) { currentPage = 249 }
                panel23.sample(page: currentPage, raw: raw, bridge: active, root: root)
            }
            if !guestUIVisible && (!jetta20 || vehiclePanelOpen) && Self.hasLitPixels(raw) { guestUIVisible = true }
            if jetta20, !guestUIVisible, let start = bootStarted, Date().timeIntervalSince(start) > 90 {
                bootStage = "Sem imagem da bancada ARM. Confira a inicialização em Ver log."
            }
            if !jetta20, !guestUIVisible, b8MenuPending, !vehiclePanelOpen,
               firmwareTar.hasSuffix("-BR10-QEMU-APENAS.tar"), let start = bootStarted {
                let now = Date()
                if darkSince == nil { darkSince = now }
                if currentPage == 38 {
                    if lastVisitToDarkScreen == nil { lastVisitToDarkScreen = now }
                } else { lastVisitToDarkScreen = nil }
                let age = now.timeIntervalSince(start)
                let interval = now.timeIntervalSince(lastVisitToDarkScreen ?? darkSince ?? now)
                switch Self.startupAction(darkSeconds: interval, page: currentPage, ready: seenReady,
                                           woke: wakeAttempted, retried: bootRetried, sinceStart: age) {
                case "wake":
                    wakeAttempted = true
                    audioBootPending = 0
                    lastRadioTry = now
                    bootStage = "Ligando o visor virtual…"
                    button("POWER")
                case "restart":
                    if let proc, proc.isRunning {
                        restartOnExit = true
                        bootStage = "O visor não abriu. Reiniciando apenas o QEMU…"
                        proc.terminate()
                        return
                    }
                default:
                    if bootRetried && age > 120 { bootStage = "Sem imagem. Consulte o log do emulador." }
                }
            }
            // The FM settings back action restores the radio without ShowPage.
            // Ignore the first transitional frame and require the guest's own button.
            if previousPage == 250, currentPage == 250, !vehiclePanelOpen,
               firmwareTar.contains("performance-nativa"), Self.hasRadioBadge(raw) {
                currentPage = 249
            }
            if b8Selected {
                if br10 && vehiclePanelOpen && welcome != nil {
                    let action = welcome?.observe(now: ProcessInfo.processInfo.systemUptime,
                                                  grid: Self.hasHomeGrid(raw))
                    switch action {
                    case .ready:
                        welcome = nil
                        b8Page = 0
                    case .redrawHome:
                        redrawWelcome()
                    case .manual:
                        inputWarning = "A abertura demorou. Pressione MENU para tentar novamente."
                    default: break
                    }
                }
                // ShowPage can arrive one frame before the pixels. A stale FM
                // badge must not overwrite a newly announced native page.
                let radioCandidate = b8MenuPending || currentPage == 249 || currentPage == 232 || currentPage == nil ||
                    (currentPage == 250 && previousPage == 250)
                b8IsRadio = !vehiclePanelOpen && radioCandidate && Self.hasRadioBadge(raw)
                if delayedAtlas,
                   let step = radioRefresh.step(now: ProcessInfo.processInfo.systemUptime,
                       page: currentPage, pending: b8MenuPending && guestUIVisible && !vehiclePanelOpen && !b8IsRadio,
                       ready: seenReady) {
                    knob(step)
                }
                if br10 && b8MenuPending && !vehiclePanelOpen {
                    switch menuReturn.observe(ProcessInfo.processInfo.systemUptime, badge:b8IsRadio, page:currentPage) {
                    case .tapBadge:
                        currentPage = 249
                        forwardInput("tap 512 443")
                    case .radio:
                        forwardInput("btn RADIO")
                    case .cancel:
                        b8MenuPending = false
                        inputWarning = "O menu não abriu. Tente Menu novamente."
                    case nil: break
                    }
                } else if b8IsRadio {
                    currentPage = 249
                    if b8MenuPending {
                        b8MenuPending = false
                        tap(x: 512, y: 443)
                    }
                }
                if let requested = b8SoundRequested {
                    let elapsed = Date().timeIntervalSince(requested)
                    if elapsed > 10 { b8SoundRequested = nil }
                    else if currentPage == 238 && elapsed > 1.75 && !b8IsRadio {
                        b8SoundRequested = nil
                        tap(x: 323, y: 101)
                    }
                }
            }
            log = guestUIVisible ? "Emulação em execução" : bootStage
        } else if let reply {
            panel23.hide()
            log = "Aguardando frame — \(reply == "OK" ? "imagem inválida" : reply)"
        } else {
            log = "Ponte do emulador encerrou. Pare e reinicie; consulte o log."
        }
    }

    /// Track actual ShowPage events, reading only appended log bytes. Unknown
    /// pages are never fragmented by the executive presentation.
    static func benchPage(in line: String) -> Int? {
        guard let prefix = line.range(of: "VST-B8: PAGE ") else { return nil }
        let tail = line[prefix.upperBound...]
        let digits = tail.prefix(while: { $0.isNumber })
        guard tail.dropFirst(digits.count).hasPrefix(" MODE "),
              let page = Int(digits), (0...49).contains(page) || (51...79).contains(page) else { return nil }
        return page
    }

    private func updatePageFromLog() {
        guard let url = logFile, let handle = try? FileHandle(forReadingFrom: url) else { return }
        defer { try? handle.close() }
        do {
            try handle.seek(toOffset: pageLogOffset)
            guard let data = try handle.read(upToCount: 262144), !data.isEmpty else { return }
            pageLogOffset += UInt64(data.count)
            pageLogRemainder.append(data)
            guard let end = pageLogRemainder.lastIndex(of: 10) else {
                if pageLogRemainder.count > 262144 { pageLogRemainder.removeAll() }
                return
            }
            let text = String(decoding: pageLogRemainder[...end], as: UTF8.self)
            pageLogRemainder.removeSubrange(...end)
            if text.contains("VST-B8: READY") { seenReady = true }
            if !guestUIVisible {
                if text.contains("Starting headless") { bootStage = "Inicializando o QEMU…" }
                if text.contains("JETTA23: starting display") || text.contains("JETTA22: starting display") || text.contains("JETTA21: starting display") || text.contains("JETTA20: starting display") { bootStage = "Preparando o visor ARM…" }
                if text.contains("Linux version") { bootStage = "Carregando o sistema da central…" }
                if text.contains("HMI main start") { bootStage = "Iniciando a interface da central…" }
                if text.contains("VPageManager::ShowPage") { bootStage = "Aguardando a primeira imagem…" }
            }
            let lines = text.components(separatedBy: .newlines)
            // The RH850 can stall before sending audio mode. Marker once per
            // virtual boot, independent of how many log lines are received.
            if hmiBegan == nil && text.contains("[HMI_START]HMI main start") {
                hmiBegan = Date()
            }
            for line in lines {
                if vmf23 { panel23.receive(line) }
                if arm23, let sample = VehicleDataReport(line) { dataReport = sample }
                if line.contains("VST-GUEST: native menu OPEN") {
                    vehiclePanelOpen = true
                    b8MenuPending = false
                    menuReturn = MenuReturn()
                }
                if line.contains("VST-GUEST: native menu CLOSE") {
                    vehiclePanelOpen = false
                    b8Page = nil
                    welcome = nil
                }
                if br10 && b8Selected && vehiclePanelOpen && line.contains("VST-B8: SPLASH ") {
                    welcome = WelcomeTransition(now: ProcessInfo.processInfo.systemUptime)
                    b8Page = nil
                }
                guard b8Selected else { continue }
                let testing = ProcessInfo.processInfo.environment["VS_B8"] == "1"
                if jetta16 && vehiclePanelOpen && (!testing || (jetta22 && ProcessInfo.processInfo.environment["VS_UI22_MEDIA"] == "1")) {
                    if let r = line.range(of:"VST-B8: MIX ") {
                        let mix = line[r.upperBound...].split(whereSeparator: { $0.isWhitespace }).compactMap { Int($0) }
                        jettaPlayback.mix(mix)
                    }
                    if let r = line.range(of:"VST-B8: AUDIO ") {
                        let command = line[r.upperBound...].split(whereSeparator: { $0.isWhitespace })
                        if command.count == 2, !testing || command[0] != "open", let value = Int(command[1]) {
                            jettaPlayback.command(String(command[0]),value)
                        }
                    }
                }
                if ProcessInfo.processInfo.environment["VS_B8"] != "1", let r = line.range(of: "VST-B8: UNITS "),
                   let flags = Int(line[r.upperBound...].prefix(1)), (0...7).contains(flags) {
                    UserDefaults.standard.set(flags, forKey: jetta23 ? "mib2.discoverUnits" : "mib2.units")
                }
                if ProcessInfo.processInfo.environment["VS_B8"] != "1", let r = line.range(of: "VST-B8: LANG "), let language = Int(line[r.upperBound...].prefix(1)), (0...2).contains(language) {
                    UserDefaults.standard.set(language,forKey:"mib2.language")
                }
                if jetta23, !testing, let range = line.range(of:"VST-B8: PERSONAL ") {
                    let prefs = String(line[range.upperBound...]).trimmingCharacters(in: .whitespacesAndNewlines)
                    if Self.validDiscoverPanels(prefs) {
                        UserDefaults.standard.set(prefs,forKey:"mib2.discoverPanels")
                    }
                }
                if jetta23, let range = line.range(of:"VST-B8: DISPLAY ") {
                    let state = Array(line[range.upperBound...])
                    if state.count == 3 && state.allSatisfy({ $0 == "0" || $0 == "1" }) {
                        discoverGestures = state[0] == "1"
                        discoverBar = state[1] == "1"
                        discoverFeedback = state[2] == "1"
                    }
                }
                if jetta23, let range = line.range(of:"VST-B8: LAYOUT ") {
                    let state = line[range.upperBound...].split(separator:" ")
                    if state.count == 2, let slot = Int(state[1]), (0...2).contains(slot) {
                        pickerOpen = state[0] == "1"
                        homeAudioSlot = slot
                    }
                }
                if let page = Self.benchPage(in:line) {
                    if page != 31 && page != 62 { devicePage = nil }
                    if page != 25 { pickerOpen = false }
                    if page != 0 { welcome = nil }
                    if welcome == nil { b8Page = page }
                }
                if jetta20, b8Page == 31 || b8Page == 62, let r = line.range(of: "VST-B8: DEVICES "),
                   let action = Int(line[r.upperBound...].prefix(1)) {
                    devicePage = DevicePage(rawValue: action)
                }
                if jetta19, let r = line.range(of:"VST-B8: THEME "),
                   ProcessInfo.processInfo.environment["VS_B8"] != "1",
                   let tone = Int(line[r.upperBound...].trimmingCharacters(in:.whitespacesAndNewlines)),
                   (-2...23).contains(tone) {
                    UserDefaults.standard.set(tone,forKey:"mib2.theme")
                }
                if let r = line.range(of: "VST-B8: VISUAL "),
                   supportsVisualOptions,
                   ProcessInfo.processInfo.environment["VS_B8"] != "1" {
                    let current = String(line[r.upperBound...]).trimmingCharacters(in:.whitespacesAndNewlines)
                    if Self.validVisual(current) { UserDefaults.standard.set(current,forKey:"mib2.visual") }
                }
                if let r = line.range(of: "VST-B8: KEY ") {
                    let name = String(line[r.upperBound...]).trimmingCharacters(in: .whitespaces)
                    switch name {
                    case "MEDIA", "PHONE", "SETUP", "APP": button(name)
                    case "SOUND": b8SoundRequested = Date(); button("SETUP")
                    default: break // The radio was already visible underneath the guest menu.
                    }
                }
            }
            for line in lines.reversed() {
                guard let marker = line.range(of: "VPageManager::ShowPage ") else { continue }
                if let id = Int(line[marker.upperBound...].prefix(while: { $0.isNumber })) {
                    currentPage = id
                    break
                }
            }
        } catch { /* Keep the previous observed page; the native frame still works. */ }
    }

    /// Report delivery errors instead of silently losing touch or faceplate input.
    private var tapSerial = 0
    private func forwardInput(_ command: String, animateVolume: Bool = false) {
        tapSerial &+= 1
        let serial = tapSerial
        guard running, let active = bridge else { return }
        Task { [weak self] in
            let response = await active.command(command)
            guard let self, self.running, self.bridge === active else { return }
            self.inputWarning = response == "OK" ? nil : "Controle: \(response ?? "ponte desconectada")"
            guard self.jetta20, response == "OK" else { return }
            // Keep the normal sampling interval on idle pages. During a knob
            // turn, sample the ARM framebuffer through the end of its motion.
            let deadline = ProcessInfo.processInfo.systemUptime + 0.23
            await self.refresh()
            if animateVolume {
                while ProcessInfo.processInfo.systemUptime < deadline {
                    try? await Task.sleep(nanoseconds: 17_000_000)
                    guard self.running, self.bridge === active, self.tapSerial == serial else { return }
                    await self.refresh()
                }
            }
        }
    }

    // Dashboard.h bTouch: on the opening page x < 65, y >= 420
    // selects page zero, outside the language and page editor targets.
    // This is an idempotent command sent only to the local virtual display.
    private func redrawWelcome() {
        guard running, br10, b8Selected, vehiclePanelOpen, welcome != nil else { return }
        forwardInput("tap 28 444")
    }

    // Reserved final slot in the virtual key strip. Each step moves eight pixels.
    func scrollSettings(_ steps:Int) {
        guard jetta19, vehiclePanelOpen, b8Page == 22 || (jetta23 && [30,51,55,56,69].contains(b8Page ?? -1)), welcome == nil, steps != 0 else { return }
        forwardInput("tap \(760+min(39,max(-39,steps))) 2")
    }

    // Two reserved keys select the expanded and resting instrument plates.
    // Use only the Discover revision that understands this display command.
    func setSportCompact(_ compact: Bool) {
        guard firmwareTar.hasSuffix("r1-UI23-JETTA-BR10-QEMU-APENAS.tar"),
              b8Page == 3, vehiclePanelOpen, welcome == nil else { return }
        forwardInput(compact ? "tap 607 2" : "tap 588 2")
    }

    /// Inject a touch at display coordinate (0..799, 0..479).
    func openVMF(_ page: VMFPanel.Page) {
        guard vmf23, running, let bridge, let root = logFile?.deletingLastPathComponent() else { return }
        panel23.request(page.command, bridge: bridge, root: root)
    }

    func virtualParking(_ preset: Int) {
        guard arm23, running, bridge != nil, (0...2).contains(preset) else { return }
        parkingPreset = preset
        let bank = (jettaSensors && panel23.reversing && preset == 0) ? 1 : preset
        forwardInput("ops23 \(bank)")
    }

    func virtualReverse(_ enabled: Bool) {
        guard vmf23 || arm23, running, bridge != nil else { return }
        panel23.setReverse(enabled)
        // The virtual VIP models the gear and parking module separately.
        // A button or proximity event stays selected when reverse ends.
        let command = jettaSensors && parkingPreset == 0 ? "parkreverse23" : "reverse23"
        forwardInput(command + (enabled ? " 1" : " 0"))
    }

    func tap(x: Int, y: Int) {
        guard (0..<800).contains(x), (0..<480).contains(y) else { return }
        if vmf23, panel23.active {
            guard panel23.image != nil, let bridge, let root = logFile?.deletingLastPathComponent() else { return }
            if let key = panel23.tap(x: x, y: y, bridge: bridge, root: root) { button(key) }
            return
        }
        // A tap on the welcome image skips it without selecting a hidden tile.
        if welcome != nil { redrawWelcome(); return }
        if br10 && guestUIVisible && b8MenuPending { b8MenuPending = false }
        let y = jetta16 ? max(8,y) : y
        forwardInput("tap \(x) \(y)")
        // This arrow always selects page 2, even if the first touch just arrived.
        // Only repeat this idempotent home action, never a toggle or an edit.
        if firmwareTar.hasSuffix("-BR10-QEMU-APENAS.tar"), vehiclePanelOpen, b8Page == 0,
           x >= 690, y >= 420, let session = logFile {
            let marker = tapSerial
            Task { [weak self] in
                try? await Task.sleep(nanoseconds: 3_500_000_000)
                guard let self, self.running, self.logFile == session, self.tapSerial == marker,
                      self.vehiclePanelOpen, self.b8Page == 0 else { return }
                self.forwardInput("tap \(x) \(y)")
            }
        }
    }

    /// Press a faceplate button over the VIP control port.
    func button(_ name: String) {
        if jetta16 && vehiclePanelOpen { jettaKey(name); return }
        guard Self.buttons.contains(name) else { return }
        if vmf23 || arm23 {
            if name == "MUTE" { forwardInput("mute23"); return }
            panel23.hide()
        }
        if br10 && name != "RADIO" && guestUIVisible { b8MenuPending = false }
        forwardInput("btn \(name)")
    }

    // Reserved virtual keys are interpreted by the UI21 ARM guest.
    // The guest sends the same MIX event as the on-screen volume slider.
    func volume(_ direction: Int) {
        if vmf23 || arm23 {
            if direction == 0 { button("MUTE") }
            else { forwardInput(direction < 0 ? "volume23 -1" : "volume23 1") }
            return
        }
        guard jetta21, guestUIVisible, vehiclePanelOpen, welcome == nil else { return }
        let key = direction < 0 ? 652 : direction > 0 ? 713 : 700
        forwardInput("tap \(key) 2", animateVolume: true)
    }

    /// Rotate the TUNE knob (+clockwise / −counter-clockwise) over the VIP port.
    func knob(_ steps: Int) {
        forwardInput("knob \(steps)")
    }

    // BR10 bHome: detect the two rows of four top edges, not the badge,
    // accent, text, or icons. Languages and theme colors can vary.
    nonisolated static func hasHomeGrid(_ frame: Data) -> Bool {
        let header = "P6\n800 480\n255\n".utf8
        guard frame.count == header.count + 800 * 480 * 3, frame.starts(with: header) else { return false }
        return frame.withUnsafeBytes { (bytes: UnsafeRawBufferPointer) -> Bool in
            for y in [51, 245] {
                for x in [109, 303, 497, 691] {
                    let i = header.count + 3 * (800 * y + x)
                    guard bytes[i] == 0x78, bytes[i+1] == 0x79, bytes[i+2] == 0x7e,
                          bytes[i-2400] < 32, bytes[i+2400] < 64 else { return false }
                }
            }
            return true
        }
    }

    static func hasLitPixels(_ frame: Data) -> Bool {
        frame.withUnsafeBytes { (bytes: UnsafeRawBufferPointer) -> Bool in
            guard bytes.count > 18, let p = bytes.baseAddress else { return false }
            let pixels = p.advanced(by: 15).assumingMemoryBound(to: UInt8.self)
            let size = bytes.count - 15
            // Black startup frames are often a repeated dark RGB triplet.
            // Use a single vectorized comparison instead of scanning 1.15 MB in Swift.
            if pixels[0] <= 180 && pixels[1] <= 180 && pixels[2] <= 180,
               memcmp(pixels, pixels.advanced(by:3), size-3) == 0 { return false }
            var n = 0, i = 0
            while i < size {
                if pixels[i] > 180 {
                    n += 1
                    if n > 3000 { return true }
                }
                i += 1
            }
            return false
        }
    }

    /// QEMU P6 and the exact fill/underline of vehicle.c badge(), independent of radio language.
    static func hasRadioBadge(_ frame: Data) -> Bool {
        let header = "P6\n800 480\n255\n".utf8
        guard frame.count == header.count + 800 * 480 * 3, frame.starts(with: header) else { return false }
        return frame.withUnsafeBytes { (bytes: UnsafeRawBufferPointer) -> Bool in
            func matches(_ x: Int, _ y: Int, _ color: Int) -> Bool {
                let i = header.count + (800 * y + x) * 3
                return (Int(bytes[i]) << 16 | Int(bytes[i+1]) << 8 | Int(bytes[i+2])) == color
            }
            for x in [450, 589] {
                guard matches(x,423,0x2b4b59), matches(x,459,0x2b4b59),
                      matches(x,465,0x65b9da) else { return false }
            }
            return matches(515,465,0x65b9da)
        }
    }

    static func loadPPM(_ path: String) -> CGImage? {
        guard let data = FileManager.default.contents(atPath: path) else { return nil }
        return decodePPM(data)
    }

    /// Minimal P6 (binary RGB) PPM decoder → CGImage.
    static func decodePPM(_ data: Data) -> CGImage? {
        guard data.count > 15 else { return nil }
        var i = 0
        func token() -> String {
            while i < data.count, data[i] == 0x20 || data[i] == 0x0a || data[i] == 0x0d || data[i] == 0x09 { i += 1 }
            var s = [UInt8]()
            while i < data.count, !(data[i] == 0x20 || data[i] == 0x0a || data[i] == 0x0d || data[i] == 0x09) { s.append(data[i]); i += 1 }
            return String(decoding: s, as: UTF8.self)
        }
        guard token() == "P6" else { return nil }
        guard let w = Int(token()), let h = Int(token()), let maxv = Int(token()), maxv == 255 else { return nil }
        i += 1 // single whitespace after maxval
        guard (1...8192).contains(w), (1...8192).contains(h) else { return nil }
        let need = w * h * 3
        guard data.count - i >= need else { return nil }
        // QMP already supplies tightly packed 24-bit RGB in display order.
        // Let Core Graphics retain these bytes instead of running a per-pixel
        // Swift expansion to RGBA on the main actor for every live frame.
        let bytes = data.subdata(in: i..<(i + need))
        guard let provider = CGDataProvider(data: bytes as CFData) else { return nil }
        return CGImage(width:w, height:h, bitsPerComponent:8, bitsPerPixel:24,
                       bytesPerRow:w*3, space:CGColorSpaceCreateDeviceRGB(),
                       bitmapInfo:CGBitmapInfo(rawValue:CGImageAlphaInfo.none.rawValue),
                       provider:provider, decode:nil, shouldInterpolate:true, intent:.defaultIntent)
    }

    #if canImport(AppKit)
    /// NSOpenPanel helper for the Arquivos pickers.
    func pickPath(directory: Bool, into set: @escaping (String) -> Void) {
        let panel = NSOpenPanel()
        panel.canChooseFiles = !directory
        panel.canChooseDirectories = directory
        panel.allowsMultipleSelection = false
        if panel.runModal() == .OK, let url = panel.url { set(url.path) }
    }
    #endif
}

/// Owns the persistent emu_daemon.py process and serializes every command
/// (frame grab, touch, button, knob) over one QMP + one VIP connection. Being
/// an actor, its blocking pipe I/O runs off the main actor, so the UI never
/// freezes and QMP is never hit by two clients at once.
actor EmuBridge {
    private let proc = Process()
    private let inPipe = Pipe()
    private let outPipe = Pipe()
    private var buf = Data()

    init(python: String, env: [String: String], daemon: String, qmpSock: String, vipTarget: String, logURL: URL) throws {
        proc.executableURL = URL(fileURLWithPath: python)
        proc.environment = env
        proc.arguments = ["python3", daemon, qmpSock, vipTarget]
        proc.standardInput = inPipe
        proc.standardOutput = outPipe
        let output = try FileHandle(forWritingTo: logURL)
        defer { try? output.close() }
        proc.standardError = output
        try proc.run()
    }

    /// Send one command line, return its single reply line (nil if the daemon closed).
    func command(_ line: String) -> String? {
        guard proc.isRunning else { return nil }
        guard let data = (line + "\n").data(using: .utf8) else { return nil }
        do { try inPipe.fileHandleForWriting.write(contentsOf: data) }
        catch { return nil }
        let fd = outPipe.fileHandleForReading.fileDescriptor
        let until = DispatchTime.now().uptimeNanoseconds + 12_000_000_000
        while !buf.contains(0x0a) {
            let now = DispatchTime.now().uptimeNanoseconds
            guard now < until, buf.count < 65_536 else {
                if proc.isRunning { proc.terminate() }
                return "ERR timeout da ponte"
            }
            var descriptor = pollfd(fd: fd, events: Int16(POLLIN), revents: 0)
            let ms = Int32(max(1, (until - now) / 1_000_000))
            let result = Darwin.poll(&descriptor, 1, ms)
            if result < 0 && errno == EINTR { continue }
            guard result > 0 else {
                if proc.isRunning { proc.terminate() }
                return "ERR timeout da ponte"
            }
            var chunk = [UInt8](repeating: 0, count: 4096)
            let count = chunk.withUnsafeMutableBytes { Darwin.read(fd, $0.baseAddress, $0.count) }
            if count < 0 && errno == EINTR { continue }
            guard count > 0 else { return nil }
            buf.append(contentsOf: chunk.prefix(count))
        }
        guard let nl = buf.firstIndex(of: 0x0a) else { return nil }
        let lineData = buf[buf.startIndex..<nl]
        buf.removeSubrange(buf.startIndex...nl)
        return String(decoding: lineData, as: UTF8.self)
    }

    func stop() {
        if proc.isRunning { proc.terminate() }
    }
}
