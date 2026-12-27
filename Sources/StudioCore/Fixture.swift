import Foundation

/// Synthetic package with the documented structure and none of the original content.
public enum SyntheticFirmware {
    public static func make(version: String = "5516", packType: String = "VW_PQ_PSS", tint: UInt8 = 0) -> Data {
        var tar = TarFixtureWriter()
        tar.add("config.txt", Data("kernel_update:0\nbootloader_update:0\nvip_update:0\nbt_update:0\nmiddleware_update:1\n[file]:[opt]\n".utf8))
        tar.add("script/before_app_update.sh", Data("#!/bin/sh\n# sintetico\n".utf8))
        tar.add("script/after_app_update.sh", Data("#!/bin/sh\n# sintetico\n".utf8))
        tar.add("opt/stdplus.ini", Data("[Version]\nAP_VER=0.0.0.0\nCUSTM_PQ=\(version)\n[Upgrade]\nPACK_TYPE=\(packType)\n".utf8))

        var textures: [(String, Int, Int, PixelFormat, Data)] = []
        for (i, spec) in [("img_demo_background", 160, 96), ("img_demo_button", 96, 48), ("img_demo_icon", 48, 48)].enumerated() {
            let (name, w, h) = spec
            var rgba: [UInt8] = []
            for y in 0..<h {
                for x in 0..<w {
                    let edge = x < 3 || y < 3 || x >= w - 3 || y >= h - 3
                    rgba += edge ? [47, 184, 230, 255] : [UInt8(20 + y), UInt8(40 + i * 30) &+ tint, 90, 255]
                }
            }
            textures.append(("gresfiles/\(name)_ovg.bin", w, h, .rgba8888, OVG.encodeRLE(rgba: rgba, format: .rgba8888)))
        }
        tar.add("opt/hmi", elf(textures))
        for t in textures { tar.add("opt/" + t.0, t.4) }
        return tar.finish()
    }

    static func elf(_ textures: [(String, Int, Int, PixelFormat, Data)]) -> Data {
        func le16(_ v: Int) -> [UInt8] { [UInt8(v & 255), UInt8(v >> 8 & 255)] }
        func le32(_ v: Int) -> [UInt8] { le16(v & 0xffff) + le16(v >> 16) }
        let base = 0x8000, table = 0x100
        let strings = table + textures.count * 24 + 4
        var names: [UInt8] = [], rows: [UInt8] = []
        for (path, w, h, format, body) in textures {
            rows += [format.rawValue, 2] + [UInt8](repeating: 0, count: 6) + le32(body.count) + le16(w) + le16(h)
            rows += le32(0xff00_0000) + le32(base + strings + names.count)
            names += Array(path.utf8) + [0]
        }
        let total = strings + names.count
        var head: [UInt8] = [0x7f, 0x45, 0x4c, 0x46, 1, 1, 1] + [UInt8](repeating: 0, count: 9)
        head += le16(2) + le16(40) + le32(1) + le32(base) + le32(52) + le32(0) + le32(0)
        head += le16(52) + le16(32) + le16(1) + le16(0) + le16(0) + le16(0)
        head += le32(1) + le32(0) + le32(base) + le32(base) + le32(total) + le32(total) + le32(5) + le32(0x8000)
        head += [UInt8](repeating: 0, count: table - head.count)
        return Data(head + rows + [0, 0, 0, 0] + names)
    }
}
