#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Replay v116 direct release evidence with the unchanged frame join."""
import os
from pathlib import Path
import runpy
import shlex
import subprocess
import tempfile

root = Path(__file__).resolve().parent
frame = runpy.run_path(str(root / "test-stock-composer-frame.py"))
decode = runpy.run_path(str(root / "decode-stock-puts.py"))["decode"]
te = frame["te"]
prefix = frame["START"] + frame["MODE"] + frame["overflow_irq"]() + frame["RETURN"]
helper = [te("rp_put", 5), te("rp_raw", 0xfffffff5), te("rp_norm", 0)]
events = [te("rp_rs"), *helper, te("rp_re", 0)]


def exercise(exe):
    def run(rows, change=None):
        data = frame["trace"](prefix + rows)
        if change:
            assert change[0] in data
            data = data.replace(*change)
        result = subprocess.run([exe], input=data, text=True, capture_output=True,
                                timeout=10)
        output = result.stdout
        pu = [line for line in output.splitlines() if line.startswith("PU ")]
        if change:
            assert result.returncode == 1 and not output and "frame unavailable" in result.stderr
        else:
            assert result.returncode == 0 and "joined=1" in output
        return pu

    assert decode(run(events))["puts"][0]["caller"] == "reset"
    assert decode(run(helper * 32))["unattributed_count"] == 32
    for bad in ([], helper * 32 + events, [te("rp_put", 3)], [te("rp_put", 4, tid=0)]):
        assert run(bad) == ["PU unavailable"]
    for change in (("gte_rp_raw 40 0", "gte_rp_raw 40 1"),
                   ("gte_rp_rs 40 0\n", ""), ("gte_rp_norm 40 0", "gte_rp_norm 0 0"),
                   ("gte_rp_put: (probe) a=0x5", "gte_rp_put: (probe) a=(fault)")):
        run(events, change)
    print("PU collector, frame join, profile, invalid values and 96-row cap passed")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / "put"
        subprocess.run([*shlex.split(os.environ.get("CC", "cc")), "-Wall", "-Wextra",
                        "-Werror", "-DFRAME_REPLAY", "-DFRAME_DETAIL",
                        root / "stock-composer-frame.c", "-o", exe], check=True)
        exercise(exe)
