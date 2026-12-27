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
window.contentView=view;window.center();window.makeKeyAndOrderFront(nil);app.activate(ignoringOtherApps:true)
let root=URL(fileURLWithPath:FileManager.default.currentDirectoryPath)
let url=root.appendingPathComponent("docs/b8-lab/br12/web/MIB2-Jetta.html")
let script=try String(contentsOfFile:"tools/b8/colab/verifyFinal.js",encoding:.utf8)
let dest=root.appendingPathComponent("docs/b8-lab/br12/retina/")
let pages=["go(0)","go(9)","go(3)","go(1)","show('service')","go(16)","show('app')","show('sound')","show('balance')","show('setup')","show('ac');prefs8.air=1;prefs8.temp=[16.5,26.5];renderView()","prefs8.air=2;prefs8.temp=[17,26];renderView()","restRail()","go(3);restRail()","go(16);restRail()","go(2);restRail()","show('fm');restRail()","go(1);restRail()","go(0);restRail()","show('sound');restRail()","selected12=0;show('health')","action12('demo');","action12('part',1)","action12('part',2)","action12('demo')","action12('part',3)","action12('part',4)","action12('part',5)","action12('part',0);restRail()","action12('part',1);action12('demo')","action12('part',0);action12('demo')","action12('part',2);action12('demo')","action12('part',0);action12('closeUp')","action12('demo')","action12('part',1);action12('closeUp')","action12('part',2);action12('closeUp')","go(1);action('carMenu')","show('journeyVW')","show('parkVW')","show('offroadVW')","show('eco')","show('map');action('compassVW')","go(1);restRail()","show('journeyVW');restRail()","show('health');action('part:4');action('closeUp')","go(13)","engine.press(440,32);draw(true)","engine.press(492,280);draw(true);go(0)","route10.zoom=1;compassOpen=false;show('map')","go(14)","go(17)","show('profileName')","go(16)","show('homeEdit')","go(2)"]
func capture(_ i:Int){
 if i==pages.count{
   print("WebKit screens",i,"visible",window.occlusionState.contains(.visible))
   guard let prefs=scratchStore.data(forKey:"mib2.studio.v10"),let object=try? JSONSerialization.jsonObject(with:prefs) as? [String:Any],let items=object["pages"] as? [[String:Any]],items.first?["title"] as? String=="Jetta TSI" else {print("NATIVE SAVE FAILED");exit(1)}
   view.loadHTMLString(original.replacingOccurrences(of:"STUDIO_OPTIONS_BASE64",with:prefs.base64EncodedString()),baseURL:url.deletingLastPathComponent())
   DispatchQueue.main.asyncAfter(deadline:.now()+5.5) {
      view.evaluateJavaScript("Boolean(engine&&prefs8.pages.length===1&&prefs8.pages[0].title==='Jetta TSI'&&prefs8.pages[0].items[3]==='power'&&prefs8.stations[14]===948&&prefs8.lang===0&&prefs8.profileName==='João'&&prefs8.menuTone===7&&engine.menuTone()===7)"){token,err in
       print("Reload",token as Any,err as Any)
       scratchStore.removePersistentDomain(forName:storageKey)
       exit((token as? Bool)==true ? 0:1)
      }
   }
   return
 }
 view.evaluateJavaScript(pages[i]){ _,err in
    if let err{print(err);exit(1)}
    DispatchQueue.main.asyncAfter(deadline:.now()+0.38){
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
DispatchQueue.main.asyncAfter(deadline:.now()+180){print("timeout");exit(2)}
app.run()
