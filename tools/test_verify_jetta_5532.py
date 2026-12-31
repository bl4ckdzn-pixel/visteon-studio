"""Small archive regression tests with synthetic contents. No firmware required."""
from io import BytesIO
from pathlib import Path
import gzip
import struct
import subprocess
import tarfile
import tempfile
import unittest
from unittest.mock import patch

from jetta_live import prepare23 as panel

from probe_jetta_5532 import ATLAS, PAYLOAD, check, staged_name
from verify_jetta_5532 import (PQ_RX_REFERENCE, check_stage, inspect_ui23, native_references,
                               pq_rx_comparison, row_report_comparison,
                               startup_references, unpack_rgba)


def archive(dest, members):
    with tarfile.open(dest, "w:") as tar:
        for key, (data, mode) in members.items():
            item = tarfile.TarInfo(key)
            item.size = len(data)
            item.mode = mode
            tar.addfile(item, BytesIO(data))


class VerificationTests(unittest.TestCase):
    def test_5532_label_never_establishes_component_equivalence(self):
        with tempfile.TemporaryDirectory() as work:
            path = Path(work) / "stock"
            archive(path, {"opt/stdplus.ini": (b"AP_VER=5.9.9.9\r\n", 0o644),
                           "opt/hmi": (b"hmi", 0o755), "opt/launch.sh": (b"script", 0o755),
                           "vipImage.bin": (b"vip", 0o644)})
            with tarfile.open(path) as stock:
                result = row_report_comparison(stock)
            self.assertEqual(result["ls_ap_ver"], result["row_report_ap_ver"])
            self.assertEqual(result["published_checksum_matches"],
                             {"opt/hmi": False, "opt/launch.sh": False, "vipImage.bin": False})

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

    def test_static_pq_inventory_distinguishes_parking_from_climate(self):
        def inventory(extra):
            values = sorted(PQ_RX_REFERENCE) + extra
            values += [0xffff] * (38 - len(values))
            return pq_rx_comparison(bytes(0x5A276) + struct.pack("<38H", *values))

        base = inventory([])
        self.assertTrue(base["bap_ops"] and base["bap_ops_02"] and base["matches_reference"])
        self.assertFalse(base["bap_clima"] or base["mclima_ids"])
        self.assertTrue(base["motor7"])
        self.assertEqual(base["mfa_ids"], ["0x629", "0x62b", "0x62d"])
        changed = inventory([0x6DB, 0x3E3, 0x529])
        self.assertEqual(changed["mfa_ids"], base["mfa_ids"] + ["0x529"])
        self.assertTrue(changed["bap_clima"])
        self.assertEqual(changed["mclima_ids"], ["0x3e3"])
        self.assertFalse(changed["matches_reference"])
        with self.assertRaises(ValueError):
            pq_rx_comparison(bytes(0x5A276 + 76))

    def test_oem_input_comparison(self):
        hmi = self.root / "opt/hmi"
        hmi.parent.mkdir()
        for data in (None, b"test", b"same", b"shorter or longer"):
            if data is not None:
                hmi.write_bytes(data)
            if data == b"test":
                self.assertEqual(check_stage(self.stock, self.root, ["opt/hmi"]), ["opt/hmi"])
            else:
                with self.assertRaisesRegex(ValueError, "opt/hmi"):
                    check_stage(self.stock, self.root, ["opt/hmi"])
        hmi.unlink()
        clone = self.root / "clone"
        clone.write_bytes(b"test")
        hmi.symlink_to(clone)
        with self.assertRaisesRegex(ValueError, "opt/hmi"):
            check_stage(self.stock, self.root, ["opt/hmi"])

    def test_native_references_do_not_infer_live_features(self):
        script = b"# BACKUP_PSS\n#list_alldir /media\n"
        name = self.root / "reference"
        archive(name, {
            "opt/hmi": (b"CopylogtoSDHandler\0ts_ready\0ts_open\0eglSwapBuffers\0", 0o755),
            "opt/pwr_agent": (b"./hmi_helper\0./hmi &\0", 0o755),
            "opt/exlap": (b"currentOutputPower\0absChargingAirPressureSuffix\0seatHeater_zone1\0", 0o755),
            "opt/feature_config.ini": (b"PLATFORM =PQ\r\n#OPS_ATTR=TRUE\nRVC_ATTR\t=TRUE\r\n", 0o644),
            "opt/launch.sh": (b"export QWS_DISPLAY=LinuxFb\n#export QWS_DISPLAY=VNC\n#./hmi -qws &\n", 0o755),
            "script/before_app_update.sh": (script, 0o755),
            "script/after_app_update.sh": (script+b"list_alldir /media\n", 0o755)})
        with tarfile.open(name) as stock:
            refs = native_references(stock)
        self.assertEqual(refs["hmi_strings"], ["CopylogtoSDHandler"])
        self.assertEqual(refs["hmi_startup"], dict(direct_shell_command=False,
                                                  power_agent_commands=["./hmi &"]))
        self.assertEqual(refs["hmi_display_input_strings"], ["eglSwapBuffers", "ts_open"])
        self.assertEqual(refs["exlap_catalog_strings"], ["currentOutputPower","seatHeater_zone1"])
        self.assertIsNone(refs["build_features"]["OPS_ATTR"])
        self.assertEqual(refs["build_features"]["PLATFORM"], "PQ")
        self.assertEqual(refs["launch_exports"]["QWS_DISPLAY"], "LinuxFb")
        self.assertEqual(refs["pss_media_scan_commented"], dict(before=True, after=False))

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

    def test_ui23_is_a_display_bench(self):
        bench = {"etc/rc.d/rcS": (b"exec /opt/launch.sh\n", 0o755),
                 "opt/launch.sh": (b"# ./vgw &\nexec /opt/vstudio/jetta23\n", 0o755),
                 "opt/vstudio/jetta23": (b"test", 0o555)}
        path = self.root / "bench"
        archive(path, bench)
        with tarfile.open(path) as t:
            result = inspect_ui23(t)
            self.assertFalse(result["vehicle_installable"])
            self.assertEqual(result["startup_references"], ["jetta23"])
        for key, data in [("opt/hmi", b"test"), ("config.txt", b"test"),
                          ("script/update", b"test"), ("u-boot.bin", b"test"),
                          ("opt/launch.sh", b"./vmf&\nexec /opt/vstudio/jetta23")]:
            archive(path, {**bench, key: (data, 0o755)})
            with self.subTest(key=key), tarfile.open(path) as t, self.assertRaises(ValueError):
                inspect_ui23(t)

    def test_compact_panel_and_oem_coexistence(self):
        # A tiny atlas with the same slice boundaries, no OEM assets.
        private = self.root / "ui23"
        archive(private, {panel.FONT: (b"font", 0o444), ATLAS: (b"xxxxDATA", 0o444)})
        members = {key: (self.stock.extractfile(key).read(), self.stock.getmember(key).mode)
                   for key in self.stock.getnames() if key != "config.txt"}
        launch = members[panel.LAUNCH][0] + panel.START
        members.update({panel.LAUNCH: (launch, 0o755), panel.CLIENT: (b"test-client", 0o555),
                        panel.FONT: (b"font", 0o444), panel.COMPACT: (b"DATA", 0o444)})
        path = self.root / "companion"
        with tarfile.open(private) as guest, patch.multiple(panel, DISCOVER_START=4, DISCOVER_END=8):
            args = self.stock, guest, path, b"test-client", (panel.FONT, panel.COMPACT)
            archive(path, members)
            panel.validate(*args)
            changes = [(panel.LAUNCH,(launch+panel.START,0o755)), ("opt/hmi",(b"modified",0o755)),
                       ("config.txt",(b"update",0o644)), ("script/update",(b"install",0o755)),
                       (panel.CLIENT,(b"modified",0o555)), (panel.COMPACT,(b"DIFF",0o444)),
                       (panel.COMPACT,(b"DAT",0o444)), (panel.COMPACT,(b"DATA+",0o444))]
            for key, value in changes:
                with self.subTest(key=key,value=value[0][:10]), self.assertRaises(ValueError):
                    archive(path, {**members,key:value})
                    panel.validate(*args)

    def test_arm23_display_and_single_guest_start(self):
        private = self.root / "ui23"
        archive(private, {panel.FONT: (b"font", 0o444), ATLAS: (b"xxxxDATA", 0o444)})
        members = {key: (self.stock.extractfile(key).read(), self.stock.getmember(key).mode)
                   for key in self.stock.getnames() if key != "config.txt"}
        original, mode = members[panel.LAUNCH]
        launch = original + panel.START_ARM
        client, display = b"test-client", b"test-display"
        members.update({panel.LAUNCH: (launch, mode), panel.CLIENT: (client, 0o555),
                        panel.DISPLAY: (display, 0o555), panel.FONT: (b"font", 0o444),
                        panel.COMPACT: (b"DATA", 0o444)})
        path = self.root / "5532-ARM23-guest-QEMU-APENAS.tar"
        with tarfile.open(private) as guest, patch.multiple(panel, DISCOVER_START=4, DISCOVER_END=8):
            args = self.stock, guest, path, client, (panel.FONT, panel.COMPACT)
            archive(path, members)
            panel.validate(*args, display=display)
            changes = [
                ("missing display", panel.DISPLAY, None),
                ("changed display", panel.DISPLAY, (b"fake-display", 0o555)),
                ("non-executable display", panel.DISPLAY, (display, 0o444)),
                ("writable display", panel.DISPLAY, (display, 0o755)),
                ("no guest start", panel.LAUNCH, (original, mode)),
                ("listener only", panel.LAUNCH, (original + panel.START, mode)),
                ("duplicate start", panel.LAUNCH, (launch + panel.START_ARM, mode)),
                ("installer", "config.txt", (b"update", 0o644)),
            ]
            for label, key, value in changes:
                with self.subTest(case=label):
                    changed = members.copy()
                    if value is None:
                        del changed[key]
                    else:
                        changed[key] = value
                    archive(path, changed)
                    with self.assertRaises(ValueError):
                        panel.validate(*args, display=display)

    def test_listener_format(self):
        image = bytearray(24)
        image[:6] = b"\x7fELF\x01\x01"
        image[16:20] = b"\x02\x00\x28\x00"
        image.extend(b"nw_vmf_connect nw_vmf_register_msg_group nw_vmf_receive "
                     b"nw_vmf_disconnect /tmp/jetta-panel /opt/vstudio/font.raw")
        panel.validate_listener(image)
        for data in [image[1:], image[:25], image+b"nw_vmf_send", image+b"/dev/input",
                     image+b"/dev/fb0", image+b"/dev/mtd0", image+b"/dev/event0"]:
            with self.assertRaises(ValueError):
                panel.validate_listener(data)

    def test_private_boot_is_independent_of_the_display(self):
        # Exercise the actual shell block in isolation with harmless local peers.
        block = (panel.START_ARM.decode()
                 .replace("/tmp/jetta-panel", "./state")
                 .replace("/dev/console", "/dev/null")
                 .replace("/proc/cmdline", "./cmdline")
                 .replace("/opt/vstudio/", "./"))
        self.assertNotIn("/opt/", block)
        self.assertNotIn("/tmp/", block)
        for index, (command, display) in enumerate([
                ("", False), ("console=ttyS0", False), ("vst.arm23=10", False),
                ("console=ttyS0 vst.arm23=1", True)]):
            with self.subTest(command=command):
                root = self.root / str(index)
                root.mkdir()
                (root / "cmdline").write_text(command)
                for program in ("jetta23-vmf", "arm23-display"):
                    exe = root / program
                    exe.write_text("#!/bin/sh\necho started >> " + program + ".log\n")
                    exe.chmod(0o700)
                # Two concurrent launch requests still produce one reader.
                # The adapter is asynchronous. Leave the capture pipe open in
                # both children until their writes finish, even if the reader exits first.
                subprocess.run(["sh", "-c", "exec 3>&1\n" + block + block + "\nwait\n"], cwd=root,
                               capture_output=True, check=True, timeout=5)
                self.assertEqual((root / "jetta23-vmf.log").read_text(), "started\n")
                viewer = root / "arm23-display.log"
                self.assertEqual(viewer.exists(), display)
                if display:
                    self.assertEqual(viewer.read_text(), "started\n")

    def test_display_must_match_the_arm23_reader_and_image(self):
        binary = self.root / "reader"
        display = self.root / "display"
        target = self.root / "5532-ARM23-test-QEMU-APENAS.tar"
        legacy = self.root / "5532-VMF-UI23-QEMU-APENAS.tar"
        with patch.object(panel, "listener", return_value=panel.NATIVE_FRAME):
            for name, viewer, compact in [(legacy, display, True), (target, None, True),
                                          (target, display, False)]:
                with self.subTest(name=name,viewer=viewer,compact=compact), self.assertRaises(ValueError):
                    panel.prepare(binary, name, compact=compact, display=viewer)
        with patch.object(panel, "listener", return_value=b"other reader"), self.assertRaises(ValueError):
            panel.prepare(binary, target, compact=True, display=display)
        for dependency in (b"fm.ready", b"/proc/cmdline", b"vst.arm23=1", b"/dev/console", b"J22_RGB_START"):
            with self.subTest(dependency=dependency), patch.object(
                    panel, "listener", return_value=panel.NATIVE_FRAME+dependency), self.assertRaisesRegex(
                    ValueError, "emulator dependencies"):
                panel.prepare(binary, target, compact=True, display=display)
        self.assertFalse(target.exists())
        self.assertFalse(legacy.exists())

    def test_display_format_and_emulator_marker(self):
        binary = self.root / "client"
        image = bytearray(24)
        image[:6] = b"\x7fELF\x01\x01"
        image[16:20] = b"\x02\x00\x28\x00"
        image.extend(b"vst.arm23=1 /proc/cmdline /dev/fb0 /dev/event1 "
                     b"/tmp/jetta-panel/display VST-ARM23 display ready")
        binary.write_bytes(image)
        self.assertEqual(panel.display_client(binary), image)
        for bad in [image[1:], image.replace(b"vst.arm23=1",b"vst.arm23=0"), image[:25],
                    image+b"nw_vmf_send", image+b"/dev/mtd0"]:
            binary.write_bytes(bad)
            with self.assertRaises(ValueError):
                panel.display_client(binary)

    def test_rle_literal_and_repeat(self):
        self.assertEqual(unpack_rgba(b"\x00abcd\x81efgh", 3), b"abcdefghefgh")

    def test_rle_rejects_truncated_underflow_and_overflow(self):
        for payload in (b"\x00a", b"\x00abcd", b"\x82abcd"):
            with self.subTest(payload=payload), self.assertRaises(ValueError):
                unpack_rgba(payload, 2)


if __name__ == "__main__":
    unittest.main()
