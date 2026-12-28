"""Use the owner's verified 5532 graphics, locally and without rescaling."""
from pathlib import Path
import tarfile
from verify_jetta_5532 import BACKUP, LS_SHA, digest, read, unpack_rgba

SOURCES = ("usb", "aux", "bt")
# The spelling 'overveiw' is part of the manufacturer's resource names.
MAIN = "media_main_overview_"
PICK = "media_main_overveiw_"
SPRITES = [(MAIN + name, 58, 39) for name in (
    "play_icon_n", "pause_icon_n", "prenormal", "nextnormal", "brwnormal",
    *("controlbar_source_" + kind + "_n" for kind in SOURCES))]
SPRITES += [(PICK + "pushup_" + kind + "_n", 39, 39) for kind in SOURCES]
SPRITES += [("car_miniplayer_source_icon_" + kind, 72, 72) for kind in SOURCES]
SPRITES += [(PICK + "icon_" + name, 54, 39) for name in ("repeat_track", "mix_n")]
SPRITES += [(MAIN + "progressbar_" + name, width, 15)
            for name, width in (("bg", 542), ("fg_ml", 8), ("fg_mc", 20), ("fg_mr", 8))]


EXTRA = [
    ("BACK","image_btn_appconnect_view_info_back_icon",39,39),
    ("CLOSE","image_btn_car_ops_cancel_icon",39,39),
    ("GEARS","img_btn_climate_main_controlbar_setup_states_n",58,39),
    ("SEARCH","image_btn_station_list_update_station_icon",39,39),
    ("ARROW","image_btn_callstack_dropdown_icon_n",39,39),
    ("UP","im_bt_main_dial_scroll_up",39,39),
    ("DOWN","im_bt_main_dial_scroll_down",39,39),
    ("TICK","img_car_entry_main_vs_user_dropdown_item01_checkbox_s",39,39),
    ("SD","img_media_main_overveiw_pushup_sd_n",39,39),
    ("NOTE","img_media_main_overview_controlbar_source_music_n",58,39),
    ("SD_LIST","img_media_brw_item01_sd_1icon_n",39,39),
    ("USB_LIST","img_media_brw_item01_usb_1icon_d",39,39),
    ("BT_LIST","img_media_brw_item01_btaudio_1icon_n",39,39),
    ("AUX_LIST","img_media_brw_item01_aux_1icon_n",39,39),
    ("PHONE","img_phone_main_icon_plate",226,256),
    ("COVER","im_media_main_overview_sourceoff_ipod",242,282),
    ("LINE_IN","img_media_main_overview_aux_icon",242,282),
    ("WIRELESS","im_media_main_overview_sourceoff_bt",242,282),
    ("QR","img_appconnect_view_info_pic",180,180),
    ("SPOT","img_app_connect_view_spot",800,299),
    ("ROW","img_callstack_setup_listitem1_bg_mc_n",28,86),
    *[("SPINNER" if i == 1 else "SPINNER_"+str(i),f"im_search_result_loading_icon_{i}",54,54)
      for i in range(1,13)],
]


def header():
    offset = sum(w*h*4 for _, w, h in SPRITES)
    lines = ["// Generated from the manifest in media_5532.py"]
    for key, _, w, h in EXTRA:
        lines.append(f"#define OEM_{key} (mediaArt+{offset})")
        offset += w*h*4
    return "\n".join(lines + [f"#define OEM_BYTES {offset}", ""])


def local_art():
    if digest(BACKUP) != LS_SHA:
        raise ValueError("Mismatched 5532 LS reference")
    with tarfile.open(BACKUP, "r:") as archive:
        pixels = bytearray()
        for name, w, h in SPRITES:
            data = read(archive, "opt/gresfiles/img_" + name + "_ovg.bin", 1 << 20)
            try:
                pixels.extend(unpack_rgba(data, w*h))
            except ValueError as exc:
                raise ValueError(name) from exc
        for key, name, w, h in EXTRA:
            data = read(archive, "opt/gresfiles/" + name + "_ovg.bin", 4 << 20)
            pixels.extend(unpack_rgba(data, w*h))
        face = read(archive, "opt/gresfiles/VWThesis MQB Regular.ttf", 8 << 20)
    return pixels, face


if __name__ == "__main__":
    import sys
    art, font = local_art()
    target = Path(sys.argv[1])
    target.mkdir(parents=True, exist_ok=True)
    (target / "media5532.raw").write_bytes(art)
    (target / "VWThesis MQB Regular.ttf").write_bytes(font)
    (target / "media22_assets.h").write_text(header())
    print(len(SPRITES)+len(EXTRA), "sprites,", len(art), "bytes")
