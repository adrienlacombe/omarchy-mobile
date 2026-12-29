#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Replay bounded branch observations without assigning backend put ownership."""
from collections import Counter
import os
from pathlib import Path
import re
import runpy
import shlex
import subprocess
import tempfile

root = Path(__file__).resolve().parent
pu = runpy.run_path(str(root / "test-stock-put-trace.py"))
frame, te, prefix = pu["frame"], pu["te"], pu["prefix"]
sites = ["pc_" + c for c in "abcdefghijklmno"] + ["rp_rs", "rp_ds", "rp_os"]
asynchronous = {"pc_" + c for c in "abchijkm"}
selectors = {s: int(s not in asynchronous) for s in sites}


def exercise(exe):
    def run(rows, change=None, reject=False, tied=False):
        data = frame["idle_trace"](prefix + rows)
        if tied:
            data = re.sub(r"51\.\d{6}:", "51.000000:", data)
            data = data.replace("[002] d.... 51.000000: gte_pc_c", "[005] d.... 51.000000: gte_pc_c")
        if change:
            assert change[0] in data
            data = data.replace(*change)
        p = subprocess.run([exe], input=data, capture_output=True, text=True, timeout=60)
        if reject:
            assert p.returncode == 1 and not p.stdout and "frame unavailable" in p.stderr, p
            return
        assert p.returncode == 0 and "joined=1" in p.stdout, p.stderr
        lines = p.stdout.splitlines()
        pc, = [s for s in lines if s.startswith("PC ")]
        assert len(pc) < 136
        assert lines[lines.index(pc)-1].startswith(("PU ", "PZ "))
        assert lines[lines.index(pc)+1].startswith("VO ")
        return pc, [s for s in lines if not s.startswith(("PC ", "VO "))]

    def count(rows, idle=(), task=(), **kwargs):
        pc, other = run(rows, **kwargs)

        def vector(names):
            n = Counter(names)
            return ",".join(str(n[s]) for s in sites)

        assert pc == (f"PC total={len(idle)+len(task)} profile=3ffff "
                      f"idle={vector(idle)} task={vector(task)} end"), pc
        return other

    def blocked(rows, why, n, site, **kwargs):
        pc, other = run(rows, **kwargs)
        assert pc == f"PC unavailable reason={why} row={n} site={site} end", pc
        return other

    # A registered site with no ring hits is valid even with no profile hits.
    count([])
    count([], change=("gte_pc_a 40 0", "gte_pc_a 0 0"))
    for site, selector in selectors.items():
        count([te(site, selector)], task=[site])
        count([te(site, selector, tid=0)], idle=[site])
        blocked([te(site, 1-selector)], "selector", 1, site)
    idle = [te(s, selectors[s], tid=0) for s in sites]
    task = [te(s, selectors[s]) for s in reversed(sites)]
    count(idle + task, sites, sites)
    # Identical PU/PZ and frame evidence can accompany different caller-site counts.
    mixed = pu["events"] + [te("rp_put", 5, tid=0), te("rp_raw", 0, tid=0), te("rp_norm", 0, tid=0)]
    ref = count(mixed[:5] + [te("pc_a", 0, tid=0)] + mixed[5:], ["pc_a"], ["rp_rs"], tied=True)
    assert any(line.startswith("PU unavailable reason=tid row=6 ") for line in ref)
    assert "PZ total=8 hits=1,1,1 end" in ref
    for site in ("pc_b", "pc_c", "pc_m"):
        rows = mixed[:5] + [te(site, 0, tid=0)] + mixed[5:]
        assert count(rows, [site], ["rp_rs"], tied=True) == ref
    # Cover all three shared boundaries. Selector metadata must stay out of PU.
    clean = [te("rp_" + c + "s", 1) for c in "rdo"]
    pu_rows = [line for line in count(clean, task=sites[-3:]) if line.startswith("PU ")]
    assert [line.split()[-2:] for line in pu_rows] == [[site, "0"] for site in sites[-3:]]

    cap = idle[:3] * 32
    count(cap, sites[:3] * 32)
    blocked(cap + [te("pc_c", 7)], "limit", 97, "pc_c")
    blocked([te("pc_b", 2)] + cap, "selector", 1, "pc_b")
    blocked(task[:2] + idle[:1], "format", 3, "pc_a", change=(frame["IDLE_PREFIX"], "worker-0 ( 0)"))
    # Overflow in either stream must not borrow the other stream's budget.
    more = count(pu["helper"] * 32 + [te("rp_put", 5)] + cap, sites[:3] * 32)
    assert any(line.startswith("PU unavailable reason=limit row=97 ") for line in more)
    more = blocked(cap + idle[:1] + pu["helper"] * 32, "limit", 97, "pc_a")
    assert len([line for line in more if line.startswith("PU ")]) == 96
    at = f"51.{len(prefix):06d}:"
    blocked(idle[:1], "time", 1, "pc_a", change=(at, "119.999999999:"))
    run(idle[:1], change=(at, "120.000000:"), reject=True)
    for site in ("pc_a", "rp_rs"):
        line = f"gte_{site} 40 0\n"
        for bad in ("", line * 2, f"gte_{site} 0 0\n", f"gte_{site} 40 1\n",
                    f"gte_{site} 40 0 junk\n", f"gte_{site} -1 0\n",
                    f"gte_{site} 18446744073709551616 0\n"):
            run(idle, change=(line, bad), reject=True)
        arg = f"gte_{site}: (probe) a=0x{selectors[site]}"
        for suffix in ("", " a=(fault)", " b=0x1", " a=0x0 a=0x0", " a=0x100000000", " a=-0"):
            run(idle, change=(arg, f"gte_{site}: (probe)" + suffix), reject=True)
    print("All 18 caller branches, idle/task separation, profile, cap and PU/PZ independence passed")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / "caller-trace"
        subprocess.run([*shlex.split(os.environ.get("CC", "cc")), "-Wall", "-Wextra",
                        "-Werror", "-DFRAME_REPLAY", "-DFRAME_DETAIL",
                        root / "stock-composer-frame.c", "-o", exe], check=True)
        exercise(exe)
