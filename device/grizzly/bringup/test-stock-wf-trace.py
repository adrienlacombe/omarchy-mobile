#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Replay multiple PM conflicts without accepting the rejected worker get."""
import os
from pathlib import Path
import runpy
import shlex
import subprocess
import tempfile

root = Path(__file__).resolve().parent
prior = runpy.run_path(str(root / "test-stock-wx-foreign.py"))
worker = prior["worker"]
dc = "f600000.dc9x00"


def sample(data, tid=127):
    return f"worker-{tid} ( 101) [001] d.... 55.989135: {data}"


def ret(op="idle", role=dc, value=0, tid=127):
    return sample(f"rpm_return_int: rpm_{op}+0x4/0x80:{role} ret={value}", tid)


def fixture(*rows, idle=False):
    return prior["fixture"](True, 5, rows, idle=idle)


def exercise(exe):
    def run(text, events=None, *, rejection=None, count=2, failed=False):
        result = subprocess.run([exe], input=text, capture_output=True, text=True, timeout=60)
        rows = result.stdout.splitlines()
        wf = [r for r in rows if r.startswith("WF ")]
        if failed:
            assert result.returncode and "frame unavailable" in result.stderr and not wf
            return
        assert not result.returncode and not result.stderr and "joined=1" in result.stdout, result.stderr
        if events is None and rejection is None:
            assert not wf
            return
        detail = f"events={events}" if events else f"unavailable reason={rejection}"
        assert wf == [f"WF {detail} end"], (wf, detail)
        assert len(wf[0]) <= 134
        wx = f"WX unavailable reason=foreign foreign={count} end"
        assert rows[rows.index(wf[0])-1] == wx
        block = [r for r in rows if r.startswith(("VO ", "WR ", "WC ", "SD ", "WS ", "WX ", "WF "))]
        report = worker["foreign"](block)
        assert {k: v for k, v in report.items() if k != "wf"} == worker["overlap"](block[:-1])
        assert report["reason"] == "rpm-task" and report["supplier_path"] == "unavailable"
        assert all(report[k] == "unproven" for k in ("ownership", "vote", "drop", "causal_link"))
        return block[:-1]

    # Revisit the indistinguishable histories. Skipped local returns and a
    # later task change now have their own evidence while WX still refuses.
    names = [*(f"genpd:{i}:{dc}" for i in (1, 2, 3)), "f190000.disp_smmu", f"genpd:0:{dc}"]
    extra = [ret(op, name) for name in names for op in ("idle", "suspend")] + [ret("suspend")]
    sequence = "FDD.2" + "".join(f"F{role}I02F{role}S02" for role in "123M0") + "FDS02"
    baseline = run(fixture(*extra), sequence, count=12)
    assert prior["projection"](worker["overlap"](baseline)) == prior["expected"]
    assert run(fixture(*extra, idle=True), sequence + "LDI-e", count=12) == baseline
    assert run(fixture(ret(role="f7d8000.dsi2host", tid=128), *extra[1:]),
               sequence.replace("F1I02", "OHI02"), count=12) == baseline
    assert run(fixture(*extra[:-1], ret(value="?")), rejection="format", count=12) == baseline
    for active, groups in ((False, 3), (False, 4), (True, 3), (True, 4)):
        assert run(prior["fixture"](active, groups, extra), sequence, count=12) == baseline

    # No task IDs or raw results escape. All roles, operations and return
    # classes are exercised, including an interleaved local skip.
    phy = "f7c0000.dw_mipi_cdphy"
    run(fixture(sample(f"rpm_resume: {phy} flags-4 cnt-1 dep-0 auto-1 p-0 irq-0 child-0"),
                sample(f"rpm_status: {phy} status=RPM_RESUMING"),
                ret("suspend", tid=123, value=-11),
                sample(f"rpm_status: {phy} status=RPM_ACTIVE"),
                ret("resume", phy, 1, 128), ret("idle", dc + ":dpu_be@80000", 17),
                sample(f"rpm_status: {phy} status=RPM_SUSPENDING")),
        "FDD.2FYE.2FYR.2LDS-2FYA.2OYX12FBI+2FYP.2", count=7)

    local = ret("idle", tid=123)
    # A local skip can precede WC. Compare subsequent IDs against WC,
    # even when the first event in WF is a worker return.
    lines = fixture(local, ret()).splitlines()
    i, = [j for j, r in enumerate(lines) if "55.987971:" in r]
    lines[i], lines[i+1] = (lines[i+1].replace("987972", "987971"),
                            lines[i].replace("987971", "987972"))
    run("\n".join(lines) + "\n", "LDI02FDD.2FDI02")
    maximum = [ret()] * 15 + [local] * 8
    run(fixture(*maximum), "FDD.2" + "FDI02" * 15 + "LDI02" * 8, count=16)
    run(fixture(*maximum, ret()), rejection="limit", count=17)
    run(fixture(*maximum, local), rejection="limit", count=16)
    run(fixture(*([local] * 9), ret()), rejection="limit")
    run(fixture(*([ret()] * 16)), rejection="limit", count=17)
    run(fixture(ret(tid="0127")), rejection="task")
    run(fixture(ret(tid=0)), rejection="task")
    run(fixture(ret(), ret(tid="0123")), rejection="task")
    run(fixture(ret(), ret(tid=123, value="?")), rejection="format")

    # A repeated worker rejection must never obscure ordering or corruption.
    text = fixture(ret())

    def change(old, new):
        assert text.count(old) == 1
        return text.replace(old, new)

    for left, right in (("987691", "987692"), ("987971", "987972"), ("987972", "987973"),
                        ("987982", "987983"), ("987988", "987989"), ("987989", "988146")):
        run(change(f"55.{left}:", f"55.{right}:"), rejection="order")
    run(change("55.987983: <stack trace>\n", "55.987983: <stack trace>\n => rpm_resume+0x1/0x1\n"),
        rejection="damage")
    run(fixture(ret(), sample("gte_pm_get: (probe)", 115),
                sample("gte_pm_got: (probe) a=0x0", 115)), rejection="damage")
    run(fixture())
    run(fixture(idle=True))
    run(change("55.988146: gte_vo_get: (probe) a=0x0", "55.988146: gte_vo_get: (probe) a=0x1"))
    run(change("55.987971: rpm_status:", "55.987971: rpm_unknown:"))
    run(text.rstrip("\n"), failed=True)
    run(text.replace("overrun: 0", "overrun: 1", 1), failed=True)
    run(change("55.987983: <stack trace>", "55.987983: LOST EVENTS"), failed=True)
    print("WF conflict classes, skipped returns, limits, order, integrity and worker veto passed")


if __name__ == "__main__":
    if not __debug__:
        raise SystemExit("Run without -O")
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / "wf"
        subprocess.run([*shlex.split(os.environ.get("CC", "cc")), "-Wall", "-Wextra", "-Werror",
                        "-DFRAME_REPLAY", "-DFRAME_DETAIL", "-DFRAME_RESUME_ENTRY",
                        "-DCLOCK114_SYNTHETIC", root / "stock-composer-frame.c", "-o", exe], check=True)
        exercise(exe)
