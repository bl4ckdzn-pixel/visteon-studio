import Foundation
import CoreText
import CoreGraphics
let cw=24, ch=32, cols=16, rows=6, w=24*16, h=32*6
var pixels=[UInt8](repeating:0,count:w*h)
pixels.withUnsafeMutableBytes { ptr in
    let ctx=CGContext(data:ptr.baseAddress,width:w,height:h,bitsPerComponent:8,bytesPerRow:w,space:CGColorSpaceCreateDeviceGray(),bitmapInfo:CGImageAlphaInfo.none.rawValue)!
    ctx.setFillColor(gray:0,alpha:1);ctx.fill(CGRect(x:0,y:0,width:w,height:h))
    let font=CTFontCreateWithName("Menlo-Bold" as CFString,22,nil)
    for i in 0..<96 {
        let str=String(UnicodeScalar(i+32)!)
        let attrs=[kCTFontAttributeName:font,kCTForegroundColorAttributeName:CGColor(gray:1,alpha:1)] as CFDictionary
        let line=CTLineCreateWithAttributedString(CFAttributedStringCreate(nil,str as CFString,attrs))
        ctx.textPosition=CGPoint(x:(i%cols)*cw+3,y:h-(i/cols+1)*ch+7)
        CTLineDraw(line,ctx)
    }
}
try Data(pixels).write(to:URL(fileURLWithPath:CommandLine.arguments[1]))
