#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Disentangle a vblank cancellation from a worker PM task mismatch."""
import os
from pathlib import Path
import re
import runpy
import shlex
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parent
base = runpy.run_path(str(root / "test-stock-worker-trace.py"))
worker = base["worker"]
resume = base["base"]["decoder"]
te, entry, status, ret, dc, be = (base[k] for k in ("te", "entry", "status", "ret", "dc", "be"))
refusal = "WR unavailable reason=rpm-task n=28 stack=3 shared=0 end"


def rejected(rows):
    assert [r for r in rows if r.startswith("WR ")] == [refusal]
    d = worker["diagnostic"]([refusal])
    assert d["supplier_path"] == d["pairing"] == "unavailable"
    assert d["ownership"] == d["drop"] == d["vote"] == "unproven"
    try:
        worker["decode"](rows)
    except ValueError as exc:
        assert str(exc) == "expected one terminal WR summary"
    else:
        raise AssertionError("worker accepted a task conflict")


def fixture(active):
    # Both supplier outcomes can yield 28 selected samples. Change the
    # number of active siblings to compensate for the two-sample difference.
    items = base["fixture"](active)
    i = items.index((123, entry(base["peer"])[1]))
    siblings = []
    for j, name in enumerate((base["peer"], "genpd:2:" + dc, "genpd:3:" + dc,
                              "f190000.disp_smmu", "f7d8000.dsi2host", "f7c0000.dw_mipi_cdphy")):
        siblings.append(entry(name))
        if j < 2 + int(active):
            siblings.extend([status(name, "RESUMING"), status(name, "ACTIVE"), ret(name)])
        else:
            siblings.append(ret(name, 1))
    items[i:i+2] = [(123, data) for _, data in siblings]
    assert items.pop(2) == te("vo_cancel", 1, tid=128)
    return items


def synthetic(exe):
    def run(items):
        trace = base["s"]["frame"]["idle_trace"](base["prefix"] + base["queued"] + items)
        # Keep the idle cancellation on a different CPU from the worker.
        trace = "".join(line.replace("[002]", "[003]") if "<idle>-0" in line else line
                        for line in trace.splitlines(keepends=True))
        result = subprocess.run([exe], input=trace, capture_output=True, text=True,
                                check=True, timeout=15)
        assert not result.stderr and "joined=1" in result.stdout
        lines = result.stdout.splitlines()
        controls = [r for r in lines if r.startswith(resume["PREFIXES"])]
        paths = resume["decode"](controls + base["gets"]["links"])["supplier_entry_paths"]
        assert [p["vote_observed"] for p in paths] == [True, True, False, True]
        # Compare only the v123 projection. Later diagnostics may add more detail.
        return [r for r in lines if r.startswith(("VO ", "WR "))]

    cancel = te("vo_cancel", 1, tid=0)
    ignored = (123, ret(be, 0, "rpm_idle")[1])
    projections = set()
    for active, expected in ((False, "resume"), (True, "already_active")):
        items = fixture(active)
        start, rest = items[:1], items[1:]
        valid = start + [ignored, cancel, ignored] + rest
        decoded = worker["decode"](run(valid))
        assert decoded["supplier_path"] == expected
        assert [(e["site"], e["tid"]) for e in decoded["disable_observations"]] == [("vo_cancel", 0)]
        for foreign in ((0, ignored[1]), (124, ignored[1]), (125, entry(dc, 0)[1]),
                        (126, status(be, "ACTIVE")[1])):
            # The mismatch alone suffices. Outside the open get it has no effect.
            rejected(run(start + [foreign] + rest))
            assert worker["decode"](run([foreign] + valid + [foreign]))["supplier_path"] == expected
            for before, after in ((foreign, ignored), (ignored, foreign), (foreign, foreign)):
                rows = run(start + [before, cancel, after] + rest)
                rejected(rows)
                projections.add(tuple(rows))
    # Neither the supplier outcome nor the order w.r.t. cancellation can
    # be reconstructed from this shared VO + WR projection.
    assert len(projections) == 1
    print("Both supplier paths and 24 conflict histories share one rejected v123 projection")


def saved(work):
    trial = work / "grizzly-v123-trial"
    tag = (work / "grizzly-v123-worker" / "tag").read_bytes().strip()
    direct, android = [(trial / f).read_bytes() for f in ("ramoops.local", "latest.local")]
    assert re.fullmatch(rb"[0-9a-f]{32}", tag)
    assert direct.count(b"grizzly-retain: boot " + tag + b" ") == 1
    assert len(direct) >= 65536 and direct[-65536:] in android

    def records(data):
        return re.findall(r"grizzly-composer-exec: (.*)", data.decode(errors="replace"))

    rows, other = records(direct), records(android)
    assert other and rows[-len(other):] == other and "Binder profile intact" in other
    fields = resume["PREFIXES"] + ("PC ", "VO ", "WR ", "frame ", "SD ", "FS ")
    assert [r for r in rows if r.startswith(fields)] == [r for r in other if r.startswith(fields)]
    assert len([r for r in rows if r.startswith("frame end ") and " joined=1 " in r]) == 1
    paths = resume["decode"]([r for r in rows if r.startswith(resume["PREFIXES"])])
    assert [(p["kind"], p["vote_observed"]) for p in paths["supplier_entry_paths"]] == [
        ("R", True), ("E", True), ("E", False), ("R", True)]
    rejected([r for r in rows if r.startswith(("VO ", "WR "))])
    vo = worker["vo"]["with_callers"]([r for r in rows if r.startswith(("PC ", "VO "))])
    assert vo["caller_counts_checked"] and vo["total"] == 34 and not vo["tied_us"]
    markers = vo["events"][20:26]
    assert [(e["site"], e["value"]) for e in markers] == [
        ("pm_worker", 0), ("vo_cancel", 1), ("vo_get", 0), ("vo_pending", 0),
        ("pc_a", 0), ("vo_worker_ret", 0)]
    worker_tid = markers[0]["tid"]
    assert worker_tid > 0 and [e["tid"] for e in markers] == [worker_tid, 0] + [worker_tid] * 4
    assert [e["cpu"] for e in markers] == [0, 1, 0, 0, 0, 0]
    assert [e["us"] - markers[0]["us"] for e in markers] == [0, 403, 4149, 4153, 4156, 4176]
    panel = [r for r in rows if r.startswith("PH ")]
    assert len(panel) == 42 and panel[0] == "PH on=1 pre=9 post=47 lost=0/15"
    begin, end = markers[0]["us"], markers[2]["us"]
    assert panel[-2:] == [f"PH 39 us={begin} cpu=0 tid={worker_tid} pm_worker 0",
                          f"PH 40 us={end - 134} cpu=0 tid={worker_tid} pm_begin 0"]
    # Independent overlaps cannot supply a missing worker event.
    suspend = [r for r in rows if r.startswith("SD ")]
    assert len(suspend) == 5
    match = re.fullmatch(r"SD 2/5 tid=([1-9]\d*) us=(\d+)-(\d+) disables=1 "
                         r"seen=3f3f zero=3f3f done=0 other=0 result=1", suspend[1])
    task, left, right = map(int, match.groups())
    assert left == begin - 106 and right == begin + 1388
    queued = vo["events"][19]
    assert queued["site"] == "vo_queue" and queued["value"] == 1
    caller = queued["tid"]
    assert caller > 0 and len({task, worker_tid, caller}) == 3
    lane = [r for r in rows if r.startswith("LP ")]
    assert lane[:3] == [f"LP {i}/11 us={begin+delta} cpu=5 tid={caller} {site} 0"
                       for i, (delta, site) in enumerate(((179, "enter"), (185, "sample"),
                                                          (190, "entered")), 1)]
    assert f"FS 746 us={begin+211} cpu=5 tid={caller} be=0 tail 0" in rows
    print("v123 both copies: cancellation at +403 us, worker get 4149 us, conflict time unknown")


if __name__ == "__main__":
    if not __debug__ or len(sys.argv) > 2:
        sys.exit("Run without -O: test-stock-worker-conflict.py [PRIVATE_WORK_DIR]")
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / "worker"
        subprocess.run([*shlex.split(os.environ.get("CC", "cc")), "-Wall", "-Wextra",
                        "-Werror", "-DFRAME_REPLAY", "-DFRAME_DETAIL", "-DFRAME_RESUME_ENTRY",
                        "-DCLOCK114_SYNTHETIC", root / "stock-composer-frame.c", "-o", exe], check=True)
        synthetic(exe)
    if len(sys.argv) > 1:
        saved(Path(sys.argv[1]))
