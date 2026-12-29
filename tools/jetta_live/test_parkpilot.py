"""Offline 4+4 priority checks. Run python3 -B test_parkpilot.py.

Set PARKPILOT_LOG to an existing pq-sensor-events.log to also check the
paired 5532 guest observations. Only the fields printed by both listeners
are compared. VMF envelopes, wake, power and timing are synthetic.
"""
from itertools import groupby
import os
from pathlib import Path
import re
import subprocess
import tempfile
import unittest

HERE = Path(__file__).resolve().parent
CLEAR = bytes([255]*4)


def event(group, code, *values):
    return bytes([2]) + bytes(19) + bytes([group, code, 0, 0, len(values), 0, *values])


def bank(side, values):
    return event(112, 1, (1, 3)[side], *values)


def reverse(primary, secondary):
    return [event(162, 6, 0, 0, 0, 0, 0, 0, primary),
            event(198, 0, 1, 0, 0xae, 0, 0, 0, secondary)]


def public_samples():
    # Only the four decoded distances are projected into VMF. No CAN driver.
    path = HERE / "fixtures/pq41_ops_ack_rx.crtd"
    for line in path.read_text().splitlines():
        row = bytes.fromhex(line.split(" ", 3)[3])
        if len(row)==8 and row[0] in (0x32, 0x42) and row[1] in (0x92, 0x93):
            yield row[1]-0x92, row[2:6]


class ParkPilot(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        temp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(temp.cleanup)
        cls.reader = Path(temp.name) / "reader"
        subprocess.run(["cc", "-std=gnu11", str(HERE / "test_parkpilot.c"),
                        "-o", str(cls.reader)], check=True)

    def check(self, events, expected, *, reverse_known=True):
        initial = [event(110, 200, 2), event(12, 1, 3), bank(0, CLEAR), bank(1, CLEAR)]
        if reverse_known:
            initial.extend(reverse(0, 0))
        result = subprocess.run([self.reader], input=b"".join(initial + events),
                                stdout=subprocess.PIPE, check=True)
        lines = result.stdout.decode().splitlines()
        self.assertEqual(lines[len(initial)-1], "clear waiting" if reverse_known else "waiting waiting")
        self.assertEqual(lines[len(initial):], expected)

    def test_synthetic_reverse_and_unacknowledged_close(self):
        # A popup is observable, but its physical trigger is unknown.
        for source in (0, 1):
            engage = reverse(1, 1)[source]
            release = reverse(0, 0)[source]
            opened = event(112, 1, 0x4b, 1, 1, 0)
            close = event(112, 1, 0x4b, 1, 0, 0)
            ack = event(112, 1, 0x4b, 2, 0, 0)
            self.check([engage, opened, close, release, ack],
                       ["parking waiting"] + ["parking parking"]*3 + ["clear waiting"])
            self.check([opened, engage, close, ack, release],
                       ["parking parking"]*3 + ["parking waiting", "clear waiting"])

    def test_public_passat_b7_distances(self):
        seen = [set(), set()]
        occupied = [False, False]
        events, expected = [], []
        for side, values in public_samples():
            events.append(bank(side, values))
            occupied[side] = values != CLEAR
            if occupied[side]:
                seen[side].add(values)
            expected.append("parking parking" if any(occupied) else "clear waiting")
        self.assertEqual([len(rows) for rows in seen], [16, 22])
        self.check(events, expected)

    @unittest.skipUnless(os.getenv("PARKPILOT_LOG"), "no paired guest log supplied")
    def test_recorded_5532_fields(self):
        # Discard the preceding QEMU synthetic control and start at the
        # waiting state before the public OPS trace. Keep no log in the repo.
        text = Path(os.environ["PARKPILOT_LOG"]).read_text(errors="replace")
        _, marker, text = text.partition("UI23-OBS popup op=2 mode=0 held=0")
        self.assertTrue(marker)
        _, marker, text = text.partition("UI23-OBS vehicle=waiting")
        self.assertTrue(marker)
        _, marker, text = text.partition("UI23-OBS vehicle=parking")
        self.assertTrue(marker)
        popups = re.findall(r"CarIfPopupCmd_(Request|Acknowledge) ([01])", text)
        self.assertEqual(popups, [("Request", "1"), ("Acknowledge", "1"),
                                  ("Request", "0"), ("Acknowledge", "0")])
        ui = re.findall(r"UI23-OBS popup op=([12]) mode=([01]) held=([01])", text)
        self.assertEqual(ui, [("1","1","1"), ("2","1","1"), ("1","0","1"), ("2","0","0")])
        order = re.findall(r"UI23-OBS (popup|OPS1|OPS2)", text)
        self.assertEqual([token for token, _ in groupby(order)], ["popup", "OPS1", "OPS2"])
        events = [event(112, 1, 0x4b, int(op), int(mode), 0) for op, mode, _ in ui]
        expected = ["parking parking"]*3 + ["waiting waiting"]
        for side, prefix in enumerate(("v", "h")):
            rows = re.findall(r"UI23-OBS OPS%d=(\d+,\d+,\d+,\d+)" % (side+1), text)
            readings = [bytes(map(int, x.split(","))) for x in rows]
            pattern = ", ".join(prefix + label + r" = (\d+)" for label in ("la","lm","rm","ra"))
            original = [bytes(map(int, x)) for x in re.findall(pattern, text)]
            public = [x for x, _ in groupby(v for i, v in public_samples() if i==side)]
            # Both processes must match the same prefix, including any repeated
            # reading after a different one. Some stored logs end mid-rear sweep.
            self.assertEqual(readings, original)
            self.assertEqual(readings, public[1:1+len(readings)])
            self.assertGreaterEqual(len(set(readings)-{CLEAR}), (16, 15)[side])
            if side==0:
                self.assertEqual(readings[-1], CLEAR)
            for values in readings:
                events.append(bank(side, values))
                expected.append("parking parking" if values != CLEAR else "waiting waiting")
        recorded = ["parking"] + re.findall(r"UI23-OBS vehicle=(\w+)", text)
        self.assertEqual(recorded, [name for name, _ in groupby(row.split()[0] for row in expected)])
        self.check(events, expected, reverse_known=False)


if __name__ == "__main__":
    unittest.main(verbosity=2)
