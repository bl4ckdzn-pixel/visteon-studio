import AVFoundation
import SwiftUI

/// Keep artwork and text on the Mac. The ARM display receives only transport counters.
struct DiscoverLocalMedia: View {
    let playback: JettaPlayback
    let home: Bool
    let slot: Int
    let picker: Bool
    let emulator: URL
    @State private var tags = Tags()
    private struct Tags {
        var file: URL?
        var title = ""
        var artist = ""
        var album = ""
        var art: NSImage?
    }
    private var file: URL? {
        guard playback.source == 0, playback.files.indices.contains(playback.index) else { return nil }
        return playback.files[playback.index]
    }
    private func loadTags(_ url: URL?) async {
        tags = Tags()
        guard let url, url.isFileURL else { return }
        let asset = AVURLAsset(url:url)
        guard let values = try? await asset.load(.commonMetadata) else { return }
        var result = Tags(file:url)
        for entry in values {
            guard !Task.isCancelled else { return }
            switch entry.commonKey {
            case .commonKeyTitle: result.title = (try? await entry.load(.stringValue)) ?? ""
            case .commonKeyArtist: result.artist = (try? await entry.load(.stringValue)) ?? ""
            case .commonKeyAlbumName: result.album = (try? await entry.load(.stringValue)) ?? ""
            case .commonKeyArtwork:
                if let data = try? await entry.load(.dataValue), data.count < 12_000_000 {
                    result.art = NSImage(data:data)
                }
            default: break
            }
        }
        if !Task.isCancelled && file == url { tags = result }
    }
    var body: some View {
        let info = tags.file == file ? tags : Tags()
        let title = playback.message.isEmpty ? (info.title.isEmpty ? playback.track ?? "" : info.title) : playback.message
        ZStack(alignment:.topLeading) {
            Color.clear
            if file != nil && !picker && (!home || slot > 0) {
                let dy: CGFloat = slot == 2 ? 219 : 0
                if home {
                    if let art = info.art {
                        Image(nsImage:art).resizable().scaledToFill().frame(width:94,height:94).clipped()
                            .position(x:672,y:136+dy)
                    }
                    VStack(spacing:0) {
                        Text(title).font(JettaFont.face(20,emulator))
                        Text(info.artist).font(JettaFont.face(18,emulator)).foregroundStyle(.secondary)
                    }.frame(width:242,height:48).background(Color.black).position(x:672,y:212+dy)
                } else {
                    if let art = info.art {
                        Image(nsImage:art).resizable().scaledToFill().frame(width:242,height:242).clipped()
                            .position(x:625,y:196)
                    }
                    VStack(alignment:.trailing,spacing:4) {
                        Text(title).font(JettaFont.face(29,emulator))
                        Text(info.artist).font(JettaFont.face(25,emulator))
                        Text(info.album).font(JettaFont.face(23,emulator)).foregroundStyle(.secondary)
                    }.frame(width:451,height:126,alignment:.topTrailing)
                     .background(Color.black).position(x:254,y:137)
                }
            }
        }
        .lineLimit(1).foregroundStyle(.white).environment(\.colorScheme,.dark)
        .task(id:file) { await loadTags(file) }
    }
}
