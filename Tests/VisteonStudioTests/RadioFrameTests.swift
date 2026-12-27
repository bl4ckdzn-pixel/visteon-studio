import Foundation
import XCTest
@testable import VisteonStudio

final class RadioFrameTests: XCTestCase {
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
