"""Art of the UI23 ParkPilot page: the car seen from above and the sound symbol.

The car is the picture chosen by the owner (tools/b8/JettaParkTop.png), cut to
the frame of the factory car so that the sensors stay aligned. The symbol
belongs to the firmware of the unit. It is only read from the local gallery
and never stored in the repository.
"""
import hashlib
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
GALLERY = ROOT / "emulator/redux-lab/gallery-5532/06-veiculo"
PARTS = ((ROOT / "tools/b8/JettaParkTop.png", (450, 281)),
         (GALLERY / "img_btn_car_ops_mute.png", (66, 48)))
DIGEST = "3b72041ddbdf00234b3a5a828484c4e788be311c5591f11b3c63710e243590e3"


def park_art():
    from PIL import Image
    raw = bytearray()
    for path, size in PARTS:
        with Image.open(path) as image:
            if image.size != size:
                raise ValueError(f"Unexpected dimensions for {path.name}")
            raw += image.convert("RGBA").tobytes()
    if hashlib.sha256(raw).hexdigest() != DIGEST:
        raise ValueError("ParkPilot artwork differs from the local reference")
    return bytes(raw)


if __name__ == "__main__":
    Path(sys.argv[1]).write_bytes(park_art())
