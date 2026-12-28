"""Run inside the isolated graphics workspace with ui_assets.h, atlas and fonts."""
from pathlib import Path
import subprocess as sp
import sys


def build():
    for source in ("font.raw", "arm.raw", "ui_assets.h", "1709.png", "1764.png", "1751.png", "1750.png", "1753.png"):
        if not Path(source).is_file():
            raise FileNotFoundError(source)
    inc = ["-I.", "-Iemulator/b8-lab", "-DVST_PQ_DIALS", "-DVST_UI21"]
    sp.run(["cc", "tools/b8/oem_dials.c", "-lpng", "-o", "decode"], check=True)
    with open("pq_dials.h", "w") as out:
        sp.run(["./decode", "1709.png", "1764.png", "1751.png", "1750.png", "1753.png"], stdout=out, check=True)
    sp.run(["cc", *inc, "-O1", "-g", "-no-pie", "-fsanitize=undefined,address",
            "-fno-sanitize-recover=all", "tools/b8/preview16.c", "-lm", "-o", "check21"], check=True)
    sp.run(["./check21"], check=True)
    sp.run([sys.executable, "-m", "ziglang", "cc", *inc, "-target", "arm-linux-musleabi",
            "-static", "-mcpu=arm1176jzf_s", "-O2", "-s", "-DVST_B8", "-DVST_NATIVE_STYLE",
            "-DVST_PRO_VEHICLE", "tools/guest_vehicle/jetta_qemu.c", "-lm", "-o", "jetta21"], check=True)
    sp.run(["file", "jetta21"], check=True)


if __name__ == "__main__":
    build()
