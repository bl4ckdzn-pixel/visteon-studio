"""Run with python3 -m unittest discover -s tools -p test_emu_daemon.py."""
import pathlib
import os
import subprocess
import sys
import tempfile
import unittest

DAEMON = pathlib.Path(__file__).with_name("emu_daemon.py")

class DaemonTests(unittest.TestCase):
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
