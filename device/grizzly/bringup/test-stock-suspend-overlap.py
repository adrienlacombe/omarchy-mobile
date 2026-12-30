#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Project v128 marker order into the host ownership model, without a supplier join."""
import os
from pathlib import Path
import re
import runpy
import shlex
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parent
parent = runpy.run_path(str(root / "test-stock-parent-suspend.py"))
worker = parent["worker"]
sites = "vo_dup pm_active pm_queue vo_queue pm_worker vo_cancel vo_get vo_pending pc_a vo_worker_ret".split()
offsets = [-320, -317, -313, -301, 0, 187, 3024, 3029, 3036, 3061]


def project(rows, task, index, total):
    assert not any(r.startswith("WM ") for r in rows)
    vo = worker["vo"]["with_callers"]([r for r in rows if r.startswith(("PC ", "VO "))])
    assert vo["caller_counts_checked"] and not vo["tied_us"]
    block = [r for r in rows if r.startswith(("VO ", "WR ", "WC ", "SD ", "WS "))]
    parent["suite"]["rejected"]([r for r in block if r.startswith(("VO ", "WR "))])
    d = worker["sweep"](block)
    assert d["causal_link"] == d["drop"] == d["ownership"] == d["vote"] == "unproven"
    assert d["supplier_path"] == d["pairing"] == "unavailable"
    assert d["sweep"] == dict(index=index, total=total, gap_us=13, task=task)
    begin = d["begin_us"]
    assert d["conflict"] == dict(us=begin+1443, cpu=1, task="other", role="D", op="D", prior=2)
    sd = [worker["SD"].fullmatch(r) for r in rows if r.startswith("SD ")][index-1]
    assert sd.group(7, 8, 9, 10, 11) == ("3f3f", "3f3f", "0", "0", "1")
    events = vo["events"]
    i, = [j for j, e in enumerate(events) if e["site"] == "pm_worker"]
    seq = events[i-4:i+6]
    assert [e["site"] for e in seq] == sites
    assert [e["us"] - begin for e in seq] == offsets
    assert [e["value"] for e in seq] == [0, 0, 0, 1, 0, 1, 0, 0, 0, 0]
    assert [e["cpu"] for e in seq] == [1]*4 + [0, 1, 0, 0, 0, 0]
    assert seq[0]["tid"] and [e["tid"] for e in seq] == (
        [seq[0]["tid"]]*4 + [d["tid"], 0] + [d["tid"]]*4)
    if total == 5:
        assert len(events) == 34 and i == 20
        assert [(e["site"], e["value"]) for e in events[i+6:]] == [
            ("vo_dup", 0), ("pm_active", 1), ("vo_cancel", 0), ("vo_enabled", 1),
            ("vo_temp", 1), ("pc_b", 0), ("pc_c", 0), ("vo_final_ret", 0)]
    # Only the ordered branch markers cross into the model. The same/different
    # observation never enters a ticket, put disposition or supplier lookup.
    order = [(e["us"], code) for e, code in zip(seq[4:], "WCGNUR", strict=True)]
    order.extend([(int(sd[4]), "B"), (int(sd[5]), "E"),
                  (d["conflict"]["us"], "P" if task == "same" else "D")])
    assert [t-begin for t, _ in sorted(order)] == [-125, 0, 187, 1430, 1443, 3024, 3029, 3036, 3061]
    return "".join(code for _, code in sorted(order))


def saved(work):
    trial = work / "grizzly-v128-trial"
    a, b = [(trial / f).read_bytes() for f in ("ramoops.local", "latest.local")]
    tag = (work / "grizzly-v128-worker/tag").read_bytes().strip()
    assert re.fullmatch(rb"[0-9a-f]{32}", tag)
    assert a.count(b"grizzly-retain: boot ") == 1
    assert re.search(rb"grizzly-retain: boot " + tag + rb" [0-9a-f]{32}$", a, re.M)
    assert len(a) >= 65536 and b.count(a[-65536:]) == 1
    direct, copy = [re.findall(r"grizzly-composer-exec: (.*)", s.decode(errors="replace"))
                    for s in (a, b)]
    assert copy and direct[-len(copy):] == copy
    for rows in direct, copy:
        assert rows.count("Binder profile intact") == 1
        assert sum(r.startswith("frame end ") and " joined=1 " in r for r in rows) == 1
        assert project(rows, "same", 2, 5) == "BWCEPGNUR"
    return project(direct, "same", 2, 5)


def refuse_changes(rows, task):
    for old, new in (("gap_us=13", "gap_us=12"), ("task=other", "task=idle"),
                     ("vo_cancel 1", "vo_cancel 0"), ("vo_pending 0", "vo_pending 1"),
                     ("vo_worker_ret 0", "vo_worker_ret 1"), ("prior=2", "prior=3"),
                     ("reason=rpm-task", "reason=parent-active"), ("pc_a 0", "pc_b 0")):
        bad = [row.replace(old, new) for row in rows]
        assert bad != rows
        try:
            project(bad, task, 1, 1)
        except (ValueError, AssertionError):
            continue
        raise AssertionError(f"accepted changed marker {old}")


def exercise(frame, model):
    for task, foreign in (("same", 127), ("different", 128)):
        projections = []
        for active in (False, True):
            for source in (None, foreign):
                text = parent["trace"](active, True, source, v128=True)
                p = subprocess.run([frame], input=text, capture_output=True, text=True,
                                   timeout=15, check=True)
                assert not p.stderr and "joined=1" in p.stdout
                rows = p.stdout.splitlines()
                if source is None:
                    d = worker["decode"]([r for r in rows if r.startswith(("VO ", "WR "))])
                    assert d["supplier_path"] == ("already_active" if active else "resume")
                    continue
                refuse_changes(rows, task)
                projections.append([r for r in rows if r.startswith(("VO ", "WR ", "WC ", "SD ", "WS "))])
                subprocess.run([model, project(rows, task, 1, 1)], timeout=15, check=True)
        assert projections[0] == projections[1]
    print("Both supplier paths indistinguishable per task comparison, 16 model schedules passed")


if __name__ == "__main__":
    if not __debug__ or len(sys.argv) > 2:
        sys.exit("Run without -O: test-stock-suspend-overlap.py [PRIVATE_WORK_DIR]")
    with tempfile.TemporaryDirectory() as tmp:
        frame, model = (Path(tmp) / s for s in ("frame", "model"))
        cc = [*shlex.split(os.environ.get("CC", "cc")), "-Wall", "-Wextra", "-Werror"]
        subprocess.run([*cc, "-DFRAME_REPLAY", "-DFRAME_DETAIL", "-DFRAME_RESUME_ENTRY",
                        "-DCLOCK114_SYNTHETIC", root / "stock-composer-frame.c", "-o", frame], check=True)
        subprocess.run([*cc, "-std=c11", root / "test-dc9x00-suspend-overlap.c", "-o", model], check=True)
        exercise(frame, model)
        if len(sys.argv) == 2:
            subprocess.run([model, saved(Path(sys.argv[1]))], check=True, timeout=15)
            print("Both saved v128 projections matched, four ownership schedules passed")
