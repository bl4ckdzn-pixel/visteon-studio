import XCTest
@testable import VisteonStudio

final class VehicleDataTests: XCTestCase {
    func testPresenceAndExpiry() throws {
        let time = Date(timeIntervalSince1970: 100)
        let report = try XCTUnwrap(VehicleDataReport("[tty] VST-DATA23 100663296 END\r", at: time))
        XCTAssertEqual(report.current(at: time), 3 << 25)
        XCTAssertNil(report.current(at: time.addingTimeInterval(2)))
        XCTAssertNil(report.current(at: time.addingTimeInterval(-1)))
        XCTAssertEqual(VehicleDataReport("VST-DATA23 0 END")?.mask, 0)
        XCTAssertEqual(VehicleDataReport("VST-DATA23 2147483648 END")?.mask, 1 << 31)
        XCTAssertEqual(VehicleDataReport("VST-DATA23 4294967295 END")?.mask, UInt32.max)
        XCTAssertEqual(VehicleDataReport.groups.flatMap { Array($0.bits) }, Array(0..<32))
        for group in VehicleDataReport.groups { XCTAssertEqual(group.bits.count, group.labels.count) }
    }

    func testRejectsOtherAndDamagedReports() {
        for text in ["VST-VMF23 123 END", "VST-DATA23 4294967296 END", "VST-DATA23 -1 END",
                     "VST-DATA23 124", "VST-DATA23 1 END ?"] {
            XCTAssertNil(VehicleDataReport(text))
        }
    }
}
