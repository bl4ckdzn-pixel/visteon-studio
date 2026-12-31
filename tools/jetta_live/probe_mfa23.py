#!/usr/bin/env python3
"""Probe whether the emulator's PQ VIP can inject MFA/trip/range (group 198
pq_measure) so the already-built TRIP view can show real data. Read-only
investigation: boots the companion bench, tries candidate VIP commands, and
captures the tripStart page before/after.

Usage: PYTHONPATH=tools:tools/jetta_live:emulator/rcd330-fw/tools \
       python3 tools/jetta_live/probe_mfa23.py <bench.tar> <result-dir>
"""
import json, os, sys, time, zlib
from pathlib import Path
import tempfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "emulator/rcd330-fw/tools"))
from hmi_qemu import Rcd330Qemu

CMD = "LD_LIBRARY_PATH=/opt/lib:/usr/lib /opt/vstudio/jetta23-vmf "

# Candidate VIP commands that might feed group 198 pq_measure (MFA) or range.
CANDIDATES = ["HELP", "MFA 1 85", "MFA1 85", "MEASURE ca 850", "MFD 1 85",
              "TRIP 0 1250 95 780 64", "RANGE 500", "CONSUMPTION 85",
              "VMF 198 0 01 02 ca 00 00 03 52", "MEAS 202 850"]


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
    report = {"candidates": {}}
    with tempfile.TemporaryDirectory() as tmp:
        prof = json.loads((ROOT / "emulator/coding/coding_pq.json").read_text())
        prof["can_speed"] = "LS"
        pf = Path(tmp) / "p.json"; pf.write_text(json.dumps(prof))
        with Rcd330Qemu(coding_file=str(pf)) as q:
            q.wait_serial(r"HMI main start", 150)
            try: q.wait_serial(r"gl_fb_shim: eglSwapBuffers #1", 25)
            except Exception: pass
            for _ in range(3):
                q.vip("SAFECODE 0"); time.sleep(2)
            q.exec_guest(CMD + "page tripStart"); time.sleep(1)
            report["trip_before"] = {k: status(q).get(k) for k in ("page",)}
            report["frame_trip_before"] = frame(q, result, "trip_before")
            for c in CANDIDATES:
                try: report["candidates"][c] = q.vip(c)[:60]
                except Exception as e: report["candidates"][c] = "EXC " + str(e)[:40]
            time.sleep(2)
            q.exec_guest(CMD + "page tripStart"); time.sleep(1)
            st = status(q)
            report["status_after"] = {k: st.get(k) for k in
                ("page", "mfa1Rate", "mfa1Unit", "rangeKm", "tripKm") if k in st}
            report["all_status_keys"] = sorted(st.keys())
            report["frame_trip_after"] = frame(q, result, "trip_after")
    (result / "probe.json").write_text(json.dumps(report, indent=2, ensure_ascii=False))
    print(json.dumps(report, ensure_ascii=False)[:700])


if __name__ == "__main__":
    main()
