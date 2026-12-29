"""Run with python3 -m unittest discover -s tools -p test_emu_daemon.py."""
import pathlib
import os
import subprocess
import sys
import tempfile
import unittest

DAEMON = pathlib.Path(__file__).with_name("emu_daemon.py")

class DaemonTests(unittest.TestCase):
    def test_panel_only_on_vmf_fixture_and_validates_commands(self):
        with tempfile.TemporaryDirectory(prefix="vs-test-", dir="/tmp") as d:
            for enabled in ("0", "1", "guest"):
                commands = ["panel23 tap 800 2", "panel23 page ../menu", "panel23 capture extra",
                            "volume23 2", "reverse23 -1", "mute23 1", "ops23 -1", "ops23 3", "ops23 1 2",
                            "parkreverse23 2", "parkreverse23 0 1"]
                if enabled != "guest":
                    commands += ["ops23 1", "parkreverse23 1"]
                if enabled == "guest":
                    commands += ["panel23 page menu", "panel23 capture", "panel23 tap 310 300"]
                if enabled == "0":
                    commands += ["panel23 page menu", "volume23 1", "mute23", "reverse23 1"]
                result = subprocess.run(
                    [sys.executable, "-B", str(DAEMON), d+"/missing.sock", "127.0.0.1:1"],
                    input="\n".join(commands+["ping", "quit", ""]), text=True,
                    capture_output=True, timeout=5,
                    env=dict(os.environ, VS_EMU_PANEL23=enabled))
                self.assertEqual(result.returncode, 0, result.stderr)
                lines = result.stdout.splitlines()
                self.assertEqual(len(lines), len(commands)+1)
                self.assertEqual(lines[-1], "OK")
                self.assertTrue(all(line.startswith("ERR ") for line in lines[:-1]))
                self.assertFalse(list(pathlib.Path(d).glob("vmf-*")))


    def test_missing_qmp_returns_error_then_ping(self):
        with tempfile.TemporaryDirectory(prefix="vs-test-", dir="/tmp") as d:
            env = dict(os.environ, VS_EMU_QMP_TIMEOUT="0.4")
            result = subprocess.run(
                [sys.executable, str(DAEMON), d+"/missing.sock", "127.0.0.1:1"],
                input="shot "+d+"/out.ppm\nping\nquit\n",
                text=True, capture_output=True, timeout=4, env=env,
            )
            self.assertEqual(result.returncode, 0, result.stderr)
            lines = result.stdout.splitlines()
            self.assertEqual(len(lines), 2, lines)
            self.assertTrue(lines[0].startswith("ERR "), lines)
            self.assertEqual(lines[1], "OK")
if __name__ == "__main__":
    unittest.main()
