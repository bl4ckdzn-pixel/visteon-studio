import Foundation
import XCTest
@testable import VisteonStudio

final class RadioFrameTests: XCTestCase {
    @MainActor
    func testPageRecordRejectsSplitDigits() {
        XCTAssertEqual(EmulatorEngine.benchPage(in:"VST-B8: PAGE 41 MODE 2 SPEED 65 LOAD 35"),41)
        XCTAssertNil(EmulatorEngine.benchPage(in:"VST-B8: PAGE 4qemu-system-rh850: warning"))
        XCTAssertNil(EmulatorEngine.benchPage(in:"VST-B8: PAGE 50 MODE 0"))
    }
    func testGuestGestures() {
        func swipe(_ page: Int, _ x: CGFloat, _ y: CGFloat) -> Int? {
            MIBSwipe.target(page:page,x:410,y:202,dx:x,dy:y)?.0
        }
        XCTAssertNil(swipe(0,-45,0))
        XCTAssertEqual(swipe(0,-290,0),747)
        XCTAssertEqual(swipe(9,210,0),40)
        XCTAssertNil(swipe(9,-250,0))
        XCTAssertEqual(swipe(2,-210,0),750)
        XCTAssertEqual(swipe(2,210,0),45)
        XCTAssertEqual(swipe(3,0,109),410)
        XCTAssertEqual(MIBSwipe.target(page:3,x:135,y:220,dx:0,dy:88)?.1,375)
        XCTAssertEqual(MIBSwipe.target(page:3,x:135,y:220,dx:0,dy:-88)?.1,108)
        XCTAssertNil(swipe(22,0,110))
        XCTAssertNil(swipe(0,-90,85))
    }

    func testDiscoverBarRestAndSheets() throws {
        for page in [1,2,3,11,15,19,25,26,27,40,41,70,72] {
            let bar = try XCTUnwrap(MIBBarLayout.discover(page:page,pickerOpen:false))
            XCTAssertEqual(bar.cut,393)
            XCTAssertEqual(bar.rest,64)
            XCTAssertNil(bar.hit(402))
        }
        for page in [4,5,8,13,14,16,18,49,79,22,28,29,30,31,32,35,36,39,42,47,48,51,55,56,62,76,77] {
            XCTAssertNil(MIBBarLayout.discover(page:page,pickerOpen:false))
        }
        XCTAssertNil(MIBBarLayout.discover(page:25,pickerOpen:true))
        XCTAssertEqual(MIBBarLayout.delay,3)
    }
    func testCompactDockTouches() throws {
        for page in [1, 2, 3, 11, 16, 18, 22, 25, 40, 41, 49] {
            let dock = try XCTUnwrap(MIBBarLayout(page:page))
            XCTAssertEqual(dock.hit(392),392)
            XCTAssertNil(dock.hit(412))
            XCTAssertEqual(dock.hit(432),432)
        }
        for page in [0,9] {
            let dock = try XCTUnwrap(MIBBarLayout(page:page))
            XCTAssertNil(dock.hit(430))
            XCTAssertEqual(dock.hit(460),452)
        }
        for page in [13,17,34,36,42,249] {
            XCTAssertNil(MIBBarLayout(page:page))
        }
    }


    @MainActor
    func testLateGraphicsRefreshOnlyOnIdleRadio() async {
        var refresh = EmulatorEngine.RadioRefresh()
        XCTAssertNil(refresh.step(now:0, page:249, pending:true, ready:false))
        XCTAssertNil(refresh.step(now:7, page:249, pending:true, ready:false))
        XCTAssertNil(refresh.step(now:8, page:232, pending:true, ready:false))
        XCTAssertNil(refresh.step(now:10, page:249, pending:true, ready:false))
        XCTAssertEqual(refresh.step(now:18, page:249, pending:true, ready:false),1)
        XCTAssertNil(refresh.step(now:19, page:249, pending:true, ready:false))
        XCTAssertEqual(refresh.step(now:30, page:249, pending:true, ready:false),-1)
        XCTAssertNil(refresh.step(now:51, page:249, pending:true, ready:true))
        XCTAssertNil(refresh.step(now:75, page:249, pending:false, ready:false))
        var stalled = EmulatorEngine.RadioRefresh()
        let attempts = (0...300).compactMap { t in
            stalled.step(now:Double(t), page:249, pending:true, ready:false)
        }
        XCTAssertEqual(attempts,[1,-1,1,-1,1,-1])
    }

    @MainActor
    func testMenuReturnWaitsForConfirmedFrames() async {
        var r = EmulatorEngine.MenuReturn()
        XCTAssertNil(r.observe(0, badge:true, page:249))
        XCTAssertNil(r.observe(1, badge:false, page:99))
        XCTAssertNil(r.observe(2, badge:true, page:249))
        XCTAssertNil(r.observe(2.7, badge:true, page:249))
        XCTAssertEqual(r.observe(3.2, badge:true, page:249), .tapBadge)
        XCTAssertNil(r.observe(4, badge:false, page:250))
        XCTAssertEqual(r.observe(7, badge:false, page:250), .radio)
        XCTAssertNil(r.observe(8, badge:true, page:249))
        XCTAssertEqual(r.observe(9.3, badge:true, page:249), .tapBadge)
        XCTAssertEqual(r.observe(13.1, badge:true, page:249), .cancel)
        var q = EmulatorEngine.MenuReturn()
        XCTAssertNil(q.observe(0, badge:true, page:249))
        XCTAssertEqual(q.observe(2, badge:true, page:249), .tapBadge)
        XCTAssertEqual(q.observe(7, badge:false, page:238), .cancel)
    }

    @MainActor
    func testRadioBadgeAndStartupThreshold() async {
        var data = Data("P6\n800 480\n255\n".utf8)
        let start = data.count
        data.append(Data(count: 800*480*3))
        XCTAssertFalse(EmulatorEngine.hasLitPixels(data))
        XCTAssertFalse(EmulatorEngine.hasRadioBadge(data))
        var edge = data
        edge.replaceSubrange(start..<(start+3000),with:Data(repeating:181,count:3000))
        XCTAssertFalse(EmulatorEngine.hasLitPixels(edge))
        edge[edge.count-1] = 181
        XCTAssertTrue(EmulatorEngine.hasLitPixels(edge))
        XCTAssertFalse(EmulatorEngine.hasLitPixels(Data()))
        var dark = Data("P6\n800 480\n255\n".utf8)
        dark.append(Data([10,16,24].map { UInt8($0) }))
        for _ in 0..<13 { dark.append(dark.dropFirst(start)) }
        XCTAssertFalse(EmulatorEngine.hasLitPixels(dark))
        XCTAssertFalse(EmulatorEngine.hasLitPixels(Data(dark.dropLast(2))))
        for y in 415...465 {
            for x in 447...592 {
                let i = start + (800*y + x)*3
                let c: [UInt8] = y < 464 ? [43,75,89] : [101,185,218]
                data[i]=c[0]; data[i+1]=c[1]; data[i+2]=c[2]
            }
        }
        XCTAssertTrue(EmulatorEngine.hasRadioBadge(data))
        XCTAssertFalse(EmulatorEngine.hasRadioBadge(Data(data.dropLast())))
        data[start + (465 * 800 + 515) * 3] = 0
        XCTAssertFalse(EmulatorEngine.hasRadioBadge(data))
        data.replaceSubrange(start..<(start+4000), with: Data(repeating: 255, count: 4000))
        XCTAssertTrue(EmulatorEngine.hasLitPixels(data))
    }
}
