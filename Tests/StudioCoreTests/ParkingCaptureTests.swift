import Foundation
import XCTest
@testable import StudioCore

final class ParkingCaptureTests: XCTestCase {
    private let config41 = "0.00 1R11 6DA 32 82 03 01 0A 00 04 01\n"
    private let config33 = "0.00 1R11 6DA 02 82 03 00 0A 00 03 03\n"
    private let eventHeader = "# VAGbit PQ Event Logger v1.5.0 nonblocking\n# FORMAT,timestamp_ms,can_id,extended,dlc,data\n"
    private let pqConfig = "PQCSV,100,6DA,8,42 82 03 00 0A 00 03 03\n"

    func testVAGbitEventLoggerSkipsOnlyBootNoiseAndChecksConfiguration() throws {
        let url = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString + ".log")
        defer { try? FileManager.default.removeItem(at: url) }
        let log = eventHeader + """
        # EVENT,100,ON
        100,6DA,0,6,32 92 10 11 12 13
        200,6DA,0,8,02 82 03 00 0A 00 03 03
        300,6DA,0,6,32 93 01 02 03 04
        310,6DA,1,6,32 92 AA BB CC DD
        320,672,0,6,32 92 10 11 12 13
        """
        let bytes = Data([0, 0xFF, 0x80]) + Data(log.utf8)
        try bytes.write(to: url)
        let sample = try ParkingCapture.read(url)
        XCTAssertEqual(sample.frameCount, 3)
        XCTAssertEqual(sample.unclassifiedCount, 1)
        XCTAssertEqual(sample.dataFormat, "3.3")
        XCTAssertNil(sample.front)
        XCTAssertEqual(sample.rear, [1, 2, 3, 4])
        try (bytes + Data([0xFF])).write(to: url)
        XCTAssertThrowsError(try ParkingCapture.read(url))
        XCTAssertEqual(try ParkingCapture.parse("200,6DA,0,8,02 82 03 00 0A 00 03 03").frameCount, 0)
    }

    func testPQCSVSerialRecordsAndIsolation() throws {
        let sample = try ParkingCapture.parse(pqConfig + """
        [PQ MON] ALL
        PQCSV,101,6da,6,32 92 05 06 07 08
        PQCSV,102,6DA,6,32 93 FF FF FF FF
        TX,103,6DA,6,32 92 AB CD EF 00
        """)
        XCTAssertEqual(sample.frameCount, 3)
        XCTAssertEqual(sample.front, [5, 6, 7, 8])
        XCTAssertEqual(sample.rear, [255, 255, 255, 255])
        for bad in ["PQCSV,99,6DA,2,32 84", "PQCSV,101,6DA,6,32 93 FF FF",
                    "PQCSV,102,6DA,2,32 GG", "PQCSV,103,6DA,2,32 93,00",
                    "PQCSV,104,6DA,8,42 82 03 00 0A 00 04 01",
                    "1 1R11 6DA 32 93 FF FF FF FF", eventHeader + "104,6DA,0,2,32 84"] {
            XCTAssertThrowsError(try ParkingCapture.parse(pqConfig + bad), bad)
        }
        XCTAssertThrowsError(try ParkingCapture.parse(eventHeader + "1,6DA,2,2,32 84"))
        XCTAssertThrowsError(try ParkingCapture.parse(eventHeader + eventHeader))
    }

    func testVAGbitOutsideTemperatureIsSeparateFromParkingAndCRTD() throws {
        let valid = "PQCSV,11,527,6,00 00 00 00 00 7D\n"
        let onlyTemperature = try ParkingCapture.parse(valid)
        XCTAssertEqual(onlyTemperature.frameCount, 0)
        XCTAssertEqual(onlyTemperature.outsideCelsius, 12.5)
        XCTAssertTrue(onlyTemperature.outsideSummary?.contains("12,5 °C") == true)
        let missing = try ParkingCapture.parse(valid + "PQCSV,12,527,6,00 00 00 00 00 FF")
        XCTAssertNil(missing.outsideCelsius)
        XCTAssertEqual(missing.outsideCount, 1)
        XCTAssertNil(try ParkingCapture.parse("0 R11 527 00 00 00 00 00 7D").outsideSummary)
        XCTAssertNil(try ParkingCapture.parse("PQCSV,12,527,6,00 00 00 00 00 FB").outsideSummary)
        XCTAssertThrowsError(try ParkingCapture.parse("PQCSV,10,527,5,00 00 00 00 00"))
        XCTAssertEqual(try ParkingCapture.parse(valid + "PQCSV,12,527,6,00 00 00 00 00 64").outsideCelsius, 0)
    }

    func testVAGbitPublicLogsWhenAvailable() throws {
        guard let folder = ProcessInfo.processInfo.environment["VAGBIT_LOG_DIR"] else {
            throw XCTSkip("Defina VAGBIT_LOG_DIR para conferir os três registros do PQ25.")
        }
        let files = try FileManager.default.contentsOfDirectory(at: URL(fileURLWithPath: folder),
                                                                 includingPropertiesForKeys: nil)
        let expected = [("141156", 70, 4, 0, 315, 12.5), ("142143", 22, 1, 0, 100, 12.5),
                        ("142233", 33, 1, 2, 151, 13.0)]
        for (id, count, pairs, unknown, temperatures, celsius) in expected {
            let file = try XCTUnwrap(files.first { $0.lastPathComponent.hasPrefix("VAGbit_PQ_20261026_" + id) })
            let sample = try ParkingCapture.read(file)
            XCTAssertEqual(sample.frameCount, count)
            XCTAssertEqual(sample.dataFormat, "3.3")
            XCTAssertEqual(sample.frontCount, pairs)
            XCTAssertEqual(sample.rearCount, pairs)
            XCTAssertEqual(sample.unclassifiedCount, unknown)
            XCTAssertEqual(sample.outsideCount, temperatures)
            XCTAssertEqual(sample.outsideCelsius, celsius)
            XCTAssertEqual(sample.front, [255, 255, 255, 255])
            XCTAssertEqual(sample.rear, [255, 255, 255, 255])
        }
    }

    func testSeparateFrontRearAndDoNotConfuseExtraBytesWithSensors() throws {
        let result = try ParkingCapture.parse(config41 + """
        0.01 1R11 000006da 32 92 FF 01 02 03 00 F0
        0.02 1R11 6DA 42 93 04 05 06 07 EE EE
        0.03 1R11 6DA 42 92 00 80 10 FF 11 22
        0.04 1R11 6DA 42 93 08 09 0A 0B
        """)
        XCTAssertEqual(result.frameCount, 5)
        XCTAssertEqual(result.dataFormat, "4.1")
        XCTAssertEqual(result.frontCount, 2)
        XCTAssertEqual(result.rearCount, 1)
        XCTAssertEqual(result.unclassifiedCount, 1)
        XCTAssertEqual(result.front, [0, 128, 16, 255])
        XCTAssertEqual(result.rear, [4, 5, 6, 7])
    }

    func testDF33AcceptsOnlyFourCodesAndReceiveFrames() throws {
        let result = try ParkingCapture.parse(config33 + """
        1 R11 6DA 32 92 01 02 03 04
        2 1R11 6DA 42 93 05 06 07 08 FF FF
        3 1T11 6DA 32 93 05 06 07 08
        4 1R29 6DA 32 93 05 06 07 08
        5 1R11 6DB 32 93 05 06 07 08
        6 1R11 6DA 12 93
        7 1R11 6DA C0 93 01 02 03 04
        """)
        XCTAssertEqual(result.frameCount, 5)
        XCTAssertEqual(result.dataFormat, "3.3")
        XCTAssertEqual(result.front, [1, 2, 3, 4])
        XCTAssertNil(result.rear)
        XCTAssertEqual(result.unclassifiedCount, 1)
    }

    func testUnknownOrLateConfigurationDoesNotAssignReadings() throws {
        let sample = "0 1R11 6DA 32 92 10 20 30 40 00 00\r\n"
        let result = try ParkingCapture.parse(sample + "1 1R11 6DA 32 82 03 01 0A 00 04 09\n" +
                                              "2 1R11 6DA 42 93 10 20 30 40 00 00")
        XCTAssertFalse(result.isSupported)
        XCTAssertEqual(result.dataFormat, "4.9")
        XCTAssertNil(result.front)
        XCTAssertNil(result.rear)
        XCTAssertEqual(result.unclassifiedCount, 2)
        XCTAssertNil(try ParkingCapture.parse(sample + config41).front)
    }

    func testRejectMixedOrCorruptRecords() {
        for line in [config33, "0 2R11 6DA 32 84 0A", "1 1R11 6DA 32 82 03 01 01 00 04 01",
                     "1 1R11 6DA 42 92 11 12 GG 14 15 16", "nan 1R11 6DA 42 93",
                     "2 1R11 6DA 42 92 11 12 13 14 15 16 17", "2 1R11 6DA 32 84 0A\n1 1R11 6DA 32 84 0A"] {
            XCTAssertThrowsError(try ParkingCapture.parse(config41 + line), line)
        }
    }

    func testPublicPassatCapturesAreIndependent() throws {
        let fixtures = URL(fileURLWithPath: #filePath).deletingLastPathComponent()
            .deletingLastPathComponent().deletingLastPathComponent().appendingPathComponent("tools/jetta_live/fixtures")
        let start = try ParkingCapture.read(fixtures.appendingPathComponent("pq41_ops_startup_rx.crtd"))
        XCTAssertEqual(start.frameCount, 45)
        XCTAssertEqual(start.dataFormat, "4.1")
        XCTAssertEqual(start.frontCount, 2)
        XCTAssertEqual(start.rearCount, 1)
        XCTAssertEqual(start.rear, [255, 255, 255, 255])
        let ack = try ParkingCapture.read(fixtures.appendingPathComponent("pq41_ops_ack_rx.crtd"))
        XCTAssertEqual(ack.frameCount, 311)
        XCTAssertEqual(ack.unclassifiedCount, 70)
        XCTAssertNil(ack.dataFormat)
        XCTAssertNil(ack.front)
        XCTAssertNil(ack.rear)
        let climate = try ParkingCapture.read(fixtures.appendingPathComponent("pq33_rx.crtd"))
        XCTAssertEqual(climate.frameCount, 0)
    }
}
