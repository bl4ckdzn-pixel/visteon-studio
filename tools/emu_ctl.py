#!/usr/bin/env python3
"""Minimal QMP control for the Visteon Studio emulator module.

Drives a running qemu-system-arm (-M rcd330) over its QMP unix socket:
  screendump <sock> <out.ppm>   -> dumps the 800x480 framebuffer
  tap <sock> <x> <y>            -> touch at display coord (0..799, 0..479)
  button <host:port> <NAME>     -> faceplate button press/release over VIP
  knob <host:port> <steps>      -> rotate the TUNE encoder over VIP (+/-)

Touch reaches the atmel_mxt touchscreen via input-send-event (abs 0..32767),
exactly as tools/hmi_qemu.py does. Faceplate buttons and the TUNE knob go to
the RH850 VIP control port (BTN/ENC commands), like tools/hmi_qemu.py. No
anti-theft/SAFE handling here.
"""
import socket, json, sys, time


def qmp_connect(path):
    s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    s.connect(path)
    f = s.makefile("rw")
    f.readline()  # greeting
    f.write(json.dumps({"execute": "qmp_capabilities"}) + "\n"); f.flush()
    f.readline()
    return s, f


def cmd(f, execute, arguments=None):
    msg = {"execute": execute}
    if arguments is not None:
        msg["arguments"] = arguments
    f.write(json.dumps(msg) + "\n"); f.flush()
    # read until a return/error (skip async events)
    while True:
        line = f.readline()
        if not line:
            return None
        d = json.loads(line)
        if "return" in d or "error" in d:
            return d


def vip_send(target, lines):
    host, port = target.rsplit(":", 1)
    s = socket.create_connection((host, int(port)), timeout=3)
    try:
        for ln in lines:
            s.sendall((ln + "\n").encode())
            time.sleep(0.3)
    finally:
        s.close()


def abs_xy(x, y):
    x = max(0, min(799, int(x))); y = max(0, min(479, int(y)))
    return round(x * 32767 / 799.0), round(y * 32767 / 479.0)


def main():
    if len(sys.argv) < 3:
        print("usage: emu_ctl.py {screendump|tap} <sock> ...", file=sys.stderr); return 2
    op = sys.argv[1]
    # VIP ops take host:port, not a QMP socket — handle before connecting QMP.
    if op == "button":
        target, name = sys.argv[2], sys.argv[3]
        vip_send(target, [f"BTN {name} 1", f"BTN {name} 0"])
        print("button", name); return 0
    if op == "knob":
        target, steps = sys.argv[2], sys.argv[3]
        vip_send(target, [f"ENC TUNE {int(steps)}"])
        print("knob", steps); return 0
    sock = sys.argv[2]
    s, f = qmp_connect(sock)
    try:
        if op == "screendump":
            out = sys.argv[3]
            r = cmd(f, "screendump", {"filename": out})
            print(json.dumps(r)); return 0 if r and "return" in r else 1
        elif op == "tap":
            x, y = sys.argv[3], sys.argv[4]
            ax, ay = abs_xy(x, y)
            cmd(f, "input-send-event", {"events": [
                {"type": "abs", "data": {"axis": "x", "value": ax}},
                {"type": "abs", "data": {"axis": "y", "value": ay}},
                {"type": "btn", "data": {"down": True, "button": "left"}},
            ]})
            time.sleep(0.15)
            cmd(f, "input-send-event", {"events": [
                {"type": "btn", "data": {"down": False, "button": "left"}},
            ]})
            print("tapped", x, y); return 0
        else:
            print("unknown op", op, file=sys.stderr); return 2
    finally:
        s.close()


if __name__ == "__main__":
    raise SystemExit(main())
