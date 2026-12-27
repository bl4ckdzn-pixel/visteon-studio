import Foundation
import CoreGraphics

/// Presentation geometry for the actual QEMU framebuffer. Source rectangles
/// partition the original frame, and every visible pixel remains interactive.
/// These layouts do not modify the ARM HMI or generate installation files.
public struct LiveMenuLayout: Sendable {
    public struct Region: Sendable {
        public let source: CGRect
        public let card: CGRect

        public var destination: CGRect {
            let scale = min(card.width / source.width, card.height / source.height)
            let width = source.width * scale, height = source.height * scale
            return CGRect(x: card.midX - width / 2, y: card.midY - height / 2, width: width, height: height)
        }

        public func originalPoint(at point: CGPoint) -> CGPoint? {
            let d = destination
            guard d.contains(point) else { return nil }
            return CGPoint(x: min(source.maxX - 1, source.minX + floor((point.x - d.minX) / d.width * source.width)),
                           y: min(source.maxY - 1, source.minY + floor((point.y - d.minY) / d.height * source.height)))
        }

        public func displayPoint(for point: CGPoint) -> CGPoint? {
            guard source.contains(point) else { return nil }
            let d = destination
            return CGPoint(x: d.minX + (point.x - source.minX + 0.5) / source.width * d.width,
                           y: d.minY + (point.y - source.minY + 0.5) / source.height * d.height)
        }
    }

    public let title: String
    public let selectedButton: String?
    public let regions: [Region]
    public let reorganized: Bool

    public func originalPoint(at point: CGPoint) -> CGPoint? {
        regions.lazy.compactMap { $0.originalPoint(at: point) }.first
    }

    public func displayPoint(for point: CGPoint) -> CGPoint? {
        regions.lazy.compactMap { $0.displayPoint(for: point) }.first
    }

    public static let mainPages = [249, 82, 99, 4, 238]
    public static let reorganizedPages = mainPages + [250, 230, 239, 237, 102, 3]
    public static func forPage(_ page: Int?) -> LiveMenuLayout {
        func rect(_ x: CGFloat, _ y: CGFloat, _ w: CGFloat, _ h: CGFloat) -> CGRect {
            CGRect(x: x, y: y, width: w, height: h)
        }
        func region(_ s: CGRect, _ d: CGRect) -> Region { Region(source: s, card: d) }
        let status = region(rect(0, 0, 800, 45), rect(14, 56, 636, 36))
        let footer = region(rect(0, 385, 800, 95), rect(14, 386, 636, 76))
        switch page {
        case 249:
            return .init(title: "Rádio", selectedButton: "RADIO", regions: [
                status,
                region(rect(0, 45, 800, 125), rect(14, 106, 636, 100)),
                region(rect(0, 170, 800, 215), rect(14, 218, 636, 155)),
                footer
            ], reorganized: true)
        case 82:
            return .init(title: "Mídia", selectedButton: "MEDIA", regions: [
                status,
                region(rect(0, 45, 500, 340), rect(14, 106, 386, 266)),
                region(rect(500, 45, 300, 340), rect(410, 106, 240, 266)),
                footer
            ], reorganized: true)
        case 99:
            return .init(title: "Telefone", selectedButton: "PHONE", regions: [
                status,
                region(rect(0, 45, 525, 340), rect(14, 106, 396, 266)),
                region(rect(525, 45, 275, 340), rect(420, 106, 230, 266)),
                footer
            ], reorganized: true)
        case 4:
            return .init(title: "App-Connect", selectedButton: "APP", regions: [
                status,
                region(rect(0, 45, 800, 235), rect(14, 106, 636, 178)),
                region(rect(0, 280, 800, 105), rect(14, 296, 636, 77)),
                footer
            ], reorganized: true)
        case 238, 250, 230, 239, 237, 102, 3:
            // Verified list pages use a taller, 68 px header with the actual
            // Back button. Keep each list item and the scrollbar intact.
            let titles: [Int: (String, String)] = [
                238: ("Configurações", "SETUP"), 250: ("Configurações de rádio", "RADIO"),
                230: ("Som", "SETUP"), 239: ("Configurações de tela", "SETUP"),
                237: ("Idioma", "SETUP"), 102: ("Configurações do telefone", "PHONE"),
                3: ("Informações do App-Connect", "APP")
            ]
            let selected = page.flatMap { titles[$0] }
            return .init(title: selected?.0 ?? "Configurações", selectedButton: selected?.1, regions: [
                region(rect(0, 0, 800, 68), rect(14, 56, 636, 55)),
                region(rect(0, 68, 800, 412), rect(14, 122, 636, 340))
            ], reorganized: true)
        default:
            // Dialogs and unverified page IDs remain completely intact.
            // No guessed segmentation of unknown controls, alerts or projection.
            return .init(title: "Multimídia", selectedButton: nil,
                         regions: [region(rect(0, 0, 800, 480), rect(14, 58, 636, 404))], reorganized: false)
        }
    }
}
