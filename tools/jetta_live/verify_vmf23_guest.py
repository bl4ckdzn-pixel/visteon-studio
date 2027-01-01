"""Use the existing PQ LS guest and a temporary RAM disk. No update package."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shlex
import shutil
import socket
import subprocess
import sys
import tarfile
import tempfile
import time

ROOT = Path(__file__).resolve().parents[2]
EMU = ROOT / "emulator/rcd330-fw"
sys.path[:0] = [str(EMU / "tools"), str(ROOT / "tools")]
import rcd330_coding as coding
from verify_jetta_5532 import BACKUP, LS_SHA, check_stage, digest, pq_rx_comparison, read


def require(ok, message):
    if not ok:
        raise RuntimeError(message)


def wait_for_ipcl(arm, log, timeout=120):
    """Pair the older QEMU guests at SPI open, before any test traffic."""
    deadline = time.monotonic() + timeout
    # The ARM HAL reports SPI open before IPCL starts servicing the bridge.
    # Console readiness precedes this by several seconds on a loaded host.
    # No inference from power, anti-theft, parking or display contents.
    with log.open("rb") as stream:
        data = b""
        while time.monotonic() < deadline:
            require(arm.poll() is None, "ARM stopped before IPCL startup")
            chunk = stream.read(65536)
            if chunk:
                data = data[-256:] + chunk
                require(b"Kernel panic" not in data, "ARM kernel panic before IPCL startup")
                if re.search(rb"hal_shim: opened /dev/spidev0\.0 -> fd=[0-9]+", data):
                    return
            else:
                time.sleep(.01)
    raise RuntimeError("ARM did not open the virtual SPI interface")


def check_native_io(data, vip_log=b""):
    """A frozen frame must not hide a touch failure or loss of the VMF service."""
    require(b"RH850 CAN backlog full" not in vip_log, "Virtual RH850 dropped CAN messages")
    require(b"Kernel panic" not in data, "ARM kernel panic")
    require(b"VMF sendto:" not in data and b"nw_vmf_ipc_send: sendto error!" not in data,
            "VMF datagram delivery failed")
    require(b"msgsnd rx queue is full" not in data, "IPCL receive queue saturated")
    require(not re.search(rb"HMI ==== INFO: ts_open error[ \t]*[\r\n]", data),
            "Original 5532 HMI exhausted touch initialization retries")
    require(b"UI23-OBS disconnected" not in data, "Lost native VMF subscription")
    require(b"UI23-OBS unexpected focus" not in data, "Unexpected display or touch focus")


def check_native_vehicle(data, expected):
    check_native_io(data)
    states = re.findall(rb"UI23-OBS vehicle=(\w+)", data)
    require(states and states[-1] == expected,
            f"Expected current vehicle state {expected!r}, recent events {states[-5:]}")


def check_native_media(data):
    # Preserve parking diagnostics even if a separate LS service fails.
    # An OEM frame alone cannot certify a successful startup.
    require(b"GStreamer-CRITICAL" not in data, "Critical error in the OEM media service")


def initial_panel_off(data):
    """First explicit VW backlight report in the virtual boot, before any use."""
    reports = re.findall(rb"VPowerProxy::onSendDisplayOnToVIP pData\[5\]=(\d+)\b", data)
    return bool(reports) and all(state == b"5" for state in reports)


def check_native_baseline(rgb):
    """Offline regression only. Never grant access based on a screenshot."""
    # Reference from the independent unhosted LS boot, ignoring only its
    # blinking 2 x 39 cursor. Comparing to a blank or stalled frame must fail.
    pixels = bytearray(rgb)
    for y in range(85,124):
        p = (800*y+205)*3
        pixels[p:p+6] = bytes(6)
    require(hashlib.sha256(pixels).hexdigest() ==
            "31e6020f8810c3c5bbb4354d8c1f705b8520e8588ef09d1ca1c2ca368214b5e4",
            "Unexpected 5532 LS startup frame")


def parking_markers(command):
    """Both independent HMI and UI23 readings must match all four positions."""
    op, *values = command.split()
    require(op == b"OPS" and len(values) == 4, "Expected a four-position OPS fixture")
    for channel, prefix in ((b"1", b"v"), (b"2", b"h")):
        yield b"UI23-OBS OPS" + channel + b"=" + b",".join(values)
        fields = (prefix + suffix + b" = " + value
                  for suffix, value in zip((b"la", b"lm", b"rm", b"ra"), values))
        yield b"HMI ==== INFO: " + b", ".join(fields)


def buffered_init(script):
    """Set queue capacity only inside the ephemeral Linux 3.0 guest."""
    require(script.startswith(b"#!/bin/sh\n"), "Missing RAM init script")
    # UNIX socket limits from rcd330-fw b9f86a66 tools/arm_init/init.c.
    # Also give the IPCL SysV RX queue 64 KiB. Leave mounts and PID 1
    # to /sbin/init, even if the guest lacks a sysctl. The VMF server
    # can reset max_dgram_qlen to 200. Reapply once for new clients.
    return b"""#!/bin/sh
(
n=0
until [ -e /proc/self/stat ] && [ -c /dev/console ]; do
    n=$((n+1)); [ "$n" -le 100 ] || exit 1
    /bin/usleep 5000
done
exec >/dev/console 2>&1
echo 4096 > /proc/sys/net/unix/max_dgram_qlen || exit 1
echo 65536 > /proc/sys/kernel/msgmnb || exit 1
echo 8388608 > /proc/sys/net/core/rmem_max || exit 1
echo 4194304 > /proc/sys/net/core/rmem_default || exit 1
q=$(/bin/cat /proc/sys/net/unix/max_dgram_qlen)
r=$(/bin/cat /proc/sys/net/core/rmem_default)
echo "UI23-LAB startup queue=$q rmem=$r"
n=0
until [ -S /tmp/127.0.0.1 ]; do
    n=$((n+1)); [ "$n" -le 200 ] || exit 1
    /bin/usleep 25000
done
q=$(/bin/cat /proc/sys/net/unix/max_dgram_qlen)
if [ "$q" = 200 ]; then
    echo 4096 > /proc/sys/net/unix/max_dgram_qlen || exit 1
    q=$(/bin/cat /proc/sys/net/unix/max_dgram_qlen)
fi
m=$(/bin/cat /proc/sys/kernel/msgmnb)
echo "UI23-LAB running queue=$q msgmnb=$m"
) </observer.stdin &
""" + script.split(b"\n", 1)[1]


def check_buffers(data):
    start = data.find(b"UI23-LAB startup queue=4096 rmem=4194304")
    ready = data.find(b"UI23-LAB running queue=4096 msgmnb=65536")
    require(0 <= start < ready, "Could not confirm guest queue capacity")


def native_init(observe_at, buffered=False):
    # Process startup is a readiness signal for the passive observer only.
    # Neither its existence nor the initial screen grants any control.
    delay = b"sleep 1"
    if observe_at:
        service = {"power": b"pwr_agent", "preload": b"pwr_agent", "hmi": b"hmi"}[observe_at]
        delay = (b"n=0; until /bin/pidof " + service + b" >/dev/null 2>&1; do "
                 b"n=$((n+1)); [ \"$n\" -le 120 ] || exit 1; sleep 1; done; "
                 b"echo 'UI23-OBS service started'")
    if observe_at == "preload":
        # Only unpack UI23 assets early. The same pwr_agent readiness
        # check still precedes VMF subscription. No marker grants focus.
        delay += b"; : > /tmp/ui23-service-ready) </observer.stdin &\n("
    else:
        delay += b"; "
    script = (b"#!/bin/sh\n(" + delay +
              b"LD_LIBRARY_PATH=/labgl:/opt/lib:/usr/lib exec /ui23-observe" +
              (b" --preload" if observe_at == "preload" else b"") +
              b") </observer.stdin &\nexec /sbin/init\n")
    return buffered_init(script) if buffered else script


def test_ramdisk(stage, work, cfg, late=False, native=False, observe_at=None, buffered=False):
    """Append only the lab profile and reader. Keep OEM files in the cache intact."""
    ini = work / "stdplus.ini"
    shutil.copyfile(stage / "pss1/stdplus.ini", ini)
    coding._update_stdplus_ini(ini, cfg)
    require(b"RVC=0" in ini.read_bytes(), "Expected camera off")
    settings = coding.build_pss_block(bytes.fromhex(cfg["coding_hex"]), data_len=25,
                                      client_tag=0, counter=1)
    files = {
        "pss1/stdplus.ini": ini.read_bytes(),
        "pss1/DIAG_PSS_CODING.pss": settings,
        "pss2/DIAG_PSS_CODING.pss": settings,
        "dev/null": b"",
        # /sbin/init may replace /dev as the background shell redirects
        # its stdin. Give the observer its own empty, read-only file.
        "observer.stdin": b"",
        "lib/libui23.so": (work / "libui23.so").read_bytes(),
        "ui23-observe": (work / "observe").read_bytes(),
        "ui23-lab": (b"#!/bin/sh\n(sleep 1; LD_LIBRARY_PATH=/opt/lib:/usr/lib "
                     b"exec /ui23-observe" + (b" --late" if late else b"") +
                     b") </observer.stdin &\nexec /sbin/init\n"),
        "TRAILER!!!": b""
    }
    if native:
        # Private search path for this test process only. Never replace the
        # display libraries that QEMU supplies for the original VW process.
        files.pop("TRAILER!!!")
        files["ui23-lab"] = native_init(observe_at, buffered)
        files["labgl"] = b""
        files["labgl/libui23page.so"] = (work / "libui23page.so").read_bytes()
        with tarfile.open(BACKUP,"r:") as stock:
            for soname, target in (("libGLESv2.so.2","libGLESv2-fb.so.2.0.0"),
                                   ("libEGL.so.1","libEGL-fb.so"),
                                   ("libGAL.so","libGAL-fb.so")):
                link = stock.getmember("usr/lib/" + soname)
                require(link.issym() and link.linkname == target, "Unexpected native library")
                files["labgl/"+soname] = read(stock,"usr/lib/"+target,1 << 24)
        files["TRAILER!!!"] = b""
    ram = work / "vmf-test.cpio"
    shutil.copyfile(stage.parent / "rootfs.cpio.gz", ram)
    with ram.open("ab") as stream:
        def align():
            stream.write(bytes(-stream.tell() % 4))
        align()
        for i, (name, data) in enumerate(files.items(), 1):
            device = name == "dev/null"
            mode = 0o100755 if name.startswith(("ui23-", "lib/")) else 0o100644
            if not data:
                mode = 0o20666 if device else 0
            if name == "observer.stdin":
                mode = 0o100444
            if name == "labgl":
                mode = 0o40755
            n = name.encode() + b"\0"
            values = (i, mode, 0, 0, 1, 0, len(data), 0, 0, int(device), 3*int(device), len(n), 0)
            stream.write(b"070701" + b"".join(f"{v:08x}".encode() for v in values) + n)
            align()
            stream.write(data)
            align()
    return ram


def klima_replies():
    """Fixed Passat B7 reference, module-to-radio direction only."""
    path = Path(__file__).with_name("fixtures") / "pq33_rx.crtd"
    rows = []
    for line in path.read_text(encoding="ascii").splitlines():
        m = re.fullmatch(r"(\d{1,2}\.\d{6}) 1R11 000006DB ((?:[0-9A-F]{2} ){1,7}[0-9A-F]{2})", line)
        require(m, "Expected a classic CAN Klima1 reply")
        stamp = float(m[1])
        require((not rows or rows[-1][0] < stamp) and stamp < 60, "Bad reference timeline")
        rows.append((stamp, b"CAN 6DB " + m[2].encode("ascii")))
    require(len(rows) == 90 and rows[0][0] == 0, "Incomplete PQ climate reference")
    return rows


def ops_replies():
    """Two fixed, receive-only PQ traces. No arbitrary files or vehicle targets."""
    for tag, count, expected in (
        ("startup", 45, "7ea1b8966bbd745bd0c7b1aeb8cfbe2f9f5ad40759407e49a741c8d34e634315"),
        ("ack", 311, "e46e5c4cb0e4bcce3aee9d134b072f935c57e928aff4f9aed131c5ae96bcb9bc"),
    ):
        path = Path(__file__).with_name("fixtures") / f"pq41_ops_{tag}_rx.crtd"
        require(digest(path) == expected, "Unexpected OPS fixture")
        rows = []
        for line in path.read_bytes().splitlines():
            m = re.fullmatch(rb"(\d{1,2}\.\d{6}) 1R11 000006DA ((?:[0-9A-F]{2} ){1,7}[0-9A-F]{2})", line)
            require(m, "Invalid OPS sensor report")
            stamp = float(m[1])
            require((not rows or rows[-1][0] < stamp) and stamp < 31, "Bad OPS timeline")
            # The recorded Passat also declares side sensors, a layout that UI23
            # leaves to the factory page. Declare the 4+4 sensors of the Jetta.
            data = m[2].replace(b"8E 04 04 04 04", b"8E 04 04 00 00")
            rows.append((stamp, data))
        require(len(rows) == count, "Incomplete OPS reference")
        yield tag, rows


def verify(stage, work, sockets, trip=False, climate=False, late=False, ops=False,
           native=False, sync_vip=False, observe_at=None, smp=1, spi_start=False, buffered=False,
           pace_arm=False, panel_power=False, climate_vip=False):
    require(smp in (1, 2), "Expected one or two virtual ARM cores")
    require(not (sync_vip or spi_start) or native, "Synchronized startup requires the native page test")
    require(not (sync_vip and spi_start), "Choose one RH850 startup trigger")
    require(not buffered or native, "Buffered startup requires the native page test")
    require(not pace_arm or (native and smp == 1), "Instruction clock requires one native ARM CPU")
    require(not panel_power or (native and observe_at), "Power button test requires a deferred observer")
    require(not observe_at or native, "Waiting for an OEM service requires the native page test")
    require(digest(BACKUP) == LS_SHA, "Expected the original 5532 LS archive")
    with tarfile.open(BACKUP, "r:") as stock:
        checked = check_stage(stock, stage)
        if climate or ops or native or climate_vip:
            image = read(stock, "vipImage.bin", 1 << 24)
        if climate:
            print("Static PQ RX candidates:", pq_rx_comparison(image), flush=True)
    print(f"Verified {len(checked)} staged OEM files against 5532 LS", flush=True)
    profile = work / "test-pq.json"
    cfg = coding.normalize_coding_config(dict(platform="PQ", brand="VW", can_speed="LS",
        ops_mode="8K", part_number="6RF035187C", coding_hex="0E000400040013"))
    require(cfg["ops_mode"] == "8K" and not coding.decode_coding_fields(cfg)["rvc_enabled"],
            "Expected 4+4 virtual sensors without RVC")
    profile.write_text(json.dumps(cfg))
    qmp = sockets / "qmp"
    with socket.socket() as free:
        free.bind(("127.0.0.1", 0))
        port = free.getsockname()[1]
    env = {k: v for k, v in os.environ.items()
           if k in ("PATH","HOME","USER","TMPDIR","SHELL","LANG","LOGNAME")}
    env.update(QEMU_VIP_PORT=str(port), QEMU_SMP=str(smp))
    args = [EMU / "tools/run_rcd330.sh", "--dry-run", "--headless", "--fw", BACKUP,
            "--coding-file", profile, "--vip-dflash", work / "scratch.bin", "--qmp", qmp]
    lines = subprocess.check_output(args, env=env, text=True).splitlines()
    arm, vip = (shlex.split(line) for line in lines[-2:])
    require(Path(arm[0]) == EMU / "qemu/build/qemu-system-arm" and
            Path(vip[0]) == EMU / "qemu/build/qemu-system-rh850", "Unexpected guest commands")
    if climate or ops or native:
        vip_path = Path(vip[vip.index("-kernel") + 1])
        require(vip_path == stage.parent / "vipImage.bin" and vip_path.read_bytes() == image,
                "Virtual CAN processor differs from the 5532 LS archive")
    if climate_vip:
        # An adapted copy in the work folder. The cached stock image stays intact.
        sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "vip_climate"))
        import patch_vip
        adapted = work / "vip-climate.bin"
        adapted.write_bytes(patch_vip.patch(image)[0])
        vip[vip.index("-kernel") + 1] = str(adapted)
    # --dry-run exits before starting either guest. Use an isolated socket
    # and match the ARM-server-first order of run_rcd330.sh.
    bridge = sockets / "vip"
    for cmd in (arm, vip):
        endpoints = [i for i,arg in enumerate(cmd) if arg.startswith("socket,id=vipbr,path=")]
        require(len(endpoints)==1, "Unexpected VMF bench bridge")
        idx = endpoints[0]
        suffix = cmd[idx].split(",",3)[3]
        require(suffix == ("server=on,wait=off" if cmd is arm else "reconnect-ms=100"),
                "Unexpected VIP socket role")
        cmd[idx] = f"socket,id=vipbr,path={bridge},{suffix}"
    require("rcd330-vip.part-num=6RF035187C " in arm and "rcd330-vip.can-speed=2" in arm
            and "rcd330-vip.coding-hex=0E000400040013" in arm, "Wrong guest profile")
    if native:
        endpoint = f"socket,id=vipctl,host=127.0.0.1,port={port},server=on,wait=off"
        require(arm.count(endpoint) == 1 and "rcd330-vip.chardev=vipctl" in arm,
                "Unexpected guest control socket")
        arm[arm.index(endpoint)] = f"socket,id=vipctl,path={sockets}/profile,server=on,wait=off"
    init, append = arm.index("-initrd")+1, arm.index("-append")+1
    require(Path(arm[init]) == stage.parent / "rootfs.cpio.gz"
            and "rdinit=/sbin/init" in arm[append], "Unexpected staged rootfs")
    arm[init] = str(test_ramdisk(stage, work, cfg, late, native, observe_at, buffered))
    if pace_arm:
        # Advance guest timers by executed instructions instead of charging
        # ARM timeouts for time descheduled by macOS. RH850 is independent.
        arm += ["-icount", "shift=2,align=off,sleep=on", "-accel", "tcg,thread=single"]
    arm[append] = arm[append].replace("rdinit=/sbin/init", "rdinit=/ui23-lab")
    log = work / "vmf-arm.log"
    vip_log = work / "vmf-vip.log"
    children = []

    def wait_for(marker, since=0, timeout=8):
        # VST_TEST_PATIENCE=4 gives a busy computer more time. What must happen stays the same.
        deadline = time.monotonic()+timeout*float(os.environ.get("VST_TEST_PATIENCE", "1"))
        while time.monotonic() < deadline:
            data = log.read_bytes()
            if native:
                check_native_io(data, vip_log.read_bytes())
            if marker in data[since:]:
                return
            require(all(p.poll() is None for p in children), "Guest stopped early")
            time.sleep(.15)
        recent = log.read_bytes()[since:].splitlines()
        events = [line[-100:] for line in recent if b"UI23-OBS" in line]
        gaps = [line.split(b"UI23-OBS gaps=")[-1] for line in recent if b"UI23-OBS gaps=" in line]
        if gaps:
            print(f"Last VMF input gaps: {gaps[-1][:100]!r}", flush=True)
        raise RuntimeError(f"Missing guest event {marker!r}, recent events {events[-8:]}")

    def simulate(command, *, starting=False):
        if native:
            with socket.socket(socket.AF_UNIX) as sim:
                sim.settimeout(3)
                sim.connect(str(sockets / "profile"))
                with sim.makefile("rb") as stream:
                    for _ in range(40 if starting else 1):
                        sim.sendall(command+b"\n")
                        reply = stream.readline(100).split()
                        if b"disconnected" not in reply:
                            break
                        time.sleep(.1)
                require(reply[:2] == [b"OK", command.split()[0]],
                        f"Guest rejected virtual {command!r}: {reply!r}")
            return
        # The ephemeral VIP port belongs only to this pair of QEMU guests.
        with socket.create_connection(("127.0.0.1",port),timeout=3) as sim:
            sim.sendall(command+b"\n")
            require(sim.recv(100).startswith(b"OK"), "QEMU rejected test signal")

    def ops_checks():
        # Positive control uses the VIP emulator's own synthetic sensor banks.
        # Both listeners must respond before we interpret the trace results.
        for command in (b"OPS 40 30 28 42", b"OPS 255 255 255 255"):
            start = log.stat().st_size
            simulate(command)
            for marker in parking_markers(command):
                wait_for(marker, start)
        wait_for(b"UI23-OBS vehicle=clear",start)
        time.sleep(.8)
        reference = capture("ops-reference")
        for tag, rows in ops_replies():
            start = log.stat().st_size
            origin = time.monotonic()
            expected = {1:set(), 2:set()}
            for stamp, data in rows:
                frame = bytes.fromhex(data.decode("ascii"))
                if len(frame)==8 and frame[0] in (0x32,0x42) and frame[1] in (0x92,0x93):
                    values = tuple(frame[2:6])
                    if min(values)<255:
                        expected[frame[1]-0x91].add(values)
                time.sleep(max(0, origin+stamp-time.monotonic()))
                simulate(b"CAN 6DA " + data)
            time.sleep(.8)
            section = log.read_bytes()[start:]
            for bank, prefix in ((1,b"v"),(2,b"h")):
                decoded = set()
                for row in re.findall(rb"UI23-OBS OPS%d=(\d+,\d+,\d+,\d+)" % bank, section):
                    decoded.add(tuple(map(int,row.split(b","))))
                matches = expected[bank] & decoded
                common = 0
                for values in matches:
                    fields = [prefix + suffix + b" = " + str(v).encode()
                              for suffix,v in zip((b"la",b"lm",b"rm",b"ra"),values)]
                    common += b"HMI ==== INFO: " + b", ".join(fields) in section
                print(f"OPS {tag} bank {bank} distinct occupied samples: source {len(expected[bank])}, "
                      f"UI23 matches {len(matches)}, both UI23 and HMI {common}",flush=True)
                require(common == len(expected[bank]), f"Missing {tag} sensor samples in bank {bank}")
            # Compare each process in its own order, since log lines interleave.
            # Repeated requests are possible before the acknowledgement arrives.
            ui = re.findall(rb"UI23-OBS popup op=(\d+) mode=(\d+) held=(\d+)",section)
            hmi = re.findall(rb"CarIfPopupCmd_(Request|Acknowledge) (\d+)",section)
            if tag == "ack":
                def distinct(events):
                    return [event for i,event in enumerate(events) if not i or event!=events[i-1]]
                require(distinct(ui) == [(b"1",b"1",b"1"),(b"2",b"1",b"1"),
                                         (b"1",b"0",b"1"),(b"2",b"0",b"0")],
                        f"Unexpected UI23 popup priority sequence {ui}")
                require(distinct(hmi) == [(b"Request",b"1"),(b"Acknowledge",b"1"),
                                          (b"Request",b"0"),(b"Acknowledge",b"0")],
                        f"Unexpected 5532 popup sequence {hmi}")
            print(f"OPS {tag}: {len(rows)} RX, popup events UI23 {len(ui)}, HMI {len(hmi)}, "
                  f"parking transitions {section.count(b'UI23-OBS vehicle=parking')}",flush=True)
            # Never treat a successful emulated delivery as proof of physical focus.
            out = capture("ops-" + tag)
            require(all(205<=i//3%800<=206 and 85<=i//3//800<=123
                        for i,(a,b) in enumerate(zip(reference,out)) if a!=b),
                    "Unexpected difference outside stock cursor")

    def climate_checks():
        # Positive controls use the same QEMU CAN input as the four PQ35
        # samples. A socket acknowledgement alone does not prove VMF delivery.
        def control(payload, marker):
            start = log.stat().st_size
            for _ in range(4):
                simulate(payload)
                time.sleep(.15)
            wait_for(b"UI23-OBS " + marker, start)
            print("Virtual PQ control:", marker.decode(), flush=True)

        control(b"CAN 62B 50 10 20 40 48 00 2B 40", b"MFA2 OK")
        # Synthetic mClima_1..4 fixtures, not a recording of the Jetta.
        # Preserve DLC (mClima_3 has seven bytes) and nominal periods.
        # Raw seat codes are distinct test values, not heat levels.
        # These frames do not exercise a negotiated BAP_Clima session.
        for phase, samples in [
            ("baseline", (b"3E1 00 90 00 00 00 00 00 00",
                          b"3E3 00 00 8E 00 00 00 00 00",
                          b"5E1 00 00 00 00 00 00 00",
                          b"5E3 8E 8E 00 00 00 00 00 00")),
            ("A/C, seats, air distribution and fan", (
                          b"3E1 14 90 00 00 7D 00 02 00",
                          b"3E3 00 00 8E 13 00 00 00 00",
                          b"5E1 91 00 00 42 00 00 00",
                          b"5E3 8D 94 00 00 05 00 00 00")),
        ]:
            start = log.stat().st_size
            for tick in range(24):
                for period, frame in zip((1, 8, 2, 4), samples):
                    if tick % period == 0:
                        simulate(b"CAN " + frame)
                time.sleep(.1)
            events = log.read_bytes()[start:]
            print(f"Virtual PQ {phase}: {events.count(b'UI23-OBS BAP candidates=')} "
                  "changes in cumulative candidate mask", flush=True)
        if climate_vip:
            # Every frame must arrive once, in order, with its exact bytes.
            burst = [(0, "14 90 00 00 7D 00 02 00"), (1, "00 00 8E 13 00 00 00 01"),
                     (2, "91 00 00 42 00 00 5A"), (3, "8D 94 00 00 05 00 00 08"),
                     (4, "80 0A 38 01 02 03")] * 8
            names = ("3E1", "3E3", "5E1", "5E3", "6DB")
            time.sleep(1)
            start = log.stat().st_size
            sent = []
            for count, (kind, data) in enumerate(burst):
                data = f"{count:02X}" + data[2:]
                simulate(f"CAN {names[kind]} {data}".encode())
                sent.append((kind, data))
                time.sleep(.05)
            time.sleep(1)
            seen = []
            for line in log.read_bytes()[start:].splitlines():
                m = re.search(rb"UI23-OBS CLIMATE (\d) (\d)((?: [0-9A-F]{2}){8})\.", line)
                if m:
                    seen.append((int(m[1]), " ".join(m[3].decode().split()[:int(m[2])])))
            print(f"Adapted VIP: {len(seen)}/{len(sent)} climate frames reached Linux", flush=True)
            require(seen == sent, f"Lost, repeated or changed climate frames: {seen[:6]}")
            control(b"CAN 62D 56 20 56 40 73 00 28 40", b"MFA3 OK")
        rows = klima_replies()
        start = log.stat().st_size
        origin = time.monotonic()
        for offset, command in rows:
            time.sleep(max(0, origin + offset - time.monotonic()))
            simulate(command)
        time.sleep(.7)
        control(b"CAN 555 00 00 00 00 00 00 00 8D", b"oil OK")
        events = log.read_bytes()[start:]
        print(f"Passat B7 DF3.3: {len(rows)} virtual replies, "
              f"{events.count(b'UI23-OBS VMF52/1 ')} reports on 52/1, "
              f"{events.count(b'UI23-OBS BAP candidates=')} changes in 112/1 candidate mask. "
              "No 0x6CB requests or live session.", flush=True)

    def trip_checks():
        # Virtual PQ35 odometer memories. MFA2 in L/100 km, MFA3 in km/L.
        # Fixed simulated readings only. The ARM library has no vehicle TX.
        # Separate the inputs so each readout can be attributed to a single
        # virtual source. Move elapsed time first to exercise change reports.
        for name,cmd in [
            ("MFA2",b"CAN 62B 50 10 20 40 48 00 2B 40"),
            ("MFA3",b"CAN 62D 56 20 56 40 73 00 28 40"),
            ("oil",b"CAN 555 00 00 00 00 00 00 00 8D"),
            ("oil fault",b"CAN 555 10 00 00 00 00 00 00 9E"),
        ]:
            start = log.stat().st_size
            if name in ("MFA2","MFA3"):
                parts=cmd.split()
                parts[6]=b"31"
                for _ in range(4):
                    simulate(b" ".join(parts))
                    time.sleep(.18)
            for _ in range(6):
                simulate(cmd)
                time.sleep(.15)
            wait_for(f"UI23-OBS {name} OK".encode(),start)
            print(f"Virtual PQ {name} decoded",flush=True)
        for speed in (26,68,0):
            start = log.stat().st_size
            simulate(f"SPEED {speed}".encode())
            for group in (162,16):
                wait_for(f"UI23-OBS speed{group}={speed * 100}".encode(),start)
            print(f"Virtual speed {speed} km/h in both channels",flush=True)
        for rpm in (840,2370,0):
            start = log.stat().st_size
            simulate(f"RPM {rpm}".encode())
            wait_for(f"UI23-OBS rpm4={rpm * 4} matched".encode(), start)
            print(f"Virtual engine {rpm} rpm in both channels", flush=True)
        # Vary unit and reading independently, then invalidate the unit.
        for rate, unit in [(80, 1), (80, 2), (80, 8), (8, 8), (8, 3)]:
            start = log.stat().st_size
            expected = -1 if unit == 3 else unit
            marker = f"UI23-OBS MFA1 rate={rate} unit={expected}.".encode()
            # Keep the simulated sender active until the change reaches VMF.
            # An ACK from the virtual CAN socket alone is insufficient.
            for _ in range(12):
                simulate(f"CAN 629 {rate:02X} {unit << 4:02X} 4D 41 20 10 40 00".encode())
                time.sleep(.1)
                if marker in log.read_bytes()[start:]:
                    break
            wait_for(marker, start, timeout=1)
            print(f"Virtual MFA1 decoded {rate} tenths, unit {expected}", flush=True)

    def capture(name):
        dest = work / (name + ".ppm")
        with socket.socket(socket.AF_UNIX) as sock:
            sock.settimeout(4)
            sock.connect(str(qmp))
            with sock.makefile("rb") as inp:
                require("QMP" in json.loads(inp.readline()), "Failed QMP handshake")
                for msg in [dict(execute="qmp_capabilities"),
                            dict(execute="screendump", arguments=dict(filename=str(dest)))]:
                    sock.sendall(json.dumps(msg).encode()+b"\n")
                    reply = json.loads(inp.readline())
                    while "event" in reply:
                        reply = json.loads(inp.readline())
                    require("return" in reply, "Failed capture")
        raw = dest.read_bytes()
        require(raw[:15] == b"P6\n800 480\n255\n" and len(raw) == 1152015, "Wrong screen")
        return raw[15:]

    startup_error = None
    try:
        with vip_log.open("xb") as v, log.open("xb") as a:
            for cmd, out in [(arm,a), (vip,v)]:
                if cmd is vip:
                    deadline = time.monotonic()+3
                    while not bridge.is_socket():
                        require(children[0].poll() is None, "ARM stopped before opening the VIP bridge")
                        require(time.monotonic()<deadline, "VIP bridge unavailable")
                        time.sleep(.02)
                    if spi_start:
                        wait_for_ipcl(children[0], log)
                        print("ARM opened SPI, starting virtual RH850", flush=True)
                    elif sync_vip:
                        # ARM unpacks the full LS initramfs before enabling its
                        # console. Starting the virtual RH850 during that long
                        # interval can overflow the emulator's CAN backlog.
                        # Synchronize on kernel progress, never an HMI state.
                        wait_for(b"console [ttymxc0] enabled", timeout=90)
                        print("ARM kernel console ready, starting virtual RH850", flush=True)
                children.append(subprocess.Popen(cmd, env=env, stdin=subprocess.DEVNULL,
                                stdout=out, stderr=subprocess.STDOUT))
            if native:
                # The headless bridge needs the sensor layout before the
                # guest initializes its BAP receivers, just as in verify_boot.
                require(coding.OPS_MODES[cfg["ops_mode"]] == (4,4,0,0), "Unexpected sensor layout")
                if not sync_vip and not spi_start and not observe_at:
                    # Retain the original virtual ignition-on regression case.
                    # Deferred startup uses the same passive geometry-only
                    # profile as the independent verify_boot.py reference.
                    simulate(b"IGN 2", starting=True)
                simulate(b"OPS_CFG 4 4 0 0", starting=True)
            # Time both captures from the original wake, including any
            # time spent pressing the front-panel button. Some LS boots
            # publish no OPS until the panel is on.
            wait_for(b"SendWakeStateToPowerAgent wakeState=2", timeout=120)
            markers = (b"launcher started",b"subscribed",b"wake=2",b"drained",b"vehicle=clear",b"delivered=500 ")
            if native:
                wake = time.monotonic()
                if buffered:
                    check_buffers(log.read_bytes())
                if panel_power:
                    # Dedicated front-panel fixture. Only use the private
                    # emulated button. Never treat this as an automatic boot,
                    # a grant, or a command to a connected radio.
                    if initial_panel_off(log.read_bytes()):
                        print("Backlight initially off, one QEMU POWER press", flush=True)
                        try:
                            simulate(b"BTN POWER 1")
                            time.sleep(.35)
                        finally:
                            simulate(b"BTN POWER 0")
                    else:
                        print("No virtual POWER press", flush=True)
                # Compare with the independently captured original, not merely
                # with a first frame that might itself already be incorrect.
                def check_wake(delay):
                    time.sleep(max(0, wake+delay-time.monotonic()))
                    rgb = capture(f"native-wake-{delay}")
                    return rgb

                def compare_wake(delay, rgb):
                    check_native_baseline(rgb)
                    print(f"Stock LS display at wake +{delay}s matches baseline", flush=True)
                early = check_wake(4)
                if observe_at:
                    # Keep the second frame as evidence even if an early
                    # frame differs. Either mismatch still fails the test.
                    settled = check_wake(16)
                    try:
                        compare_wake(4, early)
                    except RuntimeError as error:
                        if not panel_power:
                            raise
                        # The front-panel fixture can still collect parking
                        # diagnostics if the settled OEM frame is correct.
                        # Do not turn a late wake into a passing startup.
                        startup_error = error
                        print(f"FAIL wake +4s: {error}. Diagnostics only.", flush=True)
                    compare_wake(16, settled)
                    if panel_power:
                        require(b"onSendDisplayOnToVIP pData[5]=4" in log.read_bytes(),
                                "VW did not enable the virtual backlight")
                    wait_for(b"UI23-OBS service started")
                    wait_for(b"UI23-OBS native loaded")
                    if observe_at == "preload":
                        data = log.read_bytes()
                        require(0 <= data.find(b"UI23-OBS artwork ready") < data.find(b"UI23-OBS native loaded"),
                                "Artwork was not ready before VMF startup")
                    require(log.read_bytes().index(b"UI23-OBS service started") <
                            log.read_bytes().index(b"UI23-OBS native loaded"),
                            "Native module preceded service startup")
                else:
                    compare_wake(4, early)
                for marker in parking_markers(b"OPS 255 255 255 255"):
                    if marker.startswith(b"HMI "):
                        wait_for(marker)
                markers = (b"native loaded",b"subscribed",b"vehicle=clear",b"waiting for page owner")
            for event in markers:
                wait_for(b"UI23-OBS "+event, timeout=30)
            if late:
                split = b"UI23-OBS restarting"
                wait_for(split, timeout=15)
                offset = log.read_bytes().index(split)
                wait_for(b"UI23-OBS delivered=500 ", offset, timeout=70)
                for tag, section in zip(("startup", "late"), log.read_bytes().split(split,1)):
                    window = re.search(rb"UI23-OBS window wake=(\d+) power=(\d+) banks=(\d+) "
                                       rb"reverse=(\d+)/(\d+) state=(\d+)\.", section)
                    require(window is not None, "Missing 500-event window")
                    _, power, banks, rev, alt, state = map(int,window.groups())
                    require(rev and alt, "Missing positive controls in VMF window")
                    if not power or banks<2:
                        require(state!=2 and b"UI23-OBS vehicle=clear" not in section,
                                "Reused power or parking status across restart")
                    print(tag, window[0].decode(), flush=True)
            elif ops:
                ops_checks()
            elif climate:
                climate_checks()
            elif trip:
                trip_checks()
            else:
                reference = capture("before")
                if native:
                    check_native_baseline(reference)
                    check_native_vehicle(log.read_bytes(), b"clear")
                # These are emulator commands for the private QEMU VIP only.
                near, far = b"OPS 40 30 28 42", b"OPS 255 255 255 255"
                # Start with each trigger separately, then release the two
                # overlapping triggers in both orders. None means hold priority.
                for test, cmd, signal, state in [
                    ("approach", near, b"banks=3", b"parking"),
                    ("clear", far, b"banks=0", b"clear"),
                    ("reverse", b"REV 1", b"reverse=1", b"parking"),
                    ("both", near, b"banks=3", None),
                    ("still-near", b"REV 0", b"reverse=0", None),
                    ("depart", far, b"banks=0", b"clear"),
                    ("near-again", near, b"banks=3", b"parking"),
                    ("both-again", b"REV 1", b"reverse=1", None),
                    ("still-reversing", far, b"banks=0", None),
                    ("end", b"REV 0", b"reverse=0", b"clear"),
                ]:
                    start = log.stat().st_size
                    simulate(cmd)
                    # Native mode emits only changes of aggregate priority.
                    if not native:
                        wait_for(b"UI23-OBS "+signal, start)
                    if cmd in (near, far):
                        for marker in parking_markers(cmd):
                            if not native or marker.startswith(b"HMI "):
                                wait_for(marker, start)
                        if not native:
                            print(f"Virtual {test}: HMI and UI23 agree on 4+4 sensors", flush=True)
                    if state is not None:
                        wait_for(b"UI23-OBS vehicle="+state, start)
                    time.sleep(.8)
                    output = capture(test)
                    if native:
                        check_native_baseline(output)
                        data = log.read_bytes()
                        check_native_vehicle(data, state or b"parking")
                        changes = re.findall(rb"UI23-OBS vehicle=(\w+)", data[start:])
                        require(changes == ([] if state is None else [state]),
                                f"Unexpected parking transitions during {test}: {changes}")
                    if state is None:
                        require(b"UI23-OBS vehicle=" not in log.read_bytes()[start:],
                                f"Parking priority changed during {test}")
                    # Only the blinking text cursor may differ on this reference.
                    diff = {i//3 for i,(x,y) in enumerate(zip(reference,output)) if x!=y}
                    label = state.decode() if state is not None else "parking held"
                    print(f"Virtual {test}: {label}, changed pixels {len(diff)}", flush=True)
                    require(all(205<=p%800<=206 and 85<=p//800<=123 for p in diff),
                            "Stock frame changed outside the cursor, review the guest")
                if native and not observe_at:
                    compare_wake(16, check_wake(16))
    finally:
        for child in children:
            child.terminate()
        for child in children:
            try:
                child.wait(3)
            except subprocess.TimeoutExpired:
                child.kill()
                child.wait()
    data = log.read_bytes()
    if native:
        check_native_io(data, vip_log.read_bytes())
        check_native_vehicle(data, b"clear")
        check_native_media(data)
    require(b"UI23-OBS unexpected" not in data, "Unexpected presentation or release")
    breaks = re.findall(rb"UI23-OBS disconnected[^\r\n]{0,55}", data)
    require(not breaks, f"Lost VMF subscription {breaks[:3]}")
    require(b"rvc coding off" in data and b"ReleaseAppVideo" in data, "Check stock startup")
    require(digest(BACKUP) == LS_SHA, "Reference archive changed")
    if native:
        if startup_error is not None:
            raise RuntimeError("Front panel failed the +4s startup comparison") from startup_error
        print("ARM page loaded with stock LS libraries. No focus provided, no frame or input accepted.")
        return
    # A kernel message can land inside a line. Only whole records count.
    signals = [int(value) for value in re.findall(rb"UI23-OBS audio=(\d+)\r?\n", data)]
    heard = signals[-1] if signals else 0
    seen = [int(value) for value in re.findall(rb"UI23-OBS BAP candidates=(\d+)\b", data)]
    print(f"Candidate BAP climate / seat fields observed: {(seen[-1] if seen else 0).bit_count()}/10")
    for i, name in enumerate(("tuner", "media", "balance", "fader")):
        print(f"Passive {name} status in stock guest: {'observed' if heard & (1 << i) else 'not observed'}")
    print("5532 LS VMF: passive listener only. No OEM grant or physical installation tested.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("stage", type=Path)
    parser.add_argument("work", type=Path)
    parser.add_argument("--smp", type=int, choices=(1, 2), default=1,
                        help="ARM guest CPU count, independent of the RH850 guest")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--trip", action="store_true")
    mode.add_argument("--climate", action="store_true")
    parser.add_argument("--climate-vip", action="store_true", help="Run an adapted copy of the CAN processor")
    mode.add_argument("--late", action="store_true")
    mode.add_argument("--ops", action="store_true")
    mode.add_argument("--native", action="store_true")
    startup = parser.add_mutually_exclusive_group()
    startup.add_argument("--sync-vip", action="store_true",
                        help="With --native, start RH850 at ARM console readiness and set geometry only")
    startup.add_argument("--spi-start", action="store_true",
                        help="With --native, wait for the IPCL SPI device before starting RH850")
    parser.add_argument("--buffered", action="store_true",
                        help="With --native, expand the VMF socket queues in the temporary guest")
    parser.add_argument("--pace-arm", action="store_true", help="Use an instruction clock on one ARM CPU")
    parser.add_argument("--panel-power", action="store_true",
                        help="Test a single virtual POWER press on an initially off display")
    parser.add_argument("--observe-at", choices=("power", "hmi", "preload"),
                        help="With --native, defer the passive observer until an OEM service starts")
    args = parser.parse_args()
    if (args.sync_vip or args.spi_start) and not args.native:
        parser.error("Synchronized startup requires --native")
    with tempfile.TemporaryDirectory(dir="/tmp",prefix="u23-") as sockets:
        verify(args.stage.resolve(), args.work.resolve(), Path(sockets),
               trip=args.trip, climate=args.climate, late=args.late, ops=args.ops,
               native=args.native, sync_vip=args.sync_vip, observe_at=args.observe_at, smp=args.smp,
               spi_start=args.spi_start, buffered=args.buffered,
               pace_arm=args.pace_arm, panel_power=args.panel_power,
               climate_vip=args.climate_vip)
