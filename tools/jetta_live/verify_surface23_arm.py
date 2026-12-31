"""Boot only the UI23 test and its runtime on the lab ARM CPU.

No stock HMI, update components, physical inputs, network or storage devices.
The guest harness provides the focus and parking events for this test.
"""

import os
import re
import subprocess
import sys
import time
from pathlib import Path

INITIAL_SCREENS = ("f9", "52", "0a", "direct", "primary", "authorized")
HOST_TIMEOUT_S = 180


def verify_scene_links(work):
    """Require the same ARM shared objects for the two cooperating probes."""
    from verify_native23 import dump, imports_from
    libs = {"libui23page.so", "libui23.so", "libGLESv2.so.2"}
    callbacks = {"ui23_native_prepare", "ui23_native_target", "ui23_igdt_pump",
                 "ui23_host_vmf_idle", "ui23_host_vmf_start", "ui23_host_vmf_report",
                 "ui23_host_vmf_lost",
                 "ui23_igdt_post", "ui23_igdt_start", "ui23_vehicle_status"}
    for name in ("owner.arm", "stack.arm"):
        path = work / name
        deps = set(re.findall(r"NEEDED\s+(\S+)", dump("-p", path)))
        if not libs <= deps or not callbacks <= imports_from(path):
            raise SystemExit(f"{name} must exercise the shared ARM display and touch modules")


def test_archive(stage, work, scene=False):
    """Construct a throwaway, uncompressed newc for the CPU test."""
    archive = work / "surface-test.cpio"
    with archive.open("xb") as stream:
        def align():
            stream.write(bytes(-stream.tell() % 4))

        def add(name, mode, data=b"", major=0, minor=0):
            name = name.encode() + b"\0"
            fields = (1 + stream.tell(), mode, 0, 0, 1, 0, len(data), 0, 0, major, minor, len(name), 0)
            stream.write(b"070701" + b"".join(f"{n:08x}".encode() for n in fields) + name)
            align()
            stream.write(data)
            align()

        for directory in ("lib", "dev"):
            add(directory, 0o40755)
        add("dev/console", 0o20600, major=5, minor=1)
        add("dev/null", 0o20666, major=1, minor=3)
        for src in ("lib/ld-linux.so.3", "lib/libc.so.6", "lib/libm.so.6",
                    "lib/libgcc_s.so.1", "usr/lib/libz.so.1", "usr/lib/libexpat.so.0",
                    "opt/lib/libvmf_client.so", "lib/libpthread.so.0", "lib/librt.so.1"):
            path = stage / src
            add("lib/" + path.name, 0o100755, path.read_bytes())
        if scene:
            add("lib/libui23page.so", 0o100755, (work / "libui23page.so").read_bytes())
            add("lib/libGLESv2.so.2", 0o100755, (work / "gl_probe.arm.so").read_bytes())
            add("lib/libstdc++.so.6", 0o100755, (stage / "lib/libstdc++.so.6").read_bytes())
            add("stack", 0o100755, (work / "stack.arm").read_bytes())
            add("opt", 0o40755)
            add("opt/gresfiles", 0o40755)
            assets = set()
            for screen in INITIAL_SCREENS:
                log = (work / f"stack-{screen}.log").read_text(errors="replace")
                paths = re.findall(r"(?m)^UI23_ART (gresfiles/[\w+.-]+\.bin)$", log)
                if not paths or len(paths) != log.count("UI23_ART "):
                    raise SystemExit(f"Invalid LS artwork list for {screen}")
                assets.update(paths)
            for relative in sorted(assets):
                path = stage / "opt" / relative
                if path.is_symlink() or not path.is_file():
                    raise SystemExit(f"Invalid LS artwork path {relative}")
                add("opt/" + relative, 0o100444, path.read_bytes())
            print(f"OK: {len(assets)} LS artwork files in temporary ARM guest")
        add("lib/libui23.so", 0o100755, (work / "libui23.so").read_bytes())
        add("init", 0o100755, (work / ("owner.arm" if scene else "runner")).read_bytes())
        add("TRAILER!!!", 0)
    return archive


def run_guest(stage, exe, work, scene=False):
    args = [exe, "-M", "rcd330", "-smp", "1", "-kernel", stage.parent / "zImage",
            "-initrd", test_archive(stage, work, scene),
            "-append", "console=ttymxc0,115200 lpj=1000000 rdinit=/init",
            "-nic", "none", "-monitor", "none", "-display", "none", "-serial", "stdio", "-no-reboot"]
    # Optional repeatable ordering test under TCG. Never substitute this
    # clock silently for the normal host-time presentation check.
    if scene and os.environ.get("VST_UI23_SCENE_ICOUNT") == "1":
        args.extend(["-icount", "shift=0,sleep=off"])
        print("IGDT timing: virtual instruction clock, not a latency measurement", flush=True)
    log = work / "arm-run.log"
    with log.open("xb") as out:
        proc = subprocess.Popen(args, stdin=subprocess.DEVNULL, stdout=out, stderr=subprocess.STDOUT)
        try:
            # Both the 278 full frames and the LS coordinate sweep can take
            # over 35 s in software emulation. This timeout only bounds the
            # host process. Focus and sensor lifetimes stay in guest time.
            deadline = time.monotonic() + HOST_TIMEOUT_S
            timed_out = False
            while proc.poll() is None and time.monotonic() < deadline:
                serial = log.read_bytes()
                tag = b"IGDT ARM" if scene else b"UI23 ARM"
                if any(mark in serial for mark in (b"PASS " + tag, b"FAIL " + tag, b"Kernel panic")):
                    break
                time.sleep(.15)
            else:
                timed_out = proc.poll() is None
        finally:
            if proc.poll() is None:
                proc.terminate()
                try:
                    proc.wait(timeout=2)
                except subprocess.TimeoutExpired:
                    proc.kill()
                    proc.wait()
    text = log.read_text(errors="replace")
    if timed_out:
        raise SystemExit(text[-1800:] + f"\nARM guest exceeded the {HOST_TIMEOUT_S} s host timeout")
    return text


def verify(stage, exe, work):
    frames, remainder = divmod((work / "raw.rgb").stat().st_size, 800 * 480 * 3)
    if frames < 7 or remainder:
        raise SystemExit("Incomplete reference frames")
    text = run_guest(stage, exe, work)
    counts = re.findall(r"Presented (\d+) frames under explicit test grants", text)
    if (counts != [str(frames)] or "PASS UI23 ARM" not in text or "Kernel panic" in text
            or "PASS UI23 native page:" not in text or "PASS UI23 primary: 13 tiles" not in text):
        raise SystemExit(text[-1800:] + "\nARM runtime test failed")
    print("ARM native page tests passed with simulated page owner, VMF and GLES calls.")
    print(f"ARM guest passed with {frames} test frames. Synthetic focus, touch and vehicle events.")


if __name__ == "__main__":
    if sys.argv[1:2] == ["--scene"]:
        work = Path(sys.argv[4])
        verify_scene_links(work)
        factory = "#define UI23_TEST_POPUP_FACTORY 1" in (work / "stack.inc").read_text()
        layers = ("OK: four protected layers retained input in the mock page factory" if factory
                  else "OK: four passive LS layers isolate the covered page")
        text = run_guest(*map(Path, sys.argv[2:]), scene=True)
        if ("PASS IGDT ARM" not in text or "Kernel panic" in text
                or "ovg load failed:" in text
                or any(f"OK: initial screen {screen}," not in text for screen in INITIAL_SCREENS)
                or "OK: Media ready on first status" not in text
                or "OK: persisted clear status" not in text
                or "OK: launch waited for the configured device, Qt route and running touch reader" not in text
                or "OK: reader failure retired the display and touch target until a fresh poll" not in text
                or "OK: slow handoff waits for a new poll" not in text
                or "OK: protected window requests wait for matching removals" not in text
                or "OK: OPS round trip discarded stale lifts" not in text
                or text.count("OK: warm startup after idle reopened UI23 once") != 1
                or text.count(layers) != 3
                or text.count("OK: UI23 Radio without tuning data and Back stayed inside the primary menu") != 1
                or (factory and text.count("OK: live Radio and Media notifications stayed local, unrelated windows kept their routes") != 1)
                or (factory and text.count("OK: local System, Sound and Balance/Fader notifications plus Back on the same layer") != 1)
                or text.count("OK: first accepted foreground redraw after protected pages and OPS belongs to UI23") != 1
                or text.count("OK: first eligible redraw after tuner return already contains UI23 with live touch") != 1
                or (factory and text.count("OK: mock authorization plus protected page removal, UI23 pixels on first redraw and first tap") != 1)
                or (factory and text.count("OK: display proxy and page stack agree after Vehicle, parking and Radio") != 3)
                or (factory and "OK: System keeps Vehicle as Back destination" not in text)
                or "OK: launch waited for both queued Qt widget events on the tuner" not in text
                or text.count("OK: UI23 resumed only after the delayed OPS widget release") != 4
                or "OK: a press losing focus during Qt dispatch" not in text
                or "OK: duplicate clear OPS reports held focus" not in text
                or "OK: suspended OEM lift cancelled" not in text
                or "OK: an undrained rear sensor event vetoed touch" not in text
                or "OK: delayed OPS return discarded the expired grant" not in text
                or "OK: held OEM contacts across both OPS transitions" not in text
                or "OK: saturated IGDT lift cancelled across OPS close and open" not in text
                or "OK: a queued radio tap did not click" not in text
                or text.count("OK: delayed touch blocked in both directions across the OPS transition") != 4
                or text.count("OK: relock and confirmed release") != 3
                or "OK: 5532 LS OPS touch map" not in text
                or "5532 LS: 384000 points, 13693 OPS hits, 370307 underlying hits outside OPS, 0 mismatches" not in text
                or "OK: OPS received only its own press and release" not in text):
            raise SystemExit(text[-1900:] + "\nIGDT scene runtime test failed")
        print("OK: IGDT scene using both ARM modules, test services, synthetic skin and in-memory GLES")
        print("OK: 5532 LS OPS touch map in ARM guest, 384000 positions and both transitions")
        print("OK: ARM Radio, Media and Vehicle stack probes with LS artwork and test services")
        print("OK: ARM UI23 primary menu, local Radio, Back and return after OPS")
        print("OK: ARM primary UI23 without a duplicate prompt on simulated authorized startup")
        print("OK: ARM simulated ready-at-boot, parking before base page and relock cycles")
        print("OK: queued taps cancelled on handoff and first tap delivered after IGDT saturation")
        print("OK: touch startup prerequisites, device failure and reader recovery")
    else:
        verify(*map(Path, sys.argv[1:]))
