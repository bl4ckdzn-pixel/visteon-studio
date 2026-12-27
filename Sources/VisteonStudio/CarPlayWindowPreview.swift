import SwiftUI
import ScreenCaptureKit
import CoreImage
import CoreMedia

/// Mirrors only the Device Hub CarPlay Simulator window selected by the user.
/// No input events, audio, file output or forwarding to the guest.
@MainActor
final class CarPlayWindowPreview: NSObject, ObservableObject, SCContentSharingPickerObserver, SCStreamOutput, SCStreamDelegate {
    @Published private(set) var choosing = false
    @Published private(set) var image: CGImage?
    @Published private(set) var issue: String?
    private var live: SCStream?
    private var watching = false
    private let frames = DispatchQueue(label: "mib2.apple-preview.frames",qos:.userInitiated)
    nonisolated private let ci = CIContext(options: [.cacheIntermediates:false])
    nonisolated static func accepts(owner:String?, title:String?, count:Int) -> Bool {
        guard count == 1,owner == "com.apple.dt.Devices",let title else {return false}
        return title == "CarPlay Simulator" || title.hasPrefix("CarPlay Simulator - ") || title.hasPrefix("CarPlay Simulator – ")
    }
    func select() {
        guard #available(macOS 15.2,*) else { issue="Use o Device Hub na janela da Apple. A prévia requer macOS 15.2 ou posterior.";return }
        guard !watching else { return }
        issue=nil
        choosing=true
        var conf=SCContentSharingPickerConfiguration()
        conf.allowedPickerModes = [.singleWindow]
        conf.allowsChangingSelectedContent=false
        let picker=SCContentSharingPicker.shared
        picker.defaultConfiguration=conf
        picker.add(self)
        watching=true
        picker.isActive=true
        picker.present(using:.window)
    }
    func stop(_ message:String?=nil){
        let old=live
        live=nil
        choosing=false
        issue=message
        image=nil
        if watching {
            let picker=SCContentSharingPicker.shared
            picker.remove(self)
            picker.isActive=false
            watching=false
        }
        if let old {Task { try? await old.stopCapture() }}
    }
    nonisolated func contentSharingPicker(_ picker:SCContentSharingPicker,didCancelFor stream:SCStream?) {
        Task { @MainActor in if choosing { stop() } }
    }
    nonisolated func contentSharingPickerStartDidFailWithError(_ error: Error){
        Task { @MainActor in stop("O macOS não conseguiu abrir o seletor de janelas.") }
    }
    nonisolated func contentSharingPicker(_ picker:SCContentSharingPicker,didUpdateWith filter:SCContentFilter,for stream:SCStream?) {
        Task { @MainActor in
            guard #available(macOS 15.2,*),choosing,watching,live == nil else {return}
            let list=filter.includedWindows
            guard let target=list.first, Self.accepts(owner:target.owningApplication?.bundleIdentifier,title:target.title,count:list.count) else {
                stop("Selecione somente a janela CarPlay Simulator do Device Hub.")
                return
            }
            let config=SCStreamConfiguration()
            config.capturesAudio=false
            config.showsCursor=false
            config.queueDepth=3
            config.minimumFrameInterval=CMTime(value:1,timescale:15)
            let factor=min(2,1280/max(1,target.frame.width),960/max(1,target.frame.height))
            config.width=max(2,Int(factor*target.frame.width)/2*2)
            config.height=max(2,Int(factor*target.frame.height)/2*2)
            let channel=SCStream(filter:filter,configuration:config,delegate:self)
            live=channel
            do{
                try channel.addStreamOutput(self,type:.screen,sampleHandlerQueue:frames)
                try await channel.startCapture()
                if live !== channel { try? await channel.stopCapture(); return }
                try await Task.sleep(nanoseconds:6_000_000_000)
                if live === channel && image == nil {stop("A janela não forneceu imagem. Confira o simulador da Apple.")}
            }catch{
                if live === channel {stop("Prévia indisponível. Confira a janela CarPlay Simulator.")}
            }
        }
    }
    nonisolated func stream(_ stream:SCStream,didStopWithError error:Error){
        Task { @MainActor in if live === stream {stop("A prévia foi encerrada pelo macOS.")} }
    }
    nonisolated func stream(_ stream:SCStream,didOutputSampleBuffer sampleBuffer:CMSampleBuffer,of outputType:SCStreamOutputType){
        guard outputType == .screen,sampleBuffer.isValid,let buffer=sampleBuffer.imageBuffer,
              let meta=CMSampleBufferGetSampleAttachmentsArray(sampleBuffer,createIfNecessary:false) as? [[SCStreamFrameInfo:Any]],
              let status=meta.first?[.status] as? Int,status == SCFrameStatus.complete.rawValue else{return}
        let input=CIImage(cvPixelBuffer:buffer)
        guard let frame=ci.createCGImage(input,from:input.extent) else{return}
        Task { @MainActor in
            guard live === stream && watching else{return}
            choosing=false
            image=frame
        }
    }
}

