#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Counterexamples for filtering zero-task events before release attribution."""
import os
from pathlib import Path
import re
import runpy
import shlex
import subprocess
import tempfile

root = Path(__file__).parent
trace = runpy.run_path(str(root / "test-stock-put-trace.py"))
fixtures = runpy.run_path(str(root / "test-stock-puts.py"))
joint = runpy.run_path(str(root / "decode-stock-release-window.py"))
resume = runpy.run_path(str(root / "test-stock-resumes.py"))
gets = resume["base"]["fixture"](focused=True) + resume["STACKS"]
call = fixtures["call"]
reset = call("r")
zero = call(tid=0, flags=5)
other = call(tid=2)
tail = call("d") + call("o") + reset + other * 6
# Each synthetic history has 41 release rows and the same first rejection.
mixed = reset + zero + tail
more_zero = reset + zero + tail[:-3] + zero
bad_flags = mixed[:-3] + call(tid=2, flags=3)


def rows(events):
    # Tied microseconds on one CPU remove timing as a distinguishing feature.
    return [re.sub(r"us=\d+ cpu=\d+", "us=100 cpu=1", s) for s in fixtures["rows"](events)]


def replay(exe, events, idle=True, corrupt=False):
    items = list(trace["prefix"])
    for tid, site, value in events:
        args = (1,) if site in ("rs", "ds", "os") else (value & 0xffffffff,)
        items.append(trace["te"]("rp_" + site, *args, tid=tid))
    frame = trace["frame"]
    data = frame["idle_trace" if idle else "trace"](items)
    if corrupt:
        data = data.replace("gte_rp_raw 40 0", "gte_rp_raw 40 1")
    out = subprocess.run([exe], input=data, text=True, capture_output=True, timeout=15)
    if corrupt:
        assert out.returncode == 1 and not out.stdout and "frame unavailable" in out.stderr
        return
    assert out.returncode == 0 and "joined=1" in out.stdout
    return [s for s in out.stdout.splitlines() if s.startswith("PU ")]


def refused(batch):
    fixtures["reject"](batch)
    try:
        joint["decode"](gets + batch)
    except ValueError as exc:
        assert "PU" in str(exc) or "rejected reason=tid" in str(exc), exc
    else:
        raise AssertionError("joint decoder accepted zero-task history")


def exercise(exe):
    assert len(mixed) == 41
    marker = replay(exe, mixed)
    line, = marker
    assert "reason=tid row=6 site=rp_put" in line
    assert line.endswith("flags=5 profile=1ff hits=11,11,11,2,2,1,1,1,1")
    assert replay(exe, mixed, idle=False) == marker
    assert replay(exe, more_zero) == marker
    assert replay(exe, bad_flags) == marker
    replay(exe, mixed, corrupt=True)
    refused(marker)
    # First error is sticky even when later events exceed the shared cap.
    assert "reason=tid row=1" in replay(exe, zero + other * 32)[0]
    assert "reason=limit row=97" in replay(exe, other * 32 + zero)[0]
    assert len(joint["resumes"]["decode"](gets)["supplier_entry_paths"]) == 4

    # A deliberately unsafe filter in this test only. Deleting and renumbering
    # creates exactly the same input as a clean reset, hiding the interruption.
    clean = rows(reset)
    assert joint["decode"](gets + clean)["releases"]["puts"][0]["caller"] == "reset"
    for hidden in (zero, zero[:1], call("d", tid=0), call(tid=0, flags=3)):
        interrupted = reset[:2] + hidden + reset[2:]
        refused(rows(interrupted))
        refused(replay(exe, interrupted))
        subset = [s for s in rows(interrupted) if " tid=0 " not in s]
        refused(subset)
        renumbered = [f"PU {i}/{len(subset)} " + s.split(" ", 2)[2]
                      for i, s in enumerate(subset, 1)]
        assert renumbered == clean
    print("Indistinguishable PU summaries and unsafe reindexing demonstrated. Mixed joins refused.")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / "zero"
        subprocess.run([*shlex.split(os.environ.get("CC", "cc")), "-Wall", "-Wextra",
                        "-Werror", "-DFRAME_REPLAY", "-DFRAME_DETAIL",
                        root / "stock-composer-frame.c", "-o", exe], check=True)
        exercise(exe)
