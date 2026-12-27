import Foundation
import CoreGraphics
import ImageIO
// Restrict decorative graphics to matched empty-state screens. Never cover a playing track or incoming call.
let from = "docs/performance-native/qemu-pt-final/"
let en = "docs/emulacao-executivo/"
var out = "/* Native screens, 800 x 480. */\n"
for (key,suffix,english,area) in [("media","media","1-MEDIA",[560,130,705,300]),("phone","phone","2-PHONE",[590,186,703,316]),("app","app","3-APP",[155,124,646,205])] {
    for (locale, path) in [("pt",from+"pt-"+suffix+".png"),("en",key=="app" ? en+"menu-"+english+".png" : from+"pt-"+suffix+".png")] {
        let url=URL(fileURLWithPath:path)
        let source=CGImageSourceCreateWithURL(url as CFURL,nil)!
        let img=CGImageSourceCreateImageAtIndex(source,0,nil)!
        precondition(img.width==800 && img.height==480)
        var buf=[UInt8](repeating:0,count:800*480*4)
        buf.withUnsafeMutableBytes { b in
            let c=CGContext(data:b.baseAddress,width:800,height:480,bitsPerComponent:8,bytesPerRow:3200,space:CGColorSpaceCreateDeviceRGB(),bitmapInfo:CGImageAlphaInfo.premultipliedLast.rawValue)!
            c.draw(img,in:CGRect(x:0,y:0,width:800,height:480))
        }
        var pts=[String]()
        for y in area[1]..<area[3] {for x in area[0]..<area[2] {
            let i=(y*800+x)*4
            if min(buf[i],buf[i+1],buf[i+2])>175 {pts.append("{\(x),\(y)}")}
        }}
        precondition(pts.count>32,path)
        out += "static const struct vpoint b8_\(key)_\(locale)[32]={"+(0..<32).map{pts[$0*pts.count/32]}.joined(separator:",")+"};\n"
    }
}
try out.write(toFile:"emulator/b8-lab/b8frames.h",atomically:true,encoding:.utf8)
