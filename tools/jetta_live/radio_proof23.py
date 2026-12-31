#!/usr/bin/env python3
"""Rádio proof: boot the 5532-VMF-UI23 bench, activate the OEM tuner so it
broadcasts group 111, then have the read-only jetta23-vmf companion render its
UI23 TUNER page from that live VMF data.

Reuses the bench scaffolding (same FW, coding, Rcd330Qemu) but drives only the
radio path. Writes <result>/tuner.ppm and the decoded status JSON.

Usage: PYTHONPATH=tools:tools/jetta_live:emulator/rcd330-fw/tools \
       python3 tools/jetta_live/radio_proof23.py <bench.tar> <result-dir>
"""
import json
import os
import sys
import time
import zlib
from pathlib import Path
import tempfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "emulator/rcd330-fw/tools"))
from hmi_qemu import Rcd330Qemu

CMD = "LD_LIBRARY_PATH=/opt/lib:/usr/lib /opt/vstudio/jetta23-vmf "


def status(q):
    rc, data = q.exec_guest("cat /tmp/jetta-panel/status", timeout=10)
    try:
        return json.loads(data[data.index("{"):data.rindex("}") + 1])
    except Exception:
        return {}


def frame(q, d, name):
    rc, v = q.exec_guest(CMD + "capture", timeout=48)
    if rc or "J22_RGB_START" not in v:
        return False
    rgb = zlib.decompress(bytes.fromhex(v.split("J22_RGB_START")[1].split("J22_RGB_END")[0]))
    (d / (name + ".ppm")).write_bytes(b"P6\n800 480\n255\n" + rgb)
    return len(rgb) == 1152000


def main():
    bench, result = Path(sys.argv[1]).resolve(), Path(sys.argv[2])
    result.mkdir(parents=True, exist_ok=True)
    os.environ["RCD330_TEST_FW"] = str(bench)
    for k in ("RCD330_CODING_PROFILE", "RCD330_VIP_IMAGE", "RCD330_TEST_CODING"):
        os.environ.pop(k, None)
    report = {}
    with tempfile.TemporaryDirectory() as tmp:
        profile = json.loads((ROOT / "emulator/coding/coding_pq.json").read_text())
        profile["can_speed"] = "LS"
        pf = Path(tmp) / "profile.json"
        pf.write_text(json.dumps(profile))
        with Rcd330Qemu(coding_file=str(pf)) as q:
            q.wait_serial(r"HMI main start", 150)
            try:
                q.wait_serial(r"gl_fb_shim: eglSwapBuffers #1", 25)
            except Exception:
                pass
            # Antitheft off (emulator only) so the OEM reaches the radio.
            for _ in range(3):
                q.vip("SAFECODE 0")
                time.sleep(2)
            # Activate the OEM tuner so its stack broadcasts group 111.
            for cmd in ("BTN RADIO", "BTN RADIO"):
                try:
                    q.vip(cmd)
                except Exception:
                    pass
                time.sleep(3)
            # Let group 111 flow, then render the companion's TUNER page.
            time.sleep(6)
            q.exec_guest(CMD + "page tuner")
            time.sleep(2)
            report["status_tuner"] = status(q)
            report["frame_tuner_ok"] = frame(q, result, "tuner")
            rc, svc = q.exec_guest(
                "for p in hmi vmf jetta23-vmf pwr_agent; do pidof $p >/dev/null && echo $p; done")
            report["services"] = svc.split()
            report["groups_seen"] = report["status_tuner"].get("groups", {})
            report["radio"] = {k: report["status_tuner"].get(k)
                               for k in ("khz", "fm", "station", "tuning", "page")}
    (result / "radio_report.json").write_text(json.dumps(report, indent=2, ensure_ascii=False))
    print(json.dumps(report, ensure_ascii=False)[:600])


if __name__ == "__main__":
    main()
