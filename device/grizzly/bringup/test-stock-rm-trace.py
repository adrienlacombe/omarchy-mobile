#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Replay rejected runtime PM brackets separately from worker failures."""
import os
from pathlib import Path
import runpy
import shlex
import subprocess
import tempfile

root = Path(__file__).resolve().parent
worker = runpy.run_path(str(root / "test-stock-worker-trace.py"))
diagnostic = runpy.run_path(str(root / "decode-stock-rm.py"))["diagnostic"]
s = worker["s"]
entry, status, ret, dc, be, te = (s[k] for k in ("entry", "status", "ret", "dc", "be", "te"))


def exercise(exe):
    def run(items, idle=True, malformed_tid=False):
        text = s["frame"]["trace"](items)
        if idle:
            text = text.replace("worker-0 ( 0) [002]", s["frame"]["IDLE_PREFIX"] + " [003]")
        if malformed_tid:
            assert text.count("worker-117 ( 101)") == 1
            text = text.replace("worker-117 ( 101)", "worker-0117 ( 101)")
        p = subprocess.run([exe], input=text, capture_output=True, text=True, timeout=15, check=True)
        assert not p.stderr and "joined=1" in p.stdout
        assert all(x not in p.stdout for x in ("private_name", "rpm_resume", "genpd:", "+0x", "/0x"))
        return p.stdout.splitlines()

    def reject(items, reason, task, event, get=2, kind="E", rows=2, samples=14, **kwargs):
        out = run(items, **kwargs)
        expected = (f"RD reason={reason} get={get} kind={kind} rows={rows} samples={samples} "
                    f"task={task} event={event} end")
        pair = [x for x in out if x.startswith(("RM ", "RD "))]
        assert pair == ["RM unavailable", expected], pair
        assert out[out.index("RM unavailable") + 1] == expected
        assert diagnostic(pair) == dict(reason=reason, get=get, kind=kind, rows=rows,
                                        samples=samples, task=task, event=event,
                                        supplier_path="unavailable", ownership="unproven")
        assert "GT unavailable" in out and "RS unavailable" in out
        assert not any(x.startswith(("WC ", "WS ")) for x in out)

    for extra in ([], [ret(dc, 0, "rpm_idle"), ret(dc, 0, "rpm_suspend")]):
        out = run(s["events"](extra))
        assert not any(x.startswith("RD ") for x in out)
        assert sum(x.startswith("RM ") for x in out) == 6 and "RM unavailable" not in out
        assert sum(x.startswith("GT ") for x in out) == 3

    suspended = status(dc, "SUSPENDED")
    foreign = (117, suspended[1])
    bad = entry("private_name")
    reject(s["events"]([foreign, bad]), "task", "other", "DD")
    reject(s["events"]([bad, foreign]), "format", "same", "??")
    reject(s["events"]([suspended]), "format", "same", "DD")
    reject(s["events"]([(117, bad[1])]), "task", "other", "??")
    reject(s["events"]([foreign]), "task", "unknown", "DD", malformed_tid=True)
    for site, op in (("rpm_idle", "DI"), ("rpm_suspend", "DS")):
        data = ret(dc, 0, site)[1]
        reject(s["events"]([(0, data)]), "task", "idle", op)
        reject(s["events"]([(0, data)]), "task", "unknown", op, idle=False)
        reject(s["events"]([(117, data)]), "task", "other", op)

    # The first reset opens before any selected samples. The last reset
    # follows two 14-sample windows packed continuously into eight-wide rows.
    events = s["events"]()
    starts = [i for i, item in enumerate(events) if item == entry(be)]
    assert len(starts) == 3
    for index, n in ((0, 0), (2, 28)):
        i = starts[index]
        reject(events[:i] + [foreign] + events[i:], "task", "other", "DD",
               get=index + 1, kind="R", rows=(n + 7) // 8, samples=n)
    # 42 normal samples plus 470 fit exactly. The next one must veto RM.
    full = run(s["events"]([entry(be)] * 470))
    assert sum(x.startswith("RM ") for x in full) == 64
    assert not any(x.startswith("RD ") for x in full)
    reject(s["events"]([entry(be)] * 471), "limit", "same", "BX",
           get=3, kind="R", rows=64, samples=512)
    # Force saturation inside the enable instead of the final reset.
    reject(s["events"]([entry(be)] * 499), "limit", "same", "BE", rows=64, samples=512)

    # Boundary faults stay separate, including an orphan before any get.
    i = events.index(te("pm_get"))
    j = events.index(te("pm_got", 0))
    k = events.index(te("rp_sync"))
    reject(events[:i] + [te("pm_get", tid=0)] + events[i+1:], "start-task", "idle", "??")
    reject(events[:i] + events[i+1:], "orphan", "unknown", "??", get=1, kind="R")
    reject(events[:j] + [te("pm_got", 0, tid=117)] + events[j+1:],
           "end-task", "other", "??", rows=4, samples=28)
    reject(events[:j] + events[j+1:], "nested", "same", "??", rows=4, samples=28)
    reject(events[:k] + [te("pm_got", 0)] + events[k:],
           "orphan", "unknown", "??", get=0, kind="-", rows=0, samples=0)
    reject(events[:k+1] + [te("pm_got", 0)] + events[k+1:],
           "end-kind", "same", "??", get=1, kind="R", rows=0, samples=0)
    reject(events + [te("pm_get")], "open", "unknown", "??", get=4, rows=6, samples=42)
    no_pm = [item for item in events if not item[1].startswith("rpm_")]
    reject(no_pm + [entry(be)], "empty", "unknown", "??", get=3, kind="R", rows=0, samples=0)
    assert not any(x.startswith(("RD ", "RM ")) for x in run(no_pm))

    items = worker["fixture"]()
    out = run(worker["prefix"] + worker["queued"] + items[:2] + [foreign] + items[2:])
    assert any(x.startswith("WR unavailable reason=rpm-task ") for x in out)
    assert any(x.startswith("WC ") for x in out)
    assert not any(x.startswith("RD ") for x in out)
    assert "RM unavailable" not in out and "GT unavailable" not in out and "RS unavailable" not in out


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / "rm"
        subprocess.run([*shlex.split(os.environ.get("CC", "cc")), "-Wall", "-Wextra",
                        "-Werror", "-DFRAME_REPLAY", "-DFRAME_DETAIL", "-DFRAME_RESUME_ENTRY",
                        "-DCLOCK114_SYNTHETIC", root / "stock-composer-frame.c", "-o", exe], check=True)
        exercise(exe)
    print("Runtime PM first rejection, task classes, capacity and worker isolation passed")
