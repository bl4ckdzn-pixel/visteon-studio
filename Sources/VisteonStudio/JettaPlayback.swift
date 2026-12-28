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
    private var mode = 0
    private var choosing = false
    private(set) var message = ""
    var track: String? { files.indices.contains(index) ? files[index].deletingPathExtension().lastPathComponent : nil }
    var duration: Double { guard let file else { return 0 }; return Double(file.length)/file.processingFormat.sampleRate }
    var position: Double {
        guard let file else { return 0 }
        let elapsed = player.lastRenderTime.flatMap { player.playerTime(forNodeTime:$0) }?.sampleTime ?? 0
        return min(duration,Double(offset+elapsed)/file.processingFormat.sampleRate)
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
        file = nil
        files = []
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
            guard token == self.generation, result == .OK, !panel.urls.isEmpty else { return }
            self.files = panel.urls
            self.select(0)
        }
    }
    func select(_ n: Int) {
        guard files.indices.contains(n) else { return }
        generation += 1
        player.stop()
        engine.stop()
        playing = false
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
        if action == "mode" { mode = value; return }
        if action == "open" { choose(); return }
        guard let file, !files.isEmpty else { if ["previous","play","next"].contains(action) { choose() }; return }
        switch action {
        case "play":
            if playing { player.pause() } else { player.play() }
            playing.toggle()
        case "seek": schedule(file.length * Int64(min(1000,max(value,0)))/1000,play:playing)
        case "restart": schedule(0,play:true)
        case "previous", "next":
            let step = mode == 2 && files.count>1 ? Int.random(in:1..<files.count) : (action=="next" ? 1 : -1)
            select((index+step+files.count)%files.count)
        default: break
        }
    }
}
