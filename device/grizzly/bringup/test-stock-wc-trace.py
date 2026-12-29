#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Replay the first foreign runtime PM event through collector and decoder."""
from pathlib import Path
import os
import runpy
import shlex
import subprocess
import tempfile

root = Path(__file__).resolve().parent
suite = runpy.run_path(str(root / "test-stock-worker-conflict.py"))
base, worker, fixture, te, entry, status, ret, dc, be = (
    suite[k] for k in ("base", "worker", "fixture", "te", "entry", "status", "ret", "dc", "be"))
prefix = base["prefix"] + base["queued"]
cancel = te("vo_cancel", 1, tid=0)


def exercise(exe):
    def run(items, idle=True):
        trace = base["gets"]["trace"](prefix + items)
        if idle:
            trace = trace.replace("worker-0 ( 0) [002]", base["s"]["frame"]["IDLE_PREFIX"] + " [003]")
        p = subprocess.run([exe], input=trace, capture_output=True, text=True, timeout=15, check=True)
        assert not p.stderr and "joined=1" in p.stdout
        assert all(x not in p.stdout for x in ("private_name", "rpm_resume", "genpd:", "+0x", "/0x"))
        return [r for r in p.stdout.splitlines() if r.startswith(("VO ", "WR ", "WC "))]

    def check(items, i, task, role, op, prior):
        rows = run(items)
        assert rows[-2] == suite["refusal"], rows[-2:]
        suite["rejected"](rows[:-1])
        result = worker["conflict"](rows)
        assert result["conflict"] == dict(us=51000000 + len(prefix) + i,
                                          cpu=3 if task == "idle" else 2, task=task,
                                          role=role, op=op, prior=prior), result
        assert result["supplier_path"] == "unavailable" and result["causal_link"] == "unproven"
        return result

    later = (124, ret(dc)[1])
    for active in (False, True):
        items = fixture(active)
        for before in (True, False):
            idle = (0, ret(be, 0, "rpm_idle.cold")[1])
            middle = [idle, cancel] if before else [cancel, idle]
            result = check(items[:2] + middle + [later] + items[2:], 2 if before else 3,
                           "idle", "B", "I", 1)
            assert (result["conflict"]["us"] < result["disable_observations"][0]["us"]) == before
        # A concurrent suspend sweep spans the worker start. Keep its
        # own markers independent of the return on the foreign task.
        sweep = runpy.run_path(str(root / "test-stock-suspend.py"))
        first, *tail = [(127, data) for _, data in sweep["good"]]
        mixed = [first, items[0], cancel, *tail]
        assert worker["decode"](run(mixed + items[1:]))
        foreign = (127, ret(dc, 0, "rpm_suspend")[1])
        check(mixed + [foreign] + items[1:], len(mixed), "other", "D", "S", 0)
        at = items.index(base["end"])
        check(items[:at] + [later] + items[at:], at, "other", "D", "X", 28)
        assert worker["decode"](run([later] + items + [later]))
        for role, name in zip("BD0123HYM", [be, dc, base["supplier"], base["peer"],
                              "genpd:2:" + dc, "genpd:3:" + dc, "f7d8000.dsi2host",
                              "f7c0000.dw_mipi_cdphy", "f190000.disp_smmu"], strict=True):
            for op, event in (("E", entry(name)), ("R", status(name, "RESUMING")),
                              ("A", status(name, "ACTIVE")), ("X", ret(name)),
                              ("I", ret(name, -16, "rpm_idle")), ("S", ret(name, 0, "rpm_suspend")),
                              ("P", status(name, "SUSPENDING")), ("D", status(name, "SUSPENDED"))):
                foreign = [(124, event[1])]
                if role == "0" and op == "E":
                    foreign.append(base["stack"](base["sites"], tid=124))
                check(items[:1] + foreign + [later] + items[1:], 1, "other", role, op, 0)
        for _, malformed in (entry("private_name"), status(dc, "UNKNOWN"),
                             ret(dc, 0, "rpm_idle_bad"), (0, entry(be)[1] + " junk")):
            check(items[:1] + [(124, malformed), later] + items[1:], 1, "other", "?", "?", 0)
        # A bad zero prefix must not become idle or be replaced by a later match.
        bad = run(items[:1] + [(0, later[1]), later] + items[1:], idle=False)
        assert bad[-1] == suite["refusal"]
        bad = run(items[:1] + [(123, entry("private_name")[1]), later] + items[1:])
        assert worker["diagnostic"]([bad[-1]])["reason"] == "rpm-format"
        for state in ("SUSPENDING", "SUSPENDED"):
            bad = run(items[:1] + [(123, status(dc, state)[1])] + items[1:])
            assert worker["diagnostic"]([bad[-1]])["reason"] == "rpm-format"


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / "wc"
        subprocess.run([*shlex.split(os.environ.get("CC", "cc")), "-Wall", "-Wextra",
                        "-Werror", "-DFRAME_REPLAY", "-DFRAME_DETAIL", "-DFRAME_RESUME_ENTRY",
                        "-DCLOCK114_SYNTHETIC", root / "stock-composer-frame.c", "-o", exe], check=True)
        exercise(exe)
    print("First conflict, nine roles, eight operations, idle prefixes and rejection isolation passed")
