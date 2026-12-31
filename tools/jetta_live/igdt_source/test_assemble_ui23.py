"""Offline tests for the UI23 bench directory assembler."""
import os
from pathlib import Path
import tarfile
import tempfile
import unittest

from assemble_ui23 import (BENCH_QT_SHA, BENCH_QT_SOURCE, FONTS, LOADER, QT, assemble,
                           asset_paths, digest, pinned_qt, publish, resolve_lib)
from verify_native23 import BACKUP, IGDT_REFERENCE


def link(name, to):
    item = tarfile.TarInfo(name)
    item.type = tarfile.SYMTYPE
    item.linkname = to
    return item


class AssemblyTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.base = Path(tmp.name)

    def test_lib_alias_keeps_needed_name(self):
        name, real = "lib/libz.so.1", "lib/libz.so.1.2.5"
        entries = {name: link(name, "libz.so.1.2.5"), real: tarfile.TarInfo(real)}
        self.assertEqual(resolve_lib(entries, "libz.so.1"), (name, real))
        self.assertIsNone(resolve_lib(entries, QT))

    def test_unsafe_alias_or_needed_name(self):
        name = "usr/lib/libz.so.1"
        for target in ("../opt/hmi", "/etc/passwd", "libz.so.1", "libmissing.so.1", "sub/libz.so"):
            with self.subTest(target=target), self.assertRaises(ValueError):
                resolve_lib({name: link(name, target)}, "libz.so.1")
        for needed in ("/lib/libz.so.1", "lib/../opt/hmi", "../libz.so", "opt/hmi", "libz.so/.."):
            with self.subTest(needed=needed), self.assertRaises(ValueError):
                resolve_lib({}, needed)

    def test_assets_are_allowlisted_and_deduplicated(self):
        path = self.base / "assets.txt"
        path.write_text("gresfiles/a.bin\ngresfiles/a.bin\n")
        self.assertEqual(asset_paths(path), ["opt/gresfiles/a.bin"])
        self.assertEqual(asset_paths(None), [])
        for item in ("../gresfiles/a.bin", "gresfiles/../a.bin", "/gresfiles/a.bin",
                     "gresfiles/rcS", "gresfiles/a.bin.sh", "opt/hmi", "\n"):
            path.write_text(item)
            with self.subTest(item=item), self.assertRaises(ValueError):
                asset_paths(path)

    def test_existing_directory_even_empty_is_preserved(self):
        dest = self.base / "UI23"
        source = self.base / "temp"
        source.mkdir()
        dest.mkdir()
        with self.assertRaises(FileExistsError):
            publish(source, dest)
        self.assertTrue(source.is_dir())
        self.assertEqual(list(dest.iterdir()), [])

    def test_invalid_stock_aborts_before_any_copy(self):
        invalid = self.base / "bad.tar"
        invalid.write_bytes(b"unverified")
        dest = self.base / "UI23"
        with self.assertRaisesRegex(ValueError, "unexpected LS"):
            assemble(invalid, invalid, dest)
        self.assertFalse(dest.exists())

    def test_wrong_qt_rejected_even_with_expected_filename(self):
        invalid = self.base / QT
        invalid.write_bytes(b"not the verified library")
        with self.assertRaisesRegex(ValueError, "unexpected bench Qt binary"):
            pinned_qt(invalid)

    @unittest.skipUnless(os.environ.get("VS_UI23_INTEGRATED"), "requires private ARM bench inputs")
    def test_explicit_bench_qt_brings_only_its_ls_dependencies(self):
        dest = self.base / "UI23"
        hmi = Path(os.environ["VS_UI23_INTEGRATED"])
        qt = Path(__file__).resolve().parents[3] / BENCH_QT_SOURCE
        report = assemble(BACKUP, hmi, dest, bench_qt=qt)
        self.assertFalse(report["installable"])
        self.assertFalse(report["bench_qt"]["oem"])
        self.assertEqual(report["missing_oem"], [QT])
        self.assertEqual(report["missing_needed"], [])
        self.assertEqual(digest(dest / "usr/lib" / QT), BENCH_QT_SHA)
        files = report["files"]
        self.assertEqual(files[f"usr/lib/{QT}"]["source"], BENCH_QT_SOURCE)
        self.assertIn("libglib-2.0.so.0", files[f"usr/lib/{QT}"]["needed"])
        self.assertIn("usr/lib/libglib-2.0.so.0", files)
        self.assertEqual(files["usr/lib/libEGL.so.1"]["source"], "usr/lib/libEGL-fb.so")
        self.assertEqual(files["usr/lib/libGLESv2.so.2"]["source"], "usr/lib/libGLESv2-fb.so.2.0.0")
        self.assertGreater(report["strong_imports_checked"][f"usr/lib/{QT}"], 0)
        self.assertEqual({n for n in files if n.endswith("/libgcc_s.so.1")}, {"lib/libgcc_s.so.1"})

    @unittest.skipUnless(os.environ.get("VS_UI23_INTEGRATED"), "requires private ARM bench inputs")
    def test_private_arm_dependencies(self):
        dest = self.base / "UI23"
        hmi = Path(os.environ["VS_UI23_INTEGRATED"])
        report = assemble(BACKUP, hmi, dest)
        self.assertEqual(report["missing_needed"], [QT])
        self.assertNotIn("bench_qt", report)
        self.assertNotIn(f"usr/lib/{QT}", report["files"])
        self.assertNotIn("usr/lib/libglib-2.0.so.0", report["files"])
        self.assertFalse(report["installable"])
        self.assertEqual(digest(dest / "opt/hmi"), digest(hmi))
        names = set(report["files"])
        self.assertEqual(names, {str(p.relative_to(dest)) for p in dest.rglob("*")
                                 if p.is_file() and p.name != "integracao.json"})
        self.assertTrue(all(not p.is_symlink() for p in dest.rglob("*")))
        self.assertTrue(set(FONTS).issubset(names))
        self.assertIn("lib/" + LOADER, names)
        self.assertIn("lib/libdl.so.2", names)
        self.assertIn("usr/lib/libGAL.so", names)
        self.assertNotIn(IGDT_REFERENCE, [f["sha256"] for f in report["files"].values()])
        needed = {n for f in report["files"].values() for n in f.get("needed", [])}
        self.assertEqual(needed - {Path(name).name for name in names}, {QT})
        for path, item in report["files"].items():
            self.assertEqual(digest(dest / path), item["sha256"])
            self.assertTrue(path in ("opt/hmi", *FONTS, "lib/" + LOADER) or Path(path).name in needed)


if __name__ == "__main__":
    unittest.main()
