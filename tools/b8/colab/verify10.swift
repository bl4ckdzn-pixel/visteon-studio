import AppKit
import WebKit
import Foundation
let app=NSApplication.shared
app.setActivationPolicy(.accessory)
let config=WKWebViewConfiguration()
config.websiteDataStore = .nonPersistent()
config.userContentController.addUserScript(WKUserScript(source:"window.studioErrors=[];window.addEventListener('error',e=>studioErrors.push([e.message,e.lineno]));window.addEventListener('unhandledrejection',e=>studioErrors.push(String(e.reason)))",injectionTime:.atDocumentStart,forMainFrameOnly:true))
let size=CGRect(x:0,y:0,width:874,height:677)
let view=WKWebView(frame:size,configuration:config)
let window=NSWindow(contentRect:size,styleMask:[.titled,.closable],backing:.buffered,defer:false)
window.title="Visteon Studio · Teste de fluidez"
window.contentView=view;window.center();window.orderFront(nil)
let root=URL(fileURLWithPath:FileManager.default.currentDirectoryPath)
let url=root.appendingPathComponent("dist/MIB2-Jetta.html")
let script=try String(contentsOfFile:"tools/b8/colab/verify10.js",encoding:.utf8)
let dest=root.appendingPathComponent("docs/b8-lab/colab/br10/")
let pages=["go(1)","go(13)","show('fm')","show('ac')","show('custom')","show('new')","show('prefs')","go(0)","go(3)","show('setup')","show('comfort')","go(6)"]
func capture(_ i:Int){
 if i==pages.count{print("WebKit screens",i);exit(0)}
 view.evaluateJavaScript(pages[i]){ _,err in
    if let err{print(err);exit(1)}
    DispatchQueue.main.asyncAfter(deadline:.now()+0.28){
        view.takeSnapshot(with:nil){ screen,err in
           guard let screen,let bits=screen.tiffRepresentation,let png=NSBitmapImageRep(data:bits)?.representation(using:.jpeg,properties:[.compressionFactor:0.9]) else {print("Snapshot",err as Any);exit(1)}
           do {try png.write(to:dest.appendingPathComponent("studio\(i).jpg"));capture(i+1)}catch{print(error);exit(1)}
        }
    }
 }
}
func verify(){
 view.callAsyncJavaScript("if (typeof engine === 'undefined'||!engine||!document.querySelector('#cover').hidden) return JSON.stringify(window.studioErrors)+document.querySelector('#cover span')?.textContent;"+script+"\nreturn await verify();",arguments:[:],in:nil,in:.page){result in
    switch result{
    case .failure(let err): print("JS error",String(describing:(err as NSError).userInfo).prefix(500));exit(1)
    case .success(let token):
       let value=(token as? String) ?? "-"
       if value.hasPrefix("PASS"){print(value);capture(0)}
       else {print("Wait",value.prefix(220));DispatchQueue.main.asyncAfter(deadline:.now()+0.6){verify()}}
    }
 }
}
view.loadFileURL(url,allowingReadAccessTo:url)
DispatchQueue.main.asyncAfter(deadline:.now()+0.65){verify()}
DispatchQueue.main.asyncAfter(deadline:.now()+38){print("timeout");exit(2)}
app.run()
