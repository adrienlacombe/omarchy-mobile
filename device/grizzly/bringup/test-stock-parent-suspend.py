#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Replay v124 parent suspension without assigning a conflict to the sweep."""
import os
from pathlib import Path
import re
import runpy
import shlex
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parent
suite = runpy.run_path(str(root / "test-stock-worker-conflict.py"))
base, worker, te = (suite[k] for k in ("base", "worker", "te"))
sweep = runpy.run_path(str(root / "test-stock-suspend.py"))
start = 55987691


def trace(active=False, cancel=True, foreign=127, *, v128=False):
    begin, cancelled, finished, suspended, returns = (
        (-125, 187, 1430, 1443, (3024, 3029, 3036, 3061)) if v128 else
        (-235, 353, 634, 644, (2373, 2377, 2380, 2390)))
    # Synthetic layout of otherwise unobserved PM events. Only marker
    # times, WC fields and the number of selected samples are constrained.
    items = suite["fixture"](active)
    layers = [te("sd_layer", i, 0, 0) for i in sweep["ids"]]
    finish = layers + [te("sd_result", 1), *sweep["tail"]]
    timed = [(begin, te("sd_begin", tid=127)), (0, items[0]), (1, items[1]), (2, items[2])]
    if cancel:
        timed.append((cancelled, te("vo_cancel", 1, tid=0)))
    timed.extend((finished + 1 - len(finish) + i, (127, data)) for i, (_, data) in enumerate(finish))
    if foreign is not None:
        timed.append((suspended, (foreign, suite["status"](suite["dc"], "SUSPENDED")[1])))
    end = items.index(base["end"])
    timed.extend(enumerate(items[3:end], suspended + 1))
    timed.extend(zip(returns, items[end:], strict=True))
    prefix = base["prefix"] + base["queued"]
    text = sweep["frame"]["idle_trace"](prefix + [row for _, row in timed])

    def adjust(m):
        i = int(m[1]) - len(prefix)
        if v128 and -4 <= i < 0:
            offset = (-320, -317, -313, -301)[i]
        elif i < 0:
            return m[0]
        else:
            offset = timed[i][0]
        cpu = 1 if 0 <= offset <= 2 else 0
        if v128:
            cpu = int(i < 0 or offset in (cancelled, suspended))
        return f"[{cpu:03d}] d.... 55.{start - 55000000 + offset:06d}:"

    return re.sub(r"\[002\] d\.\.\.\. 51\.(\d{6}):", adjust, text)


def verify(rows, cancel):
    # Compare only the v124 projection, excluding any newer diagnostics.
    block = [r for r in rows if r.startswith(("VO ", "WR ", "WC "))]
    suite["rejected"](block[:-1])
    d = worker["conflict"](block)
    assert d["begin_us"] == start and d["end_us"] == start + 2373 and d["pending"] == 0
    assert d["conflict"] == dict(us=start + 644, cpu=0, task="other", role="D", op="D", prior=2)
    assert d["causal_link"] == "unproven" and d["supplier_path"] == "unavailable"
    assert [(e["site"], e["tid"], e["cpu"], e["us"] - start, e["value"])
            for e in d["disable_observations"]] == ([("vo_cancel", 0, 0, 353, 1)] if cancel else [])
    sd = [r for r in rows if r.startswith("SD ")]
    hits = [re.fullmatch(rf"SD \d+/\d+ tid=([1-9]\d*) us={start-235}-{start+634} "
                         r"disables=\d+ seen=3f3f zero=3f3f done=0 other=0 result=1", r) for r in sd]
    tid, = [int(hit[1]) for hit in hits if hit]
    assert tid != d["tid"]
    return tuple(block + sd)


def exercise(exe):
    def run(active, cancel, foreign):
        p = subprocess.run([exe], input=trace(active, cancel, foreign), text=True, timeout=15,
                           capture_output=True, check=True)
        assert not p.stderr and "joined=1" in p.stdout
        return p.stdout.splitlines()

    for cancel in (False, True):
        projections = set()
        for active in (False, True):
            control = run(active, cancel, None)
            assert not any(r.startswith("WC ") for r in control)
            ok = worker["decode"]([r for r in control if r.startswith(("VO ", "WR "))])
            assert ok["supplier_path"] == ("already_active" if active else "resume")
            for foreign in (127, 128):
                projections.add(verify(run(active, cancel, foreign), cancel))
        assert len(projections) == 1
    print("Same and different sweep tasks give identical v124 evidence with either supplier path per cancellation case")


def saved(work):
    trial = work / "grizzly-v124-trial"
    tag = (work / "grizzly-v124-worker" / "tag").read_bytes().strip()
    a, b = [(trial / f).read_bytes() for f in ("ramoops.local", "latest.local")]
    assert re.fullmatch(rb"[0-9a-f]{32}", tag)
    assert a.count(b"grizzly-retain: boot ") == a.count(b"grizzly-retain: boot " + tag + b" ") == 1
    assert len(a) >= 65536 and a[-65536:] in b
    direct, copy = [re.findall(r"grizzly-composer-exec: (.*)", s.decode(errors="replace")) for s in (a, b)]
    assert copy and direct[-len(copy):] == copy
    assert verify(direct, True) == verify(copy, True)
    for rows in (direct, copy):
        assert "Binder profile intact" in rows
        assert len([r for r in rows if r.startswith("frame end ") and " joined=1 " in r]) == 1
        vo = worker["vo"]["with_callers"]([r for r in rows if r.startswith(("PC ", "VO "))])
        assert vo["caller_counts_checked"] and vo["total"] == 34 and not vo["tied_us"]
        markers = vo["events"][20:26]
        assert [e["site"] for e in markers] == [
            "pm_worker", "vo_cancel", "vo_get", "vo_pending", "pc_a", "vo_worker_ret"]
        assert [e["us"] - start for e in markers] == [0, 353, 2373, 2377, 2380, 2390]
        tid = markers[0]["tid"]
        assert [e["tid"] for e in markers] == [tid, 0, tid, tid, tid, tid]
        assert [e["cpu"] for e in markers] == [1, 0, 0, 0, 0, 0]
        assert f"PH 40 us={start+2289} cpu=0 tid={tid} pm_begin 0" in rows
        paths = suite["resume"]["decode"]([r for r in rows if r.startswith(suite["resume"]["PREFIXES"])])
        assert [p["vote_observed"] for p in paths["supplier_entry_paths"]] == [True, True, False, True]
    print("Both v124 copies: parent suspended 10 us after sweep marker, 291 us after cancellation, task match unknown")


if __name__ == "__main__":
    if not __debug__ or len(sys.argv) > 2:
        sys.exit("Run without -O: test-stock-parent-suspend.py [PRIVATE_WORK_DIR]")
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / "suspend"
        subprocess.run([*shlex.split(os.environ.get("CC", "cc")), "-Wall", "-Wextra",
                        "-Werror", "-DFRAME_REPLAY", "-DFRAME_DETAIL", "-DFRAME_RESUME_ENTRY",
                        "-DCLOCK114_SYNTHETIC", root / "stock-composer-frame.c", "-o", exe], check=True)
        exercise(exe)
    if len(sys.argv) > 1:
        saved(Path(sys.argv[1]))
