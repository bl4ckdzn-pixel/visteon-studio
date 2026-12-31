"""Passive UI23 observation using synthetic console logs only."""
import unittest

if __package__:
    from .verify_boot import check_passive_ui23, ui23_observation, service_observation
else:
    from verify_boot import check_passive_ui23, ui23_observation, service_observation


class PassiveObservation(unittest.TestCase):
    ready = b"[UI23] VMF attached\r\n[UI23] page prepared\r\n[UI23] input ready\r\n"
    monitored = ready + b"[UI23] display and touch probes active\r\n"
    frame = b"[UI23] first frame presented\n"
    target = b"[UI23] first touch target routed\n"
    combined = b"[UI23] first presentation with input\n"

    def test_presence_requires_complete_input(self):
        self.assertIsNone(service_observation(self.ready))
        self.assertIsNone(service_observation(b"[UI23] observed 00000000 00000000 00000000"))
        self.assertIsNone(service_observation(b"[UI23] observed 00000000 00000000 000000001\n"))

    def test_seen_distinct_from_active_and_authorized(self):
        sample = (b"[UI23] observed 000000c0 86000002 00000670\r\n"
                  b"[UI23] observed 00000000 00000000 00000080\n")
        self.assertEqual(service_observation(sample), dict(changes=2, last_gaps=0,
                         signals=["rpm", "front_seen", "rear_seen", "layout_4_4"],
                         services=["bt_signal", "bt_battery", "odometer", "radio", "front_near", "rear_near"]))
        check_passive_ui23(ui23_observation(self.monitored + sample))

    def test_primary_selection_must_precede_vmf(self):
        primary = b"[UI23] primary menu selected\r\n"
        self.assertTrue(ui23_observation(primary + self.monitored)["primary_before_vmf"])
        for log in (self.monitored, self.monitored + primary, primary, primary * 2 + self.monitored):
            with self.subTest(log=log):
                self.assertFalse(ui23_observation(log)["primary_before_vmf"])

    def test_preparation_does_not_establish_binding_or_focus(self):
        self.assertIsNone(ui23_observation(self.monitored)["page_bound"])
        report = ui23_observation(self.monitored + b"[UI23] page bound\n")
        self.assertIs(report["page_bound"], True)
        self.assertIs(report["presented"], False)
        self.assertIs(report["target_routed"], False)

    def test_reader_ready_is_not_a_routed_touch(self):
        report = ui23_observation(self.monitored)
        self.assertIs(report["presented"], False)
        self.assertIs(report["target_routed"], False)
        check_passive_ui23(report)

    def test_independent_or_separate_events_fail_without_combined_marker(self):
        for events in (self.frame, self.target, self.frame + self.target):
            with self.subTest(events=events):
                report = ui23_observation(self.monitored + events)
                self.assertEqual(report["presented"], self.frame in events)
                self.assertEqual(report["target_routed"], self.target in events)
                self.assertFalse(report["presented_with_input"])
                with self.assertRaisesRegex(RuntimeError, "Unexpected UI23"):
                    check_passive_ui23(report)

    def test_combined_marker_is_still_evidence_of_both(self):
        report = ui23_observation(self.ready + self.combined)
        self.assertTrue(report["presented_with_input"])
        self.assertTrue(report["presented"] and report["target_routed"])
        with self.assertRaisesRegex(RuntimeError, "Unexpected UI23"):
            check_passive_ui23(report)

    def test_missing_probes_are_inconclusive(self):
        report = ui23_observation(self.ready)
        self.assertIsNone(report["presented"])
        self.assertIsNone(report["target_routed"])
        with self.assertRaisesRegex(RuntimeError, "Missing independent"):
            check_passive_ui23(report)


if __name__ == "__main__":
    unittest.main()
