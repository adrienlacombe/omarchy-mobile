#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Project parent PM transitions without changing worker attribution."""
import os
from pathlib import Path
import re
import runpy
import shlex
import subprocess
import tempfile

root = Path(__file__).resolve().parent
suite = runpy.run_path(str(root / "test-stock-parent-suspend.py"))
base, sweep, te = (suite[k] for k in ("base", "sweep", "te"))
status, dc, be, entry, ret = (base[k] for k in ("status", "dc", "be", "entry", "ret"))
decode = runpy.run_path(str(root / "decode-stock-parent-window.py"))["decode"]


def trace(extra=(), inside=()):
    rpm = [entry(be), entry(dc, 0), ret(dc, 1), status(be, "RESUMING"),
           status(be, "ACTIVE"), ret(be)]
    worker = [base["start"], *inside, *((123, data) for _, data in rpm),
              base["end"], te("vo_pending", 1, tid=123)]
    disable = [te(k, v, tid=0) for k, v in (
        ("vo_cancel", 0), ("vo_enabled", 1), ("vo_temp", 1),
        ("pc_b", 0), ("pc_c", 0), ("vo_final_ret", 0))]
    layers = [te("sd_layer", i, 0, 0) for i in sweep["ids"]]
    return sweep["frame"]["idle_trace"]([
        *sweep["prefix"], *base["queued"], status(dc, "RESUMING"), status(dc, "ACTIVE"),
        *worker, *disable, *extra, status(dc, "SUSPENDING"),
        te("sd_begin"), *layers, te("sd_result", 1), *sweep["tail"],
        status(dc, "SUSPENDED")])


def exercise(exe):
    def run(text):
        p = subprocess.run([exe], input=text, capture_output=True, text=True,
                           timeout=15, check=True)
        assert not p.stderr and "joined=1" in p.stdout
        return [r for r in p.stdout.splitlines() if r.startswith(("VO ", "WR ", "SD ", "WM "))]

    rows = run(trace())
    result = decode(rows)
    assert result["supplier_path"] == "unavailable"
    assert re.findall("[RAPD]", rows[-1]) == list("RAPD")
    assert result["final_to_sweep_us"] == 2
    assert [s["from_sweep_us"] for s in result["parent_statuses"]][-2:] == [-1, 18]
    extra = [status(dc, k) for k in ("SUSPENDING", "SUSPENDED", "RESUMING", "ACTIVE")] * 4
    full = run(trace(extra))
    assert len(decode(full)["parent_statuses"]) == 20
    assert len("grizzly-composer-exec: " + full[-1]) <= 232
    text = trace()
    first, second = re.findall(r"(51\.[0-9]+): rpm_status: f600000.dc9x00 status=RPM_(?:RESUMING|ACTIVE)", text)
    for damaged in (text.replace(second, first), trace(extra + [status(dc, "ACTIVE")]),
                    trace().replace("status=RPM_SUSPENDING", "status=RPM_UNKNOWN")):
        bad = run(damaged)
        assert bad[-1] == "WM unavailable" and rows[-3] == bad[-3]
    assert run(trace([status(be, "SUSPENDED")]))[-1].startswith("WM n=4 ")
    conflict = run(trace(inside=[(321, status(dc, "SUSPENDED")[1])]))
    assert any("reason=rpm-task" in r for r in conflict)
    assert not any(r.startswith("WM ") for r in conflict)
    assert not any(r.startswith("WM ") for r in run(suite["trace"]()))


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / "parent"
        subprocess.run([*shlex.split(os.environ.get("CC", "cc")), "-Wall", "-Wextra",
                        "-Werror", "-DFRAME_REPLAY", "-DFRAME_DETAIL", "-DFRAME_RESUME_ENTRY",
                        "-DCLOCK114_SYNTHETIC", root / "stock-composer-frame.c", "-o", exe], check=True)
        exercise(exe)
    print("parent status capture, capacity, malformed rows and conflict isolation passed")
