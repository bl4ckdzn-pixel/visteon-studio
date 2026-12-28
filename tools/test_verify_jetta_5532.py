"""Small archive regression tests with synthetic contents. No firmware required."""
from io import BytesIO
from pathlib import Path
import gzip
import tarfile
import tempfile
import unittest

from probe_jetta_5532 import ATLAS, PAYLOAD, check, staged_name
from verify_jetta_5532 import startup_references, unpack_rgba


def archive(dest, members):
    with tarfile.open(dest, "w:") as tar:
        for key, (data, mode) in members.items():
            item = tarfile.TarInfo(key)
            item.size = len(data)
            item.mode = mode
            tar.addfile(item, BytesIO(data))


class VerificationTests(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.root = Path(work.name)
        base = {"etc/rc.d/rcS": (b"/opt/camera &\n./vmf &", 0o755),
                "opt/launch.sh": (b"./hal_init\n#./pwr_agent -v &", 0o755),
                "opt/hmi": (b"test", 0o755)}
        self.probe = {**base, **{key: (b"test", 0o444) for key in PAYLOAD}}
        self.probe[staged_name(ATLAS)] = gzip.compress(self.probe.pop(ATLAS)[0]), 0o444
        archive(self.root / "stock", {**base, "config.txt": (b"removed", 0o644)})
        archive(self.root / "guest", {key: (b"test", 0o755) for key in PAYLOAD})
        self.stock = self.enterContext(tarfile.open(self.root / "stock"))
        self.guest = self.enterContext(tarfile.open(self.root / "guest"))

    def stage(self, members):
        path = self.root / "probe"
        archive(path, members)
        return check(self.stock, self.guest, path)

    def test_preserves_launch_and_keeps_additions_inactive(self):
        self.assertEqual(startup_references(self.stock), ["camera", "vmf", "hal_init"])
        result = self.stage(self.probe)
        self.assertFalse(result["ui21_enabled"])
        self.assertFalse(result["vehicle_installable"])
        self.assertEqual(result["preserved_entries"], 3)

    def test_rejects_altered_launch_executable_or_installer(self):
        for key, value in [("opt/launch.sh", (b"different", 0o755)),
                           ("opt/vstudio/jetta21", (b"test", 0o755)),
                           ("opt/hmi", (b"changed", 0o755)),
                           (staged_name(ATLAS), (gzip.compress(b"changed"), 0o444)),
                           ("config.txt", (b"update", 0o644))]:
            with self.subTest(key=key), self.assertRaises(ValueError):
                self.stage({**self.probe, key: value})

    def test_rle_literal_and_repeat(self):
        self.assertEqual(unpack_rgba(b"\x00abcd\x81efgh", 3), b"abcdefghefgh")

    def test_rle_rejects_truncated_underflow_and_overflow(self):
        for payload in (b"\x00a", b"\x00abcd", b"\x82abcd"):
            with self.subTest(payload=payload), self.assertRaises(ValueError):
                unpack_rgba(payload, 2)


if __name__ == "__main__":
    unittest.main()
