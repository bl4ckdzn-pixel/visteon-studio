import AppKit
import WebKit
import Foundation

let app=NSApplication.shared
app.setActivationPolicy(.prohibited)
let config=WKWebViewConfiguration()
config.websiteDataStore = WKWebsiteDataStore.nonPersistent()
let view=WKWebView(frame:CGRect(x:0,y:0,width:1024,height:795), configuration:config)
let url=URL(fileURLWithPath:FileManager.default.currentDirectoryPath).appendingPathComponent("dist/MIB2-Jetta.html")
let script=try String(contentsOfFile:"tools/b8/colab/verify-web.js",encoding:.utf8)
let dest=URL(fileURLWithPath:FileManager.default.currentDirectoryPath).appendingPathComponent("docs/b8-lab/colab/br7/testkit.png")
func capture(){
 view.takeSnapshot(with:nil){ screen,err in
    guard let screen, let bits=screen.tiffRepresentation,let png=NSBitmapImageRep(data:bits)?.representation(using:.png,properties:[:]) else {print("Snapshot",err as Any);exit(1)}
    do {try png.write(to:dest);print("WebKit OK",png.count);exit(0)} catch {print(error);exit(1)}
 }
}
func verify(){
 view.callAsyncJavaScript("if (typeof engine === 'undefined' || !engine) return document.querySelector('#cover span')?.textContent || 'loading'; if(!booting){go(17);booting=true;}"+script+"\nreturn await verify();",arguments:[:],in:nil,in:.page) { result in
    switch result{
    case .failure(let err): print("JS error",(err as NSError).userInfo);exit(1)
    case .success(let token):
       if token as? String == "MIB2_OK" {print("MIB2_OK");DispatchQueue.main.asyncAfter(deadline:.now()+0.4){capture()}}
       else {print("Wait", token as Any);DispatchQueue.main.asyncAfter(deadline:.now()+0.5){verify()}}
    }
 }
}
view.loadFileURL(url,allowingReadAccessTo:url)
DispatchQueue.main.asyncAfter(deadline:.now()+0.5){verify()}
DispatchQueue.main.asyncAfter(deadline:.now()+34){print("timeout");exit(2)}
app.run()
