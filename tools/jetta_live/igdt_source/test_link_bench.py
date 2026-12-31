"""Offline metadata tests. No firmware, cross-compiler or emulator required."""
import unittest
from pathlib import Path
from unittest.mock import patch

import link_bench as bench


class SharedLink(unittest.TestCase):
    def setUp(self):
        self.libs = {"libui23.so", "libui23page.so", "libvmf_client.so", "libQtCore.so.4",
                     "libOSAL.so.1", "libEGL.so.1", "libGLESv2.so.2", "libts-1.0.so.0",
                     "libfreetype.so.6", "libstdc++.so.6", "libc.so.6"}
        self.refs = bench.HOST_CORE | bench.HOST_PAGE | {"nw_vmf_receive", "nw_vmf_register_msg_group"}
        self.symbols = {"_ZTV13Ui23LsArtwork", "_ZTV15Ui23VmfListener", "_ZN9VmfThread3runEv",
                        "_Z16Ui23LauncherWakehb", "_Z17Ui23SelectPrimaryv",
                        "_ZN12VPageManager8ShowPageEh", "_Z14Ui23SceneFrameb",
                        "_Z14Ui23SceneInputRK14IgdtTouchEventy", "_Z14Ui23StampInputv",
                        "_Z17Ui23DispatchTouchiiiRK14Ui23InputStamp",
                        "_Z15Ui23WidgetsIdlev", "_Z16Ui23WidgetQueuedv",
                        "_ZN18Ui23WidgetDeliveryD1Ev", "_ZNK12VPageManager17Ui23TunerUpdatingEv",
                        "_ZN11VMultiTouch13SigTouchEventE19Ui23QueuedTouchData",
                        "_ZN12VDisplayTask12OnTouchEventE19Ui23QueuedTouchData"}

    def host(self, with_popups=False):
        def metadata(flag, path):
            if flag == "-p":
                return "\n".join("  NEEDED   " + name for name in self.libs)
            self.assertEqual(flag, "-t")
            return "\n".join(" w .text " + s for s in self.symbols)

        with patch.object(bench, "check_arm"), patch.object(bench, "digest", return_value="bench"), \
                patch.object(bench, "imports_from", return_value=self.refs), \
                patch.object(bench, "dump", side_effect=metadata):
            return set(bench.check_shared_host("bench.arm", with_popups=with_popups))

    def test_passive_host(self):
        self.assertEqual(self.host(), self.libs)

    def test_hmi_must_select_primary_menu(self):
        self.refs.remove("ui23_use_primary_menu")
        with self.assertRaisesRegex(ValueError, "ui23_use_primary_menu"):
            self.host()
        self.refs.add("ui23_use_primary_menu")
        self.symbols.remove("_Z17Ui23SelectPrimaryv")
        with self.assertRaisesRegex(ValueError, "Ui23SelectPrimary"):
            self.host()

    def test_stale_main_or_owner_cannot_silently_restore_the_old_menu(self):
        refs = {
            Path("main.cpp.o"): ["ui23_host_vmf_start", "ui23_host_vmf_report",
                                 "ui23_host_vmf_lost", "_Z17Ui23SelectPrimaryv"],
            Path("VmfThread.cpp.o"): ["ui23_host_vmf_lost"],
            Path("ui23_owner.cpp.o"): ["ui23_host_vmf_idle", "ui23_use_primary_menu",
                                        "_Z16Ui23PrimeVehicley", "ui23_select_source",
                                        "ui23_prepare_source"],
            Path("ui23_scene.cpp.o"): ["ui23_native_prime", "ui23_animating", "ui23_texture_reset"],
            Path("vdisplaytask.cpp.o"): ["_Z15Ui23CommandTickv", "_Z20Ui23SelectLiveSourcePKvh"],
            Path("vamfmproxy.cpp.o"): ["_Z15Ui23StationListPKhj"],
            Path("vbtproxy.cpp.o"): ["_Z12Ui23BtBrowsehhPKhj"],
            Path("ui23_commands.cpp.o"): ["ui23_take_order", "ui23_update_state",
                                         "ui23_take_contact", "ui23_car_link"],
        }
        def symbols(flag, path):
            return "\n".join("*UND* " + name for name in refs[path])

        with patch.object(bench, "dump", side_effect=symbols):
            bench.check_boot_objects(refs, with_popups=True)
            for path in refs:
                last = refs[path].pop()
                with self.subTest(path=path), self.assertRaisesRegex(ValueError, last):
                    bench.check_boot_objects(refs, with_popups=True)
                refs[path].append(last)
            for ref in ("SafeCode", "PSSWrite", "nw_vmf_send"):
                owner = refs[Path("ui23_owner.cpp.o")]
                owner.append(ref)
                with self.subTest(ref=ref), self.assertRaisesRegex(ValueError, "credentials"):
                    bench.check_boot_objects(refs)
                owner.pop()

    def test_factory_probe_ignores_undefined_references(self):
        for present, expected in (({bench.PASSIVE_MARKER}, False), (bench.POPUP_MARKERS, True),
                                  (set(), None), (bench.POPUP_MARKERS | {bench.PASSIVE_MARKER}, None)):
            text = "\n".join(" w .data " + s for s in present)
            text += "\n *UND* " + bench.PASSIVE_MARKER + "\n *UND* " + sorted(bench.POPUP_MARKERS)[0]
            with self.subTest(symbols=present), patch.object(bench, "dump", return_value=text):
                if expected is None:
                    with self.assertRaises(ValueError):
                        bench.popup_factory("probe")
                else:
                    self.assertIs(bench.popup_factory("probe"), expected)

    def test_integrated_host_has_no_added_dependencies(self):
        stock = (self.libs - {bench.CORE, bench.PAGE}) | {"libz.so.1", "libexpat.so.0"}
        actual = set(stock)
        refs = self.refs - bench.HOST_CORE - bench.HOST_PAGE
        self.symbols.remove(bench.PASSIVE_MARKER)
        self.symbols.update(bench.POPUP_MARKERS | bench.PAGE_LIFECYCLE |
                            bench.HOST_CORE | bench.HOST_PAGE | bench.PAGE_CORE)
        with patch.object(bench, "check_arm"), patch.object(bench, "digest", return_value=bench.IGDT_REFERENCE), \
                patch.object(bench, "dependencies", side_effect=lambda path: stock if path == "stock" else actual), \
                patch.object(bench, "imports_from", return_value=refs), \
                patch.object(bench, "defined_symbols", return_value=self.symbols):
            self.assertEqual(bench.check_integrated_host("host", "stock"), stock)
            for group, entry in ((actual, bench.CORE), (refs, "ui23_igdt_start"),
                                 (self.symbols, "ui23_test_input"), (self.symbols, bench.PASSIVE_MARKER)):
                group.add(entry)
                with self.subTest(foreign=entry), self.assertRaises(ValueError):
                    bench.check_integrated_host("host", "stock")
                group.remove(entry)
            self.symbols.remove("ui23_native_target")
            with self.assertRaises(ValueError):
                bench.check_integrated_host("host", "stock")

    def test_popup_factory_requires_full_set_and_lifecycle(self):
        self.symbols.remove(bench.PASSIVE_MARKER)
        self.symbols.update(bench.POPUP_MARKERS | bench.PAGE_LIFECYCLE)
        self.assertEqual(self.host(True), self.libs)
        with self.assertRaises(ValueError):
            self.host()
        for symbol in bench.POPUP_MARKERS | bench.PAGE_LIFECYCLE:
            with self.subTest(symbol=symbol):
                self.symbols.remove(symbol)
                with self.assertRaises(ValueError):
                    self.host(True)
                self.symbols.add(symbol)
        self.symbols.add(bench.PASSIVE_MARKER)
        for popups in (False, True):
            with self.assertRaises(ValueError):
                self.host(popups)

    def test_incomplete_or_unrelated_binary(self):
        for pool, symbol in ((self.libs, "libui23page.so"), (self.libs, "libui23.so"),
                             (self.refs, "ui23_host_vmf_start"), (self.refs, "ui23_host_vmf_report"),
                             (self.refs, "ui23_igdt_post"), (self.refs, "nw_vmf_receive"),
                             (self.symbols, "_Z16Ui23LauncherWakehb"),
                             (self.symbols, "_Z17Ui23DispatchTouchiiiRK14Ui23InputStamp"),
                             (self.symbols, "_Z15Ui23WidgetsIdlev"),
                             (self.symbols, "_Z16Ui23WidgetQueuedv"),
                             (self.symbols, "_ZN18Ui23WidgetDeliveryD1Ev"),
                             (self.symbols, "_ZNK12VPageManager17Ui23TunerUpdatingEv"),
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
