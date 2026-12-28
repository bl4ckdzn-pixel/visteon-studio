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

    func release(from start: CGPoint, to end: CGPoint, held: TimeInterval) {
        let dx = end.x - start.x, dy = end.y - start.y
        let x = Int(start.x), y = Int(start.y)
        if hypot(dx,dy) < 16 {
            if discover && page == 16 && held >= 0.55 && x >= 544 && y >= 42 {
                tap(y < 261 ? 747 : 788, 9)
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
        guard gestures else { return }
        if discover && page == 16 && start.x >= 544 && start.y >= 42 &&
            abs(dx) > 56 && abs(dx) > abs(dy) {
            tap(start.y < 261 ? 747 : 788, dx < 0 ? 20 : 32)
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
        private var scrolling = false
        private var lastY: CGFloat = 0
        private var pending: CGFloat = 0
        private var flush: Task<Void,Never>?

        private func reset() {
            press = nil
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
            guard let p = input.point(pos,in:bounds) else { return }
            press = (p,time,input)
            lastY = p.y
            scrolling = false
            input.interact()
        }
        func move(to pos: CGPoint) {
            guard let down = press, isList(down.point),
                  let p = input.point(pos,in:bounds),
                  scrolling || abs(lastY - p.y) > 7 else { return }
            scrolling = true
            enqueue(lastY - p.y)
            lastY = p.y
        }
        func end(at pos: CGPoint, time: TimeInterval) {
            defer { press = nil }
            guard let down = press, let end = input.point(pos,in:bounds), !scrolling else { return }
            input.interact()
            down.input.release(from:down.point,to:end,held:time - down.time)
        }
        override func mouseDown(with e:NSEvent) { begin(at:position(e),time:e.timestamp) }
        override func mouseDragged(with e:NSEvent) { move(to:position(e)) }
        override func mouseUp(with e:NSEvent) { end(at:position(e),time:e.timestamp) }
    }
}
