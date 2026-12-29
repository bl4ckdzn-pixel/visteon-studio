"""Offline transport tests. All UART and QEMU operations are mocked."""
from pathlib import Path
import tempfile
import threading
import time
import unittest
from unittest.mock import patch
import zlib

if __package__:
    from . import display23 as display
else:
    import display23 as display


RGB = bytes(range(256)) * 4500


def response(raw):
    return "J22_RGB_START\n" + zlib.compress(raw).hex() + "\nJ22_RGB_END\n"


FRAME = response(RGB)


class DisplayTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.directory = Path(tmp.name)
        mock = patch.object(display, "Rcd330Qemu")
        self.guest = mock.start().return_value
        self.addCleanup(mock.stop)
        self.panel = display.VMFDisplay("mock.sock", tmp.name)
        self.addCleanup(self.stop)

    def stop(self):
        self.panel.close()
        self.panel._thread.join(2)
        self.assertFalse(self.panel._thread.is_alive())
        self.guest.start.assert_not_called()

    def result(self, ticket, suffix="ppm"):
        path = self.directory / f"vmf-{ticket}.{suffix}"
        end = time.monotonic() + 2
        while not path.exists() and time.monotonic() < end:
            time.sleep(0.005)
        self.assertTrue(path.exists(), path.name)
        return path.read_bytes()

    def test_rejects_invalid_commands_before_uart(self):
        for cmd in ("", "page", "page unknown", "page sport ", "page SPORT",
                    "capture\n", "capture; date", "tap -1 0", "tap 800 0", "tap 1 480",
                    "tap 0 4.2", "tap 00 +1", "tap ６ 0", "tap 0 0\n", None):
            with self.subTest(command=cmd), self.assertRaises(ValueError):
                self.panel.request(cmd)
        self.guest.exec_guest.assert_not_called()

    def test_waits_for_arm_before_capturing_page_and_tap(self):
        self.guest.exec_guest.side_effect = [
            (0, ""), (0, '3\n{"page":"sport"}'), (0, '3\n{"page":"menu"}'), (0, FRAME),
            (0, ""), (0, '5\n{"page":"menu"}'), (0, '5\n{"page":"vehicle"}'), (0, FRAME),
        ]
        for command in ("page menu", "tap 300 350"):
            ticket = self.panel.request(command)
            self.assertEqual(self.result(ticket), b"P6\n800 480\n255\n" + RGB)
        self.assertEqual(self.guest.cmd_path, "mock.sock")
        self.assertEqual([call.args[0] for call in self.guest.exec_guest.call_args_list], [
            display._CLI + "page menu", display._STATE, display._STATE, display._CLI + "capture",
            display._CLI + "tap 300 350", display._STATE, display._STATE, display._CLI + "capture",
        ])

    def test_busy_and_close_do_not_wait_for_uart(self):
        entered, release = threading.Event(), threading.Event()

        def blocked(command, timeout):
            entered.set()
            release.wait(3)
            return 0, FRAME

        self.guest.exec_guest.side_effect = blocked
        try:
            ticket = self.panel.request("capture")
            self.assertGreater(ticket, 0)
            self.assertTrue(entered.wait(1))
            with self.assertRaises(RuntimeError):
                self.panel.request("tap 799 479")
            self.assertFalse(list(self.directory.iterdir()))
            self.panel.close()
            self.panel.close()
            with self.assertRaises(RuntimeError):
                self.panel.request("tap 0 0")
        finally:
            release.set()
        self.panel._thread.join(1)
        self.assertFalse(list(self.directory.iterdir()))
        self.guest.exec_guest.assert_called_once_with(display._CLI + "capture", timeout=48)

    def test_failure_is_private_then_recovers_and_expires_old_tickets(self):
        other = self.directory / "vmf-other.ppm"
        other.write_bytes(b"other")
        self.guest.exec_guest.side_effect = [
            TimeoutError("private UART"), (1, "private guest"),
            (0, "J22_RGB_START\nzz\nJ22_RGB_END"), (0, response(RGB[:-1])),
            (0, response(RGB + b"x")), (0, response(bytes(len(RGB)))), (0, FRAME),
        ]
        previous = 0
        for i in range(6):
            ticket = self.panel.request("capture")
            self.assertGreater(ticket, previous)
            previous = ticket
            self.assertNotIn(b"private", self.result(ticket, "error"))
            self.assertFalse((self.directory / f"vmf-{ticket}.ppm").exists())
        self.assertEqual(self.result(self.panel.request("capture")), b"P6\n800 480\n255\n" + RGB)
        self.panel.close()
        self.panel._thread.join(1)
        self.assertEqual(len(list(self.directory.glob("vmf-*.error"))), 2)
        self.assertEqual(other.read_bytes(), b"other")


if __name__ == "__main__":
    unittest.main()
