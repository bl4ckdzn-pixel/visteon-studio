// Package the four Jetta views at a single scale per view. Work only on the
// UI23 copy of the atlas. Older benches may share a hard link to the base.
import Foundation
import CoreGraphics
import ImageIO

let lab = URL(fileURLWithPath: CommandLine.arguments[1], isDirectory: true)
let raw = lab.appendingPathComponent("arm.raw")
let table = lab.appendingPathComponent("ui_assets.h")
let marker = "// Discover Pro Jetta artwork\n"
let previous = try String(contentsOf: table, encoding: .utf8)
let base = previous.components(separatedBy: marker)[0]
func byteCount(_ header: String) -> Int {
    let bytes = header.split(separator:"\n").last { $0.hasPrefix("#define B8_BYTES ") }!
    return Int(bytes.split(separator:" ").last!)!
}
let original = try Data(contentsOf: raw, options: .mappedIfSafe)
precondition(original.count == byteCount(previous) && original.count >= byteCount(base))
var payload = Data()
var header = base + marker

func image(_ name: String) -> CGImage {
    let root = URL(fileURLWithPath: #filePath).deletingLastPathComponent()
    let file = root.appendingPathComponent("colab/\(name).png")
    guard let source = CGImageSourceCreateWithURL(file as CFURL, nil),
          let art = CGImageSourceCreateImageAtIndex(source, 0, nil) else { fatalError(file.path) }
    return art
}
func append(_ name: String, _ source: CGImage, _ bounds: CGRect, width: Int) {
    let view = source.cropping(to: bounds)!
    let height = Int((Double(width) * Double(view.height) / Double(view.width)).rounded())
    var pixels = Data(count: width * height * 4)
    pixels.withUnsafeMutableBytes { buffer in
        let context = CGContext(data: buffer.baseAddress, width: width, height: height,
            bitsPerComponent: 8, bytesPerRow: 4 * width, space: CGColorSpace(name: CGColorSpace.sRGB)!,
            bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
        context.interpolationQuality = .high
        context.draw(view, in: CGRect(x: 0, y: 0, width: width, height: height))
        if name == "ArtFrontGlass" {
            // The adjoining X of MAX extends into the lower-left padding.
            context.clear(CGRect(x:0,y:0,width:4,height:21))
        }
    }
    header += "static const B8Sprite dp\(name)={\(byteCount(base)+payload.count),\(width),\(height)};\n"
    payload.append(pixels)
}
let sheet = image("JettaDiscover")
precondition(sheet.width == 1254 && sheet.height == 1254)
append("Front", sheet, CGRect(x:60,y:76,width:1150,height:490), width:640)
append("Profile", sheet, CGRect(x:22,y:742,width:1216,height:416), width:646)
append("Rear", image("JettaRear"), CGRect(x:72,y:66,width:1630,height:796), width:640)
append("Roof", image("JettaRoof"), CGRect(x:98,y:60,width:1580,height:776), width:410)
// Heat shows only the front cushions. Balance fills the area below the
// title with both rows, keeping the original aspect ratio in each crop.
let front = image("Jetta2016GTIFront")
let top = image("Jetta2016GTITop")
precondition(top.width == 1254 && top.height == 1254)
append("CabinFront", front, CGRect(x:0,y:0,width:front.width,height:front.height), width:772)
append("CabinSeats", top, CGRect(x:0,y:316,width:1254,height:536), width:800)
append("CabinBalance", top, CGRect(x:0,y:318,width:1254,height:936), width:560)
// Use the local PQ originals at native size. Their order is the same as modes[].
// Skin 0 contains development placeholders with visible labels.
let resources = URL(fileURLWithPath: #filePath).deletingLastPathComponent()
    .deletingLastPathComponent().deletingLastPathComponent()
    .appendingPathComponent("emulator/mib-reference/skin1-images-reference-png")
func originalSprite(_ name: String, _ id: Int, scene: Bool = false, width: Int? = nil, region: CGRect? = nil) {
    let url = resources.appendingPathComponent(String(format:"%05d.png", id))
    guard let src = CGImageSourceCreateWithURL(url as CFURL, nil),
          let img = CGImageSourceCreateImageAtIndex(src, 0, nil) else { fatalError(url.path) }
    if scene { precondition(img.width == 780 && img.height == 342, url.path) }
    let bounds = region ?? CGRect(x:0,y:0,width:img.width,height:img.height)
    append(name, img, bounds, width:width ?? Int(bounds.width))
}
// Use only the windshield symbol. The MAX label would imply full fan speed.
originalSprite("ArtFrontGlass", 1197, region: CGRect(x:37,y:0,width:39,height:39))
for (i, id) in [1910,1911,1906,1902,1908].enumerated() {
    originalSprite("Scene\(i)", id, scene:true)
}
for (i, id) in [1459,1463,1447,1433,1451].enumerated() {
    originalSprite("Mode\(i)", id, scene:false)
}
// DISCOVER_STOCK
// Stock menu artwork includes its own highlights, shadows and transparent
// padding. Keep the original pixels when the icon fits the display.
let stock: [(String,Int)] = [
 ("Radio",1550),("Media",1561),("Online",1558),("Connect",1568),
 ("Phone",1556),("Car",1566),("Nav",1557),("Traffic",1551),
 ("TV",1552),("Photo",1555),("Setup",1554),("Sound",1553),("Climate",1564),
 ("HeatLeft",563),("HeatRight",562),
 ("ClimateHeatLeft",1192),("ClimateHeatRight",1193),
 ("Recirc",789),("RearGlass",556),("Fan",501),
 ("Road",1749),("Handset",1707),("Manual",867),("List",871),("Gears",837),
 ("Selection",853),("Fuel",1008),("Note",843),("RadioSmall",841),
 ("Album",1794),("Aux",1808),("Wireless",1797),("Photos",383),
 ("LeftSpin",1283),("RightSpin",1282),("Fit",1281),("POI",307),
 ("EcoText",1312),("Coast",1326),("Revs",1323),("Economy",1325),
 ("TimerPlay",1087),("TimerPause",1091),("TimerNew",1093),
 ("TimerReset",1095),("Coolant",1100),("OilTemp",1098),("FM",916),
 ("Check",121),("Warning",122),("Marker",305),("StatusCar",76),
 ("ArrowUp",491),("ArrowDown",495),("CarPlay",1495),("Android",1493),("Mirror",1494)
]
for (name,id) in stock { originalSprite("Art"+name,id,scene:false) }
// These are layers of the original instruments, including the open spaces
// for live angle, temperature and distance readings.
let layers: [(String,Int,Int)] = [
 ("Thermometer",1750,206), ("Meter",1751,206), ("SteeringRing",1754,206),
 ("SteeringWheel",1765,206), ("SteeringInner",1753,206), ("Pointers",1752,206),
 ("CompassFrame",1757,206), ("CompassFace",1755,206), ("North",1756,206),
 ("SideDial",1745,249),("IdleDial",1744,249),("Stopwatch",1709,231),
 ("StationTile",1675,139),("HomeAudio",1794,98),("HomeAux",1808,98),("HomeBT",1797,98)
]
for (name,id,w) in layers { originalSprite("Art"+name,id,width:w) }
let size = byteCount(base) + payload.count
header += "#undef B8_BYTES\n#define B8_BYTES \(size)\n"
if original.count != size || !original.suffix(payload.count).elementsEqual(payload) {
    var output = original.prefix(byteCount(base))
    output.append(payload)
    try output.write(to: raw, options: .atomic)
}
if previous != header { try header.write(to: table, atomically: true, encoding: .utf8) }
