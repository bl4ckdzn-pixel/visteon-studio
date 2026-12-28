import AppKit
import AVFoundation
import Observation
import UniformTypeIdentifiers

/// Local files stay on the Mac. Guest messages carry only button names and numeric values.
@MainActor @Observable
final class JettaPlayback {
    private let engine = AVAudioEngine()
    private let player = AVAudioPlayerNode()
    private let filters = AVAudioUnitEQ(numberOfBands:3)
    private var file: AVAudioFile?
    private(set) var files: [URL] = []
    private(set) var index = 0
    private(set) var playing = false
    private var generation = 0
    private var offset: AVAudioFramePosition = 0
    // Snapshot the file frame before pausing. AVAudioPlayerNode can return
    // nil for playerTime while paused and during the first render after resume.
    private var heldFrame: AVAudioFramePosition = 0
    private var mode = 0
    private var includeFolders = true
    private(set) var source = 0
    // One atomic, bounded UART record. Never include the file URL or tags.
    var record22: Data {
        let length = Int(min(999999999, max(0, duration * 1000)))
        let elapsed = min(length, Int(max(0, position * 1000)))
        let line = String(format:"M%d%09d%09d%05d\n", length > 0 && playing ? 1 : 0,
                          elapsed, length, length > 0 ? min(index + 1, 99999) : 0)
        return Data(line.utf8)
    }
    private var choosing = false
    private(set) var message = ""
    var track: String? { files.indices.contains(index) ? files[index].deletingPathExtension().lastPathComponent : nil }
    var duration: Double { guard let file else { return 0 }; return Double(file.length)/file.processingFormat.sampleRate }
    private var currentFrame: AVAudioFramePosition {
        guard let file else { return 0 }
        guard playing, let render = player.lastRenderTime,
              let elapsed = player.playerTime(forNodeTime: render)?.sampleTime else { return heldFrame }
        return min(file.length, max(heldFrame, offset + elapsed))
    }
    var position: Double {
        guard let file else { return 0 }
        return Double(currentFrame) / file.processingFormat.sampleRate
    }

    init() {
        engine.attach(player)
        engine.attach(filters)
        let types: [AVAudioUnitEQFilterType] = [.lowShelf,.parametric,.highShelf]
        for (i,band) in filters.bands.enumerated() {
            band.filterType = types[i]
            band.frequency = [95,950,8800][i]
            band.bandwidth = 1.6
            band.bypass = false
        }
        mix([65,0,0,0,0,0])
    }
    func mix(_ values: [Int]) {
        guard values.count == 6, (0...100).contains(values[0]),
              values.dropFirst().allSatisfy({ (-10...10).contains($0) }) else { return }
        player.volume = Float(values[0])/100
        for i in 0..<3 { filters.bands[i].gain = Float(values[i+1]) }
        player.pan = Float(values[4])/10
        // Fader belongs to the vehicle. A stereo Mac output has no rear pair.
    }
    func stop() {
        generation += 1
        player.stop()
        engine.stop()
        playing = false
        heldFrame = 0
        offset = 0
        file = nil
        files = []
        source = 0
        message = ""
    }
    private func choose() {
        guard !choosing else { return }
        let panel = NSOpenPanel()
        panel.title = "Abrir áudio local"
        panel.allowedContentTypes = [.audio]
        panel.allowsMultipleSelection = true
        panel.canChooseDirectories = false
        choosing = true
        let token = generation
        panel.begin { [weak self] result in
            guard let self else { return }
            self.choosing = false
            guard token == self.generation, self.source == 0, result == .OK, !panel.urls.isEmpty else { return }
            self.openLocalFiles(panel.urls)
        }
    }
    func openLocalFiles(_ urls: [URL]) {
        guard !urls.isEmpty, urls.allSatisfy({ $0.isFileURL }) else { return }
        files = urls
        select(0)
    }
    func select(_ n: Int) {
        guard files.indices.contains(n) else { return }
        generation += 1
        player.stop()
        engine.stop()
        playing = false
        heldFrame = 0
        offset = 0
        file = nil
        index = n
        do {
            let media = try AVAudioFile(forReading:files[n])
            guard media.length>0, media.length<=Int64(UInt32.max) else { message = "Duração de áudio inválida"; return }
            file = media
            engine.connect(player,to:filters,format:media.processingFormat)
            engine.connect(filters,to:engine.mainMixerNode,format:media.processingFormat)
            try engine.start()
            schedule(0,play:true)
            message = ""
        } catch {
            file = nil
            message = "Não foi possível reproduzir este arquivo."
        }
    }
    private func schedule(_ frame: AVAudioFramePosition,play: Bool) {
        guard let file else { return }
        generation += 1
        let token = generation
        player.stop()
        offset = min(max(0,frame),file.length-1)
        heldFrame = offset
        player.scheduleSegment(file, startingFrame:offset,frameCount:AVAudioFrameCount(file.length-offset),
                               at:nil,completionCallbackType:.dataPlayedBack) { [weak self] _ in
            Task { @MainActor in
                guard let self, token == self.generation else { return }
                self.command(self.mode == 1 ? "restart" : "next",0)
            }
        }
        if play { player.play() }
        playing = play
    }
    func command(_ action:String,_ value:Int) {
        if action == "source", (0...2).contains(value) {
            if source != value && playing { command("play",0) }
            source = value
            return
        }
        if action == "folders" { includeFolders = value != 0; return }
        if action == "eject" { let current = source; stop(); source = current; return }
        guard source == 0 else { return }
        if action == "mode" { mode = value; return }
        if action == "open" { choose(); return }
        guard let file, !files.isEmpty else { if ["previous","play","next"].contains(action) { choose() }; return }
        switch action {
        case "play":
            if playing {
                heldFrame = currentFrame
                player.pause()
                playing = false
            } else {
                // Resume the scheduled segment. Its sample clock already
                // includes the time played before pause, so keep offset intact.
                player.play()
                playing = true
            }
        case "seek": schedule(file.length * Int64(min(1000,max(value,0)))/1000,play:playing)
        case "restart": schedule(0,play:true)
        case "previous", "next":
            let parent = files[index].deletingLastPathComponent()
            let order = files.indices.filter { includeFolders || files[$0].deletingLastPathComponent() == parent }
            guard let current = order.firstIndex(of: index) else { return }
            let step = mode == 2 && order.count>1 ? Int.random(in:1..<order.count) : (action=="next" ? 1 : -1)
            select(order[(current+step+order.count)%order.count])
        default: break
        }
    }
}
