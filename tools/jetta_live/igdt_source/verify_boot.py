"""Passive LS boot, QEMU RAM only. Use --shared-dir DIR with a dynamically
linked reconstruction from link_bench.py. The original HMI cannot use this option.
"""
from pathlib import Path
import argparse, json, os, re, shutil, socket, shlex, subprocess, sys, tarfile, tempfile, time

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[3]
sys.path[:0] = [str(Path(__file__).resolve().parent), str(ROOT / "tools/jetta_live")]
from verify_vmf23_guest import BACKUP, LS_SHA, EMU, check_native_baseline, check_stage, coding, digest, read, require
from verify_vmf23_guest import buffered_init, check_buffers, check_native_io, wait_for_ipcl
from link_bench import (IGDT_REFERENCE, PAGE_GL, check_arm, check_shared_host,
                        dependencies, directory, functions, shared_modules)

CACHE = EMU / "build/cache/std_plus_pss-6.5inch_5532_VW_PQ_ROW_LS_3339064799"
STAGE = CACHE / "stage"
MAIN = b"[HMI_START]HMI main start"
FRAME = b"SendWakeStateToPowerAgent wakeState=2"
ERROR = re.compile(rb"error while loading shared libraries|undefined symbol|symbol lookup error|"
                   rb"version .* not found|segmentation fault|kernel panic|illegal instruction|"
                   rb"unhandled fault|relocation error|assertion .* failed|hmi.*cannot execute", re.I)


def boot_files(hmi, shared_dir, gl_shim, report):
    """Classify by ELF content, never by the displayed image or host filename."""
    hmi = hmi.resolve(strict=True)
    binaries = {"opt/hmi": hmi}
    stock = digest(hmi) == IGDT_REFERENCE
    report.update(application="original LS" if stock else "custom bench executable",
                  graphics="explicit QEMU GL shim" if gl_shim else "emulator cache")
    if shared_dir:
        report["host_needed"] = check_shared_host(hmi)
        for library in shared_modules(shared_dir):
            # In the private RAM filesystem only. The regular ELF loader
            # resolves the two SONAMEs from its default system search path.
            binaries["usr/lib/" + library.name] = library
        report["application"] = "passive LS reconstruction with shared UI23"
    elif not stock:
        require(not any(name.startswith("libui23") for name in dependencies(hmi)),
                "shared UI23 host requires --shared-dir")
    if gl_shim:
        shim = gl_shim.resolve(strict=True)
        if shared_dir:
            check_arm(shim, 3)
            dependencies(shim, "libEGL.so.1")
            require(PAGE_GL | {"eglSwapBuffers"} <= functions(shim),
                    "expected the QEMU EGL/GLES renderer for the shared page")
        binaries["usr/lib/libEGL.so.1"] = shim
    report["sha256"] = {name: digest(path) for name, path in binaries.items()}
    return binaries


def ramdisk(tmp, cfg, binaries, buffered=False):
    ini = tmp / "stdplus.ini"
    shutil.copyfile(STAGE / "pss1/stdplus.ini", ini)
    coding._update_stdplus_ini(ini, cfg)
    require(b"RVC=0" in ini.read_bytes(), "Unexpected camera profile")
    block = coding.build_pss_block(bytes.fromhex(cfg["coding_hex"]), data_len=25, client_tag=0, counter=1)
    entries = {"pss1/stdplus.ini": ini.read_bytes(), "pss1/DIAG_PSS_CODING.pss": block,
               "pss2/DIAG_PSS_CODING.pss": block}
    for name, path in binaries.items():
        data = path.read_bytes()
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
        entries["lab-init"] = buffered_init(b"#!/bin/sh\nexec /sbin/init\n")
    entries["TRAILER!!!"] = b""
    ram = tmp / "boot.cpio"
    shutil.copyfile(CACHE / "rootfs.cpio.gz", ram)
    with ram.open("ab") as out:
        def align():
            out.write(bytes(-out.tell() % 4))
        align()
        for ino, (name, data) in enumerate(entries.items(), 1):
            mode = 0o100755 if name.startswith("opt/") or name == "lab-init" else 0o100644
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


def commands(tmp, env, binaries, buffered=False):
    require(digest(BACKUP) == LS_SHA, "Unexpected 5532 LS reference")
    with tarfile.open(BACKUP, "r:") as stock:
        check_stage(stock, STAGE)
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
    arm[idx] = str(ramdisk(tmp, cfg, binaries, buffered))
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


def boot(tmp, dest, binaries, report, spi_start=False, buffered=False):
    env = {k: os.environ[k] for k in ("PATH", "HOME", "LANG", "USER") if k in os.environ}
    env.update(QEMU_SMP="1", PYTHONDONTWRITEBYTECODE="1", TMPDIR=str(tmp))
    arm, vip = commands(tmp, env, binaries, buffered)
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
        # Set only geometry via this guest's private emulator socket. No CAN,
        # reverse, proximity, touch, power or authorization events are sent.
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
            report["ui23"] = dict(vmf_attached=b"[UI23] VMF attached" in data,
                                  page_prepared=b"[UI23] page prepared" in data,
                                  input_ready=b"[UI23] input ready" in data,
                                  input_lost=b"[UI23] input lost" in data,
                                  presented_with_input=b"[UI23] first presentation with input" in data)
        report.update(main=MAIN in data, wake=FRAME in data,
                      errors=[s[:300].decode(errors="replace") for s in data.splitlines()
                              if ERROR.search(s)][:15])


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("hmi", type=Path, nargs="?", default=STAGE/"opt/hmi")
    cli.add_argument("--logs", type=Path, default=Path.cwd())
    cli.add_argument("--gl-shim", type=Path)
    cli.add_argument("--shared-dir", type=directory,
                     help="directory of libui23.so and libui23page.so (passive reconstruction only)")
    cli.add_argument("--spi-start", action="store_true")
    cli.add_argument("--buffered", action="store_true")
    arg = cli.parse_args()
    os.umask(0o077)
    if os.getpriority(os.PRIO_PROCESS, 0) < 17:
        os.setpriority(os.PRIO_PROCESS, 0, 17)
    logs = arg.logs.resolve()
    require(CACHE != logs and CACHE not in logs.parents, "Keep logs outside emulator cache")
    dest = Path(tempfile.mkdtemp(dir=logs, prefix="logs-"))
    print(dest, flush=True)
    report = {"profile": "6RF035187C 5532 LS PQ 8K RVC=0", "scope": "QEMU startup only"}
    try:
        binaries = boot_files(arg.hmi, arg.shared_dir, arg.gl_shim, report)
        with tempfile.TemporaryDirectory(dir="/tmp", prefix="ls-") as tmp:
            report.update(spi_start=arg.spi_start, buffered=arg.buffered)
            boot(Path(tmp), dest, binaries, report, arg.spi_start, arg.buffered)
        # Offline visual comparison only, after both guests have stopped.
        # This does not demonstrate authentication or interactive operation.
        for frame in ("settled", "late"):
            try:
                check_native_baseline((dest / (frame + ".ppm")).read_bytes()[15:])
            except RuntimeError:
                report[frame]["matches_stock"] = False
            else:
                report[frame]["matches_stock"] = True
        arm = (dest / "arm.log").read_bytes()
        check_native_io(arm, (dest / "vip.log").read_bytes())
        if arg.buffered:
            check_buffers(arm)
        require(report["main"] and report["wake"], "Missing startup or wake marker")
        if arg.shared_dir:
            require(report["ui23"]["vmf_attached"] and report["ui23"]["page_prepared"],
                    "Missing shared UI23 startup callbacks")
            require(report["ui23"]["input_ready"] and not report["ui23"]["input_lost"],
                    "Touch device, Qt route or reader was not available throughout the test")
            require(not report["ui23"]["presented_with_input"],
                    "Unexpected UI23 presentation during passive startup")
        require(all(report[f]["matches_stock"] for f in ("settled", "late")),
                "Startup display differs from stock. Do not use on a device.")
        require(not report["errors"], "Runtime errors. Inspect arm.log and vip.log.")
    except Exception as exc:
        report["failure"] = str(exc)
        raise
    finally:
        text = json.dumps(report, indent=2)
        (dest / "report.json").write_text(text+"\n")
        print(text)
