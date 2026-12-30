#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Observe DSI0 tokens only under the existing suspend veto, never as a supplier join."""
import os
from pathlib import Path
import re
import runpy
import shlex
import subprocess
import tempfile

root = Path(__file__).resolve().parent
parent = runpy.run_path(str(root / "test-stock-parent-suspend.py"))
trace, worker = parent["trace"], parent["worker"]


def splice(text, start, end, rows):
    """Replace ordinary records, keeping the ring counts and fine ordering intact."""
    lines = text.splitlines()
    a, = [i for i, line in enumerate(lines) if "55." in line and start in line]
    b, = [i for i, line in enumerate(lines) if i >= a and end in line]
    assert a <= b and all(not r.startswith(" => ") for r in lines[a:b] + rows)
    delta = len(rows) - (b - a)
    lines[a:b] = rows
    # Leave the first conflict timestamp and all VO and sweep times unchanged.
    offset = 989135
    first = next(i for i, line in enumerate(lines) if "55.989134:" in line)
    for i in range(first + 1, len(lines)):
        if "gte_vo_get:" in lines[i]:
            break
        if not lines[i].startswith(" => "):
            lines[i] = re.sub(r"55\.\d{6}:", f"55.{offset}:", lines[i])
            offset += 1
    h, = [i for i, line in enumerate(lines) if line.startswith("# entries-in-buffer/")]
    lines[h] = re.sub(r"\d+", lambda m: str(int(m[0]) + delta), lines[h])
    return "\n".join(lines) + "\n"


def exercise(exe):
    def run(text, expected=None, *, failed=False):
        result = subprocess.run([exe], input=text, capture_output=True, text=True, timeout=15)
        lines = result.stdout.splitlines()
        wx = [r for r in lines if r.startswith("WX ")]
        if failed:
            assert result.returncode and "frame unavailable" in result.stderr and not wx
            return
        assert not result.returncode and not result.stderr and "joined=1" in result.stdout, result.stderr
        if expected is None:
            assert not wx and not any(r.startswith("WS ") for r in lines)
            return
        assert wx == ["WX " + expected + " end"], (wx, expected)
        assert len(wx[0]) <= 64 and lines[lines.index(wx[0])-1].startswith("WS ")
        rows = [r for r in lines if r.startswith(("VO ", "WR ", "WC ", "SD ", "WS ", "WX "))]
        report = worker["overlap"](rows)
        assert report["reason"] == "rpm-task"
        assert report["supplier_path"] == report["pairing"] == "unavailable"
        assert all(report[k] == "unproven" for k in ("ownership", "vote", "drop", "causal_link"))
        return [r for r in lines if r.startswith(("VO ", "WR ", "WC ", "WS ", "RM ", "GT "))]

    for task in (127, 128):
        histories = []
        for active in (False, True):
            run(trace(active, True, None, v128=True))
            text = trace(active, True, task, v128=True)
            tokens = "E4X1" if active else "E4R0A0X0"
            histories.append(run(text, f"entry={22 if active else 20} roles=7f tokens={tokens}"))
            # A supplier-only path and a full five-role envelope like those in
            # independent gets. Neither role count is inferred from WR.n.
            first, target = "55.989136:", ": rpm_resume: genpd:0:"
            group = [r for r in text.splitlines() if "55." in r and "genpd:1:" in r]
            run(splice(text, first, target, []), f"entry=4 roles=01 tokens={tokens}")
            assert len(group) == 4
            siblings = [r.replace("genpd:1:f600000.dc9x00", name) for name in
                        ("f190000.disp_smmu", "genpd:1:f600000.dc9x00",
                         "genpd:2:f600000.dc9x00", "genpd:3:f600000.dc9x00")
                        for r in group]
            run(splice(text, first, target, siblings), f"entry=20 roles=4f tokens={tokens}")
            # DSI0 can also be the first supplier. Validate each role bit
            # when only one sibling follows its return.
            solo = splice(text, first, target, [])
            after = ": rpm_status: f600000.dc9x00 status=RPM_ACTIVE"
            for bit, name in enumerate(("genpd:1:f600000.dc9x00", "genpd:2:f600000.dc9x00",
                                        "genpd:3:f600000.dc9x00", "f7d8000.dsi2host",
                                        "f7c0000.dw_mipi_cdphy", "f190000.disp_smmu"), 1):
                sibling = [r.replace("genpd:1:f600000.dc9x00", name) for r in group]
                run(splice(solo, after, after, sibling),
                    f"entry=4 roles={1 | (1 << bit):02x} tokens={tokens}")
        assert histories[0] == histories[1]

    text = trace(v128=True)
    lines = text.splitlines()
    def change(site, old, new):
        row, = [r for r in lines if site in r]
        assert old in row
        return text.replace(row, row.replace(old, new))
    def refusal(reason, count=1):
        return f"unavailable reason={reason} foreign={count}"

    # Count every foreign event, even after the first veto. Saturation cannot wrap.
    status, = [r for r in lines if "55.989134:" in r]
    def extra(rows):
        return splice(text, "55.989135:", "55.989135:", rows)
    for count in (2, 254, 255, 256, 257):
        run(extra([status] * (count - 1)), refusal("foreign", min(count, 255)))
    local = status.replace("worker-127", "worker-123")
    run(extra([local.replace("RPM_SUSPENDED", "INVALID")]), refusal("damage"))
    for site in ("rpm_idle", "rpm_suspend"):
        run(extra([local.split("rpm_status:")[0] +
                   f"rpm_return_int: {site}+0x4/0x80:f600000.dc9x00 ret=0"]), refusal("damage"))
    # A bad frame preceding the valid stack still leaves three matched hops.
    bad = text.replace("55.989153: <stack trace>\n", "55.989153: <stack trace>\n => rpm_resume+0x1/0x1\n")
    assert bad != text
    run(bad, refusal("damage"))
    for site in ("55.987692:", "55.989152:", "55.989153:", "55.989156:"):
        run(change(site, "worker-123", "worker-0123"), refusal("task"))
    # A perfectly ordered foreign event after the parent started resuming
    # cannot describe the position being studied.
    swap = lines.copy()
    i = lines.index(status)
    swap[i] = lines[i+1].replace("989135", "989134")
    swap[i+1] = status.replace("989134", "989135")
    run("\n".join(swap) + "\n", refusal("order"))
    for old, new in (("989135", "989134"), ("989152", "989151"),
                     ("989153", "989152"), ("989156", "989155")):
        run(change(f"55.{old}:", old, new), refusal("order"))
    for site in ("55.989139:", "55.989156:", "55.989161:"):
        run(change(site, "ret=0", "ret=1"), refusal("shape"))
    run(splice(text, "55.989154:", "55.989155:", []), refusal("shape"))
    run(splice(text, first, target, group + group), refusal("shape"))
    run(splice(text, first, target, group * 10), refusal("damage"))

    # No evidence without a valid WS, or on an incomplete or lost trace.
    run(change("55.989134:", "worker-127", "worker-0127"))
    run(change("55.989134:", "SUSPENDED", "ACTIVE"))
    run(change("55.990715:", "a=0x0", "a=0x1"))
    run(text.rstrip("\n"), failed=True)
    run(text.replace("overrun: 0", "overrun: 1", 1), failed=True)
    run(text.replace("55.989153: <stack trace>", "55.989153: LOST EVENTS"), failed=True)
    print("WX supplier masks, strict veto, task and order, secondary damage, clipping and saturation passed")


if __name__ == "__main__":
    if not __debug__:
        raise SystemExit("Run without -O")
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / "wx"
        subprocess.run([*shlex.split(os.environ.get("CC", "cc")), "-Wall", "-Wextra",
                        "-Werror", "-DFRAME_REPLAY", "-DFRAME_DETAIL", "-DFRAME_RESUME_ENTRY",
                        "-DCLOCK114_SYNTHETIC", root / "stock-composer-frame.c", "-o", exe], check=True)
        exercise(exe)
        # Without a raw time join, the shared stack veto blocks WS and WX.
        subprocess.run([*shlex.split(os.environ.get("CC", "cc")), "-Wall", "-Wextra",
                        "-Werror", "-DFRAME_REPLAY", "-DFRAME_DETAIL", "-DFRAME_RESUME_ENTRY",
                        root / "stock-composer-frame.c", "-o", exe], check=True)
        p = subprocess.run([exe], input=trace(v128=True), text=True, timeout=15,
                           capture_output=True, check=True)
        assert not p.stderr and "WR unavailable reason=rpm-task n=28 stack=3 shared=1 end" in p.stdout
        assert not any(r.startswith(("WS ", "WX ")) for r in p.stdout.splitlines())
