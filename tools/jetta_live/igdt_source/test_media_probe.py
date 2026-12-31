"""Local-only tests for GStreamer diagnostic evidence and the guest registry."""
import configparser
from pathlib import Path
import tempfile
import unittest

from media_probe import REGISTRY, registry, summarize


class MediaProbeTests(unittest.TestCase):
    def test_trace_attributes_only_to_registering_process(self):
        trace = "0:00:01.805   705 0xa LOG GST_ELEMENT_FACTORY gst_element_register:<beepdec> Created new elementfactory"
        issue = "(media:705): GStreamer-CRITICAL **: gst_element_class_add_pad_template: assertion failed"
        end = '0:00:01.809 705 0xa LOG GST_PLUGIN_LOADING plugin "libmfw_gst_beep.so" initialised'
        report = summarize("\r\n".join([trace, issue, issue.replace("705", "706"), end, issue]))
        self.assertEqual([e["registering"] for e in report["critical"]], ["beepdec", None, None])
        self.assertEqual(report["critical"][0]["function"], "gst_element_class_add_pad_template")

    def test_missing_dependencies_are_not_confirmation_of_playback(self):
        report = summarize("""OptLogInit called proc_name is audio_proc
OSAL ASSERT FAILURE-Process Name: MEDIA_PROCESS
(media:706): GStreamer-WARNING **: External plugin loader failed.
(media:706): GStreamer-WARNING **: Failed to load plugin '/path/x.so': lib_foo.so.2: cannot open shared object file""")
        self.assertTrue(report["audio_started"] and report["media_started"])
        self.assertEqual(report["media_assertions"], 1)
        self.assertEqual(report["critical"], [])
        self.assertEqual(report["warnings"][1]["missing"], "lib_foo.so.2")

    def test_existing_registry_refused_even_if_broken_symlink(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / REGISTRY
            path.parent.mkdir(parents=True)
            path.symlink_to("absent")
            with self.assertRaisesRegex(ValueError, "already present"):
                registry(Path(tmp))

    def test_installed_guest_wrappers(self):
        cache = Path(__file__).resolve().parents[3] / "emulator/rcd330-fw/build/cache"
        stage = cache / "std_plus_pss-6.5inch_5532_VW_PQ_ROW_LS_3339064799/stage"
        if not stage.exists():
            self.skipTest("guest stage is optional")
        config = configparser.ConfigParser()
        config.read_string(registry(stage).decode("ascii"))
        self.assertEqual(config.sections(), ["aac", "mp3", "wma", "vorbis"])
        for name in config.sections():
            self.assertTrue((stage / config[name]["library"].lstrip("/")).is_file())
            self.assertTrue(config[name]["mime"].startswith("audio/"))


if __name__ == "__main__":
    unittest.main()
