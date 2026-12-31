"""Use the prepared page lifecycle and both touch dispatchers in a local test.

These functions are copied into a temporary build only. Qt scheduling,
peripheral services and widget setup are provided by the single-thread probe.
"""
import hashlib
from pathlib import Path
import sys


def extract(src, out):
    base = src / "display/page/base/basepage.cpp"
    ops = src / "display/page/car/vcar_ops.cpp"
    # The other units were checked, then amended by prepare_scene.py.
    for path, expected in (
        (base, "4c8afd230be7826d780178b2f7543c3cbc4d16acc22bb9f22c8794d321f3aab2"
               if (src / "display/page/popup/vsafecodelockedpopuppage.h").is_file()
               else "75f41ebf15d677f312c70d49b3895935782dc73f066cbd3625de1c4c56445fc6"),
        (ops, "1526dd5c382eaf282f2cceaaa992f74ed1594bbcc7dc55cb4a82c9d278d31457"),
    ):
        if hashlib.sha256(path.read_bytes()).hexdigest() != expected:
            raise SystemExit(f"Unexpected public source in {path}")
    units = [
        (base, "VBasePage", "Start Stop Pause Resume"),
        (src / "display/page/car/vcar_entry_main.cpp", "VCarEntryMain", "Start Stop Pause Resume"),
        (ops, "VCarOpsPage", "Start Stop"),
        (src / "display/page/base/pagemanager.cpp", "VPageManager",
         "FindEntry FindPage GetLayerScreen IsScreenShown GetBaseScreen GetCurrentScreen "
         "IsPopupAboveTop IsScreenCovered IsScreenInStack ShowIgdtScreen InsertPage "
         "RemovePage ClosePage RemoveAllPage UpdateHeadline OnTouchEvent OnIgdtTouchEvent"),
        (src / "display/vdisplaytask.cpp", "VDisplayTask",
         "OnShowPage OnForceShowPage OnDisplayTimeOut OnTouchEvent IgdtTouchCallback OnIgdtTouchEvent"),
    ]
    with out.open("x") as dest:
        if (src / "display/page/popup/vsafecodelockedpopuppage.h").is_file():
            print("#define UI23_TEST_POPUP_FACTORY 1", file=dest)
            # Exercise the same logical page table as the compiled proxy.
            decoder = (src / "control_logic/subsystem/proxy_decoders.cpp").read_bytes()
            if hashlib.sha256(decoder).hexdigest() != "4af4231b6e0d8fa4d7ebd61588562e15b67c94e090918d18031ec5aa961aa693":
                raise SystemExit("Unexpected public screen mapping")
            source = decoder.decode()
            for start, end in (("const uint8_t kScreenByPage[", "\n};"), ("uint8_t ScreenForPage(", "\n}")):
                offset = source.index(start)
                print(source[offset:source.index(end, offset)+len(end)], file=dest)
            units.append((src / "control_logic/subsystem/display/vdisplayproxy.cpp",
                          "VDisplayProxy", "Ui23ConfirmNavigation Ui23KeepVehicle"))
        for path, owner, methods in units:
            lines = path.read_text().splitlines()
            for method in methods.split():
                needle = f" {owner}::{method}("
                start, = [i for i, s in enumerate(lines)
                          if needle in s and not s.startswith(("//", " ", "\t"))]
                end = lines.index("}", start)
                print("\n".join(lines[start:end+1]), file=dest)


if __name__ == "__main__":
    extract(Path(sys.argv[1]), Path(sys.argv[2]))
