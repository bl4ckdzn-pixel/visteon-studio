import Foundation
import CoreText
import CoreGraphics
// Load the user's own face for B8 only. No system-wide registration.
let b8Face: CGFont? = {
    guard CommandLine.arguments.count > 2 else { return nil }
    guard let src=CGDataProvider(url:URL(fileURLWithPath:CommandLine.arguments[2]) as CFURL),
          let face=CGFont(src) else { fatalError("Fonte B8 indisponível") }
    return face
}()
// The Discover bench has its own atlas. Render directly in the target pixel
// grid, with the original font's stem widths and no desktop emboldening.
let discover = CommandLine.arguments.dropFirst(3).contains("--discover")
if discover && b8Face?.postScriptName as String? != "VWThesisMIBRegular" {
    fatalError("A bancada Discover requer VWThesis MIB Regular")
}
let sizes:[CGFloat] = discover ? [21,29,35,49] : b8Face == nil ? [16,22,32,45] : [20,26,35,49]
let n=224, cell=64
var advances=[UInt8](repeating:0,count:sizes.count*n)
var atlas=[UInt8](repeating:0,count:sizes.count*n*cell*cell)
for (level,size) in sizes.enumerated() {
    let font=b8Face.map { CTFontCreateWithGraphicsFont($0,size,nil,nil) } ?? CTFontCreateWithName((level<2 ? "HelveticaNeue-Medium" : "HelveticaNeue-Bold") as CFString,size,nil)
    for i in 0..<n {
        let s=String(UnicodeScalar(i+32)!)
        let attrs=[kCTFontAttributeName:font,kCTForegroundColorAttributeName:CGColor(gray:1,alpha:1)] as CFDictionary
        let line=CTLineCreateWithAttributedString(CFAttributedStringCreate(nil,s as CFString,attrs))
        let idx=level*n+i
        advances[idx]=UInt8(max(1,min(59,ceil(CTLineGetTypographicBounds(line,nil,nil,nil))+(b8Face == nil ? 1 : 0))))
        if discover {
            advances[idx]=UInt8(max(1,min(59,CTLineGetTypographicBounds(line,nil,nil,nil).rounded())))
        }
        atlas.withUnsafeMutableBytes { ptr in
            let ctx=CGContext(data:ptr.baseAddress!.advanced(by:idx*cell*cell),width:cell,height:cell,bitsPerComponent:8,bytesPerRow:cell,space:CGColorSpaceCreateDeviceGray(),bitmapInfo:CGImageAlphaInfo.none.rawValue)!
            ctx.setAllowsAntialiasing(true);ctx.setShouldAntialias(true)
            if discover {
                ctx.setAllowsFontSmoothing(false)
                ctx.setShouldSmoothFonts(false)
            }
            ctx.textPosition=CGPoint(x:1,y:CGFloat(cell)-2-CTFontGetAscent(font))
            CTLineDraw(line,ctx)
        }
    }
}
var data=Data(advances);data.append(contentsOf:atlas)
try data.write(to:URL(fileURLWithPath:CommandLine.arguments[1]))
