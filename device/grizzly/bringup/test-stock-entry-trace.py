#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Replay both private stack triggers through the v115 collector."""
from pathlib import Path
import runpy
import subprocess
import tempfile

root = Path(__file__).resolve().parent
gets = runpy.run_path(str(root / "test-stock-gets-trace.py"))
decoder = runpy.run_path(str(root / "decode-stock-resumes.py"))
s = gets["s"]
stack = s["s"]["stack"]
entry = s["entry"](s["supplier"])
sites = ["rpm_resume.cold+0x20/0x2b0", "rpm_resume+0x728/0x7e0", "rpm_resume+0x328/0x7e0"]
control = "__traceiter_rpm_resume+0x54/0x78"


def fixture(compact=False, clipped=False):
    items = []
    for item in gets["fixture"](True, clipped, compact):
        items.append(item)
        if item == entry:
            items.append(stack([control, *sites, "private_name"]))
    return items


def run(exe, items, edit=lambda x: x):
    text = edit(gets["trace"](items))
    p = subprocess.run([exe], input=text, capture_output=True, timeout=15, text=True, check=True)
    assert not p.stderr and "joined=1" in p.stdout
    assert all(x not in p.stdout for x in ("private_name", "rpm_resume", "genpd:", "+0x", "/0x"))
    rows = [r for r in p.stdout.splitlines() if r.startswith(decoder["PREFIXES"])]
    assert all(len(r) <= 232 for r in rows)
    return rows + gets["links"]


def exercise(exe):
    def accept(items, **kwargs):
        result = decoder["decode"](run(exe, items, **kwargs))
        paths = result["supplier_entry_paths"]
        assert [p["vote_observed"] for p in paths] == [True, True, False, True]

    def reject(items, **kwargs):
        rows = run(exe, items, **kwargs)
        assert [r for r in rows if r.startswith("RS ")] == ["RS unavailable"], rows

    for compact in (True, False):
        for clipped in (True, False):
            accept(fixture(compact, clipped))
    items = fixture()
    indices = [i + 1 for i, t in enumerate(items) if t == entry]
    assert len(indices) == 4
    for i in indices:
        before, after = items[:i], items[i+1:]
        reject(before + after)
        reject(before + [items[i]] * 2 + after)
        reject(before + [entry, items[i]] * 2 + after)
        reject(before[:-1] + [s["entry"](s["supplier"], 0), items[i]] + after)
        reject(before + [stack(sites, tid=116)] + after)
        accept(before + [stack(sites, "kernel_stack: <stack trace>")] + after)
    # The third resume lacks a send stack. Enforce the same raw pre-filter
    # adjacency and return sites, even when wrappers encode no path letters.
    i = indices[2]
    before, after = items[:i], items[i+1:]
    for wrong in (
            [], [""], sites[:2], sites[1:], sites[::-1], sites * 2,
            [sites[0], sites[2], sites[1]], ["rpm_resume+0x1e8/0x7e0", *sites[1:]],
            [sites[0], "private_name", *sites[1:]], [*sites[:2], control, sites[2]],
            ["rpm_resume", *sites], [*sites, "rpm_resume"], [*sites, "private_name", sites[0]],
            ["private_name"] * 126 + sites):
        reject(before + [stack(wrong)] + after)
    for n, symbol in enumerate(sites):
        for wrong in (symbol + " [module]", symbol.split("/")[0], symbol + "x",
                      symbol.replace("+0x", "+0x1"), symbol.replace("/0x", "/0x1")):
            invalid = sites.copy()
            invalid[n] = wrong
            reject(before + [stack(invalid)] + after)
    accept(before + [stack(["private_name"] * 125 + sites)] + after)

    def other_cpu(index):
        def edit(text):
            src = f"[002] d.... 51.{index:06d}:"
            assert text.count(src) == 1
            return text.replace(src, src.replace("[002]", "[003]"))
        return edit

    reject(items, edit=other_cpu(i))
    accept(items, edit=other_cpu(i + 1))  # migration after pairing
    interposed = before + [s["ret"](s["supplier"], 0, "rpm_idle")] + items[i:]
    reject(interposed)
    accept(interposed, edit=other_cpu(i))
    # Ambient trigger outside any get must be consumed separately.
    accept(items + [entry, stack(["private_name"])])
    reject(items + [entry])
    reject(items + [entry, stack([])])
    reject(items + [stack(sites)])
    reject(items + [entry, stack(sites, tid=116)])


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / "detail"
        cmd = ["cc", "-Wall", "-Wextra", "-Werror", "-DFRAME_REPLAY", "-DFRAME_DETAIL",
               "-DFRAME_RESUME_ENTRY", str(root / "stock-composer-frame.c"), "-o", exe]
        subprocess.run(cmd + ["-DCLOCK114_SYNTHETIC"], check=True)
        exercise(exe)
        subprocess.run(cmd, check=True)
        assert "RS unavailable" in run(exe, fixture())
    print("Four supplier entry stacks, paired headers, raw adjacency, caps and controls passed")
