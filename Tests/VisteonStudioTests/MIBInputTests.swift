import AppKit
import SwiftUI
import XCTest
@testable import VisteonStudio

final class MIBInputTests: XCTestCase {
    func testPersonalizationRecord() {
        for value in ["0030","2130TESTE_01","3606JETTA-TSI"] {
            XCTAssertTrue(EmulatorEngine.validDiscoverPanels(value))
        }
        for value in ["","003","4030","0000","0080","0039","0030A\n","0030A B","0030ABCDEFGH123456789"] {
            XCTAssertFalse(EmulatorEngine.validDiscoverPanels(value))
        }
    }

    @MainActor
    func testMainPanelAndFaderGestures() {
        var taps = [CGPoint]()
        func input(_ page: Int) -> MIBInput {
            MIBInput(page:page,discover:true,gestures:true,compact:false,bar:nil,
                     scrollOrigin:nil,interact:{},scroll:nil) { taps.append(CGPoint(x:$0,y:$1)) }
        }
        let start = CGPoint(x:400,y:220)
        input(16).release(from:start,to:start,held:0.7)
        input(16).release(from:start,to:CGPoint(x:303,y:220),held:0.2)
        input(47).release(from:start,to:CGPoint(x:562,y:330),held:0.2)
        XCTAssertEqual(taps,[CGPoint(x:701,y:9),CGPoint(x:701,y:20),CGPoint(x:562,y:330)])
    }

    @MainActor
    func testCabinFaderTracksDragAcrossResizesAndClampsEndpoints() {
        var taps = [CGPoint]()
        let input = MIBInput(page:47,discover:true,gestures:true,compact:false,
                             bar:nil,scrollOrigin:nil,interact:{},scroll:nil) {
            taps.append(CGPoint(x:$0,y:$1))
        }
        let view = MIBInput.Surface(input)
        view.frame.size = CGSize(width:400,height:240)
        view.begin(at:CGPoint(x:200,y:135),time:1)
        view.move(to:CGPoint(x:143,y:72),time:1.1)
        view.move(to:CGPoint(x:119,y:71),time:1.12)
        view.input = input
        view.frame.size = CGSize(width:800,height:480)
        view.move(to:CGPoint(x:-20,y:50),time:1.25)
        view.end(at:CGPoint(x:808,y:492),time:1.3)
        XCTAssertEqual(taps,[CGPoint(x:286,y:144),CGPoint(x:100,y:80),CGPoint(x:700,y:460)])
    }

    @MainActor
    func testEachPageReceivesExactlyOneClickAcrossFrameUpdates() {
        for scale: CGFloat in [0.6875, 1, 1.333, 1.875] {
            for page in (0...79) where page != 50 {
                var taps = [CGPoint]()
                let input = MIBInput(page:page, discover:true, gestures:false, compact:false,
                                     bar:nil, scrollOrigin:nil, interact:{}, scroll:nil) {
                    taps.append(CGPoint(x:$0,y:$1))
                }
                let view = MIBInput.Surface(input)
                view.frame.size = CGSize(width:800*scale,height:480*scale)
                let point = CGPoint(x:303.5*scale,y:287.5*scale)
                view.begin(at:point,time:1)
                view.input = input
                view.end(at:CGPoint(x:point.x+2,y:point.y),time:1.08)
                view.end(at:point,time:1.1)
                XCTAssertEqual(taps,[CGPoint(x:303,y:287)],"page \(page), scale \(scale)")
            }
        }
    }

    @MainActor
    func testCompactDockSingleClickAndEdges() {
        for page in [0,9,1,2,3,11,12,15,19,20,21,23,25,26,27,40,41,70,72] {
            var taps = [CGPoint]()
            let bar = MIBBarLayout.discover(page:page,pickerOpen:false)!
            let input = MIBInput(page:page,discover:true,gestures:true,compact:true,
                                 bar:bar,scrollOrigin:nil,interact:{},scroll:nil) {
                taps.append(CGPoint(x:$0,y:$1))
            }
            let view = MIBInput.Surface(input)
            view.frame.size = CGSize(width:640,height:384)
            for p in [CGPoint(x:600,y:364), CGPoint(x:400,y:(bar.cut+2)*0.8),
                      CGPoint(x:640,y:20),CGPoint(x:-1,y:300),CGPoint(x:400,y:384)] {
                view.begin(at:p,time:1)
                view.end(at:p,time:1.12)
            }
            XCTAssertEqual(taps,[CGPoint(x:750,y:bar.home ? 447 : 455)])
        }
    }

    @MainActor
    func testSeparateTapHoldSwipeScrollAndPageChange() {
        var taps = [CGPoint]()
        func input(_ page: Int) -> MIBInput {
            MIBInput(page:page,discover:true,gestures:true,compact:false,bar:nil,
                     scrollOrigin:page == 22 ? 63:nil,interact:{},scroll:nil) {
                taps.append(CGPoint(x:$0,y:$1))
            }
        }
        let view = MIBInput.Surface(input(16))
        view.frame.size = CGSize(width:800,height:480)
        let p = CGPoint(x:680,y:331)
        view.begin(at:p,time:1)
        view.end(at:p,time:1.8)
        view.begin(at:p,time:2)
        view.end(at:CGPoint(x:555,y:332),time:2.3)
        view.input = input(22)
        view.begin(at:p,time:3)
        view.move(to:CGPoint(x:681,y:222))
        view.end(at:p,time:3.4)
        view.begin(at:p,time:4)
        view.input = input(0)
        view.end(at:p,time:4.1)
        view.begin(at:p,time:5)
        view.end(at:CGPoint(x:396,y:322),time:5.4)
        XCTAssertEqual(taps,[CGPoint(x:788,y:9),CGPoint(x:788,y:20),CGPoint(x:747,y:450)])
    }

    @MainActor
    func testHostedWindowMouseEvents() async throws {
        _ = NSApplication.shared
        let context = try XCTUnwrap(CGContext(data:nil,width:800,height:480,bitsPerComponent:8,
            bytesPerRow:0,space:CGColorSpaceCreateDeviceRGB(),bitmapInfo:CGImageAlphaInfo.noneSkipLast.rawValue))
        let picture = try XCTUnwrap(context.makeImage())
        let bounds = CGRect(x:0,y:0,width:720,height:432)
        let window = NSWindow(contentRect:bounds,styleMask:.borderless,backing:.buffered,defer:false)
        var events = [CGPoint]()
        let screen = MIBScreen(frame:picture,ui22:true,discover:true,page:0,scale:0.9,
                               compact:.constant(true),tap:{events.append(CGPoint(x:$0,y:$1))})
        let host = NSHostingView(rootView:screen.clipShape(RoundedRectangle(cornerRadius:8)))
        window.contentView = host
        host.frame = bounds
        host.layoutSubtreeIfNeeded()
        for (i,p) in [CGPoint(x:284.2,y:311.8),CGPoint(x:671.8,y:26.5)].enumerated() {
            let target = try XCTUnwrap(host.hitTest(host.convert(p,from:nil)) as? MIBInput.Surface)
            for type: NSEvent.EventType in [.leftMouseDown,.leftMouseUp] {
                let event = try XCTUnwrap(NSEvent.mouseEvent(with:type,location:p,modifierFlags:[],
                    timestamp:Double(i)+1,windowNumber:window.windowNumber,context:nil,
                    eventNumber:i,clickCount:1,pressure:1))
                if type == .leftMouseDown { target.mouseDown(with:event) }
                else { target.mouseUp(with:event) }
            }
        }
        XCTAssertEqual(events,[CGPoint(x:315,y:133),CGPoint(x:746,y:442)])
        window.contentView = nil
    }
}
