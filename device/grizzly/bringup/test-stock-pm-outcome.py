#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Check bounded PM histograms without reconstructing any calls."""
from itertools import repeat
import json
from pathlib import Path
import runpy
import subprocess
import sys

script = Path(__file__).with_name("decode-stock-pm-outcome.py")
decode = runpy.run_path(str(script))["decode"]
marker = ("PU unavailable reason=tid row=2 site=rp_put cpu=1 us=22 "
          "flags=5 profile=1ff hits=2,11,8,2,2,1,1,1,1")
idle = "PZ total=29 hits=1,2,0 end"
summary = "PO raw=11,4,1,2,3,1 norm=8,6,0,0,1,1 end"
rows = [marker, idle, summary]


def reject(lines, reason=""):
    try:
        decode(iter(lines))
    except ValueError as exc:
        assert reason in str(exc), exc
        return
    raise AssertionError("invalid PO accepted")


def cli(lines):
    return subprocess.run([sys.executable, script], input="\n".join(lines) + "\n",
                          capture_output=True, text=True, timeout=10)


def exercise():
    report = decode(iter(rows))
    assert report["raw"] == dict(total=11, zero=4, positive=1, again=2,
                                 inval=3, othernegative=1)
    assert report["norm"] == dict(total=8, zero=6, positive=0, again=0,
                                  inval=1, othernegative=1)
    assert report["zero_task"]["idle_hits"] == dict(put=1, raw=2, norm=0)
    assert report["pairing"] == "unavailable"
    assert report["drop"] == report["ownership"] == "unproven"
    good = cli(rows)
    assert good.returncode == 0 and json.loads(good.stdout) == report
    bad = cli(rows[1:])
    assert bad.returncode and not bad.stdout and "PO unavailable" in bad.stderr
    for lines in ([], [summary], rows[:2], rows[::-1], rows + [summary],
                  [idle, marker, summary], [marker, idle, idle], repeat(marker),
                  [marker.replace("tid", "time"), idle, summary],
                  [marker.replace("1ff", "1fd"), idle, summary],
                  [marker, "PZ unavailable reason=limit row=97 end", summary],
                  [marker, idle.replace("29", "28"), summary],
                  [marker, idle.replace("1,2,0", "0,2,0"), summary]):
        reject(lines)
    for n in range(len(summary)):
        reject([marker, idle, summary[:n]])
    for changed in (" " + summary, summary + " ", summary + "\n", summary.replace("raw", "norm"),
                    summary.replace("11,", "011,"), summary.replace("8,", "+8,"),
                    summary.replace(",4,", ",-4,"), summary.replace(",6,", ",６,"),
                    summary.replace(",6,", ",06,"), summary.replace(",4,", ","),
                    summary.replace(",4,", ",4,0,"), summary.replace(",3,", ",4,"),
                    summary.replace("8,6", "8,5"), summary.replace("11,4", "97,90")):
        reject([marker, idle, changed])
    for old, new, why in (("11,4", "10,3", "raw disagrees"), ("8,6", "9,7", "norm disagrees"),
                          ("11,4", "90,83", "capacity")):
        reject([marker, idle, summary.replace(old, new)], why)

    # Exact capacity with only one helper class, including no return hits.
    blank = "0,0,0,0,0,0"
    for i, site in enumerate(("put", "raw", "norm")):
        counts = ",".join("96" if j == i else "0" for j in range(3))
        flags = 4 if not i else 0
        first = (f"PU unavailable reason=tid row=1 site=rp_{site} cpu=0 us=1 "
                 f"flags={flags} profile=1ff hits={counts},0,0,0,0,0,0")
        pz = f"PZ total=96 hits={counts} end"
        for k, field in enumerate(("zero", "positive", "again", "inval", "othernegative")):
            full = "96," + ",".join("96" if j == k else "0" for j in range(5))
            po = f"PO raw={full if i == 1 else blank} norm={full if i == 2 else blank} end"
            result = decode([first, pz, po])
            assert result["raw"][field] == (96 if i == 1 else 0)
            assert result["norm"][field] == (96 if i == 2 else 0)
    print("PM outcome histogram, idle rejection, profile, clipping and capacity checks passed")


if __name__ == "__main__":
    exercise()
