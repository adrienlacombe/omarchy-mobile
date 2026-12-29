#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Exercise the independent bounded v119 branch-site decoder."""
import json
from pathlib import Path
import runpy
import subprocess
import sys

script = Path(__file__).with_name("decode-stock-callers.py")
decode = runpy.run_path(str(script))["decode"]
sites = [f"pc_{c}" for c in "abcdefghijklmno"] + ["rp_rs", "rp_ds", "rp_os"]


def record(idle, task):
    a, b = (",".join(map(str, v)) for v in (idle, task))
    return f"PC total={sum(idle) + sum(task)} profile=3ffff idle={a} task={b} end"


def reject(rows, message=""):
    try:
        decode(iter(rows))
    except ValueError as exc:
        assert message in str(exc), exc
        return
    raise AssertionError(f"accepted invalid PC capture {rows}")


def cli(rows):
    return subprocess.run([sys.executable, script], input="\n".join(rows) + "\n",
                          capture_output=True, text=True, timeout=10)


def exercise():
    empty = [0] * 18
    zero = record(empty, empty)
    assert decode([zero])["total"] == 0
    for i, site in enumerate(sites):
        counts = empty.copy()
        counts[i] = 96
        for a, b in ((counts, empty), (empty, counts)):
            sample = decode([record(a, b)])
            assert sample["total"] == 96
            assert sample["idle_hits"] == dict(zip(sites, a))
            assert sample["task_hits"] == dict(zip(sites, b))
            assert len(set(sample["roles"].values())) == 18
            assert sample["attribution"] == "unavailable"
            reject([record(a, b).replace("96", "97")], "counts")
        for reason in ("time", "selector", "format", "limit"):
            row, invalid = (97, 96) if reason == "limit" else (96, 97)
            bad = f"PC unavailable reason={reason} row={row} site={site} end"
            reject([bad], f"{reason} at row {row} site {site}")
            reject([bad.replace(f"row={row}", f"row={invalid}")], "ordinal")
    idle = [0, 1, 3] + [0] * 15
    task = [5] * 17 + [7]
    mixed = record(idle, task)
    sample = decode([mixed])
    assert sample["total"] == 96
    assert sample["roles"]["pc_b"] == "vblank_disable_first"
    assert sample["roles"]["pc_c"] == "vblank_disable_second"
    assert sample["roles"]["pc_m"] == "writeback_irq_disable"
    good = cli([mixed])
    assert good.returncode == 0 and json.loads(good.stdout) == sample
    bad = cli([zero, mixed])
    assert bad.returncode and not bad.stdout and "PC unavailable" in bad.stderr
    reject([record(idle, task[:-1] + [8])], "counts")
    for rows in ([], [zero, zero], [mixed, bad.stderr], [mixed, ""], ["PU unavailable", mixed],
                 [mixed, "PZ total=41 hits=2,1,0 end"], [" " + mixed], [mixed + " "]):
        reject(rows)
    for n in range(len(mixed)):
        reject([mixed[:n]])
    for old, new in (("3ffff", "3fffe"), ("3ffff", "03ffff"), ("3ffff", "3FFFF"),
                     ("96", "95"), ("96", "096"), ("idle=0,", "idle="),
                     ("idle=0,", "idle=00,"), ("idle=0,", "idle=\u0660,"),
                     ("task=5,", "task=0,5,"), ("task=5,", "task=+5,"),
                     ("task=5,", "task=-5,"), (" end", " end end")):
        assert old in mixed
        reject([mixed.replace(old, new)])
    for detail in ("reason=limit row=98 site=pc_a", "reason=time row=0 site=pc_a",
                   "reason=selector row=01 site=pc_a", "reason=format row=1 site=pc_p",
                   "reason=time row=2 site=rp_put", "reason=other row=2 site=rp_ds"):
        reject([f"PC unavailable {detail} end"], "invalid")
    print("PC site order, idle/task split, full profile, shared capacity and failure checks passed")


if __name__ == "__main__":
    exercise()
