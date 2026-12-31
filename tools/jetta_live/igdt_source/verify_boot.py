"""Passive LS boot, QEMU RAM only. Use --shared-dir DIR with a dynamically
linked reconstruction from link_bench.py. The original HMI cannot use this option.
"""
from pathlib import Path
import argparse, hashlib, json, os, re, shutil, socket, shlex, subprocess, sys, tarfile, tempfile, time

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[3]
sys.path[:0] = [str(Path(__file__).resolve().parent), str(ROOT / "tools/jetta_live")]
from verify_vmf23_guest import BACKUP, LS_SHA, EMU, check_native_baseline, check_stage, coding, digest, read, require
from verify_vmf23_guest import buffered_init, check_buffers, check_native_io, wait_for_ipcl
import media_probe
from link_bench import (IGDT_REFERENCE, PAGE_GL, check_arm, check_shared_host,
                        check_integrated_host, defined_symbols, POPUP_MARKERS, HOST_CORE,
                        dependencies, directory, functions, popup_factory, shared_modules)

CACHE = EMU / "build/cache/std_plus_pss-6.5inch_5532_VW_PQ_ROW_LS_3339064799"
STAGE = CACHE / "stage"
MAIN = b"[HMI_START]HMI main start"
FRAME = b"SendWakeStateToPowerAgent wakeState=2"
ERROR = re.compile(rb"error while loading shared libraries|undefined symbol|symbol lookup error|"
                   rb"version .* not found|segmentation fault|kernel panic|illegal instruction|"
                   rb"unhandled fault|relocation error|assertion .* failed|hmi.*cannot execute", re.I)


def ui23_startup_frame(rgb):
    """Offline only. Match the reviewed UI23 skin except for its blinking caret."""
    if len(rgb) != 800*480*3:
        return False
    pixels = bytearray(rgb)
    for y in range(85, 124):
        p = (800*y+205)*3
        pixels[p:p+6] = bytes(6)
    return hashlib.sha256(pixels).hexdigest() == (
        "a9d79661c0100648bde7c0fe9ce89d2542d77f73c0c5a4c2630b322fc42a337a")


def boot_files(hmi, shared_dir, gl_shim, report):
    """Classify by ELF content, never by the displayed image or host filename."""
    hmi = hmi.resolve(strict=True)
    binaries = {"opt/hmi": hmi}
    stock = digest(hmi) == IGDT_REFERENCE
    report.update(application="original LS" if stock else "custom bench executable",
                  graphics="explicit QEMU GL shim" if gl_shim else "emulator cache")
    if shared_dir:
        popups = popup_factory(hmi)
        report["host_needed"] = check_shared_host(hmi, with_popups=popups)
        for library in shared_modules(shared_dir):
            # In the private RAM filesystem only. The regular ELF loader
            # resolves the two SONAMEs from its default system search path.
            binaries["usr/lib/" + library.name] = library
        report["application"] = ("3g popup reconstruction with shared UI23" if popups
                                 else "passive LS reconstruction with shared UI23")
    elif not stock:
        require(not any(name.startswith("libui23") for name in dependencies(hmi)),
                "shared UI23 host requires --shared-dir")
        symbols = defined_symbols(hmi)
        if symbols & POPUP_MARKERS and symbols & HOST_CORE:
            report["host_needed"] = check_integrated_host(hmi, STAGE / "opt/hmi")
            report["application"] = "3g popup reconstruction with embedded UI23"
    # Older builds repainted the lock screen. It is the original one now.
    report["ui23_chrome"] = "host_needed" in report and "_Z15Ui23PaintChromeh" in defined_symbols(hmi)
    if gl_shim:
        shim = gl_shim.resolve(strict=True)
        if "host_needed" in report:
            check_arm(shim, 3)
            dependencies(shim, "libEGL.so.1")
            require(PAGE_GL | {"eglSwapBuffers"} <= functions(shim),
                    "expected the QEMU EGL/GLES renderer for the shared page")
        binaries["usr/lib/libEGL.so.1"] = shim
    report["sha256"] = {name: digest(path) for name, path in binaries.items()}
    return binaries


def ramdisk(tmp, cfg, binaries, buffered=False, art=None, report=None):
    ini = tmp / "stdplus.ini"
    shutil.copyfile(STAGE / "pss1/stdplus.ini", ini)
    coding._update_stdplus_ini(ini, cfg)
    require(b"RVC=0" in ini.read_bytes(), "Unexpected camera profile")
    block = coding.build_pss_block(bytes.fromhex(cfg["coding_hex"]), data_len=25, client_tag=0, counter=1)
    entries = {"pss1/stdplus.ini": ini.read_bytes(), "pss1/DIAG_PSS_CODING.pss": block,
               "pss2/DIAG_PSS_CODING.pss": block}
    if report is not None and report.get("bench_codecs"):
        entries[media_probe.REGISTRY] = media_probe.registry(STAGE)
        report["bench_registry_sha256"] = hashlib.sha256(entries[media_probe.REGISTRY]).hexdigest()
    for name, path in binaries.items():
        data = path.read_bytes()
        if art is not None:
            require(hashlib.sha256(data).hexdigest() == report["sha256"][name], "Changed ELF")
        require(data[:6] == b"\x7fELF\x01\x01" and data[18:20] == b"\x28\x00" and
                data[16:18] in (b"\x02\x00", b"\x03\x00"), f"Expected ARM ELF32: {path}")
        entries[name] = data
    # Both ES and EGL calls must use a single emulated graphics context.
    if "usr/lib/libEGL.so.1" in entries:
        entries["usr/lib/libGLESv2.so.2"] = b"libEGL.so.1"
    if buffered:
        # BusyBox ash opens /dev/null before applying the background job's
        # stdin redirect. Match the VMF guest until PID 1 mounts devtmpfs.
        entries["dev/null"] = b""
        entries["observer.stdin"] = b"\n"
        # The interface's own preferences go to guest RAM, never to a store.
        entries["lab-init"] = buffered_init(
            b"#!/bin/sh\nexport UI23_PREFERENCES_FILE=/tmp/ui23.pref\nexec /sbin/init\n")
    ram = tmp / "boot.cpio"
    if art is None:
        shutil.copyfile(CACHE / "rootfs.cpio.gz", ram)
    else:
        from isolated_boot import filter_guest
        filter_guest(CACHE / "rootfs.cpio.gz", ram, art)
        entries.update(art)
    entries["TRAILER!!!"] = b""
    with ram.open("ab") as out:
        def align():
            out.write(bytes(-out.tell() % 4))
        align()
        for ino, (name, data) in enumerate(entries.items(), 1):
            mode = 0o100755 if name in ("opt/hmi", "lab-init") else 0o100644
            if name == "usr/lib/libGLESv2.so.2":
                mode = 0o120777
            n = name.encode() + b"\0"
            device = name == "dev/null"
            if not data:
                mode = 0o20666 if device else 0
            fields = (ino, mode, 0, 0, 1, 0, len(data), 0, 0,
                      int(device), 3 * int(device), len(n), 0)
            out.write(b"070701" + b"".join(f"{x:08x}".encode() for x in fields) + n)
            align()
            out.write(data)
            align()
    return ram


def commands(tmp, env, binaries, buffered=False, folder=None, report=None):
    require(digest(BACKUP) == LS_SHA, "Unexpected 5532 LS reference")
    with tarfile.open(BACKUP, "r:") as stock:
        check_stage(stock, STAGE)
        art = None
        if folder is not None:
            from isolated_boot import selected_art
            require(set(binaries) == {"opt/hmi", "usr/lib/libEGL.so.1"},
                    "Isolated UI23 needs an embedded host and QEMU shim only")
            art = selected_art(folder, binaries["opt/hmi"], stock, report)
        require(read(stock, "vipImage.bin", 1<<24) == (CACHE / "vipImage.bin").read_bytes(),
                "LS RH850 VIP mismatch")
        require(read(stock, "kernelImage", 1<<24)[64:] == (CACHE / "zImage").read_bytes(),
                "LS kernel mismatch")
    cfg = coding.normalize_coding_config(dict(platform="PQ", brand="VW", can_speed="LS",
        ops_mode="8K", part_number="6RF035187C", coding_hex="0E000400040013"))
    require(cfg["ops_mode"] == "8K" and not coding.decode_coding_fields(cfg)["rvc_enabled"],
            "Expected 4+4 sensors and no camera")
    profile = tmp / "pq.json"
    profile.write_text(json.dumps(cfg))
    args = [EMU / "tools/run_rcd330.sh", "--dry-run", "--headless", "--fw", BACKUP,
            "--coding-file", profile, "--vip-dflash", tmp / "vip.bin", "--qmp", tmp / "qmp"]
    lines = subprocess.check_output(args, cwd=tmp, env=env, text=True).splitlines()
    arm, vip = map(shlex.split, lines[-2:])
    require(Path(arm[0]) == EMU / "qemu/build/qemu-system-arm" and
            Path(vip[0]) == EMU / "qemu/build/qemu-system-rh850" and
            arm[arm.index("-kernel")+1] == str(CACHE / "zImage") and
            vip[vip.index("-kernel")+1] == str(CACHE / "vipImage.bin") and
            vip[vip.index("-M")+1] == f"rh850-f1l,dflash-file={tmp}/vip.bin" and
            "-drive" not in arm + vip, "Expected isolated dual QEMU")
    for g in ("platform=1", "can-speed=2", "part-num=6RF035187C ", "coding-hex=0E000400040013"):
        require("rcd330-vip." + g in arm, "Unexpected profile " + g)
    for cmd in (arm, vip):
        for i, value in enumerate(cmd):
            if value.startswith("socket,id=vipbr,path="):
                role = "server=on,wait=off" if cmd is arm else "reconnect-ms=100"
                cmd[i] = f"socket,id=vipbr,path={tmp}/bridge,{role}"
            if value.startswith("socket,id=vipctl,host="):
                cmd[i] = f"socket,id=vipctl,path={tmp}/profile,server=on,wait=off"
    idx = arm.index("-initrd")+1
    require(Path(arm[idx]) == CACHE / "rootfs.cpio.gz" and
            "rdinit=/sbin/init" in arm[arm.index("-append")+1], "Wrong RAM boot")
    arm[idx] = str(ramdisk(tmp, cfg, binaries, buffered, art, report))
    if buffered:
        append = arm.index("-append")+1
        arm[append] = arm[append].replace("rdinit=/sbin/init", "rdinit=/lab-init")
    return arm, vip


def capture(tmp, path):
    with socket.socket(socket.AF_UNIX) as s:
        s.settimeout(5)
        s.connect(str(tmp / "qmp"))
        with s.makefile("rb") as stream:
            require("QMP" in json.loads(stream.readline()), "No QMP handshake")
            for msg in (dict(execute="qmp_capabilities"),
                        dict(execute="screendump", arguments=dict(filename=str(path)))):
                s.sendall(json.dumps(msg).encode()+b"\n")
                reply = json.loads(stream.readline())
                while "event" in reply:
                    reply = json.loads(stream.readline())
                require("return" in reply, str(reply))
    data = path.read_bytes()
    require(data[:15] == b"P6\n800 480\n255\n" and len(data) == 1152015, "Wrong frame geometry")
    return {"nonblank": any(data[15:]), "sha256": digest(path)}


def ui23_observation(data):
    """A legacy log cannot exclude display-only or touch-only exposure."""
    probes = b"[UI23] display and touch probes active" in data
    combined = b"[UI23] first presentation with input" in data
    absent = False if probes else None
    primary = b"[UI23] primary menu selected"
    return dict(primary_before_vmf=data.count(primary)==1 and
                0 <= data.find(primary) < data.find(b"[UI23] VMF attached"),
                vmf_attached=b"[UI23] VMF attached" in data,
                page_prepared=b"[UI23] page prepared" in data,
                page_bound=True if b"[UI23] page bound" in data else None,
                input_ready=b"[UI23] input ready" in data,
                input_lost=b"[UI23] input lost" in data,
                probes_active=probes,
                presented=combined or b"[UI23] first frame presented" in data or absent,
                target_routed=combined or b"[UI23] first touch target routed" in data or absent,
                presented_with_input=combined)


def check_passive_ui23(observation):
    require(not observation["presented"], "Unexpected UI23 presentation during passive startup")
    require(not observation["target_routed"], "Unexpected UI23 touch target during passive startup")
    require(observation["probes_active"], "Missing independent UI23 display and touch probes")
    require(observation["vmf_attached"] and observation["page_prepared"],
            "Missing UI23 startup callbacks")
    require(observation["input_ready"] and not observation["input_lost"],
            "Touch device, Qt route or reader was not available throughout the test")


OBSERVED = re.compile(rb"\[UI23\] observed ([a-f0-9]{8}) ([a-f0-9]{8}) ([a-f0-9]{8})\r?\n")
SERVICES = ("volume", "mute", "balance", "fader", "bt_signal", "bt_battery",
            "odometer", "radio", "media", "front_near", "rear_near", "parking_popup",
            "reverse", "extended_reverse")
SIGNALS = ("speed", "rpm", "temperature", "voltage", "oil", "consumption",
           "trip_km", "trip_minutes", "trip_speed", "trip_rate", "long_km", "long_minutes",
           "long_speed", "long_rate") + tuple("candidate_%d" % i for i in range(11)) + (
           "front_seen", "rear_seen", "accessory", "ignition", "brightness", "clock", "layout_4_4")


def service_observation(data):
    """Presence in the HMI, with no raw CAN frames, readings or user input."""
    rows = [tuple(int(x, 16) for x in m) for m in OBSERVED.findall(data)]
    if not rows:
        return None
    signals = services = 0
    for _, sig, svc in rows:
        signals |= sig
        services |= svc
    return dict(changes=len(rows), last_gaps=rows[-1][0],
                signals=[k for i,k in enumerate(SIGNALS) if signals & (1<<i)],
                services=[k for i,k in enumerate(SERVICES) if services & (1<<i)])


def exercise_parking(tmp, log, report):
    """Use only this pair of QEMU guests. Never send touch, PIN or authorization."""
    steps = report["virtual_parking"] = {}
    for label, cmd, mask, expected in (
            ("near", b"OPS 40 30 28 42", 0x600, 0x600),
            ("far", b"OPS 255 255 255 255", 0x600, 0),
            ("reverse", b"REV 1", 0x1000, 0x1000),
            ("forward", b"REV 0", 0x1000, 0)):
        start = log.stat().st_size
        with socket.socket(socket.AF_UNIX) as s:
            s.settimeout(3)
            s.connect(str(tmp / "profile"))
            s.sendall(cmd+b"\n")
            with s.makefile("rb") as replies:
                require(replies.readline(100).split()[:2] == [b"OK",cmd.split()[0]],
                        "Virtual parking command rejected")
        deadline = time.monotonic()+8
        steps[label] = False
        while time.monotonic() < deadline:
            rows = OBSERVED.findall(log.read_bytes()[start:])
            if rows and (int(rows[-1][2],16) & mask) == expected:
                steps[label] = True
                break
            time.sleep(.15)


def boot(tmp, dest, binaries, report, spi_start=False, buffered=False, pace_arm=False, folder=None):
    env = {k: os.environ[k] for k in ("PATH", "HOME", "LANG", "USER") if k in os.environ}
    env.update(QEMU_SMP="1", PYTHONDONTWRITEBYTECODE="1", TMPDIR=str(tmp))
    arm, vip = commands(tmp, env, binaries, buffered, folder, report)
    if pace_arm:
        # Same single-CPU timing model as verify_vmf23_guest. This changes
        # the emulator's clock only. No service or host grant is synthesized.
        arm += ["-icount", "shift=2,align=off,sleep=on", "-accel", "tcg,thread=single"]
    log = dest / "arm.log"
    children = []
    try:
        for cmd, path in ((arm, log), (vip, dest / "vip.log")):
            if cmd is vip:
                deadline = time.monotonic()+8
                while not (tmp / "bridge").is_socket():
                    require(children[0].poll() is None and time.monotonic() < deadline, "No VIP bridge")
                    time.sleep(.05)
                if spi_start:
                    wait_for_ipcl(children[0], log)
            with path.open("xb") as out:
                children.append(subprocess.Popen(cmd, cwd=tmp, env=env, stdin=subprocess.DEVNULL,
                                                  stdout=out, stderr=subprocess.STDOUT))
        # In headless mode JSON alone does not set the two sensor bank sizes.
        # Passive baseline through late capture, then optional virtual OPS.
        require(coding.OPS_MODES["8K"] == (4,4,0,0), "Bad sensor geometry")
        with socket.socket(socket.AF_UNIX) as s:
            s.settimeout(8)
            s.connect(str(tmp / "profile"))
            with s.makefile("rb") as replies:
                for _ in range(40):
                    s.sendall(b"OPS_CFG 4 4 0 0\n")
                    reply = replies.readline(100)
                    if b"disconnected" not in reply:
                        break
                    time.sleep(.1)
                report["ops_reply"] = reply.decode(errors="replace").strip()
                require(reply.startswith(b"OK OPS_CFG"), "OPS_CFG failed")
            report["sensors"] = [4,4,0,0]
        deadline = time.monotonic()+120
        while time.monotonic() < deadline:
            require(all(p.poll() is None for p in children), "QEMU stopped early")
            data = log.read_bytes()
            # Report media service assertions as failures but don't treat
            # them as a display wake marker. Still wait for HMI or timeout.
            if FRAME in data or any(ERROR.search(line) and not line.startswith(b"(media:")
                                    for line in data.splitlines()):
                break
            time.sleep(.25)
        report["first"] = capture(tmp, dest / "first.ppm")
        time.sleep(4)
        report["settled"] = capture(tmp, dest / "settled.ppm")
        time.sleep(12)
        report["late"] = capture(tmp, dest / "late.ppm")
        if report.get("check_ops"):
            report["before_ops"] = service_observation(log.read_bytes())
            exercise_parking(tmp, log, report)
        require(all(p.poll() is None for p in children), "QEMU stopped after capture")
    finally:
        for p in children:
            if p.poll() is None:
                p.terminate()
        for p in children:
            try:
                p.wait(4)
            except subprocess.TimeoutExpired:
                p.kill()
                p.wait()
        data = log.read_bytes() if log.exists() else b""
        if "host_needed" in report:
            report["ui23"] = ui23_observation(data)
            report["observed"] = service_observation(data)
        report.update(main=MAIN in data, wake=FRAME in data,
                      errors=[s[:300].decode(errors="replace") for s in data.splitlines()
                              if ERROR.search(s)][:15])


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("hmi", type=Path, nargs="?", default=STAGE/"opt/hmi")
    cli.add_argument("--logs", type=Path, default=Path.cwd())
    cli.add_argument("--gl-shim", type=Path)
    cli.add_argument("--ui23-folder", type=Path, help="Use only this assembly's artwork and integrated opt/hmi in RAM")
    cli.add_argument("--shared-dir", type=directory,
                     help="libui23.so and libui23page.so for passive observation of an LS reconstruction")
    cli.add_argument("--spi-start", action="store_true")
    cli.add_argument("--buffered", action="store_true")
    cli.add_argument("--bench-codecs", action="store_true", help="In-memory BEEP registry for LS guest only")
    cli.add_argument("--check-ops", action="store_true", help="Exercise virtual sensors after passive capture")
    cli.add_argument("--pace-arm", action="store_true",
                     help="Drive ARM guest timers from instructions on a single virtual CPU")
    arg = cli.parse_args()
    if arg.check_ops and not (arg.ui23_folder and arg.spi_start and arg.buffered and arg.pace_arm):
        cli.error("--check-ops requires --ui23-folder --spi-start --buffered --pace-arm")
    os.umask(0o077)
    if os.getpriority(os.PRIO_PROCESS, 0) < 17:
        os.setpriority(os.PRIO_PROCESS, 0, 17)
    logs = arg.logs.resolve()
    require(CACHE != logs and CACHE not in logs.parents, "Keep logs outside emulator cache")
    dest = Path(tempfile.mkdtemp(dir=logs, prefix="logs-"))
    print(dest, flush=True)
    report = {"profile": "6RF035187C 5532 LS PQ 8K RVC=0", "scope": "QEMU startup only"}
    report.update(bench_codecs=arg.bench_codecs, check_ops=arg.check_ops)
    if arg.check_ops:
        report["scope"] = "QEMU passive startup then virtual proximity and reverse, no unlock"
    try:
        binaries = boot_files(arg.hmi, arg.shared_dir, arg.gl_shim, report)
        with tempfile.TemporaryDirectory(dir="/tmp", prefix="ls-") as tmp:
            report.update(spi_start=arg.spi_start, buffered=arg.buffered, pace_arm=arg.pace_arm)
            boot(Path(tmp), dest, binaries, report, arg.spi_start, arg.buffered, arg.pace_arm,
                 arg.ui23_folder)
        # Offline visual comparison only, after both guests have stopped.
        # This does not demonstrate authentication or interactive operation.
        for frame in ("settled", "late"):
            rgb = (dest / (frame + ".ppm")).read_bytes()[15:]
            report[frame]["matches_ui23"] = ui23_startup_frame(rgb)
            try:
                check_native_baseline(rgb)
            except RuntimeError:
                report[frame]["matches_stock"] = False
            else:
                report[frame]["matches_stock"] = True
        arm = (dest / "arm.log").read_bytes()
        check_native_io(arm, (dest / "vip.log").read_bytes())
        if arg.buffered:
            check_buffers(arm)
        require(report["main"] and report["wake"], "Missing startup or wake marker")
        if "host_needed" in report:
            require(report["ui23"]["primary_before_vmf"], "Missing UI23 selection before VMF startup")
            check_passive_ui23(report["ui23"])
        expected = "matches_ui23" if report["ui23_chrome"] else "matches_stock"
        require(all(report[f][expected] for f in ("settled", "late")),
                f"Startup display failed {expected}. Do not use on a device.")
        require(not report["errors"], "Runtime errors. Inspect arm.log and vip.log.")
        if arg.check_ops:
            require(report["before_ops"] and all(report["virtual_parking"].values()),
                    "Missing integrated HMI observations for virtual parking")
    except Exception as exc:
        report["failure"] = str(exc)
        raise
    finally:
        text = json.dumps(report, indent=2)
        (dest / "report.json").write_text(text+"\n")
        print(text)
