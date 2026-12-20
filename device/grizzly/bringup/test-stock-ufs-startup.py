#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Check v86 startup framing independently of the shutdown stream."""
from pathlib import Path
import runpy
import unittest

decode = runpy.run_path(str(Path(__file__).with_name("check-stock-ufs-startup.py")))["decode"]
FIRST = b"grizzly-stock-inventory: UFS86 1 data 1 1.000001 cpu=000 uic_enter irq=99|\n"
LAST = (b"grizzly-stock-inventory: UFS86 2 end 4 delivery leaf=99 paired=1 closed=1|"
        b"timing entries=20/20 parsed=20 selected=1 malformed=0 lost=0 lanes=1 complete=1|"
        b"timing profile probes=21 missed=0|\n")


class Startup(unittest.TestCase):
    def test_interleaved(self):
        rows = decode(FIRST + b"unrelated log\n" + LAST + b"UFS85 1 live ...\n")
        self.assertEqual(len(rows), 4)
        self.assertEqual(rows[1], b"delivery leaf=99 paired=1 closed=1")

    def test_accounting(self):
        with self.assertRaises(ValueError):
            decode(FIRST + LAST, require_accounting=True)
        pre = (b"phase lane=1 part=pre_parent duration_us=7 requested_us=1 "
               b"outside_us=2 unknown_us=4|")
        post = (b"phase lane=1 part=post_parent duration_us=9 requested_us=6 "
                b"outside_us=3 unknown_us=0 expiry_us=4 before_us=2,2,0|")
        stream = (FIRST.replace(b"uic_enter", b"uic_expired") +
                  LAST.replace(b"end 4 ", b"end 6 " + pre + post))
        self.assertEqual(len(decode(stream, require_accounting=True)), 6)
        for key, bad in ((b"duration_us=7", b"duration_us=8"), (b"uic_expired", b"uic_enter"),
                         (b"before_us=2,2,0", b"before_us=0,4,0"), (b"expiry_us=4", b"expiry_us=3"),
                         (b"unknown_us=4", b"unknown_us=-4"), (b"lane=1", b"lane=2"),
                         (b"pre_parent", b"post_parent")):
            with self.assertRaises(ValueError):
                decode(stream.replace(key, bad))

    def test_history(self):
        with self.assertRaises(ValueError):
            decode(FIRST + LAST, require_history=True)
        send = (b"uic_sent cmd=2 arg1=0x15800000 idle_state=1 "
                b"state_age_us=70 entry_age_us=70")
        pre = (b"phase lane=1 part=pre_parent idle_start=1 duration_us=114 "
               b"requested_us=94 outside_us=20 unknown_us=0|")
        post = (b"phase lane=1 part=post_parent idle_start=awake duration_us=72 "
                b"requested_us=0 outside_us=72 unknown_us=0|")
        stream = (FIRST.replace(b"uic_enter irq=99", send) +
                  LAST.replace(b"end 4 ", b"end 6 " + pre + post))
        self.assertEqual(len(decode(stream, require_history=True)), 6)
        for key, bad in ((b"entry_age_us=70", b"entry_age_us=69"),
                         (b"state_age_us=70", b"state_age_us=-1"),
                         (b"idle_start=1", b"idle_start=0"),
                         (b"idle_state=1", b"idle_state=1 idle_state=1"),
                         (b"1.000001", b"0.000001")):
            with self.assertRaises(ValueError):
                decode(stream.replace(key, bad))

    def test_invalid(self):
        for stream in (FIRST, LAST, LAST + FIRST, FIRST * 2 + LAST, FIRST + LAST * 2,
                       FIRST + LAST.replace(b"leaf=99", b"leaf=0"),
                       FIRST.replace(b"data 1", b"data 2") + LAST,
                       FIRST.replace(b"|", b"||") + LAST,
                       FIRST.replace(b"irq=99", b"x" * 871) + LAST):
            with self.assertRaises(ValueError):
                decode(stream)
        for field in (b"missed=0", b"closed=1", b"parsed=20", b"selected=1",
                      b"complete=1", b"malformed=0", b"lost=0"):
            with self.assertRaises(ValueError):
                decode(FIRST + LAST.replace(field, field + b"9"))


if __name__ == "__main__":
    unittest.main()
