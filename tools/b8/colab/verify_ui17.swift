// From the repository root after make-mib2.sh, run swift tools/b8/colab/verify_ui17.swift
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
config.userContentController.addUserScript(WKUserScript(source:"window.jettaIntegrated=true;window.studioErrors=[];window.addEventListener('error',e=>studioErrors.push([e.message,e.lineno]));window.addEventListener('unhandledrejection',e=>studioErrors.push(String(e.reason)))",injectionTime:.atDocumentStart,forMainFrameOnly:true))
let size=CGRect(x:0,y:0,width:800,height:480)
let view=WKWebView(frame:size,configuration:config)
let window=NSWindow(contentRect:size,styleMask:[.titled,.closable],backing:.buffered,defer:false)
window.title="Visteon Studio · Teste de fluidez"
window.contentView=view;window.center();window.orderFront(nil)
let root=URL(fileURLWithPath:FileManager.default.currentDirectoryPath)
let url=root.appendingPathComponent("dist/Visteon Studio MIB2.app/Contents/Resources/MIB2-Jetta.html")
let original=try String(contentsOf:url,encoding:.utf8)
view.loadHTMLString(original.replacingOccurrences(of:"STUDIO_OPTIONS_BASE64",with:""),baseURL:url.deletingLastPathComponent())
let script="""
const check=(v,n)=>{if(!v)throw new Error(n+' '+view+' '+JSON.stringify(studioErrors))};
const wait=ms=>new Promise(r=>setTimeout(r,ms)),tap=id=>glass.querySelector('[data-do="'+id+'"]').click();
for(let attempt=0;attempt<60 && (!engine||booting);attempt++)await wait(150);check(engine && !booting && document.body.classList.contains('integrated'),'start '+!!engine+' '+booting+' '+document.body.className+' '+document.querySelector('#cover span')?.textContent);
for(const [i,v] of ['','overview','fm','media','phone','app','stateVW','gli','sound','setup'].entries()){
 jettaKey17(i);check(view===v,'key '+i)
}
tap('go:13');check(view==='colors17','color');tap('color17:3');check(prefs8.visual[0]==='8','swatch');
tap('color17:auto');check(prefs8.visual[1]==='1','auto');
const r=document.querySelector('#level17');r.value=4;r.dispatchEvent(new Event('input',{bubbles:true}));check(prefs8.visual[2]==='4','brightness');
tap('color17:theme');tap('color17:mono');tap('color17:19');check(prefs8.menuTone===19,'mono');tap('color17:multi');check(prefs8.menuTone===-1,'multi');
tap('color17:back');tap('setup');check(view==='setup','back');
jettaKey17(6);await wait(380);
const aspect=()=>{const box=glass.querySelector('.frontVW').getBoundingClientRect();return box.width/box.height};
const ar=aspect();restRail();await wait(380);check(Math.abs(ar-aspect())<.01 && glass.querySelector('.bar').offsetHeight===52,'compact '+ar+' '+aspect());
tap('carMenu');tap('gli');tap('chooseDial:1');tap('skin33:2');check(prefs8.dialFace[1]===2,'face');tap('chooseDial:1');tap('readings33');tap('pickDial:9');check(prefs8.dials[1]===9,'reading');
jettaKey17(6);tap('openHealth');check(view==='health','components');
for(const name of [...vehicleViews,'map','overview','sound','setup']){show(name);check(view===name && glass.children.length>0,name)}
jettaKey17(10);check(sleeping32,'standby');jettaKey17(1);check(!sleeping32 && view==='overview','wake');
const layout=sticky[5];tap('arrange');check(layout!==sticky[5],'home');tap('arrange');tap('arrange');check(sticky[5]===layout,'layouts');
tap('homeEdit');tap('homePick:2');check(new Set(prefs8.homeSlots).size===3 && prefs8.homeSlots[2]==='journeyVW','home slots');
show('online');tap('poi:2');check(view==='map'&&route10.stop===2,'map');tap('navGo');move10(19);check(route10.km>0,'route');tap('zoomIn');check(route10.zoom===1.5,'zoom');
tap('roads');tap('reroute');check(route10.detour,'detour');
go(0);go(9);await wait(760);check(engine.page()===9&&!outgoing20,'slide');go(0);await wait(760);check(engine.page()===0&&!outgoing20,'back slide');
check(!studioErrors.length,'errors');return 'PASS '+ar
"""
DispatchQueue.main.asyncAfter(deadline:.now()+3.6){
 view.callAsyncJavaScript(script,arguments:[:],in:nil,in:.page){ result in
 switch result{case .failure(let err):print((err as NSError).userInfo.description.prefix(650));exit(1)
 case .success(let token):print(token as Any);exit(0)}
 }}
DispatchQueue.main.asyncAfter(deadline:.now()+25){exit(2)}
app.run()
