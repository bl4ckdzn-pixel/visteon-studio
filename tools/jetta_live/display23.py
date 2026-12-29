"""Asynchronous snapshots of the private UI23 surface on an existing QEMU UART."""
import json
from pathlib import Path
import queue
import re
import sys
import tempfile
import threading
import time
import zlib

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "emulator/rcd330-fw/tools"))
from hmi_qemu import Rcd330Qemu


_CLI = "LD_LIBRARY_PATH=/opt/lib:/usr/lib /opt/vstudio/jetta23-vmf "
_STATE = "cd /tmp/jetta-panel && cat view && echo && cat status"
_PAGES = ("sport", "status", "home", "menu", "more", "vehicle", "audio")  # views23.h
_SIZE = 800 * 480 * 3
_RESULT = re.compile(r"vmf-([1-9][0-9]{0,18})\.(?:ppm|error)")


def _valid(command):
    if not isinstance(command, str):
        return False
    if command == "capture" or (command.startswith("page ") and command[5:] in _PAGES):
        return True
    tap = re.fullmatch(r"tap ([0-9]{1,3}) ([0-9]{1,3})", command)
    return bool(tap and int(tap[1]) < 800 and int(tap[2]) < 480)


def _ppm(text):
    _, start, rest = text.partition("J22_RGB_START")
    data, end, _ = rest.partition("J22_RGB_END")
    if not start or not end or len(data) > 3 * _SIZE:
        raise ValueError("Missing or invalid frame")
    decoder = zlib.decompressobj()
    rgb = decoder.decompress(bytes.fromhex(data), _SIZE + 1)
    if len(rgb) != _SIZE or not decoder.eof or decoder.unused_data or len(set(rgb)) < 10:
        raise ValueError("Invalid RGB surface")
    return b"P6\n800 480\n255\n" + rgb


class VMFDisplay:
    """Accept one operation at a time, publishing its result by atomic rename."""

    def __init__(self, socket_path: str, directory: str):
        self._directory = Path(directory)
        self._directory.mkdir(parents=True, exist_ok=True)
        self._ticket = max((n for n, _ in self._results()), default=0)
        self._guest = Rcd330Qemu()  # Never enter/start the harness.
        self._guest.cmd_path = socket_path
        self._jobs = queue.Queue(maxsize=1)
        self._lock = threading.Lock()
        self._closed = threading.Event()
        self._busy = False
        self._thread = threading.Thread(target=self._run, daemon=True, name="UI23 display")
        self._thread.start()

    def _results(self):
        for path in self._directory.glob("vmf-*"):
            match = _RESULT.fullmatch(path.name)
            if match and path.is_file():
                yield int(match[1]), path

    def request(self, command: str) -> int:
        if not _valid(command):
            raise ValueError("Invalid UI23 command")
        with self._lock:
            if self._closed.is_set() or self._busy:
                raise RuntimeError("UI23 closed or busy")
            self._busy = True
            self._ticket += 1
            self._jobs.put_nowait((self._ticket, command))
            return self._ticket

    def close(self):
        with self._lock:
            if not self._closed.is_set():
                self._closed.set()
                if not self._busy:
                    self._jobs.put_nowait(None)

    def _exec(self, command, timeout):
        if self._closed.is_set():
            raise RuntimeError("Closed")
        rc, output = self._guest.exec_guest(command, timeout=timeout)
        if rc:
            raise RuntimeError("Panel unavailable")
        return output

    def _snapshot(self, command):
        if command != "capture":
            self._exec(_CLI + command, 6)
            # main.c writes the requested index to view immediately, then
            # publishes status.page only after replacing panel.rgb.
            deadline = time.monotonic() + 6
            while True:
                index, status = self._exec(_STATE, 4).strip().split("\n", 1)
                expected = _PAGES[int(index)]
                if (command.startswith("tap ") or command == "page " + expected) and (
                        json.loads(status)["page"] == expected):
                    break
                if time.monotonic() >= deadline or self._closed.wait(0.1):
                    raise TimeoutError("Panel not ready")
        return _ppm(self._exec(_CLI + "capture", 48))

    def _publish(self, ticket, suffix, data):
        with tempfile.NamedTemporaryFile(dir=self._directory, delete=False) as f:
            tmp = Path(f.name)
            try:
                f.write(data)
                f.close()
                with self._lock:
                    if not self._closed.is_set():
                        tmp.replace(self._directory / f"vmf-{ticket}.{suffix}")
                    self._busy = False
            finally:
                tmp.unlink(missing_ok=True)

    def _run(self):
        try:
            while not self._closed.is_set():
                job = self._jobs.get()
                if job is None:
                    break
                ticket, command = job
                try:
                    self._publish(ticket, "ppm", self._snapshot(command))
                except Exception:
                    # UART exceptions may contain guest output. Never export it.
                    self._guest.close()
                    try:
                        self._publish(ticket, "error", b"UI23 indisponivel.\n")
                    except OSError:
                        with self._lock:
                            self._busy = False
                for number, path in self._results():
                    if number <= ticket - 3:
                        try:
                            path.unlink(missing_ok=True)
                        except OSError:
                            pass
        finally:
            self._guest.close()
