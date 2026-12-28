import AVFoundation
import XCTest
@testable import VisteonStudio

final class JettaPlaybackTests: XCTestCase {
    @MainActor
    func testPauseHoldsRenderedFrameAndResumes() async throws {
        let tmp = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString + ".caf")
        defer { try? FileManager.default.removeItem(at: tmp) }
        // A temporary silent track exercises the real macOS audio node, without
        // reading the user's library or adjusting system volume.
        let format = try XCTUnwrap(AVAudioFormat(standardFormatWithSampleRate: 44100, channels: 2))
        let buffer = try XCTUnwrap(AVAudioPCMBuffer(pcmFormat: format, frameCapacity: 44100))
        buffer.frameLength = buffer.frameCapacity
        for channel in 0..<2 {
            buffer.floatChannelData?[channel].update(repeating: 0, count: 44100)
        }
        do {
            let file = try AVAudioFile(forWriting: tmp, settings: format.settings)
            for _ in 0..<12 { try file.write(from: buffer) }
        }
        let playback = JettaPlayback()
        defer { playback.stop() }
        playback.openLocalFiles([tmp])
        XCTAssertTrue(playback.playing,playback.message)
        try await Task.sleep(nanoseconds: 820_000_000)
        playback.command("play",0)
        let held = playback.position
        XCTAssertGreaterThan(held,0.2)
        try await Task.sleep(nanoseconds: 720_000_000)
        XCTAssertEqual(playback.position,held,accuracy: 0.0001)
        playback.command("play",0)
        XCTAssertGreaterThanOrEqual(playback.position,held)
        try await Task.sleep(nanoseconds: 450_000_000)
        XCTAssertGreaterThan(playback.position,held + 0.1)
        XCTAssertLessThan(playback.position,held + 0.8)
        playback.command("play",0)
        playback.command("seek",500)
        XCTAssertFalse(playback.playing)
        try await Task.sleep(nanoseconds: 120_000_000)
        XCTAssertEqual(playback.position,6,accuracy: 0.001)
        playback.command("play",0)
        try await Task.sleep(nanoseconds: 450_000_000)
        playback.command("play",0)
        XCTAssertGreaterThan(playback.position,6.1)
        XCTAssertLessThan(playback.position,6.9)
        playback.stop()
        XCTAssertEqual(playback.position,0)
    }
}

extension PassatB8Tests {
    // Observe the live frame as it changes. Waiting a fixed number of loop
    // iterations can outlive the popup on a busy host.
    @MainActor
    func settledVolumeFrame(in dir: URL, level: Int, theme: [UInt8]) async throws -> Data {
        let source = dir.appendingPathComponent("frame.ppm")
        let start = ProcessInfo.processInfo.systemUptime
        var samples = [Int]()
        while ProcessInfo.processInfo.systemUptime - start < 2.3 {
            try await Task.sleep(nanoseconds: 16_000_000)
            guard let frame = try? Data(contentsOf: source), frame.count == 1152015 else { continue }
            let offset = 15 + 40*800*3
            let lit: Int = frame.withUnsafeBytes { (p: UnsafeRawBufferPointer) in
                var count = 0
                for x in 0..<800 {
                    let i = offset + x*3
                    if p[i] == theme[0] && p[i+1] == theme[1] && p[i+2] == theme[2] { count += 1 }
                }
                return count
            }
            if samples.last != lit { samples.append(lit) }
            if ProcessInfo.processInfo.systemUptime - start > 0.32,
               abs(lit - level*8) <= 5, frame[offset + 790*3] == 88 {
                print("ARM rail",level,samples)
                return frame
            }
        }
        XCTFail("Volume \(level), theme \(theme), samples \(samples)")
        throw NSError(domain:"VolumeFrame",code:1)
    }

    @MainActor
    func recordSportFrames(dir: URL, out: URL) async throws {
        let folder = out.appendingPathComponent("sport-capture")
        try FileManager.default.createDirectory(at:folder,withIntermediateDirectories:true)
        let source = dir.appendingPathComponent("frame.ppm")
        var previous = Data()
        let start = ProcessInfo.processInfo.systemUptime
        var times = [String]()
        while ProcessInfo.processInfo.systemUptime - start < 11.5 {
            try await Task.sleep(nanoseconds: 12_000_000)
            guard let frame = try? Data(contentsOf:source), frame.count == 1152015, frame != previous else { continue }
            let elapsed = ProcessInfo.processInfo.systemUptime - start
            try frame.write(to:folder.appendingPathComponent("\(times.count).ppm"),options:.atomic)
            times.append(String(elapsed))
            previous = frame
        }
        try times.joined(separator:"\n").write(to:folder.appendingPathComponent("times.txt"),atomically:true,encoding:.utf8)
        XCTAssertGreaterThan(times.count,20)
        print("ARM sport frames",times.count)
    }
}
