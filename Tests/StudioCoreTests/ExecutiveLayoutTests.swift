import XCTest
@testable import StudioCore

final class ExecutiveLayoutTests: XCTestCase {
    func testExecutivePreservesActionsAndBounds() throws {
        var p = StudioProject.standard()
        let before = try XCTUnwrap(p.screen(p.home))
        XCTAssertTrue(ExecutiveLayout.apply(to: &p))
        let after = try XCTUnwrap(p.screen(p.home))
        XCTAssertEqual(before.widgets.map(\.id), after.widgets.map(\.id))
        XCTAssertEqual(before.widgets.map(\.action), after.widgets.map(\.action))
        XCTAssertEqual(p.theme.dark.accent, ThemePreset.executivo.accent)
        for a in after.widgets {
            XCTAssertGreaterThanOrEqual(a.x, 0)
            XCTAssertGreaterThanOrEqual(a.y, 0)
            XCTAssertLessThanOrEqual(a.x + a.width, Screen.width)
            XCTAssertLessThanOrEqual(a.y + a.height, Screen.height)
            for b in after.widgets where a.id != b.id {
                XCTAssertFalse(a.x < b.x + b.width && b.x < a.x + a.width && a.y < b.y + b.height && b.y < a.y + a.height)
            }
        }
        XCTAssertTrue(p.audit().filter { $0.title == "Funções originais" || $0.title == "Navegação" }.allSatisfy { $0.status == .pass })
    }
    func testAlteredLayoutNotOverwritten() {
        var p = StudioProject.standard()
        p.screens[0].widgets.removeLast()
        let before = p
        XCTAssertFalse(ExecutiveLayout.apply(to: &p))
        XCTAssertEqual(p, before)
    }
}
