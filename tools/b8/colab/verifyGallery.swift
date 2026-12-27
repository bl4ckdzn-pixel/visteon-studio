import AppKit
import WebKit
import Foundation
let app=NSApplication.shared
app.setActivationPolicy(.prohibited)
let cfg=WKWebViewConfiguration()
cfg.websiteDataStore = .nonPersistent()
let v=WKWebView(frame:NSRect(x:0,y:0,width:1130,height:722),configuration:cfg)
let root=URL(fileURLWithPath:FileManager.default.currentDirectoryPath)
let page=root.appendingPathComponent("dist/Galeria-MIB2-BR10.html")
v.loadFileURL(page, allowingReadAccessTo:page)
let test="""
(()=>{
 const studio=visible.length;
 if(studio!==23)throw Error('Studio '+studio);
 document.querySelector('[data-tab=QEMU]').click();
 const guest=visible.length;
 if(guest<40)throw Error('QEMU '+guest);
 const input=document.querySelector('input');
 input.value='oleo'; input.dispatchEvent(new Event('input'));
 if(visible.length!==1)throw Error('Search '+visible.length);
 visible[0].click();if(!dlg.open)throw Error('Modal');
 document.querySelector('#close').click();if(dlg.open)throw Error('Dismiss');
 input.value='';input.dispatchEvent(new Event('input'));visible[0].click();document.querySelector('#next').click();
 if(selected!==1)throw Error('Gallery next');
 return 'PASS Studio '+studio+' QEMU '+guest;
})()
"""
func run(_ tick:Int){
    if tick>50 { print("TIMEOUT");exit(1) }
    DispatchQueue.main.asyncAfter(deadline:.now()+0.3) {
        v.evaluateJavaScript("typeof visible==='object' && visible.length>0"){ ready,err in
            if (ready as? Bool) != true {run(tick+1);return}
            v.evaluateJavaScript(test){ ok,e in
                if let s=ok as? String, s.hasPrefix("PASS") {print(s);exit(0)}
                print(e as Any);exit(2)
            }
        }
    }
}
run(0)
app.run()
