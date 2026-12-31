import Foundation
import ImageIO
import UniformTypeIdentifiers
import StudioCore

/// Write one decoded texture to a PNG. CoreGraphics lives in the CLI, not in
/// StudioCore, so the core stays portable and free of UI frameworks.
func writePNG(rgba: [UInt8], width: Int, height: Int, to url: URL) -> Bool {
    guard width > 0, height > 0, rgba.count == width * height * 4 else { return false }
    var data = rgba
    let cs = CGColorSpace(name: CGColorSpace.sRGB)!
    let info = CGBitmapInfo(rawValue: CGImageAlphaInfo.last.rawValue)
    guard let provider = CGDataProvider(data: Data(bytes: &data, count: data.count) as CFData),
          let img = CGImage(width: width, height: height, bitsPerComponent: 8, bitsPerPixel: 32,
                            bytesPerRow: width * 4, space: cs, bitmapInfo: info, provider: provider,
                            decode: nil, shouldInterpolate: false, intent: .defaultIntent),
          let dest = CGImageDestinationCreateWithURL(url as CFURL, UTType.png.identifier as CFString, 1, nil)
    else { return false }
    CGImageDestinationAddImage(dest, img, nil)
    return CGImageDestinationFinalize(dest)
}

/// Read a PNG back into top-to-bottom RGBA8888. CoreGraphics stays in the CLI.
func readPNG(_ url: URL) -> (rgba: [UInt8], width: Int, height: Int)? {
    guard let src = CGImageSourceCreateWithURL(url as CFURL, nil),
          let img = CGImageSourceCreateImageAtIndex(src, 0, nil) else { return nil }
    let (w, h) = (img.width, img.height)
    guard w > 0, h > 0 else { return nil }
    var rgba = [UInt8](repeating: 0, count: w * h * 4)
    let cs = CGColorSpace(name: CGColorSpace.sRGB)!
    let info = CGImageAlphaInfo.premultipliedLast.rawValue
    guard let ctx = rgba.withUnsafeMutableBytes({ p in
        CGContext(data: p.baseAddress, width: w, height: h, bitsPerComponent: 8, bytesPerRow: w * 4,
                  space: cs, bitmapInfo: info)
    }) else { return nil }
    ctx.draw(img, in: CGRect(x: 0, y: 0, width: w, height: h))
    return (rgba, w, h)
}

func fail(_ message: String) -> Never {
    FileHandle.standardError.write(Data((message + "\n").utf8))
    exit(1)
}

let args = Array(CommandLine.arguments.dropFirst())
do {
    switch (args.first, args.count) {
    case ("analyze"?, 2):
        let fw = try FirmwarePackage(url: URL(fileURLWithPath: args[1]))
        print("\(fw.name): \(fw.archive.entries.count) entradas, \(fw.byteCount) bytes\nSHA-256 \(fw.sha256)")
        print("Versão \(fw.customerVersion ?? "?") / \(fw.internalVersion ?? "?")  PACK_TYPE \(fw.packType ?? "?")  Texturas \(fw.textures.count)")
        for c in Compatibility.check(fw, for: UnitProfile()) { print("[\(c.status)] \(c.title): \(c.detail)") }
        let bad = fw.textures.filter { (try? fw.pixels($0)) == nil }
        print("Texturas decodificadas: \(fw.textures.count - bad.count)/\(fw.textures.count)")
    case ("diff"?, 3):
        let a = try FirmwarePackage(url: URL(fileURLWithPath: args[1])), b = try FirmwarePackage(url: URL(fileURLWithPath: args[2]))
        for c in FirmwareDiff.compare(a.archive, b.archive) { print("\(c.kind.rawValue)\t\(c.isCritical ? "CRÍTICO" : "-")\t\(c.path)") }
    case ("extract"?, 3...4):
        let withPNG = args.count == 4 && (args[3] == "--png" || args[3] == "-p")
        if args.count == 4 && !withPNG { fail("opção desconhecida: \(args[3]) (use --png)") }
        let fw = try FirmwarePackage(url: URL(fileURLWithPath: args[1]))
        let out = URL(fileURLWithPath: args[2])
        let manifest = try FileExtractor.extract(fw, to: out)
        try FileExtractor.sha256sum(manifest).write(to: out.appendingPathComponent("SHA256SUMS.txt"), atomically: true, encoding: .utf8)
        let enc = JSONEncoder(); enc.outputFormatting = [.prettyPrinted, .sortedKeys]; enc.dateEncodingStrategy = .iso8601
        try enc.encode(manifest).write(to: out.appendingPathComponent("manifest.json"))
        print("Pacote \(fw.name)\nSHA-256 \(fw.sha256)\nExtraídos \(manifest.files.count) arquivos em \(out.path)")
        if !manifest.skipped.isEmpty { print("Ignorados por caminho inseguro: \(manifest.skipped.count) — \(manifest.skipped.joined(separator: ", "))") }
        if withPNG {
            let dir = out.appendingPathComponent("_png"); try FileManager.default.createDirectory(at: dir, withIntermediateDirectories: true)
            var ok = 0
            for t in fw.textures {
                guard let px = try? fw.pixels(t) else { continue }
                let name = (t.path as NSString).lastPathComponent.replacingOccurrences(of: "_ovg.bin", with: "") + ".png"
                if writePNG(rgba: px, width: t.width, height: t.height, to: dir.appendingPathComponent(name)) { ok += 1 }
            }
            print("Texturas exportadas em PNG: \(ok)/\(fw.textures.count)")
        }
    case ("fixture"?, 2...4):
        try SyntheticFirmware.make(version: args.count > 2 ? args[2] : "5516", tint: args.count > 3 ? UInt8(args[3]) ?? 0 : 0)
            .write(to: URL(fileURLWithPath: args[1]))
    case ("export-gallery"?, 3):
        // vstudio export-gallery <base.tar> <pasta>: exporta TODAS as texturas em PNG
        // por categoria + copia PNGs e fontes crus do firmware + index.json.
        struct GalleryItem: Codable { let name, category, source: String; let width, height: Int?; let format: String?; let carArt: Bool }
        let fw = try FirmwarePackage(url: URL(fileURLWithPath: args[1]))
        let out = URL(fileURLWithPath: args[2])
        let fm = FileManager.default
        if fm.fileExists(atPath: out.path) {
            let existing = (try? fm.contentsOfDirectory(atPath: out.path))?.filter { !$0.hasPrefix(".") } ?? []
            if !existing.isEmpty { fail("a pasta de destino não está vazia: \(out.path)") }
        }
        var items: [GalleryItem] = []
        var perCat: [String: Int] = [:]
        func dir(_ c: TextureCategory) throws -> URL {
            let u = out.appendingPathComponent(c.folder)
            try fm.createDirectory(at: u, withIntermediateDirectories: true); return u
        }
        // 1) texturas OVG -> PNG
        var okTex = 0
        for t in fw.textures {
            guard let px = try? fw.pixels(t) else { continue }
            let cat = TextureClassifier.category(t.path)
            let url = try dir(cat).appendingPathComponent(t.name + ".png")
            if writePNG(rgba: px, width: t.width, height: t.height, to: url) {
                okTex += 1; perCat[cat.rawValue, default: 0] += 1
                items.append(.init(name: t.name, category: cat.rawValue, source: "firmware-ovg",
                                   width: t.width, height: t.height, format: t.format.label,
                                   carArt: TextureClassifier.looksLikeCarArt(t.name)))
            }
        }
        // 2) PNG e fontes crus do firmware, copiados tal e qual
        var okRaw = 0
        for e in fw.archive.entries where e.kind == .file {
            let lower = e.name.lowercased()
            guard lower.hasSuffix(".png") || lower.hasSuffix(".ttf") else { continue }
            let cat = lower.hasSuffix(".ttf") ? TextureCategory.font : TextureClassifier.category(e.name)
            let url = try dir(cat).appendingPathComponent(e.name)
            if (try? fw.archive.contents(of: e).write(to: url)) != nil {
                okRaw += 1; perCat[cat.rawValue, default: 0] += 1
                items.append(.init(name: e.name, category: cat.rawValue,
                                   source: lower.hasSuffix(".ttf") ? "firmware-font" : "firmware-png",
                                   width: nil, height: nil, format: nil,
                                   carArt: TextureClassifier.looksLikeCarArt(e.name)))
            }
        }
        let enc = JSONEncoder(); enc.outputFormatting = [.prettyPrinted, .sortedKeys]
        try enc.encode(items.sorted { $0.name < $1.name }).write(to: out.appendingPathComponent("index.json"))
        var md = "# Galeria de recursos originais do 5532 (reais do firmware)\n\nPacote: \(fw.name)\nSHA-256 \(fw.sha256)\n\n"
        for c in TextureCategory.allCases where perCat[c.rawValue] != nil {
            md += "- \(c.rawValue): \(perCat[c.rawValue] ?? 0) (\(c.folder)/)\n"
        }
        let cars = items.filter { $0.carArt }.map(\.name).sorted()
        md += "\n## Candidatos à troca pela arte do Jetta TSI preto\n" + (cars.isEmpty ? "nenhum\n" : cars.map { "- \($0)" }.joined(separator: "\n") + "\n")
        md += "\nTodos os itens acima são recursos REAIS do firmware. Temas, 3D e ícones redesenhados são elementos SIMULADOS do Studio, não saem daqui.\n"
        try md.write(to: out.appendingPathComponent("galeria.md"), atomically: true, encoding: .utf8)
        print("Exportados \(okTex) texturas OVG + \(okRaw) PNG/fontes crus em \(out.path)")
        print("Categorias: " + TextureCategory.allCases.compactMap { c in perCat[c.rawValue].map { n in "\(c.rawValue) \(n)" } }.joined(separator: " · "))
        print("Arte de carro/inicialização: \(cars.count) — \(cars.prefix(8).joined(separator: ", "))\(cars.count > 8 ? " …" : "")")
    case ("compat"?, 3):
        let a = try FirmwarePackage(url: URL(fileURLWithPath: args[1])), b = try FirmwarePackage(url: URL(fileURLWithPath: args[2]))
        let entries = TextureTable.compare(a, b), s = TextureTable.summary(entries)
        print("Compat de texturas  A=\(a.customerVersion ?? "?")  B=\(b.customerVersion ?? "?")")
        print("iguais \(s.identical) (trocáveis 1:1) · mudaram \(s.resized) · só A \(s.onlyInA) · só B \(s.onlyInB)")
        for e in entries where e.state != .identical { print("[\(e.state.rawValue)] \(e.name): \(e.a ?? "—") -> \(e.b ?? "—")") }
    case ("native-resource-redesign"?, 4):
        let base = try FirmwarePackage(url: URL(fileURLWithPath: args[1]))
        guard base.sha256 == "7789c68eba844d10aab929fb7919bd3db0d2a48509e824e9f2d080044c9a6b6f" else { fail("Only validated 5532") }
        let dir = URL(fileURLWithPath: args[2])
        var reps: [GraphicsReplacement] = []
        var redesigned = 0, refused = 0, recolored = 0
        for t in base.textures {
            var found = false
            let path = dir.appendingPathComponent("detail/" + t.name + ".png")
            if FileManager.default.fileExists(atPath: path.path) {
                for tier in ["detail", "compact", "simple"] {
                    guard let img = readPNG(dir.appendingPathComponent(tier + "/" + t.name + ".png")) else { continue }
                    let check = TextureReplacementCheck(rgba: img.rgba, width: img.width, height: img.height, target: t)
                    if check.fits {
                        reps.append(.init(target: t.name, source: .texture(rgba: img.rgba, width: img.width, height: img.height)))
                        print("REDESENHADO " + tier + " " + t.name + " bytes " + String(check.encodedSize) + "/" + String(check.budget))
                        redesigned += 1; found = true; break
                    }
                }
                if !found { print("PRESERVADO orçamento " + t.name); refused += 1 }
            }
            if found { continue }
            if NativeExecutiveTheme.includes(t.name), t.format != .a8, let old = try? base.pixels(t) {
                let new = NativeExecutiveTheme.recolor(old, name: t.name)
                if old != new && TextureReplacementCheck(rgba: new, width: t.width, height: t.height, target: t).fits {
                    reps.append(.init(target: t.name, source: .texture(rgba: new, width: t.width, height: t.height))); recolored += 1
                }
            }
        }
        guard redesigned > 0 else { fail("No redesigned resources") }
        let manifest = try GraphicsPackageBuilder.write(base: base, plan: .init(replacements: reps),
            to: URL(fileURLWithPath: args[3]), packageName: "redesign-lab-resources.tar")
        print("TOTAL redesigned " + String(redesigned) + " recolored " + String(recolored) + " refused " + String(refused) + " resources " + String(manifest.items.count))
    case ("native-executive-theme"?, 3):
        let base = try FirmwarePackage(url: URL(fileURLWithPath: args[1]))
        guard base.sha256 == "7789c68eba844d10aab929fb7919bd3db0d2a48509e824e9f2d080044c9a6b6f" else {
            fail("Tema nativo experimental: apenas o pacote 5532 de laboratório validado.")
        }
        var reps: [GraphicsReplacement] = []
        var refused: [String] = []
        for t in base.textures where NativeExecutiveTheme.includes(t.name) {
            guard t.format != .a8, let old = try? base.pixels(t) else { continue }
            let new = NativeExecutiveTheme.recolor(old, name: t.name)
            guard old != new else { continue }
            let check = TextureReplacementCheck(rgba: new, width: t.width, height: t.height, target: t)
            guard check.fits else { refused.append(t.name); continue }
            reps.append(.init(target: t.name, source: .texture(rgba: new, width: t.width, height: t.height)))
        }
        let manifest = try GraphicsPackageBuilder.write(base: base, plan: .init(replacements: reps),
            to: URL(fileURLWithPath: args[2]), packageName: "executivo-lab-resources.tar")
        print("Tema Executivo B8: \(manifest.items.count) recursos; \(refused.count) recusados pelo limite de bytes.")
        for n in refused { print("PRESERVADO: " + n) }

    case ("native-executive-theme-full"?, 3):
        let base = try FirmwarePackage(url: URL(fileURLWithPath: args[1]))
        guard base.sha256 == "7789c68eba844d10aab929fb7919bd3db0d2a48509e824e9f2d080044c9a6b6f" else {
            fail("Tema nativo experimental: apenas o pacote 5532 de laboratório validado.")
        }
        var reps: [GraphicsReplacement] = []
        var refused = 0, preserved = 0
        for t in base.textures where NativeExecutiveTheme.includesFull(t.name) {
            guard t.format != .a8, let old = try? base.pixels(t) else { continue }
            let new = NativeExecutiveTheme.recolor(old, name: t.name)
            guard old != new else { preserved += 1; continue }
            let check = TextureReplacementCheck(rgba: new, width: t.width, height: t.height, target: t)
            guard check.fits else { refused += 1; continue }
            reps.append(.init(target: t.name, source: .texture(rgba: new, width: t.width, height: t.height)))
        }
        let manifest = try GraphicsPackageBuilder.write(base: base, plan: .init(replacements: reps),
            to: URL(fileURLWithPath: args[2]), packageName: "executivo-full-resources.tar")
        print("Tema Executivo B8 COMPLETO: \(manifest.items.count) recursos recolorizados; \(refused) recusados pelo limite; \(preserved) sem mudança de cor.")

    case ("list-textures"?, 2):
        // name<TAB>format<TAB>width<TAB>height for every decodable non-A8 texture.
        let fw = try FirmwarePackage(url: URL(fileURLWithPath: args[1]))
        for t in fw.textures where t.format != .a8 {
            guard (try? fw.pixels(t)) != nil else { continue }
            print("\(t.name)\t\(t.format.label)\t\(t.width)\t\(t.height)")
        }

    case ("native-recolor-list"?, 4):
        // Recolor exactly the texture names listed in a file (one per line),
        // using NativeExecutiveTheme.recolor. For the bisection harness.
        let base = try FirmwarePackage(url: URL(fileURLWithPath: args[1]))
        guard base.sha256 == "7789c68eba844d10aab929fb7919bd3db0d2a48509e824e9f2d080044c9a6b6f" else {
            fail("Tema nativo experimental: apenas o pacote 5532 de laboratório validado.")
        }
        let wanted = Set(try String(contentsOf: URL(fileURLWithPath: args[3]), encoding: .utf8)
            .split(whereSeparator: \.isNewline).map { $0.trimmingCharacters(in: .whitespaces) }
            .filter { !$0.isEmpty })
        var reps: [GraphicsReplacement] = []
        var refused = 0
        for t in base.textures where wanted.contains(t.name) {
            guard t.format != .a8, let old = try? base.pixels(t) else { continue }
            let new = NativeExecutiveTheme.recolor(old, name: t.name)
            guard old != new else { continue }
            let check = TextureReplacementCheck(rgba: new, width: t.width, height: t.height, target: t)
            guard check.fits else { refused += 1; continue }
            reps.append(.init(target: t.name, source: .texture(rgba: new, width: t.width, height: t.height)))
        }
        let manifest = try GraphicsPackageBuilder.write(base: base, plan: .init(replacements: reps),
            to: URL(fileURLWithPath: args[2]), packageName: "recolor-subset.tar")
        print("recolor-subset: \(manifest.items.count) recursos; \(refused) recusados.")
    case ("gen-graphics"?, 3...):
        // vstudio gen-graphics <base.tar> <pasta-saida> [nomeDescriptor=img.png ...]
        let base = try FirmwarePackage(url: URL(fileURLWithPath: args[1]))
        let out = URL(fileURLWithPath: args[2])
        var reps: [GraphicsReplacement] = []
        if args.count > 3 {
            for pair in args[3...] {
                guard let eq = pair.firstIndex(of: "=") else { fail("esperado nome=arquivo.png, veio: \(pair)") }
                let name = String(pair[..<eq]); let png = String(pair[pair.index(after: eq)...])
                guard let img = readPNG(URL(fileURLWithPath: png)) else { fail("PNG ilegível: \(png)") }
                reps.append(.init(target: name, source: .texture(rgba: img.rgba, width: img.width, height: img.height)))
            }
        } else {
            // Sem pares: reempacota até 8 texturas do próprio base (identidade) para
            // provar o pipeline e a integridade offline, sem imagens externas.
            for t in base.textures.prefix(8) {
                guard let px = try? base.pixels(t) else { continue }
                reps.append(.init(target: t.name, source: .texture(rgba: px, width: t.width, height: t.height)))
            }
            guard !reps.isEmpty else { fail("o pacote base não tem texturas decodificáveis") }
        }
        let manifest = try GraphicsPackageBuilder.write(base: base, plan: .init(replacements: reps), to: out)
        print("Pacote gráfico EXPERIMENTAL: \(manifest.packageName)\nSHA-256 \(manifest.packageSHA256)  \(manifest.packageBytes) bytes")
        print("Recursos: \(manifest.items.count) (só opt/gresfiles). Componentes de sistema: intactos.")
        for w in manifest.warnings { print("AVISO: \(w)") }
    default:
        fail("uso: vstudio analyze <pacote.tar> | extract <pacote.tar> <pasta> [--png] | export-gallery <pacote.tar> <pasta> | diff <a.tar> <b.tar> | compat <a.tar> <b.tar> | gen-graphics <base.tar> <pasta> [nome=img.png ...] | fixture <saida.tar> [versao] [tom]")
    }
} catch { fail(error.localizedDescription) }
