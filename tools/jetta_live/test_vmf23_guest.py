"""Guest regression checks using only synthetic log excerpts and pixels."""
import unittest
from io import BytesIO
from pathlib import Path
from tempfile import TemporaryDirectory
from unittest.mock import Mock, patch

if __package__:
    from . import verify_vmf23_guest as guest
    from .igdt_source import verify_boot
else:
    import verify_vmf23_guest as guest
    from igdt_source import verify_boot


class NativeGuestChecks(unittest.TestCase):
    def test_media_failure_despite_successful_display(self):
        data = b"UI23-OBS vehicle=clear\ngl_fb_shim: eglSwapBuffers #3\n"
        guest.check_native_media(data)
        with self.assertRaisesRegex(RuntimeError, "media service"):
            guest.check_native_media(data + b"(media:718): GStreamer-CRITICAL **: assertion failed")

    def test_virtual_power_needs_explicit_initial_off(self):
        signal = b"VPowerProxy::onSendDisplayOnToVIP pData[5]="
        off, on = signal + b"5\r\n", signal + b"4\r\n"
        self.assertTrue(guest.initial_panel_off(off))
        for data in (b"", b"wakeState=2\nShowPage 38\nrgb_nz=0\n", signal + b"50",
                     signal, on, off + on, on + off, signal + b"8\n" + off):
            self.assertFalse(guest.initial_panel_off(data))
        with self.assertRaisesRegex(RuntimeError, "deferred observer"):
            guest.verify(None, None, None, native=True, panel_power=True)
        with self.assertRaisesRegex(RuntimeError, "one native ARM CPU"):
            guest.verify(None, None, None, native=True, pace_arm=True, smp=2)

    def test_spi_open_across_chunks(self):
        log = Mock()
        log.open.return_value = BytesIO(b"x"*65533 + b"hal_shim: opened /dev/spidev0.0 -> fd=7\n")
        arm = Mock()
        arm.poll.return_value = None
        guest.wait_for_ipcl(arm, log)
        self.assertEqual(arm.poll.call_count, 2)

    def test_console_or_failed_spi_open_does_not_start_vip(self):
        log, arm = Mock(), Mock()
        log.open.return_value = BytesIO(b"console [ttymxc0] enabled\n"
                                        b"hal_shim: opened /dev/spidev0.0 -> fd=-1\n")
        arm.poll.side_effect = [None, 1]
        with self.assertRaisesRegex(RuntimeError, "stopped"):
            guest.wait_for_ipcl(arm, log)
        arm.poll.side_effect = [None]
        log.open.return_value = BytesIO(b"Kernel panic - not syncing\n")
        with self.assertRaisesRegex(RuntimeError, "panic"):
            guest.wait_for_ipcl(arm, log)
        with self.assertRaisesRegex(RuntimeError, "one RH850"):
            guest.verify(None, None, None, native=True, spi_start=True, sync_vip=True)

    def test_deferred_observer_waits_only_for_process_start(self):
        with self.assertRaisesRegex(RuntimeError, "native page"):
            guest.verify(None, None, None, observe_at="hmi")
        script = guest.native_init("hmi")
        self.assertLess(script.index(b"/bin/pidof hmi"), script.index(b"exec /ui23-observe"))
        self.assertTrue(script.endswith(b"&\nexec /sbin/init\n"))
        self.assertNotIn(b"/opt/hmi", script)
        self.assertNotIn(b"pidof", guest.native_init(None))
        self.assertIn(b"/bin/pidof pwr_agent", guest.native_init("power"))
        with self.assertRaises(KeyError):
            guest.native_init("unexpected")

    def test_prefetch_does_not_skip_power_service_check(self):
        script = guest.native_init("preload", buffered=True)
        self.assertIn(b"exec /ui23-observe --preload", script)
        self.assertLess(script.index(b"/bin/pidof pwr_agent"), script.index(b"> /tmp/ui23-service-ready"))
        self.assertNotIn(b"/opt/hmi", script)
        self.assertNotIn(b"--preload", guest.native_init("power"))
        self.assertEqual(script.count(b"exec /sbin/init"), 1)

    def test_overflow_cannot_pass_on_a_prior_clear(self):
        with self.assertRaisesRegex(RuntimeError, "dropped CAN"):
            guest.check_native_io(b"UI23-OBS vehicle=clear\n",
                                  b"warning: RH850 CAN backlog full, dropping ID 0x655\n")

    def test_lost_messages_cannot_pass_with_a_good_frame(self):
        for event in (b"VMF sendto: Connection refused",
                      b"VMF sendto: Resource temporarily unavailable",
                      b"nw_vmf_ipc_send: sendto error! -- socket==5",
                      b"IPCL_SPI: received_data_process: pthread_cond_signal: msgsnd rx queue is full",
                      b"Kernel panic"):
            with self.subTest(event=event), self.assertRaises(RuntimeError):
                guest.check_native_vehicle(event + b"\nUI23-OBS vehicle=clear\n", b"clear")

    def test_buffered_guest_retains_original_init_and_observer_order(self):
        original = guest.native_init("power")
        script = guest.native_init("power", buffered=True)
        self.assertTrue(script.endswith(original.split(b"\n", 1)[1]))
        self.assertEqual(script.count(b"exec /sbin/init"), 1)
        control = guest.buffered_init(b"#!/bin/sh\nexec /sbin/init\n")
        self.assertNotIn(b"ui23-observe", control)
        self.assertIn(b") </observer.stdin &\nexec /sbin/init", control)
        with self.assertRaisesRegex(RuntimeError, "native page"):
            guest.verify(None, None, None, buffered=True)

    def test_buffered_boot_has_early_null_device(self):
        # Build only the RAM overlay with an empty dummy base. BusyBox ash
        # starts the background job before the normal /dev is mounted.
        with TemporaryDirectory() as tmp:
            base = Path(tmp)
            (base / "rootfs.cpio.gz").touch()
            (base / "pss1").mkdir()
            (base / "pss1/stdplus.ini").write_bytes(b"RVC=0\n")
            with patch.object(verify_boot, "STAGE", base), patch.object(verify_boot, "CACHE", base), \
                    patch.object(verify_boot.coding, "_update_stdplus_ini"), \
                    patch.object(verify_boot.coding, "build_pss_block", return_value=b"x"):
                data = verify_boot.ramdisk(base, {"coding_hex": ""}, {}, buffered=True).read_bytes()
            offset = data.index(b"dev/null\0") - 110
            self.assertEqual(data[offset:offset+6], b"070701")
            fields = [int(data[i:i+8], 16) for i in range(offset+6, offset+110, 8)]
            self.assertEqual((fields[1], fields[6], fields[9], fields[10]), (0o20666, 0, 1, 3))
            self.assertEqual((base / "rootfs.cpio.gz").read_bytes(), b"")

    def test_queue_capacity_requires_two_ordered_readbacks(self):
        start = b"UI23-LAB startup queue=4096 rmem=4194304\r\n"
        ready = b"UI23-LAB running queue=4096 msgmnb=65536\r\n"
        guest.check_buffers(start + ready)
        for data in (start, ready, ready + start, start + ready.replace(b"4096", b"200")):
            with self.assertRaisesRegex(RuntimeError, "queue capacity"):
                guest.check_buffers(data)

    def test_sync_mode_requires_native(self):
        with self.assertRaisesRegex(RuntimeError, "native page"):
            guest.verify(None, None, None, sync_vip=True)

    def test_terminal_touch_failure(self):
        line = b" ==== HMI ==== INFO: ts_open error"
        retry = line + b" retry 15 times \r\n"
        guest.check_native_io(retry)
        for end in (b"\r\n", b" \n"):
            with self.assertRaisesRegex(RuntimeError, "touch initialization"):
                guest.check_native_io(retry + line + end)

    def test_failed_session_does_not_recover_by_logging_clear(self):
        for event in (b"unexpected focus", b"disconnected"):
            with self.assertRaises(RuntimeError):
                guest.check_native_vehicle(b"UI23-OBS " + event + b"\nUI23-OBS vehicle=clear\n", b"clear")

    def test_expiry_after_clear_blocks_success(self):
        data = b"UI23-OBS vehicle=clear\r\n"
        guest.check_native_vehicle(data, b"clear")
        for tail in (b"waiting", b"parking"):
            with self.assertRaisesRegex(RuntimeError, "current vehicle state"):
                guest.check_native_vehicle(data + b"UI23-OBS vehicle=" + tail + b"\n", b"clear")
        with self.assertRaises(RuntimeError):
            guest.check_native_vehicle(b"OK OPS\n", b"parking")

    def test_both_sensor_groups_are_checked(self):
        markers = list(guest.parking_markers(b"OPS 40 30 28 42"))
        self.assertIn(b"HMI ==== INFO: vla = 40, vlm = 30, vrm = 28, vra = 42", markers)
        self.assertIn(b"HMI ==== INFO: hla = 40, hlm = 30, hrm = 28, hra = 42", markers)
        with self.assertRaises(RuntimeError):
            list(guest.parking_markers(b"OPS 40 30 28"))

    def test_black_display_is_not_the_stock_reference(self):
        with self.assertRaisesRegex(RuntimeError, "startup frame"):
            guest.check_native_baseline(bytes(800 * 480 * 3))


if __name__ == "__main__":
    unittest.main()
