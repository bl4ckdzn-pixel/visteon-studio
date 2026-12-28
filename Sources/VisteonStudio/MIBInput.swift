import AppKit
import SwiftUI

/// One owner of the down/up pair. Framebuffer updates may replace the picture
/// between the two events, including during a long press or a dock transition.
struct MIBInput: NSViewRepresentable {
    let page: Int?
    let discover: Bool
    let gestures: Bool
    let compact: Bool
    let bar: MIBBarLayout?
    let scrollOrigin: Int?
    let interact: () -> Void
    let scroll: ((Int) -> Void)?
    let tap: (Int, Int) -> Void

    func makeNSView(context: Context) -> Surface { Surface(self) }
    func updateNSView(_ view: Surface, context: Context) { view.input = self }

    func point(_ pos: CGPoint, in bounds: CGRect) -> CGPoint? {
        guard bounds.width > 0, bounds.height > 0, bounds.contains(pos) else { return nil }
        return CGPoint(x: (pos.x - bounds.minX) * 800 / bounds.width,
                       y: (pos.y - bounds.minY) * 480 / bounds.height)
    }

    // The entire cabin accepts a drag, except for the two fine-adjustment
    // keys. Restrict destinations to the ±10 limits, clear of those keys.
    private func faderField(_ start: CGPoint) -> Bool {
        guard discover, page == 47, start.y >= 62 else { return false }
        return !((start.x < 96 || start.x >= 704) && abs(Int(start.y) - 270) <= 36)
    }

    private func faderPoint(_ p: CGPoint) -> CGPoint {
        CGPoint(x: min(700, max(100, p.x)), y: min(460, max(80, p.y)))
    }

    func release(from start: CGPoint, to end: CGPoint, held: TimeInterval) {
        let dx = end.x - start.x, dy = end.y - start.y
        let x = Int(start.x), y = Int(start.y)
        if hypot(dx,dy) < 16 {
            if discover && page == 16 && held >= 0.55 && y >= 42 {
                tap(x < 544 ? 701 : y < 261 ? 747 : 788, 9)
            } else if discover && page == 2 && held >= 0.7 && y > 105 && y < 390 {
                tap(788,9)
            } else if compact, let bar {
                // A visible button must work on the very first click.
                if let mapped = bar.hit(start.y) { tap(x,Int(mapped)) }
            } else {
                tap(x,y)
            }
            return
        }
        if faderField(start) {
            let p = faderPoint(end)
            tap(Int(p.x), Int(p.y))
            return
        }
        guard gestures else { return }
        if discover && page == 16 && start.y >= 42 &&
            abs(dx) > 56 && abs(dx) > abs(dy) {
            tap(x < 544 ? 701 : start.y < 261 ? 747 : 788, dx < 0 ? 20 : 32)
        } else if let target = MIBSwipe.target(page: page, x: start.x, y: start.y, dx: dx, dy: dy) {
            tap(target.0,target.1)
        }
    }

    final class Surface: NSView {
        var input: MIBInput {
            didSet {
                if input.page != oldValue.page || input.scrollOrigin != oldValue.scrollOrigin {
                    reset()
                }
            }
        }
        init(_ input: MIBInput) {
            self.input = input
            super.init(frame: .zero)
        }
        required init?(coder: NSCoder) { nil }
        override var isFlipped: Bool { true }
        override func acceptsFirstMouse(for event: NSEvent?) -> Bool { true }
        override var mouseDownCanMoveWindow: Bool { false }

        private var press: (point: CGPoint, time: TimeInterval, input: MIBInput)?
        private var lastFader: (point: CGPoint, time: TimeInterval)?
        private var scrolling = false
        private var lastY: CGFloat = 0
        private var pending: CGFloat = 0
        private var flush: Task<Void,Never>?

        private func reset() {
            press = nil
            lastFader = nil
            pending = 0
            flush?.cancel()
            flush = nil
        }
        override func viewWillMove(toWindow newWindow: NSWindow?) {
            if newWindow == nil { reset() }
            super.viewWillMove(toWindow: newWindow)
        }
        private func position(_ e: NSEvent) -> CGPoint {
            convert(e.locationInWindow, from: nil)
        }
        private func isList(_ p: CGPoint) -> Bool {
            guard let origin = input.scrollOrigin else { return false }
            return p.y >= CGFloat(origin) && (origin == 63 || p.y < 393)
        }
        private func enqueue(_ pixels: CGFloat) {
            pending += pixels
            guard flush == nil else { return }
            flush = Task { [weak self] in
                while !Task.isCancelled, let self, self.window != nil {
                    do { try await Task.sleep(for: .milliseconds(100)) } catch { return }
                    guard abs(self.pending) >= 4 else {
                        self.flush = nil
                        return
                    }
                    let steps = max(-39,min(39,Int((self.pending / 8).rounded())))
                    self.pending -= CGFloat(steps * 8)
                    self.input.scroll?(steps)
                }
            }
        }
        override func scrollWheel(with e:NSEvent) {
            guard let p = input.point(position(e),in: bounds), isList(p) else {
                super.scrollWheel(with:e)
                return
            }
            input.interact()
            enqueue(-e.scrollingDeltaY * (e.hasPreciseScrollingDeltas ? 480 / bounds.height : 58))
        }
        func begin(at pos: CGPoint, time: TimeInterval) {
            press = nil
            lastFader = nil
            guard let p = input.point(pos,in:bounds) else { return }
            press = (p,time,input)
            lastY = p.y
            scrolling = false
            input.interact()
        }
        private func dragPoint(_ pos: CGPoint, from start: CGPoint) -> CGPoint? {
            // Keep tracking a captured fader even if the pointer leaves the image.
            guard input.faderField(start), bounds.width > 0, bounds.height > 0 else {
                return input.point(pos, in:bounds)
            }
            return CGPoint(x:(pos.x - bounds.minX) * 800 / bounds.width,
                           y:(pos.y - bounds.minY) * 480 / bounds.height)
        }
        func move(to pos: CGPoint, time: TimeInterval = ProcessInfo.processInfo.systemUptime) {
            guard let down = press, let p = dragPoint(pos, from:down.point) else { return }
            if down.input.faderField(down.point) {
                // Throttle intermediate QMP taps. The final position is always
                // sent by end() if it differs from the most recent sample.
                if let lastFader, time - lastFader.time < 0.10 { return }
                guard lastFader != nil || hypot(p.x-down.point.x,p.y-down.point.y) >= 16 else { return }
                let target = down.input.faderPoint(p)
                if let lastFader, lastFader.point == target { return }
                lastFader = (target,time)
                down.input.tap(Int(target.x),Int(target.y))
                return
            }
            guard isList(down.point), scrolling || abs(lastY - p.y) > 7 else { return }
            scrolling = true
            enqueue(lastY - p.y)
            lastY = p.y
        }
        func end(at pos: CGPoint, time: TimeInterval) {
            defer { press = nil; lastFader = nil }
            guard let down = press, let end = dragPoint(pos, from:down.point), !scrolling else { return }
            input.interact()
            if let lastFader {
                let target = down.input.faderPoint(end)
                if lastFader.point != target { down.input.tap(Int(target.x),Int(target.y)) }
                return
            }
            down.input.release(from:down.point,to:end,held:time - down.time)
        }
        override func mouseDown(with e:NSEvent) { begin(at:position(e),time:e.timestamp) }
        override func mouseDragged(with e:NSEvent) { move(to:position(e),time:e.timestamp) }
        override func mouseUp(with e:NSEvent) { end(at:position(e),time:e.timestamp) }
    }
}
