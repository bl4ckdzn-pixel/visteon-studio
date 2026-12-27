import Foundation
import CoreGraphics
import ImageIO
let root = URL(fileURLWithPath: FileManager.default.currentDirectoryPath)
let out = root.appendingPathComponent("emulator/b8-lab")
var blob = Data()
var symbols = "// Images from the locally supplied PQ P0478T resource pack.\n"
func sprite(_ name:String,_ id:Int,_ width:Int,_ height:Int,_ skin:Int=1,trim:Bool=false,srcURL:URL?=nil) {
    let f=srcURL ?? root.appendingPathComponent(String(format:"emulator/mib-reference/skin%d-images-reference-png/%05d.png",skin,id))
    guard let src=CGImageSourceCreateWithURL(f as CFURL,nil), var img=CGImageSourceCreateImageAtIndex(src,0,nil) else {fatalError(f.path)}
    if f.lastPathComponent == "JettaViews.png" {
        let region = name=="side" ? CGRect(x:850,y:73,width:810,height:300) : CGRect(x:0,y:16,width:810,height:390)
        img=img.cropping(to:region)!
    }
    if f.lastPathComponent == "glyphs.png" {
        img=img.cropping(to:CGRect(x:(id%5)*280,y:(id/5)*228,width:280,height:228))!
    }
    if f.lastPathComponent == "modes.webp" {
        let y=[0,281,561,841,1122][id]
        img=img.cropping(to:CGRect(x:38,y:y+2,width:950,height:274))!
    }
    // Use the two independent panes of the MK6.5 artwork, retaining the native aspect ratio.
    if f.lastPathComponent == "Jetta65.jpg" {
        let h=img.height
        let first=name=="cabin" ? h*494/1000 : 0
        let last=name=="cabin" ? h : h*485/1000
        img=img.cropping(to:CGRect(x:0,y:first,width:img.width,height:last-first))!
    }
    if trim {
        let w=img.width,h=img.height
        var s=[UInt8](repeating:0,count:w*h*4)
        s.withUnsafeMutableBytes { b in
            let ctx=CGContext(data:b.baseAddress,width:w,height:h,bitsPerComponent:8,bytesPerRow:w*4,space:CGColorSpaceCreateDeviceRGB(),bitmapInfo:CGImageAlphaInfo.premultipliedLast.rawValue)!
            ctx.draw(img,in:CGRect(x:0,y:0,width:w,height:h))
        }
        var x1=w,x2=0,y1=h,y2=0
        for y in 0..<h {for x in 0..<w where s[4*(w*y+x)+3]>45 {x1=min(x1,x);x2=max(x2,x);y1=min(y1,y);y2=max(y2,y)}}
        if x1<x2 && y1<y2 {img=img.cropping(to:CGRect(x:x1,y:y1,width:x2-x1+1,height:y2-y1+1))!}
    }
    var pixels=[UInt8](repeating:0,count:width*height*4)
    let scale=min(Double(width)/Double(img.width),Double(height)/Double(img.height))
    let dw=Double(img.width)*scale,dh=Double(img.height)*scale
    pixels.withUnsafeMutableBytes { b in
        let ctx=CGContext(data:b.baseAddress,width:width,height:height,bitsPerComponent:8,bytesPerRow:width*4,space:CGColorSpaceCreateDeviceRGB(),bitmapInfo:CGImageAlphaInfo.premultipliedLast.rawValue)!
        ctx.interpolationQuality = .high
        ctx.draw(img,in:CGRect(x:(Double(width)-dw)/2,y:(Double(height)-dh)/2,width:dw,height:dh))
    }
    symbols += "static const B8Sprite b8_\(name)={\(blob.count),\(width),\(height)};\n"
    blob.append(contentsOf:pixels)
}
let art11=root.appendingPathComponent("tools/b8/Art11")
let icons=art11.appendingPathComponent("glyphs.png")
let bodywork=root.appendingPathComponent("tools/b8/colab/JettaViews.png")
for (id,name) in ["radio", "media", "net", "connect", "phone", "auto", "navigation", "traffic", "sound", "journey", "performance", "sport", "lighting", "welcome", "instruments", "setup", "eco", "comfort", "normal", "individual"].enumerated() {
    sprite(name,id,70,57,srcURL:icons)
}
for i in 0..<5 {sprite("scene"+String(i),i,800,231,srcURL:art11.appendingPathComponent("modes.webp"))}
sprite("tile",1671,188,162)
sprite("shine",1670,188,162)
let jetta=root.appendingPathComponent("tools/b8/colab/Jetta65.jpg")
sprite("sedan",0,468,278,srcURL:bodywork)
sprite("inspection",0,468,223,srcURL:root.appendingPathComponent("tools/b8/colab/JettaInspection.png"))
sprite("side",0,392,145,srcURL:bodywork)
sprite("scale",1751,250,250)
sprite("redscale",1750,250,250)
sprite("ring",1745,220,220)
for (name,id) in [("coolant",1100),("oil",1098),("flag",1433),("gas",1008),("car",1664),("gear",1650),("pick",1659),("speaker",1649),("handset",1652),("play",1658),("wifi",1655),("stopwatch",1089)] {
  let symbol=["car":5,"gear":15,"pick":14,"speaker":8,"handset":4,"play":1,"wifi":2,"flag":11,"gas":9]
  if let ix=symbol[name] {sprite("mini_"+name,ix,38,35,srcURL:icons)}
  else {sprite("mini_"+name,id,38,35,trim:true)}
}
// Shape the turbine and dual flags at their actual display sizes.
func indicator(_ name:String,_ w:Int,_ h:Int,_ flags:Bool=false) {
    var rgba=[UInt8](repeating:0,count:w*h*4)
    rgba.withUnsafeMutableBytes { bytes in
        let c=CGContext(data:bytes.baseAddress,width:w,height:h,bitsPerComponent:8,bytesPerRow:w*4,space:CGColorSpaceCreateDeviceRGB(),bitmapInfo:CGImageAlphaInfo.premultipliedLast.rawValue)!
        c.translateBy(x:CGFloat(w)/2,y:CGFloat(h)/2)
        let k=CGFloat(h)/60
        c.scaleBy(x:k,y:-k)
        c.setLineWidth(3.3)
        c.setStrokeColor(gray:1,alpha:1)
        c.setFillColor(gray:1,alpha:1)
        c.setLineJoin(.round)
        c.setLineCap(.round)
        if flags {
            for direction: CGFloat in [-1,1] {
                c.saveGState()
                c.scaleBy(x:direction,y:1)
                c.move(to:CGPoint(x:-18,y:25));c.addLine(to:CGPoint(x:4,y:-15));c.strokePath()
                c.translateBy(x:4,y:-15)
                c.rotate(by:-0.46)
                c.setLineWidth(2);c.stroke(CGRect(x:0,y:0,width:24,height:16))
                for r in 0..<3 {for j in 0..<5 where (r+j)%2==0 {
                    c.fill(CGRect(x:CGFloat(j)*4.8,y:CGFloat(r)*5.33,width:4.9,height:5.45))
                }}
                c.restoreGState()
            }
        } else {
            c.move(to:CGPoint(x:1,y:-24));c.addLine(to:CGPoint(x:28,y:-24));c.addLine(to:CGPoint(x:28,y:-12));c.addLine(to:CGPoint(x:18,y:-12))
            c.addCurve(to:CGPoint(x:0,y:24),control1:CGPoint(x:31,y:6),control2:CGPoint(x:17,y:24))
            c.addCurve(to:CGPoint(x:1,y:-24),control1:CGPoint(x:-33,y:24),control2:CGPoint(x:-33,y:-24));c.strokePath()
            c.strokeEllipse(in:CGRect(x:-15,y:-14,width:29,height:29))
            c.fillEllipse(in:CGRect(x:-4,y:-3,width:7,height:7))
            c.setLineWidth(2.5)
            for _ in 0..<7 {
                c.move(to:CGPoint(x:0,y:0));c.addQuadCurve(to:CGPoint(x:11,y:6),control:CGPoint(x:9,y:0));c.strokePath()
                c.rotate(by:2 * .pi / 7)
            }
        }
    }
    symbols += "static const B8Sprite b8_\(name)={\(blob.count),\(w),\(h)};\n"
    blob.append(contentsOf:rgba)
}
indicator("mini_turbo",38,35)
// Keep all graphics local to the guest. The selections are read from the 5532 cache.
sprite("cabin",0,400,209,srcURL:jetta)
sprite("gForce",1753,238,238)
sprite("sun",12,38,35,srcURL:icons)


sprite("panelCar",0,242,148,srcURL:bodywork)


let base=root.appendingPathComponent("emulator/rcd330-fw/build/cache")
let rawDir=try FileManager.default.contentsOfDirectory(at:base,includingPropertiesForKeys:nil).sorted{ $0.path < $1.path }.first{ $0.lastPathComponent.hasPrefix("std_plus_pss-6.5inch_5532_VW_PQ_ROW_LS_") }!.appendingPathComponent("stage/opt/gresfiles")
for (i,name) in ["Normal","GTI","R","R_Line","GTE","Alltrack"].enumerated() {
    let image=rawDir.appendingPathComponent("Startscreen_\(name).png")
    sprite("start\(i)",0,800,480,srcURL:image)
    sprite("thumb\(i)",0,410,246,srcURL:image)
}
symbols += "#define B8_BYTES \(blob.count)\n"
try blob.write(to:out.appendingPathComponent("b8.raw"),options:.atomic)
try symbols.write(to:out.appendingPathComponent("b8_assets.h"),atomically:true,encoding:.utf8)
print("Packed",blob.count)
