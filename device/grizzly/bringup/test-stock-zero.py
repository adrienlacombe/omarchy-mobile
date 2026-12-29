#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Reject ambiguous zero-task summaries without inferring any paired calls."""
import json
from pathlib import Path
import runpy
import subprocess
import sys

script = Path(__file__).with_name("decode-stock-zero.py")
module = runpy.run_path(str(script))
decode = module["decode"]
marker = ("PU unavailable reason=tid row=6 site=rp_put cpu=1 us=55760030 "
          "flags=5 profile=1ff hits=11,11,11,2,2,1,1,1,1")
# Synthetic observations only. v117 did not record these counts.
summary = "PZ total=41 hits=2,1,0 end"
pair = [marker, summary]


def reject(lines, message=""):
    try:
        decode(lines)
    except ValueError as exc:
        assert message in str(exc), exc
        return
    raise AssertionError(f"accepted malformed PU/PZ pair {lines}")


def cli(lines):
    return subprocess.run([sys.executable, script], input="\n".join(lines) + "\n",
                          capture_output=True, text=True, timeout=10)


def exercise():
    sample = decode(iter(pair))
    assert sample == dict(total=41, idle_hits=dict(put=2, raw=1, norm=0),
                          first=dict(row=6, site="rp_put", cpu=1, us=55760030, flags=5),
                          attribution="unavailable")
    good = cli(pair)
    assert good.returncode == 0 and json.loads(good.stdout) == sample
    bad = cli(pair + [summary])
    assert bad.returncode and not bad.stdout and "PZ unavailable" in bad.stderr
    for lines in ([], [marker], [summary], pair[::-1], pair + [summary], [marker] + pair,
                  pair + ["PU 1/1 us=3 cpu=0 tid=1 rp_put 5"], ["PU unavailable", summary]):
        reject(lines)
    for reason in ("format", "caller", "time", "flags", "limit"):
        row = 97 if reason == "limit" else 6
        reject([marker, f"PZ unavailable reason={reason} row={row} end"], f"{reason} at row {row}")
    for before, after in (("tid", "time"), ("row=6", "row=0"), ("row=6", "row=06"),
                          ("row=6", "row=40"), ("cpu=1", "cpu=8"), ("cpu=1", "cpu=01"),
                          ("55760030", "0"), ("55760030", "120000000"),
                          ("rp_put", "rp_rs"), ("flags=5", "flags=0"), ("flags=5", "flags=05"),
                          ("1ff", "1ef"), ("1ff", "1FF"), ("hits=11", "hits=10")):
        assert before in marker
        reject([marker.replace(before, after), summary])
    reject([marker.replace("rp_put", "rp_rs").replace("flags=5", "flags=0"), summary])
    for changed in ("PZ total=41 hits=0,1,1", "PZ total=41 hits=2,12,0",
                    "PZ total=41 hits=02,1,0", "PZ total=41 hits=2,1", "PZ total=40 hits=2,1,0",
                    "PZ total=041 hits=2,1,0"):
        reject([marker, changed + " end"])
    reject([marker, summary + " "])
    reject([marker, " " + summary])
    for n in range(len(summary)):
        reject([marker, summary[:n]])
    for i, site in enumerate(("put", "raw", "norm")):
        counts = ",".join("96" if j == i else "0" for j in range(3))
        flags = 4 if not i else 0
        # A broader profile can include hits outside the ring.
        one = (f"PU unavailable reason=tid row=1 site=rp_{site} cpu=7 us=119999999 "
               f"flags={flags} profile=1ff hits={counts},0,0,0,0,0,0")
        all_idle = f"PZ total=96 hits={counts} end"
        assert decode([one, all_idle])["idle_hits"][site] == 96
        reject([one.replace("96", "97"), all_idle.replace("96", "97")])
        reject([one.replace("row=1 ", "row=2 "), all_idle])
    print("Zero-task summary, first ordinal, profile, capacity and conflict checks passed")


if __name__ == "__main__":
    exercise()
