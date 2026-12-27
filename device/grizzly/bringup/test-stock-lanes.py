#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Replay existing DSI reads and control markers through the production parser."""
from pathlib import Path
import os
import runpy
import shlex
import subprocess
import tempfile

root = Path(__file__).resolve().parent
s = runpy.run_path(str(root / "test-stock-stop.py"))
decode = runpy.run_path(str(root / "decode-stock-lanes.py"))["decode"]
frame, prefix, dx = s["frame"], s["prefix"], s["dx"]


def lp(site, *values):
    return frame["te"]("lp_" + site, *values)


def sample(word):
    return 115, f"regmap_reg_read: f7d8000.dsi2host reg=108 val={word:x}"


def exercise(exe):
    def run(events, mutate=lambda s: s, failure=None):
        trace = mutate(frame["trace"](prefix + events))
        p = subprocess.run([exe], input=trace, text=True, capture_output=True, timeout=10)
        if failure:
            assert p.returncode and failure in p.stderr and not p.stdout, p
            return
        assert p.returncode == 0 and "joined=1" in p.stdout, p
        return [r for r in p.stdout.splitlines() if r.startswith(("LP ", "DX "))]

    def reject(rows):
        try:
            decode(rows)
        except ValueError:
            return
        raise AssertionError(rows)

    power = [dx("poll"), dx("read", 0), dx("status", 0), dx("off"),
             dx("first", 0), dx("second", 0), dx("return", 0)]
    direct = [lp("state", 1), lp("direct"), *power, lp("end")]
    d = decode(run(direct))
    assert d["route"] == "direct" and not d["reads"]
    start = [lp("state", 3), lp("enter"), sample(0), lp("entered", 0)]
    end = [lp("left", 0), lp("exitrc", 0), lp("after"), *power, lp("end")]
    seq = [*start, lp("leave"), sample(0xffffffff), *end]
    rows = run(seq)
    d = decode(rows)
    assert d["route"] == "after" and d["physical_shutdown"] == "unproven"
    assert d["reads"][0]["sample"]["stop_mask"] == 0
    assert d["reads"][1]["sample"]["ulps_active_not"] == 31
    # All lane combinations can accompany identical host and PHY returns.
    for stop in range(32):
        for active_not in range(32):
            mask = stop | (active_not << 8)
            trial = decode([x.replace("sample 1f1f", f"sample {mask:x}") for x in rows])
            obs = trial["reads"][1]["sample"]
            assert (obs["stop_mask"], obs["ulps_active_not"]) == (stop, active_not)
            assert trial["power_call"] == d["power_call"]
            assert trial["physical_shutdown"] == "unproven"
    for bit in range(10):
        word = 1 << (8 + bit if bit < 5 else 16 + bit - 5)
        obs = decode(run([*start, lp("leave"), sample(word), *end]))["reads"][-1]["sample"]
        assert obs["stop_mask"] | obs["ulps_active_not"] << 5 == 1 << bit
    for rc in (0, 0xfffffffb):
        missing = [lp("state", 2), lp("leave"), lp("left", rc), *end[1:]]
        assert decode(run(missing))["reads"][0]["sample"] is None
    reject(run([lp("state", 2), *end[1:]]))
    reject(run([lp("state", 1), *start[1:], *direct[1:]]))
    reject(run([lp("state", 3), *seq[4:]]))
    failed_exit = [lp("state", 2), lp("exitrc", 0xfffffffb), *end[2:]]
    assert decode(run(failed_exit))["paths"][0]["exit_rc"] == 0xfffffffb
    reject(run([*seq[:6], lp("left", 1), *end[1:]]))
    reject(run([*seq[:5], (117, seq[5][1]), *end]))
    reject(run([sample(0), *direct]))
    reject(run([*direct, *direct]))
    reject(run([lp("state", 1), *seq[1:]]))
    reject(run([lp("state", 3), *end[2:]]))
    reject(run([lp("state", 2), lp("direct"), *power, lp("end")]))
    for i, line in enumerate(rows):
        reject(rows[:i] + rows[i+1:])
        reject(rows[:i] + [line] + rows[i:])
    reject([x.replace("tid=115 poll", "tid=116 poll") if x.startswith("LP ") else x for x in rows])
    reject([x.replace("sample 1f1f", "sample 201f") for x in rows])
    bound = [lp("hop", 2)] * 27 + direct
    assert len(decode(run(bound))["frequency_changes"]) == 27
    reject(run([lp("hop", 0), *bound]))
    for bad in ("reg=108 val=0 ", "reg=108 val=100000000", "reg=10c val=0", "reg=108 val=-1"):
        run(seq, lambda t: t.replace("reg=108 val=0", bad), "event")
    run(seq, lambda t: t.replace("f7d8000.", "f7d8001."), "event")
    run(seq, lambda t: t.replace("gte_lp_enter 40 0", "gte_lp_enter 40 1"), "profile-te")
    print("LP paths, 10 lane bits, missing and stale samples, task, profile, DX and cap checked")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / "lanes"
        subprocess.run([*shlex.split(os.environ.get("CC", "cc")), "-Wall", "-Wextra",
                        "-Werror", "-DFRAME_REPLAY", "-DFRAME_DETAIL",
                        root / "stock-composer-frame.c", "-o", exe], check=True)
        exercise(exe)
