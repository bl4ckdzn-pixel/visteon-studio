"""Offline metadata tests. No firmware, cross-compiler or emulator required."""
import unittest
from unittest.mock import patch

import link_bench as bench


class SharedLink(unittest.TestCase):
    def setUp(self):
        self.libs = {"libui23.so", "libui23page.so", "libvmf_client.so", "libQtCore.so.4",
                     "libOSAL.so.1", "libEGL.so.1", "libGLESv2.so.2", "libts-1.0.so.0",
                     "libfreetype.so.6", "libstdc++.so.6", "libc.so.6"}
        self.refs = bench.HOST_CORE | bench.HOST_PAGE | {"nw_vmf_receive", "nw_vmf_register_msg_group"}
        self.symbols = {"_ZTV13Ui23LsArtwork", "_ZTV15Ui23VmfListener", "_ZN9VmfThread3runEv",
                        "_ZN12VPageManager8ShowPageEh", "_Z14Ui23SceneFrameb",
                        "_Z14Ui23SceneInputRK14IgdtTouchEventy", "_Z14Ui23StampInputv",
                        "_Z17Ui23DispatchTouchiiiRK14Ui23InputStamp",
                        "_ZN11VMultiTouch13SigTouchEventE19Ui23QueuedTouchData",
                        "_ZN12VDisplayTask12OnTouchEventE19Ui23QueuedTouchData"}

    def host(self):
        def metadata(flag, path):
            if flag == "-p":
                return "\n".join("  NEEDED   " + name for name in self.libs)
            self.assertEqual(flag, "-t")
            return "\n".join(" w .text " + s for s in self.symbols)

        with patch.object(bench, "check_arm"), patch.object(bench, "digest", return_value="bench"), \
                patch.object(bench, "imports_from", return_value=self.refs), \
                patch.object(bench, "dump", side_effect=metadata):
            return set(bench.check_shared_host("bench.arm"))

    def test_passive_host(self):
        self.assertEqual(self.host(), self.libs)

    def test_incomplete_or_unrelated_binary(self):
        for pool, symbol in ((self.libs, "libui23page.so"), (self.libs, "libui23.so"),
                             (self.refs, "ui23_host_vmf_start"), (self.refs, "ui23_host_vmf_report"),
                             (self.refs, "ui23_igdt_post"), (self.refs, "nw_vmf_receive"),
                             (self.symbols, "_Z17Ui23DispatchTouchiiiRK14Ui23InputStamp"),
                             (self.symbols, "_ZN11VMultiTouch13SigTouchEventE19Ui23QueuedTouchData"),
                             (self.symbols, "_ZN12VDisplayTask12OnTouchEventE19Ui23QueuedTouchData"),
                             (self.symbols, "_ZTV13Ui23LsArtwork")):
            with self.subTest(symbol=symbol):
                pool.remove(symbol)
                with self.assertRaises(ValueError):
                    self.host()
                pool.add(symbol)

    def test_extra_shim_or_duplicated_static_callback(self):
        self.libs.add("libother.so")
        with self.assertRaises(ValueError):
            self.host()
        self.libs.remove("libother.so")
        self.symbols.add("ui23_host_vmf_start")
        with self.assertRaises(ValueError):
            self.host()

    def test_dependency_names(self):
        for metadata in ("SONAME libui23page.so", "SONAME libui23.so\nNEEDED /tmp/libother.so",
                         "SONAME libui23.so\nRPATH /tmp", "SONAME libui23.so\nRUNPATH /tmp",
                         "SONAME libui23.so\nNEEDED x.so\nNEEDED x.so"):
            with self.subTest(metadata=metadata), patch.object(bench, "dump", return_value=metadata):
                with self.assertRaises(ValueError):
                    bench.dependencies("libui23.so", "libui23.so")


if __name__ == "__main__":
    unittest.main()
