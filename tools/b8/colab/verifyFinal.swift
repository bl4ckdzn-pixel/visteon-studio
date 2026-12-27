import AppKit
import WebKit
import Foundation
let app=NSApplication.shared
app.setActivationPolicy(.accessory)
let storageKey="mib2.tests."+UUID().uuidString
let scratchStore=UserDefaults(suiteName:storageKey)!
defer { scratchStore.removePersistentDomain(forName:storageKey) }
private final class StudioPageStore: NSObject, WKScriptMessageHandler {
    func userContentController(_ controller: WKUserContentController, didReceive message: WKScriptMessage) {
        guard message.frameInfo.isMainFrame, message.name == "studioSave",
              let raw = message.body as? String, raw.utf8.count <= 32000,
              let data = raw.data(using: .utf8),
              let object = try? JSONSerialization.jsonObject(with: data) as? [String:Any],
              let pages = object["pages"] as? [Any], pages.count <= 30,
              let lang = object["lang"] as? Int, (0...2).contains(lang) else { return }
        scratchStore.set(data, forKey:"mib2.studio.v10")
        scratchStore.set(lang, forKey:"mib2.language")
    }
}

let config=WKWebViewConfiguration()
config.websiteDataStore = .nonPersistent()
config.userContentController.add(StudioPageStore(), name:"studioSave")
config.userContentController.addUserScript(WKUserScript(source:"window.studioErrors=[];window.addEventListener('error',e=>studioErrors.push([e.message,e.lineno]));window.addEventListener('unhandledrejection',e=>studioErrors.push(String(e.reason)))",injectionTime:.atDocumentStart,forMainFrameOnly:true))
let size=CGRect(x:0,y:0,width:874,height:677)
let view=WKWebView(frame:size,configuration:config)
let window=NSWindow(contentRect:size,styleMask:[.titled,.closable],backing:.buffered,defer:false)
window.title="Visteon Studio · Teste de fluidez"
window.contentView=view;window.center();window.orderFront(nil)
let root=URL(fileURLWithPath:FileManager.default.currentDirectoryPath)
let url=root.appendingPathComponent("dist/Visteon Studio MIB2.app/Contents/Resources/MIB2-Jetta.html")
let script=try String(contentsOfFile:"tools/b8/colab/verifyFinal.js",encoding:.utf8)
let dest=root.appendingPathComponent("docs/b8-lab/colab/br10/final/")
let pages=["go(1)","go(13)","show('fm')","show('ac')","show('custom')","show('new')","show('prefs')","go(0)","go(3)","show('setup')","show('comfort')","go(6)","show('map')","show('roads')","show('online')","show('sound')","show('eco')","show('places')","show('media')","go(14)","go(4)","show('lang')","show('phone')"]
func capture(_ i:Int){
 if i==pages.count{
   print("WebKit screens",i)
   guard let prefs=scratchStore.data(forKey:"mib2.studio.v10"),let object=try? JSONSerialization.jsonObject(with:prefs) as? [String:Any],let items=object["pages"] as? [[String:Any]],items.first?["title"] as? String=="Jetta TSI" else {print("NATIVE SAVE FAILED");exit(1)}
   view.loadHTMLString(original.replacingOccurrences(of:"STUDIO_OPTIONS_BASE64",with:prefs.base64EncodedString()),baseURL:url.deletingLastPathComponent())
   DispatchQueue.main.asyncAfter(deadline:.now()+5.5) {
      view.evaluateJavaScript("Boolean(engine&&prefs8.pages.length===1&&prefs8.pages[0].title==='Jetta TSI'&&prefs8.pages[0].items[3]==='power'&&prefs8.stations[14]===948&&prefs8.lang===0)"){token,err in
       print("Reload",token as Any,err as Any)
       scratchStore.removePersistentDomain(forName:storageKey)
       exit((token as? Bool)==true ? 0:1)
      }
   }
   return
 }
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
 view.callAsyncJavaScript("if (typeof engine === 'undefined'||!engine||!document.querySelector('#cover').hidden) return JSON.stringify(window.studioErrors)+(document.querySelector('#cover span')?.textContent || document.readyState);"+script+"\nreturn await verify();",arguments:[:],in:nil,in:.page){result in
    switch result{
    case .failure(let err): print("JS error",String(describing:(err as NSError).userInfo).prefix(500));exit(1)
    case .success(let token):
       let value=(token as? String) ?? "-"
       if value.hasPrefix("PASS"){print(value);capture(0)}
       else {print("Wait",value.prefix(220));DispatchQueue.main.asyncAfter(deadline:.now()+0.6){verify()}}
    }
 }
}
let original=try String(contentsOf:url,encoding:.utf8)
view.loadHTMLString(original.replacingOccurrences(of:"STUDIO_OPTIONS_BASE64",with:""),baseURL:url.deletingLastPathComponent())
DispatchQueue.main.asyncAfter(deadline:.now()+0.65){verify()}
DispatchQueue.main.asyncAfter(deadline:.now()+78){print("timeout");exit(2)}
app.run()
