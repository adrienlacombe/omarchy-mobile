#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Replay three synthetic nested resumes through the actual collector and decoder."""
from pathlib import Path
import runpy
import subprocess
import tempfile

root = Path(__file__).resolve().parent
s = runpy.run_path(str(root / "test-stock-on-trace.py"))
decoder = runpy.run_path(str(root / "decode-stock-supplier.py"))
frame, sites, vote = (s[k] for k in ("frame", "sites", "vote"))
te = frame["te"]
dc = "f600000.dc9x00"
be = dc + ":dpu_be@80000"
supplier = "genpd:0:" + dc
peer = "genpd:1:" + dc


def entry(name, flags=4):
    return 115, f"rpm_resume: {name} flags-{flags} cnt-1  dep-0  auto-1 p-0 irq-0 child-0"


def status(name, state):
    return 115, f"rpm_status: {name} status=RPM_{state}"


def ret(name, rc=0, site="rpm_resume"):
    return 115, f"rpm_return_int: {site}+0x184/0x7e0:{name} ret={rc}"


def events(extra=()):
    core = ["genpd_power_on", "genpd_runtime_resume", "rpm_resume+0x1e8/0x7e0",
            "rpm_resume+0x728/0x7e0", "rpm_resume+0x328/0x7e0",
            "__pm_runtime_resume", "dc_be_power_get"]
    begin = [entry(be), entry(dc, 0), status(dc, "RESUMING"), entry(peer),
             ret(peer, 1), entry(supplier), status(supplier, "RESUMING")]
    after = [status(supplier, "ACTIVE"), ret(supplier, 0, "rpm_idle"), ret(supplier)]
    end = [status(dc, "ACTIVE"), ret(dc), status(be, "RESUMING"), status(be, "ACTIVE"), ret(be)]
    reset = (sites[:3] + begin + vote(1, core + ["vs_dc_sw_reset", "vs_drm_postclose"]) +
             after + sites[3:5] + end + sites[5:])
    off = vote(0, ["pm_runtime_work"])
    enable = ([te("pm_vote", 0), te("pm_get")] + list(extra) + begin +
              vote(1, core + ["vs_crtc_atomic_enable", "drm_atomic_commit"]) +
              after + [te("pm_begin"), te("pm_iso"), te("pm_end", 0)] + end +
              [te("pm_got", 0), te("on"), te("on_end")])
    return s["prefix"] + reset + off + enable + s["power"] + off + reset + off


def replay(exe, extra=()):
    text = frame["trace"](events(extra))
    text = "".join(line.replace("[002]", "[000]") if "rpm_return_int:" in line else line
                   for line in text.splitlines(keepends=True))
    out = subprocess.run([exe], input=text, capture_output=True, text=True, check=True).stdout
    assert "private_name" not in out and dc not in out and "rpm_resume" not in out
    return [line for line in out.splitlines()
            if line.startswith(("RP ", "OP ", "PH ", "PV ", "DX ", "LP ", "RM "))]


def exercise(exe):
    rows = replay(exe)
    result = decoder["decode"](rows + ["ST pre=31 post=31 stable=31"])
    assert result["named_chain_confirmed"]
    assert [r["supplier"] for r in result["named_resumes"]] == [supplier] * 3
    assert not decoder["decode"](rows)["named_chain_confirmed"]
    for bad in ([entry("private_name")], [(117, entry(be)[1])],
                [(115, entry(dc)[1] + " bad")], [entry(be)] * 513):
        degraded = replay(exe, bad)
        assert [x for x in degraded if x.startswith("RM ")] == ["RM unavailable"]
        assert any(x.startswith("OP ") for x in degraded)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / "detail"
        subprocess.run(["cc", "-Wall", "-Wextra", "-Werror", "-DFRAME_REPLAY", "-DFRAME_DETAIL",
                        str(root / "stock-composer-frame.c"), "-o", exe], check=True)
        exercise(exe)
    print("Three nested resumes, migration, competing tasks, malformed and excess records passed")
