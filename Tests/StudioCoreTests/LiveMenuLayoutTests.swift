import XCTest
import CoreGraphics
@testable import StudioCore

final class LiveMenuLayoutTests: XCTestCase {
    func testAllSourcePixelsRetainedAndTouchMappingReversible() {
        let whole = CGRect(x: 0, y: 0, width: 800, height: 480)
        for page in LiveMenuLayout.mainPages + [250, 230, 239, 237, 102, 3, 232, 999] {
            let layout = LiveMenuLayout.forPage(page)
            XCTAssertEqual(layout.reorganized, LiveMenuLayout.reorganizedPages.contains(page))
            XCTAssertEqual(layout.regions.reduce(0.0) { $0 + $1.source.width * $1.source.height }, 800 * 480)
            for (i, a) in layout.regions.enumerated() {
                XCTAssertTrue(whole.contains(a.source))
                XCTAssertTrue(whole.contains(a.destination))
                XCTAssertLessThanOrEqual(a.destination.maxX, 650)
                XCTAssertEqual(a.destination.width / a.destination.height, a.source.width / a.source.height, accuracy: 0.0001)
                for b in layout.regions.dropFirst(i + 1) {
                    XCTAssertFalse(a.source.intersects(b.source))
                    XCTAssertFalse(a.destination.intersects(b.destination))
                }
            }
            for y in stride(from: 0, to: 480, by: 13) {
                for x in stride(from: 0, to: 800, by: 17) {
                    let p = CGPoint(x: x, y: y)
                    guard let mapped = layout.displayPoint(for: p) else { return XCTFail("Missing source at \(p), page \(page)") }
                    XCTAssertEqual(layout.originalPoint(at: mapped), p)
                }
            }
            XCTAssertNil(layout.originalPoint(at: CGPoint(x: 735, y: 40))) // sidebar never leaks touch to HMI
        }
    }

    func testKnownMenuControlCoordinates() throws {
        for (page, x, y) in [(249, 750, 450), (238, 330, 99), (238, 300, 165), (99, 750, 450), (4, 70, 450)] {
            let layout = LiveMenuLayout.forPage(page)
            let p = CGPoint(x: x, y: y)
            let display = try XCTUnwrap(layout.displayPoint(for: p))
            XCTAssertEqual(layout.originalPoint(at: display), p)
        }
    }

    func testVehicleTripAndDrivingProfiles() {
        var eco = VehicleLab(), sport = VehicleLab()
        eco.profile = .eco; sport.profile = .sport
        eco.targetSpeed = 90; sport.targetSpeed = 90
        eco.load = 0.8; sport.load = 0.8
        for _ in 0..<240 { eco.advance(seconds: 0.25); sport.advance(seconds: 0.25) }
        XCTAssertGreaterThan(eco.distance, 0)
        XCTAssertGreaterThan(eco.fuel, 0)
        XCTAssertNotNil(eco.economy)
        XCTAssertGreaterThan(sport.value("boost"), eco.value("boost"))
        XCTAssertGreaterThan(sport.value("rpm"), eco.value("rpm"))
        XCTAssertGreaterThan(sport.fuel, eco.fuel)
        let distance = sport.distance
        sport.running = false; sport.advance(seconds: 1)
        XCTAssertEqual(sport.distance, distance)
        sport.resetTrip()
        XCTAssertEqual(sport.fuel, 0)
        XCTAssertEqual(sport.distance, 0)
        XCTAssertNil(sport.average)
    }
}
