"""Compare real ARM framebuffer output, without sending any input to either guest."""
import hashlib
import json
import os
from pathlib import Path
import socket
import subprocess
import sys
import tempfile
import time

from probe_jetta_5532 import BACKUP, PROBE, ROOT, prepare


def read_frame(folder, port):
    frame = folder / "screen.ppm"
    response = subprocess.run(
        [sys.executable, str(Path(__file__).with_name("emu_daemon.py")),
         str(folder / "qmp.sock"), f"127.0.0.1:{port}"],
        input=f"shot {frame}\nquit\n", text=True, capture_output=True, timeout=8, check=True)
    if response.stdout.splitlines() != ["OK"]:
        raise RuntimeError("QEMU did not return the display")
    raw = frame.read_bytes()
    if not raw.startswith(b"P6\n800 480\n255\n") or len(raw) != 15 + 800 * 480 * 3:
        raise ValueError("Unexpected PPM format")
    rgb = raw[15:]
    lit = sum(1 for r, g, b in zip(rgb[::3], rgb[1::3], rgb[2::3]) if max(r, g, b) > 32)
    return dict(lit_pixels=lit, rgb_sha256=hashlib.sha256(rgb).hexdigest())


def observe(source):
    # Separate virtual processor state for each boot. No USB, SD or host input.
    with tempfile.TemporaryDirectory(dir="/tmp", prefix="vs-5532-") as tmp:
        d = Path(tmp)
        with socket.socket() as sock:
            sock.bind(("127.0.0.1", 0))
            port = sock.getsockname()[1]
        profile = json.loads((ROOT / "coding/coding_pq.json").read_text())
        profile["can_speed"] = "LS"
        (d / "profile.json").write_text(json.dumps(profile))
        runner = ROOT / "rcd330-fw/tools/run_rcd330.sh"
        log = d / "boot.log"
        with log.open("wb") as stream:
            process = subprocess.Popen(
                [str(runner), "--fw", str(source), "--headless", "--qmp", str(d / "qmp.sock"),
                 "--coding-file", str(d / "profile.json"), "--vip-dflash", str(d / "vip.bin")],
                env=dict(os.environ, QEMU_VIP_PORT=str(port)),
                stdin=subprocess.DEVNULL, stdout=stream, stderr=subprocess.STDOUT)
            try:
                limit = time.monotonic() + 150
                while time.monotonic() < limit:
                    data = log.read_bytes()
                    if process.poll() is not None:
                        raise RuntimeError("Emulator exited before the display was ready")
                    for msg in (b"failed to open /dev/fb0", b"JETTA21:", b"Kernel panic", b"Out of memory:"):
                        if msg in data:
                            raise RuntimeError("Boot failure: " + msg.decode())
                    if b"HMI main start" in data and b"gl_fb_shim: eglSwapBuffers #1 " in data:
                        time.sleep(4)
                        result = read_frame(d, port)
                        if result["lit_pixels"] >= 1000:
                            log_data = log.read_bytes()
                            return dict(result, hmi_started=True,
                                        vip_queue_warnings=log_data.count(b"VIP IPCL buffer full"),
                                        page_232=b"ShowPage 232" in log_data)
                    time.sleep(0.5)
                raise TimeoutError("No illuminated OEM display within 150 seconds")
            finally:
                if process.poll() is None:
                    process.terminate()
                    process.wait(timeout=20)


if __name__ == "__main__":
    result = prepare()
    result["profile"] = "LS, QEMU"
    result["reference_boot"] = observe(BACKUP)
    result["probe_boot"] = observe(PROBE)
    result["matching_pixels"] = result["reference_boot"]["rgb_sha256"] == result["probe_boot"]["rgb_sha256"]
    print(json.dumps(result, indent=2))
