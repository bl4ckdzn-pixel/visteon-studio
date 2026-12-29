#!/usr/bin/env python3
"""Persistent QMP + VIP bridge for the Visteon Studio emulator module.

One long-lived connection to qemu's QMP socket (frames + touch) and one to the
RH850 VIP control port (faceplate buttons + TUNE knob). Reads newline commands
on stdin and prints one reply line per command on stdout, so the app never spawns
a process per frame and never opens competing QMP connections (which froze the UI
and dropped taps).

Usage:  emu_daemon.py <qmp_unix_sock> <vip_host:port>
Commands (stdin, one per line):
  shot <out.ppm>   -> dump 800x480 framebuffer      -> "OK" | "ERR ..."
  tap <x> <y>      -> touch at display coord         -> "OK"
  btn <NAME>       -> faceplate button press+release -> "OK" | "ERR ..."
  knob <steps>     -> rotate TUNE encoder (+/-)      -> "OK" | "ERR ..."
  ping             -> liveness                        -> "OK"
  quit             -> exit
No anti-theft/SAFE handling here.
"""
import socket, json, sys, time, os

QMP_PATH = sys.argv[1]
VIP_HOST, VIP_PORT = sys.argv[2].rsplit(":", 1)
VIP_PORT = int(VIP_PORT)

_qmp = None  # (sock, file)
_vip = None
_panel = None
if os.environ.get("VS_EMU_PANEL23") == "1":
    from jetta_live.display23 import VMFDisplay
    directory = os.path.dirname(QMP_PATH)
    _panel = VMFDisplay(os.path.join(directory, "vmf.sock"), directory)
QMP_TIMEOUT = max(0.1, min(10.0, float(os.environ.get("VS_EMU_QMP_TIMEOUT", "2.0"))))


def close_qmp():
    global _qmp
    if _qmp is not None:
        s, f = _qmp
        _qmp = None
        try:
            f.close()
        finally:
            s.close()


def qmp():
    """Connect with a bounded deadline. Failed handshakes must not poison later commands."""
    global _qmp
    if _qmp is not None:
        return _qmp
    end = time.monotonic() + QMP_TIMEOUT
    last = None
    while time.monotonic() < end:
        s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        f = None
        try:
            s.settimeout(max(0.05, end - time.monotonic()))
            s.connect(QMP_PATH)
            f = s.makefile("rw")
            greeting = json.loads(f.readline())
            if "QMP" not in greeting:
                raise ConnectionError("invalid QMP greeting")
            f.write(json.dumps({"execute": "qmp_capabilities"}) + "\n"); f.flush()
            while time.monotonic() < end:
                s.settimeout(max(0.05, end - time.monotonic()))
                response = json.loads(f.readline())
                if "error" in response:
                    raise ConnectionError(str(response["error"]))
                if "return" in response:
                    s.settimeout(QMP_TIMEOUT)
                    _qmp = (s, f)
                    return _qmp
            raise TimeoutError("QMP handshake timed out")
        except (OSError, ValueError) as e:
            last = e
            if f is not None:
                f.close()
            s.close()
            time.sleep(min(0.1, max(0, end - time.monotonic())))
    raise TimeoutError(f"QMP unavailable: {last}")


def qmp_cmd(execute, arguments=None):
    s, f = qmp()
    msg = {"execute": execute}
    if arguments is not None:
        msg["arguments"] = arguments
    end = time.monotonic() + QMP_TIMEOUT
    try:
        f.write(json.dumps(msg) + "\n"); f.flush()
        while time.monotonic() < end:
            s.settimeout(max(0.05, end - time.monotonic()))
            line = f.readline()
            if not line:
                raise ConnectionError("QMP closed")
            d = json.loads(line)
            if "error" in d:
                raise RuntimeError(str(d["error"]))
            if "return" in d:
                return d
        raise TimeoutError("QMP reply timed out")
    except (OSError, ValueError):
        close_qmp()
        raise


def vip_send(lines):
    """Send one or more VIP control lines over a persistent TCP connection."""
    global _vip
    for attempt in range(2):
        try:
            if _vip is None:
                _vip = socket.create_connection((VIP_HOST, VIP_PORT), timeout=3)
            for ln in lines:
                _vip.sendall((ln + "\n").encode())
                time.sleep(0.25)
            return
        except OSError:
            try:
                if _vip:
                    _vip.close()
            except OSError:
                pass
            _vip = None
            time.sleep(0.5)
    raise ConnectionError("VIP unreachable")


def abs_xy(x, y):
    x = max(0, min(799, int(x))); y = max(0, min(479, int(y)))
    return round(x * 32767 / 799.0), round(y * 32767 / 479.0)


def handle(line):
    parts = line.split()
    if not parts:
        return "OK"
    op = parts[0]
    try:
        if op == "shot":
            r = qmp_cmd("screendump", {"filename": parts[1]})
            return "OK" if "return" in r else "ERR " + json.dumps(r.get("error", {}))
        if op == "tap":
            # These UI21-only soft keys must release before the end of the
            # level animation so the same serial bridge can sample live frames.
            volume_key = parts[2] == "2" and parts[1] in ("652", "700", "713")
            ax, ay = abs_xy(parts[1], parts[2])
            # Report QMP failures. Always send the release, even on timeout,
            # because the guest may already have consumed the press.
            def touch_event(events):
                response = qmp_cmd("input-send-event", {"events": events})
                if "return" not in response:
                    raise RuntimeError(str(response.get("error","touch failed"))[:160])
            try:
                touch_event([
                    {"type":"abs","data":{"axis":"x","value":ax}},
                    {"type":"abs","data":{"axis":"y","value":ay}},
                    {"type":"btn","data":{"down":True,"button":"left"}}
                ])
                time.sleep(0.036 if volume_key else 0.21)
            finally:
                touch_event([{"type":"btn","data":{"down":False,"button":"left"}}])
            time.sleep(0.014 if volume_key else 0.055)
            return "OK"
        if _panel is not None or os.environ.get("VS_EMU_PANEL23") == "guest":
            if op == "panel23" and _panel is not None:
                return "TICKET " + str(_panel.request(" ".join(parts[1:])))
            if op == "ops23" and os.environ.get("VS_EMU_PANEL23") == "guest" and parts[1:] in (["0"], ["1"], ["2"]):
                # Local virtual VIP only. Four raw samples are mirrored by QEMU.
                vip_send([{"0": "OPS 255 255 255 255", "1": "OPS 40 30 30 40",
                           "2": "OPS 10 10 10 10"}[parts[1]]])
                return "OK"
            if op == "parkreverse23" and os.environ.get("VS_EMU_PANEL23") == "guest" and parts[1:] in (["0"], ["1"]):
                vip_send(["REV 1", "OPS 40 30 30 40"] if parts[1] == "1" else
                         ["REV 0", "OPS 255 255 255 255"])
                return "OK"
            if op == "reverse23" and parts[1:] in (["0"], ["1"]):
                vip_send(["REV " + parts[1]])
                return "OK"
            if op == "volume23" and parts[1:] in (["-1"], ["1"]):
                # In the tested VW PQ 5532 fixture the positive raw detent
                # decreases volume. Keep the public control in UI direction.
                vip_send(["ENC VOL " + ("-1" if parts[1] == "1" else "1")])
                return "OK"
            if op == "mute23" and len(parts) == 1:
                vip_send(["SWC MUTE"])
                return "OK"
        if op == "btn":
            vip_send([f"BTN {parts[1]} 1", f"BTN {parts[1]} 0"])
            return "OK"
        if op == "knob":
            vip_send([f"ENC TUNE {int(parts[1])}"])
            return "OK"
        if op == "safe":
            # Emulator-only: factory assembly-line SAFE state (0 = not armed).
            # Drives the VIP's built-in SAFECODE command; no firmware patch.
            vip_send([f"SAFECODE {int(parts[1])}"])
            return "OK"
        if op == "ping":
            return "OK"
        if op == "quit":
            return None
        return "ERR unknown " + op
    except Exception as e:  # noqa: BLE001 - report, keep daemon alive
        return "ERR " + str(e).replace("\n", " ")


def main():
    # readline() (not `for line in sys.stdin`) so each command is handled the
    # instant its newline arrives — iteration read-ahead would buffer commands
    # and hang the caller waiting for a reply.
    while True:
        raw = sys.stdin.readline()
        if not raw:
            break
        reply = handle(raw.strip())
        if reply is None:
            break
        sys.stdout.write(reply + "\n"); sys.stdout.flush()


if __name__ == "__main__":
    try:
        main()
    finally:
        if _panel is not None:
            _panel.close()
