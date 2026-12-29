#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Replay separate raw and normalized PM outcomes without pairing calls."""
import os
from pathlib import Path
import runpy
import shlex
import subprocess
import tempfile

root = Path(__file__).resolve().parent
zero = runpy.run_path(str(root / "test-stock-zero-trace.py"))
decode = runpy.run_path(str(root / "decode-stock-pm-outcome.py"))["decode"]
frame, te, prefix = zero["frame"], zero["te"], zero["prefix"]
idle, reset = zero["idle"], zero["reset"]


def exercise(exe):
    def replay(rows, expected=None, *, change=None, reject=False):
        data = frame["idle_trace"](prefix + rows)
        if change:
            old, new = change
            assert old in data
            data = data.replace(old, new)
        result = subprocess.run([exe], input=data, text=True, capture_output=True, timeout=15)
        if reject:
            assert result.returncode == 1 and not result.stdout and "frame unavailable" in result.stderr
            return
        assert result.returncode == 0 and "joined=1" in result.stdout, result.stderr
        lines = result.stdout.splitlines()
        po = [s for s in lines if s.startswith("PO ")]
        assert po == ([] if expected is None else ["PO " + expected + " end"]), po
        assert all(len(s) < 136 for s in po)
        if po:
            report = decode(s for s in lines if s.startswith(("PU ", "PZ ", "PO ")))
            assert report["drop"] == "unproven"
        return [s for s in lines if s.startswith(("PU ", "PZ "))]

    # Clean positive-task evidence still decodes. Mixed evidence remains refused
    # even though the summary includes observations after the first rejection.
    assert zero["pu"]["decode"](replay(reset))["puts"][0]["caller"] == "reset"
    mixed = replay(reset + idle + reset, "raw=3,0,0,3,0,0 norm=3,3,0,0,0,0")
    assert mixed[0].startswith("PU unavailable reason=tid row=6 ")
    assert mixed[1] == "PZ total=13 hits=1,1,1 end"
    assert "reason=empty " in replay([])[0]

    # Exercise each signed 32-bit boundary independently at both probe sites.
    empty = "0,0,0,0,0,0"
    for value, bucket in ((0, 0), (1, 1), (0x7fffffff, 1), (-11, 2), (-22, 3),
                          (-1, 4), (-10, 4), (-12, 4), (-21, 4), (-23, 4), (-2**31, 4)):
        one = "1," + ",".join(str(int(i == bucket)) for i in range(5))
        replay([te("rp_raw", value & 0xffffffff, tid=0)], f"raw={one} norm={empty}")
        replay([te("rp_norm", value & 0xffffffff, tid=0)], f"raw={empty} norm={one}")

    # The same histograms survive reordered, incomplete observations. Equal
    # totals cannot distinguish which raw return preceded which normalized one.
    raw = [te("rp_raw", 0xffffffea, tid=0), te("rp_raw", 0xfffffff5)]
    norm = [te("rp_norm", 0), te("rp_norm", 0xffffffea, tid=0)]
    both = "raw=2,0,0,1,1,0 norm=2,1,0,0,1,0"
    replay([raw[0], norm[0], raw[1], norm[1]], both)
    replay([raw[0], norm[1], raw[1], norm[0]], both)
    replay(norm + raw + raw, "raw=4,0,0,2,2,0 norm=2,1,0,0,1,0")

    # Any late PZ error withholds the entire aggregate. Never emit a prefix.
    bounded = idle * 32
    replay(bounded, "raw=32,0,0,32,0,0 norm=32,32,0,0,0,0")
    for rows, reason in ((bounded + [idle[1]], "limit"),
                         (idle + [te("rp_put", 3)], "flags"),
                         (idle + [te("rp_ds", 1, tid=0)], "caller")):
        notes = replay(rows)
        assert notes[1].startswith("PZ unavailable reason=" + reason + " ")
    replay(idle, change=(frame["IDLE_PREFIX"], "worker-0 ( 0)"))
    replay(idle, change=(f"51.{len(prefix)+2:06d}:", "119.999999999:"))
    assert "reason=flags " in replay([te("rp_put", 3)] + idle)[0]
    for change in (("gte_rp_raw 40 0", "gte_rp_raw 40 1"),
                   ("gte_rp_norm 40 0", "gte_rp_norm 0 0"),
                   ("gte_rp_raw: (probe) a=0xfffffff5", "gte_rp_raw: (probe) a=(fault)"),
                   ("gte_rp_norm: (probe) a=0x0", "gte_rp_norm: (probe) a=0x100000000")):
        replay(idle, change=change, reject=True)
    for site, value in (("raw", "0xfffffff5"), ("norm", "0x0")):
        field = f"gte_rp_{site}: (probe) a="
        for bad in ("0x000000000", "-0", "+1", "0x1 a=0"):
            replay(idle, change=(field + value, field + bad), reject=True)
    print("PM outcome buckets, unpaired observations, idle rejection and shared cap passed")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / "pm-outcomes"
        subprocess.run([*shlex.split(os.environ.get("CC", "cc")), "-Wall", "-Wextra",
                        "-Werror", "-DFRAME_REPLAY", "-DFRAME_DETAIL",
                        root / "stock-composer-frame.c", "-o", exe], check=True)
        exercise(exe)
