import XCTest
@testable import StudioCore
final class NativeExecutiveThemeTests: XCTestCase {
    func testNativeThemePalettePreservesAlphaAndContrast() {
        let input: [UInt8] = [0,0,0,255, 200,200,200,255, 190,80,15,180, 9,8,7,0]
        let out = NativeExecutiveTheme.recolor(input, name: "img_btn_tuner_main_cb_band_fm_glow")
        XCTAssertEqual([out[3],out[7],out[11],out[15]], [255,255,180,0])
        XCTAssertLessThan(out[0], 40)
        XCTAssertGreaterThan(out[4], 170)
        XCTAssertGreaterThan(out[10], out[8])
        XCTAssertEqual(Array(out[12...15]), [9,8,7,0])
    }
    func testAllowListExcludesWarningsAndVehicleControls() {
        XCTAssertTrue(NativeExecutiveTheme.includes("img_b_window"))
        XCTAssertTrue(NativeExecutiveTheme.includes("img_btn_tuner_main_preset_01_n_bg"))
        XCTAssertFalse(NativeExecutiveTheme.includes("img_car_ops_default_bg_hlm_error"))
        XCTAssertFalse(NativeExecutiveTheme.includes("img_btn_system_safecode_input_speller_no_0_icon_disable"))
        XCTAssertFalse(NativeExecutiveTheme.includes("img_main_page_status_line_bt_battery_icon0"))
    }
}
