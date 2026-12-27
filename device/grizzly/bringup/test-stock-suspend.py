#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Replay passive D1 suspend sweeps through the real frame parser."""
import os
from pathlib import Path
import runpy
import shlex
import subprocess
import tempfile

root = Path(__file__).resolve().parent
frame = runpy.run_path(str(root / "test-stock-composer-frame.py"))
te = frame["te"]
prefix = frame["START"] + frame["MODE"] + frame["RETURN"] + frame["IRQ"]
ids = [*range(6), *range(8, 14)]
layers = [te("sd_layer", i, 0 if i < 8 else 0x38, 0) for i in ids]
tail = [te("reset"), te("sd_iso"), te("sd_vote"), te("sd_end")]
good = [te("sd_begin"), *layers, te("sd_result", 1), *tail]


def exercise(binary):
    def run(events, mutate=lambda s: s, failure=None):
        raw = frame["trace"](prefix + events)
        data = mutate(raw.replace("gte_sd_layer 40 0", "gte_sd_layer 96 0"))
        p = subprocess.run([binary], text=True, input=data, capture_output=True, timeout=15)
        if failure:
            assert p.returncode and failure in p.stderr and not p.stdout, p
            return
        assert p.returncode == 0 and "joined=1" in p.stdout, p
        return [s for s in p.stdout.splitlines() if s.startswith("SD ")]

    assert not run([])
    rows = run([te("fs_disable_end")] + good)
    assert len(rows) == 1 and rows[0].startswith("SD 1/1 tid=115 ")
    assert rows[0].endswith(" disables=1 seen=3f3f zero=3f done=3f00 other=0 result=1")
    for status, masks in [(0, "zero=3f3f done=0"), (24, "zero=0 done=3f3f")]:
        sweep = [te("sd_begin"), *(te("sd_layer", i, status, 0) for i in ids),
                 te("sd_result", 1), *tail]
        assert masks in run(sweep)[0]
    failed = [te("sd_begin"), layers[0], te("sd_layer", 1, 0, 7), te("sd_result", 0), *tail]
    assert run(failed)[0].endswith("seen=3 zero=1 done=0 other=2 result=0")
    assert len(run(good * 6)) == 6
    unknown = ["SD unavailable"]
    for i in range(len(good)):
        assert run(good[:i] + good[i+1:]) == unknown, i
        assert run(good[:i] + [good[i]] + good[i:]) == unknown, i
        assert run(good[:i] + [(117, good[i][1])] + good[i+1:]) == unknown, i
    for bad in (good * 7, good + failed[:-1], [good[0], te("fs_disable_end"), *good[1:]],
                [good[0], layers[1], layers[0], *good[3:]],
                [good[0], te("sd_layer", 32, 24, 0), *good[2:]],
                [*good[:13], te("sd_result", 0), *tail],
                [*good[:13], te("sd_result", 2), *tail],
                [*failed[:3], layers[2], *failed[3:]]):
        assert run(bad) == unknown, bad
    run(good, lambda s: s.replace("gte_sd_layer 96 0", "gte_sd_layer 11 0"), "profile-te")
    run(good, lambda s: s.replace("gte_sd_end 40 0", "gte_sd_end 40 1"), "profile-te")
    run(good, lambda s: s.replace(" c=0x0", " c=(fault)"), "event")
    print("D1 suspend sweep, early exit, loss, duplicates, mixed tasks and cap checked")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / "sweep"
        subprocess.run([*shlex.split(os.environ.get("CC", "cc")), "-Wall", "-Wextra",
                        "-Werror", "-DFRAME_REPLAY", "-DFRAME_DETAIL",
                        root / "stock-composer-frame.c", "-o", exe], check=True)
        exercise(exe)
