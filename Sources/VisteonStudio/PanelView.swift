import SwiftUI
import StudioCore

extension Color {
    init(hex: String) {
        let v = UInt32(hex.trimmingCharacters(in: CharacterSet(charactersIn: "#")), radix: 16) ?? 0
        self.init(.sRGB, red: Double(v >> 16 & 255) / 255, green: Double(v >> 8 & 255) / 255, blue: Double(v & 255) / 255)
    }
    var hex: String {
        let c = NSColor(self).usingColorSpace(.sRGB) ?? .black
        return String(format: "#%02X%02X%02X", Int((c.redComponent * 255).rounded()), Int((c.greenComponent * 255).rounded()), Int((c.blueComponent * 255).rounded()))
    }
}

extension Theme {
    func font(_ size: Double, _ weight: Font.Weight = .medium) -> Font {
        let s = size * fontScale
        return fontFamily.isEmpty ? .system(size: s, weight: weight) : .custom(fontFamily, fixedSize: s).weight(weight)
    }
}

/// Icons drawn for this project on a 24×24 grid. They are not taken from the original firmware.
struct IconShape: Shape {
    static let names = ["gauge", "media", "radio", "phone", "link", "car", "sound", "settings", "trip", "theme", "back", "oil", "turbo", "fuel"]
    let name: String

    func path(in rect: CGRect) -> Path {
        var p = Path()
        func line(_ pts: [(Double, Double)], close: Bool = false) {
            p.addLines(pts.map { CGPoint(x: $0.0, y: $0.1) })
            if close { p.closeSubpath() }
        }
        func arc(_ x: Double, _ y: Double, _ r: Double, _ a: Double, _ b: Double) {
            let start = Angle.degrees(a)
            p.move(to: CGPoint(x: x + r * cos(start.radians), y: y + r * sin(start.radians)))
            p.addArc(center: CGPoint(x: x, y: y), radius: r, startAngle: start, endAngle: .degrees(b), clockwise: false)
        }
        func circle(_ x: Double, _ y: Double, _ r: Double) { arc(x, y, r, 0, 360) }
        switch name {
        case "gauge": arc(12, 14, 9, 160, 380); line([(12, 14), (16.5, 8.5)]); circle(12, 14, 1.2)
        case "media": line([(9, 17), (9, 5), (19, 3), (19, 15)]); circle(6.5, 17, 2.5); circle(16.5, 15, 2.5)
        case "radio": circle(12, 9, 1.6); line([(12, 11), (12, 21)]); arc(12, 9, 5, -50, 50); arc(12, 9, 5, 130, 230); arc(12, 9, 9, -45, 45); arc(12, 9, 9, 135, 225)
        case "phone": p.addRoundedRect(in: CGRect(x: 7, y: 2.5, width: 10, height: 19), cornerSize: .init(width: 2.4, height: 2.4)); line([(10.5, 18.5), (13.5, 18.5)])
        case "link": p.addRoundedRect(in: CGRect(x: 2.5, y: 4, width: 19, height: 12.5), cornerSize: .init(width: 2, height: 2)); line([(8, 20.5), (16, 20.5)]); line([(10, 7.5), (15, 10.2), (10, 13)], close: true)
        case "car": line([(3, 17), (3, 12.5), (5.5, 11), (7.5, 6.5), (16.5, 6.5), (18.5, 11), (21, 12.5), (21, 17)], close: true); line([(5.5, 11), (18.5, 11)]); circle(7, 17, 2); circle(17, 17, 2)
        case "sound": line([(3, 9.5), (6.5, 9.5), (11, 5.5), (11, 18.5), (6.5, 14.5), (3, 14.5)], close: true); arc(11, 12, 5, -45, 45); arc(11, 12, 9, -45, 45)
        case "settings": line([(3, 7), (21, 7)]); line([(3, 17), (21, 17)]); circle(9, 7, 2.4); circle(15, 17, 2.4)
        case "trip": line([(9, 3), (4, 21)]); line([(15, 3), (20, 21)]); line([(12, 4), (12, 7)]); line([(12, 10.5), (12, 13.5)]); line([(12, 17), (12, 20)])
        case "theme": circle(12, 12, 8.5); arc(12, 12, 8.5, -90, 90); line([(12, 3.5), (12, 20.5)]); line([(15, 5), (15, 19)]); line([(18, 7), (18, 17)])
        case "back": line([(14.5, 5), (7.5, 12), (14.5, 19)])
        case "oil": p.move(to: .init(x: 12, y: 3)); p.addCurve(to: .init(x: 12, y: 21), control1: .init(x: 20, y: 12), control2: .init(x: 19, y: 21)); p.addCurve(to: .init(x: 12, y: 3), control1: .init(x: 5, y: 21), control2: .init(x: 4, y: 12))
        case "turbo": circle(11, 13, 7.5); circle(11, 13, 2.5); line([(11, 5.5), (21, 5.5), (21, 10), (17.8, 10)])
        case "fuel": p.addRoundedRect(in: CGRect(x: 4, y: 3, width: 10, height: 18), cornerSize: .init(width: 1.5, height: 1.5)); line([(6.5, 9), (11.5, 9)]); line([(14, 12), (17, 12), (17, 18), (20, 18), (20, 8), (17, 5)])
        default: break
        }
        let s = min(rect.width, rect.height) / 24
        return p.applying(.init(translationX: rect.midX - 12 * s, y: rect.midY - 12 * s).scaledBy(x: s, y: s))
    }
}

struct IconView: View {
    let name: String
    let size: Double
    var body: some View {
        IconShape(name: name).stroke(style: .init(lineWidth: max(1.5, size / 14), lineCap: .round, lineJoin: .round))
            .frame(width: size, height: size)
    }
}

struct WidgetView: View {
    let widget: PanelWidget
    let theme: Theme
    let dark: Bool
    let bus: SimulatedBus

    private var palette: Palette { theme.palette(dark: dark) }
    private var signal: CANSignal? { CANSignal.find(widget.signal) }
    private var value: Double? { bus.value(widget.signal) }
    private var alert: Bool { if let v = value, let top = widget.alertAbove { return v > top } else { return false } }
    private var tint: Color { Color(hex: alert ? palette.alert : palette.accent) }
    private var fraction: Double {
        guard let s = signal, let v = value else { return 0 }
        return min(max((v - s.range.lowerBound) / (s.range.upperBound - s.range.lowerBound), 0), 1)
    }
    private var number: String {
        guard let s = signal, let v = value else { return "—" }
        let digits = s.id == "boost" || s.id == "consumption" ? 1 : 0
        return v.formatted(.number.precision(.fractionLength(digits)).grouping(.never).locale(Locale(identifier: "pt_BR")))
    }
    private var surface: some View {
        RoundedRectangle(cornerRadius: theme.cornerRadius, style: .continuous).fill(Color(hex: palette.surface))
    }

    var body: some View {
        content
            .foregroundStyle(Color(hex: palette.text))
            .frame(width: widget.width, height: widget.height)
    }

    @ViewBuilder private var content: some View {
        switch widget.kind {
        case .label:
            Text(widget.title).font(theme.font(widget.fontSize, .semibold)).lineLimit(1).minimumScaleFactor(0.5)
                .frame(maxWidth: .infinity, alignment: .leading)
        case .panel: surface
        case .clock:
            TimelineView(.everyMinute) { t in
                Text(t.date, format: .dateTime.hour(.twoDigits(amPM: .omitted)).minute().locale(Locale(identifier: "pt_BR")))
                    .font(theme.font(widget.fontSize, .semibold)).monospacedDigit().frame(maxWidth: .infinity, alignment: .leading)
            }
        case .tile: tile
        case .value:
            if widget.title.isEmpty {
                reading(widget.fontSize).frame(maxWidth: .infinity, alignment: .trailing)
            } else {
                HStack {
                    Text(widget.title).font(theme.font(widget.fontSize * 0.6)).foregroundStyle(Color(hex: palette.muted))
                    Spacer(minLength: 8)
                    reading(widget.fontSize)
                }
                .padding(.horizontal, 18).frame(maxHeight: .infinity).background(surface)
            }
        case .bar:
            VStack(alignment: .leading, spacing: 10) {
                HStack(alignment: .firstTextBaseline) {
                    Text(widget.title).font(theme.font(widget.fontSize * 0.6)).foregroundStyle(Color(hex: palette.muted))
                    Spacer(minLength: 8)
                    reading(widget.fontSize)
                }
                GeometryReader { g in
                    ZStack(alignment: .leading) {
                        Capsule().fill(Color(hex: palette.muted).opacity(0.25))
                        Capsule().fill(tint).frame(width: max(8, g.size.width * fraction))
                    }
                }.frame(height: 8)
            }
            .padding(.horizontal, 18).frame(maxHeight: .infinity).background(surface)
        case .gauge: gauge
        }
    }

    private func reading(_ size: Double) -> some View {
        HStack(alignment: .firstTextBaseline, spacing: 5) {
            Text(number).font(theme.font(size, .semibold)).monospacedDigit()
                .foregroundStyle(alert ? tint : Color(hex: palette.text))
            Text(signal?.unit ?? "").font(theme.font(max(15, size * 0.5))).foregroundStyle(Color(hex: palette.muted)).fixedSize()
        }.lineLimit(1).minimumScaleFactor(0.5)
    }

    private var tileCard: some View {
        RoundedRectangle(cornerRadius: 10, style: .continuous)
            .fill(LinearGradient(colors: [Color(hex: palette.surface), Color(hex: palette.background)], startPoint: .top, endPoint: .bottom))
            .overlay(RoundedRectangle(cornerRadius: 10, style: .continuous).strokeBorder(Color.white.opacity(dark ? 0.06 : 0.12)))
    }
    private var metalIcon: LinearGradient {
        LinearGradient(colors: [Color.white, Color(white: 0.70)], startPoint: .top, endPoint: .bottom)
    }
    private var accentUnderline: some View {
        RoundedRectangle(cornerRadius: 1).fill(tint).frame(width: 34, height: 2)
            .shadow(color: tint.opacity(0.85), radius: 4)
    }
    @ViewBuilder private var tile: some View {
        let big = widget.height >= 80
        let iconSize = big ? min(widget.height * 0.34, 48) : min(widget.height * 0.5, 26)
        let label = Text(widget.title).font(theme.font(widget.fontSize, .medium)).lineLimit(1).minimumScaleFactor(0.6).foregroundStyle(Color(hex: palette.text))
        if big {
            VStack(spacing: 8) {
                if !widget.icon.isEmpty { IconView(name: widget.icon, size: iconSize).foregroundStyle(metalIcon) }
                label
                accentUnderline
            }.padding(12).frame(maxWidth: .infinity, maxHeight: .infinity).background(tileCard)
        } else {
            HStack(spacing: 10) {
                if !widget.icon.isEmpty { IconView(name: widget.icon, size: iconSize).foregroundStyle(metalIcon) }
                label
                Spacer(minLength: 4)
                accentUnderline
            }.padding(.horizontal, 12).frame(maxWidth: .infinity, maxHeight: .infinity).background(tileCard)
        }
    }

    private var gauge: some View {
        let side = min(widget.width, widget.height)
        let stroke = side * 0.055
        return ZStack {
            Circle().fill(Color(hex: palette.surface))
            Group {
                Circle().trim(from: 0, to: 0.75).stroke(Color(hex: palette.muted).opacity(0.25), style: .init(lineWidth: stroke, lineCap: .round))
                Circle().trim(from: 0, to: 0.75 * fraction).stroke(tint, style: .init(lineWidth: stroke, lineCap: .round))
            }.rotationEffect(.degrees(135)).padding(side * 0.08)
            VStack(spacing: 0) {
                Text(number).font(theme.font(widget.fontSize, .semibold)).monospacedDigit().foregroundStyle(alert ? tint : Color(hex: palette.text))
                Text(signal?.unit ?? "").font(theme.font(max(12, widget.fontSize * 0.38))).foregroundStyle(Color(hex: palette.muted))
            }.lineLimit(1).minimumScaleFactor(0.5).padding(.horizontal, side * 0.18)
            Text(widget.title).font(theme.font(max(13, side * 0.075))).foregroundStyle(Color(hex: palette.muted))
                .lineLimit(1).frame(maxWidth: side * 0.5).offset(y: side * 0.36)
        }.frame(width: side, height: side)
    }
}

/// Draws one 800×480 screen at its native size. Callers scale it.
struct ScreenCanvas: View {
    let screen: Screen
    let theme: Theme
    let dark: Bool
    let bus: SimulatedBus
    var onTap: ((PanelWidget) -> Void)?

    var body: some View {
        let p = theme.palette(dark: dark)
        return ZStack(alignment: .topLeading) {
            LinearGradient(colors: [Color(hex: p.background),
                                    Color(hex: p.surface).opacity(dark ? 0.55 : 1),
                                    Color(hex: p.background)],
                           startPoint: .top, endPoint: .bottom)
            ForEach(screen.widgets) { w in
                Group {
                    if let onTap, w.action != .none {
                        Button { onTap(w) } label: { WidgetView(widget: w, theme: theme, dark: dark, bus: bus).contentShape(.rect) }
                            .buttonStyle(PressStyle())
                    } else {
                        WidgetView(widget: w, theme: theme, dark: dark, bus: bus)
                    }
                }.offset(x: w.x, y: w.y)
            }
        }
        .frame(width: Screen.width, height: Screen.height, alignment: .topLeading)
        .clipped()
    }
}

struct PressStyle: ButtonStyle {
    func makeBody(configuration: Configuration) -> some View {
        configuration.label.opacity(configuration.isPressed ? 0.6 : 1)
    }
}

struct Fitted<Content: View>: View {
    @ViewBuilder let content: (Double) -> Content
    var body: some View {
        GeometryReader { g in
            let scale = max(0.1, min(g.size.width / Screen.width, g.size.height / Screen.height, 1.6))
            content(scale)
                .scaleEffect(scale)
                .frame(width: Screen.width * scale, height: Screen.height * scale)
                .position(x: g.size.width / 2, y: g.size.height / 2)
        }
    }
}

struct SimulatedBadge: View {
    var body: some View {
        Label("Simulação: nenhum dado vem do carro", systemImage: "testtube.2")
            .font(.callout.weight(.medium)).foregroundStyle(.orange)
    }
}

struct StatusMark: View {
    let status: CheckResult.Status
    var body: some View {
        switch status {
        case .pass: Label("Aprovado", systemImage: "checkmark.circle.fill").foregroundStyle(.green)
        case .unknown: Label("Desconhecido", systemImage: "questionmark.circle.fill").foregroundStyle(.secondary)
        case .warning: Label("Atenção", systemImage: "exclamationmark.triangle.fill").foregroundStyle(.orange)
        case .fail: Label("Reprovado", systemImage: "xmark.octagon.fill").foregroundStyle(.red)
        }
    }
}

struct CheckList: View {
    let checks: [CheckResult]
    var body: some View {
        VStack(spacing: 0) {
            ForEach(checks) { c in
                HStack(alignment: .firstTextBaseline, spacing: 12) {
                    StatusMark(status: c.status).labelStyle(.iconOnly).frame(width: 20).help(c.evidence.rawValue)
                    Text(c.title).fontWeight(.medium).frame(width: 170, alignment: .leading)
                    Text(c.detail).foregroundStyle(.secondary).frame(maxWidth: .infinity, alignment: .leading).textSelection(.enabled)
                }.padding(.vertical, 9)
                if c.id != checks.last?.id { Divider() }
            }
        }
    }
}
