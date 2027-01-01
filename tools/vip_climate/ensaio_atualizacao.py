#!/usr/bin/env python3
"""Rehearses the CAN processor update with the two QEMU guests. It never touches a radio.

The factory updater (/opt/sysupdate) and the factory flash loader of the CAN processor run unchanged and talk over their
own protocol. QEMU has no code flash controller, so a debugger connection stands in for two loader routines only: erase
one block and program 256-byte pages. It reports every address the loader asks for.

  ensaio_atualizacao.py STAGE WORK --installed a.bin --package b.bin --package-version 7.5.0.4
"""
import argparse, io, json, os, re, shlex, shutil, socket, struct, subprocess, sys, tarfile, tempfile, time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "jetta_live"))
import verify_vmf23_guest as lab

# The same two routines exist in both resident programs (boot manager at 0, flash loader at 0x8000).
ERASE, PROGRAM, GDB_PC = (0x3DF8, 0x9EB8), (0x3E34, 0x9EF4), 64
PIN = (0x455C, 0xA61C)   # after the loader reads the board signal 0x23, which the virtual board leaves low
MARK = bytes((0xA5, 0xA6, 0xA7, (0xA5 + 0xA6 + 0xA7) & 255))   # what the running program leaves at 0x1c67a
SCRIPT = b"#!/bin/sh\nexit 0\n"
PACKAGE = "std_plus_pss-6.5inch_5548_VW_PQ_ROW_UI23.tar"


class Gdb:
    def __init__(self, path):
        self.s = socket.socket(socket.AF_UNIX)
        for _ in range(100):
            try: self.s.connect(path); break
            except OSError: time.sleep(.1)
        self.buf = b""

    def send(self, text):
        data = text.encode()
        self.s.sendall(b"$" + data + b"#%02x" % (sum(data) & 255))

    def read(self, timeout):
        end = time.monotonic() + timeout
        while True:
            m = re.search(rb"\$([^#]*)#..", self.buf)
            if m:
                self.buf = self.buf[m.end():]
                self.s.sendall(b"+")
                return m[1].decode()
            left = end - time.monotonic()
            if left <= 0: return None
            self.s.settimeout(left)
            try: data = self.s.recv(65536)
            except socket.timeout: return None
            if not data: raise SystemExit("QEMU closed the debugger connection")
            self.buf += data

    def ask(self, text):
        self.send(text)
        return self.read(10)

    def reg(self, n): return struct.unpack("<I", bytes.fromhex(self.ask(f"p{n:x}"))[:4])[0]
    def set(self, n, v):
        assert self.ask(f"P{n:x}={struct.pack('<I', v).hex()}") == "OK"
    def mem(self, a, n):
        out = b""
        while len(out) < n:
            out += bytes.fromhex(self.ask(f"m{a + len(out):x},{min(1024, n - len(out)):x}"))
        return out
    def put(self, a, data):
        for i in range(0, len(data), 1024):
            part = data[i:i + 1024]
            assert self.ask(f"M{a + i:x},{len(part):x}:{part.hex()}") == "OK"


def block(n):
    """F1L code flash: eight blocks of 8 KiB, then 32 KiB each."""
    return (n * 0x2000, 0x2000) if n < 8 else (0x10000 + (n - 8) * 0x8000, 0x8000)


def package_tar(files):
    """Only the members the updater needs for the processor, in the layout of the real packages."""
    out = io.BytesIO()
    with tarfile.open(fileobj=out, mode="w", format=tarfile.GNU_FORMAT) as tar:
        seen = set()
        for name, body in files.items():
            for parent in reversed([str(p) for p in Path(name).parents if str(p) != "."]):
                if parent not in seen:
                    seen.add(parent)
                    info = tarfile.TarInfo(parent); info.type, info.mode = tarfile.DIRTYPE, 0o755
                    tar.addfile(info)
            info = tarfile.TarInfo(name); info.size, info.mode = len(body), 0o755
            tar.addfile(info, io.BytesIO(body))
    return out.getvalue()


def fat16(name, body, size=32 << 20):
    """A USB stick with one file in the root, without a partition table."""
    sectors, per, fat, root = size // 512, 4, 64, 32
    first = 1 + 2 * fat + root
    clusters = -(-len(body) // (per * 512))
    boot = struct.pack("<3s8sHBHBHHBHHHII", b"\xeb\x3c\x90", b"MSDOS5.0", 512, per, 1, 2, root * 16, 0, 0xF8, fat, 63, 255, 0, sectors)
    boot += struct.pack("<BBBI11s8s", 0x80, 0, 0x29, 1, b"UI23       ", b"FAT16   ")
    image = bytearray(size)
    image[:len(boot)] = boot; image[510:512] = b"\x55\xaa"
    chain = [0xFFF8, 0xFFFF] + list(range(3, clusters + 2)) + [0xFFFF]
    table = struct.pack(f"<{len(chain)}H", *chain)
    for copy in (1, 1 + fat): image[copy * 512:copy * 512 + len(table)] = table
    short = b"PACOTE~1TAR"
    check = 0
    for c in short: check = (((check & 1) << 7) + (check >> 1) + c) & 255
    units = list(struct.unpack(f"<{len(name)}H", name.encode("utf-16-le"))) + [0]
    units += [0xFFFF] * (-len(units) % 13)
    parts = [units[i:i + 13] for i in range(0, len(units), 13)]
    entries = b""
    for i in reversed(range(len(parts))):
        p = parts[i]
        entries += struct.pack("<B5HBBB6HH2H", (i + 1) | (0x40 if i == len(parts) - 1 else 0), *p[:5], 15, 0, check, *p[5:11], 0, *p[11:])
    entries += struct.pack("<11sBBBHHHHHHHI", short, 32, 0, 0, 0, 0x21, 0x21, 0, 0, 0x21, 2, len(body))
    at = (1 + 2 * fat) * 512
    image[at:at + len(entries)] = entries
    image[first * 512:first * 512 + len(body)] = body
    return bytes(image)


def ramdisk(stage, work, cfg, files):
    (work / "libui23.so").write_bytes(b"")
    (work / "observe").write_bytes(b"")
    ram = lab.test_ramdisk(stage, work, cfg)
    data = ram.read_bytes()
    at = data.rfind(b"070701", 0, data.rfind(b"TRAILER!!!"))
    out = bytearray(data[:at])
    dirs = sorted({str(p) for n in files for p in Path(n).parents if str(p) != "."}, key=len)
    for i, (name, body) in enumerate([(d, None) for d in dirs] + list(files.items()) + [("TRAILER!!!", b"")], 900):
        mode = 0o40755 if body is None else 0o100755
        body, n = body or b"", name.encode() + b"\0"
        out += b"070701" + b"".join(b"%08x" % v for v in (i, mode, 0, 0, 1, 0, len(body), 0, 0, 0, 0, len(n), 0)) + n
        out += bytes(-len(out) % 4) + body
        out += bytes(-len(out) % 4)
    ram.write_bytes(out)
    return ram


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("stage", type=Path); p.add_argument("work", type=Path)
    p.add_argument("--installed", type=Path, required=True); p.add_argument("--package", type=Path, required=True)
    p.add_argument("--package-version", required=True)
    p.add_argument("--flag", default="FLAG_UPDATE_HOST")
    p.add_argument("--no-mark", action="store_true",
                   help="start the processor as after a power cut, without the request that the interface makes")
    p.add_argument("--cut", type=int, default=0, help="stop after this many programmed pages, as in a power cut")
    p.add_argument("--timeout", type=int, default=1500)
    o = p.parse_args()
    stage, work = o.stage.resolve(), o.work.resolve()
    shutil.rmtree(work, ignore_errors=True); work.mkdir(parents=True)
    installed, package = o.installed.read_bytes(), o.package.read_bytes()
    cfg = lab.coding.normalize_coding_config(dict(platform="PQ", brand="VW", can_speed="LS", ops_mode="8K",
                                                  part_number="6RF035187C", coding_hex="0E000400040013"))
    profile = work / "profile.json"; profile.write_text(json.dumps(cfg))
    label = (stage / "opt/stdplus.ini").read_bytes()
    version = ".".join(map(str, installed[0xFFFFC:0x100000])).encode()
    new = re.sub(rb"VIPAP_VER=\S+", b"VIPAP_VER=" + o.package_version.encode(), label).replace(b"\nAP_VER=7.5.0.3", b"\nAP_VER=0.5.0.3")
    config = b"kernel_update:0\nbootloader_update:0\nvip_update:1\nbt_update:0\nmiddleware_update:1\n[file]:[usr]\n"
    # The radio keeps what the processor reported at the last start in [VIP].
    now = label.rstrip() + b"\n[VIP]\nVIPAP_VER=" + version + b"\nVIPBL_VER=2.0.5\n"
    log = (stage / "opt/config/sysupdate.conf").read_bytes().replace(b"ENABLE=0", b"ENABLE=1")
    ram = ramdisk(stage, work, cfg, {
        "pss1/stdplus.ini": now, "opt/stdplus.ini": now,
        # The emulator's mount stands in for the radio's own and skips everything under /dev: let the stick through.
        "bin/mount": b'#!/bin/sh\ncase "$1" in /dev/sd*) exec /bin/busybox mount "$@";; esac\n'
                     b'case "$*" in *ubi*|*remount,ro*) exit 0;; esac\n'
                     b'for t in /proc /sys /dev /tmp; do case " $* " in *" $t "*) grep -q " $t " /proc/mounts && exit 0;; esac; done\n'
                     b'exec /bin/busybox mount "$@"\n',
        "pss1/config/sysupdate.conf": log, "opt/config/sysupdate.conf": log,
        "sysupdate/flag.ini": o.flag.encode() + b"\n",
        # The radio writes this when the owner starts the update, before it restarts.
        "sysupdate/update_info.ini": b"[Package]\nPACK_NAME=" + PACKAGE.encode() + b"\nPACK_STATUS=NEW\n"})
    stick = work / "stick.img"
    stick.write_bytes(fat16(PACKAGE, package_tar({
        "config.txt": config, "opt/stdplus.ini": new, "script/before_app_update.sh": SCRIPT,
        "script/after_app_update.sh": SCRIPT, "usr/ui23-ensaio": b"x", "vipImage.bin": package})))
    with tempfile.TemporaryDirectory(dir="/tmp") as sockets:
        env = {k: v for k, v in os.environ.items() if k in ("PATH", "HOME", "USER", "TMPDIR", "SHELL", "LANG", "LOGNAME")}
        with socket.socket() as free:
            free.bind(("127.0.0.1", 0)); env["QEMU_VIP_PORT"] = str(free.getsockname()[1])
        env["QEMU_SMP"] = "1"
        lines = subprocess.check_output([lab.EMU / "tools/run_rcd330.sh", "--dry-run", "--headless", "--fw", lab.BACKUP,
            "--coding-file", profile, "--vip-dflash", work / "dflash.bin", "--usb", stick, "--qmp", sockets + "/qmp"], env=env, text=True).splitlines()
        arm, vip = (shlex.split(line) for line in lines[-2:])
        for cmd in (arm, vip):
            i = next(i for i, a in enumerate(cmd) if a.startswith("socket,id=vipbr,path="))
            cmd[i] = f"socket,id=vipbr,path={sockets}/vip," + cmd[i].split(",", 3)[3]
        arm[arm.index("-initrd") + 1] = str(ram)
        flash = work / "flash-before.bin"; flash.write_bytes(installed)
        vip[vip.index("-kernel") + 1] = str(flash)
        vip += ["-gdb", f"unix:{sockets}/gdb,server=on,wait=off", "-S"]
        children = []
        try:
            for cmd, name in ((arm, "arm.log"), (vip, "vip.log")):
                children.append(subprocess.Popen(cmd, env=env, stdin=subprocess.DEVNULL,
                                                 stdout=(work / name).open("wb"), stderr=subprocess.STDOUT))
                time.sleep(.5)
            g = Gdb(sockets + "/gdb")
            g.ask("qSupported"); g.ask("?")
            for a in ERASE + PROGRAM + PIN: assert g.ask(f"Z0,{a:x},2") == "OK"
            code = bytearray(installed[:0x100000])
            erased, pages, refused = [], [], []
            if not o.no_mark: g.put(0xFEE07FF0, MARK)
            g.send("c")
            end, quiet = time.monotonic() + o.timeout, None
            while time.monotonic() < end:
                stop = g.read(5)
                if stop is None:
                    if quiet and time.monotonic() - quiet > 20: break
                    if re.search(rb"error_result=[1-9]|count >= max", (work / "arm.log").read_bytes()): break   # refused or given up
                    continue
                at, lr = g.reg(GDB_PC), g.reg(31)
                if at in PIN:
                    g.set(10, 1)
                    for c in ("z", "s", "Z"): g.ask("s" if c == "s" else f"{c}0,{at:x},2")
                    g.send("c"); continue
                if at in ERASE:
                    start, size = block(g.reg(6))
                    assert 0x10000 <= start and start + size <= 0x100000, f"erase outside the program area: {start:#x}"
                    code[start:start + size] = b"\xff" * size
                    g.put(start, b"\xff" * size); erased.append(start)
                elif at in PROGRAM:
                    source, start, size = g.reg(6), g.reg(7), g.reg(8) * 256
                    assert 0x10000 <= start, f"write in the loader area: {start:#x}"
                    if start >= 0x100000:   # no such flash: the chip reports an error
                        refused.append((start, size, g.mem(source, 16).hex())); quiet = time.monotonic()
                        if len(refused) > 50: break   # the emulated link stalled and the loader keeps the last page
                        g.set(10, 1); g.set(GDB_PC, lr); g.send("c"); continue
                    data = g.mem(source, size)
                    assert code[start:start + size] == b"\xff" * size, f"page not erased: {start:#x}"
                    code[start:start + size] = data
                    g.put(start, data); pages.append(start)
                    if o.cut and len(pages) >= o.cut: break
                else: raise SystemExit(f"unexpected stop {stop} at {at:#x}")
                quiet = time.monotonic()
                g.set(10, 0); g.set(GDB_PC, lr); g.send("c")
        finally:
            for c in children: c.terminate()
            for c in children: c.wait()
    log = re.sub(r"\x1b\[[0-9;]*m", "", (work / "arm.log").read_text(errors="replace"))
    for text in ("TypeUpdateVIP is", "SetRecoveryFlag() flag", "error_result=", "count >= max"):
        for line in dict.fromkeys(re.findall(r"[^|\n]*" + re.escape(text) + r"[^\n\r]*", log)): print("  updater:", line)
    if refused: print("  refused by the chip:", len(refused), refused[0])
    (work / "flash-after.bin").write_bytes(bytes(code) + installed[0x100000:])
    same = code[0x10000:] == package[0x10000:0x100000]
    print(f"installed {version.decode()}, package {o.package_version}: {len(erased)} blocks erased, {len(pages)} writes, "
          f"first erase {erased[0] if erased else 0:#x}, program area {'equals the package' if same else 'differs from the package'}, "
          f"loader area {'untouched' if code[:0x10000] == installed[:0x10000] else 'CHANGED'}")


if __name__ == "__main__":
    main()
