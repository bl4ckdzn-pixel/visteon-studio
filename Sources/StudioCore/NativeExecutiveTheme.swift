import Foundation

/// Native 5532 experiment. Only graphic chrome is recolored; information,
/// warning icons, vehicle graphics, text, touch hitboxes and HMI code stay stock.
public enum NativeExecutiveTheme {
    public static func includes(_ name: String) -> Bool {
        let n = name.lowercased()
        let exact = ["img_b_window", "img_main_page_status_line_bg",
                     "img_app_connect_view_bg", "img_app_connect_view_spot",
                     "img_popup_touch_common_bg"]
        if exact.contains(n) { return true }
        if ["safe", "error", "warning", "alert", "climate", "car_", "driving",
            "park", "diag", "eol", "battery", "signal", "singnal", "disconnect",
            "disabled", "disable", "_d_", "misscall"].contains(where: { n.contains($0) }) { return false }
        let groups = ["img_app_connect_", "img_appconnect_", "image_btn_appconnect_",
            "img_btn_tuner_", "img_tuner_main_controlbar_", "img_media_main_",
            "im_media_main_", "img_media_brw_", "img_btn_phone_controlbar_",
            "img_callstack_setup_listitem1_bg_", "wdg_btn_expandeditem_bass_level_plus_bg_",
            "img_popup_com_", "img_popup_volume_", "img_btn_number_speller_setup_line4_ok_bg_"]
        return groups.contains { n.hasPrefix($0) } &&
            ["_bg", "_glow", "_divider", "_ln", "_sp", "progressbar"].contains { n.contains($0) }
    }

    /// Complete reskin: recolor every chrome texture, excluding only the
    /// safety/information set (warnings, climate, vehicle/nav graphics, gauges,
    /// disabled states, text/number glyphs). recolor() itself is conservative —
    /// it shifts near-grey/warm chrome and leaves saturated colors untouched —
    /// so information and warning colors survive even within an included texture.
    public static func includesFull(_ name: String) -> Bool {
        let n = name.lowercased()
        let forbidden = ["safe", "error", "warning", "alert", "climate", "car_",
            "driving", "park", "diag", "eol", "battery", "signal", "singnal",
            "disconnect", "disabled", "disable", "_d_", "misscall",
            "analog", "gauge", "tacho", "speed", "compass", "turn", "lane",
            "num", "digit", "clock_", "info_icon"]
        if forbidden.contains(where: { n.contains($0) }) { return false }
        // Same discipline as includes(): a known UI group AND a chrome suffix
        // (button/list/popup backgrounds, glows, dividers, bars) — never a whole
        // icon/glyph nor a fullscreen "_main_*" background (those blank the HMI).
        if n == "img_b_window" { return true }
        let exact = ["img_main_page_status_line_bg", "img_app_connect_view_bg",
                     "img_app_connect_view_spot", "img_popup_touch_common_bg"]
        if exact.contains(n) { return true }
        if n.contains("_main_") && n.contains("_bg") { return false }
        let groups = ["img_app_connect_", "img_appconnect_", "image_btn_appconnect_",
            "img_btn_tuner_", "img_tuner_main_controlbar_", "img_media_main_",
            "im_media_main_", "img_media_brw_", "img_btn_phone_", "img_phone_",
            "img_callstack_", "img_btn_setup_", "img_setup_", "img_btn_number_speller_",
            "img_home_", "img_btn_home_", "img_menu_", "img_btn_menu_",
            "img_status_", "img_main_page_", "wdg_btn_", "img_popup_com_",
            "img_popup_volume_", "img_popup_", "img_btn_"]
        return groups.contains { n.hasPrefix($0) } &&
            ["_bg", "_glow", "_divider", "_ln", "_sp", "progressbar"].contains { n.contains($0) }
    }

    /// A monotone, cool graphite/silver palette; old dark text on light controls
    /// remains legible. Preserve all alpha, even transparent edge pixels.
    /// Uniform input colors map to uniform output colors, keeping RLE economical.
    public static func recolor(_ rgba: [UInt8], name: String) -> [UInt8] {
        guard rgba.count % 4 == 0 else { return rgba }
        var result = rgba
        let accent = name.contains("glow") || name.contains("divider") || name.contains("_ln") || name.contains("progressbar")
        for i in stride(from: 0, to: rgba.count, by: 4) {
            let r = Int(rgba[i]), g = Int(rgba[i+1]), b = Int(rgba[i+2]), a = rgba[i+3]
            if a == 0 { continue }
            let hi = max(r, max(g,b)), lo = min(r,min(g,b))
            let l = (r*54 + g*183 + b*19) / 256
            let warm = r > b+18 && r > g+6
            let rgb: (Int,Int,Int)
            if accent && warm {
                rgb = (l*45/100, min(255,l*120/100+32), min(255,l*145/100+46))
            } else if hi-lo < 36 || (warm && hi < 120) {
                if l < 96 {
                    rgb = (l*82/100+10, l*90/100+16, l*98/100+24)
                } else {
                    rgb = (l*90/100+8, l*95/100+9, min(255,l+15))
                }
            } else { continue }
            result[i] = UInt8(clamping: rgb.0)
            result[i+1] = UInt8(clamping: rgb.1)
            result[i+2] = UInt8(clamping: rgb.2)
        }
        return result
    }
}
