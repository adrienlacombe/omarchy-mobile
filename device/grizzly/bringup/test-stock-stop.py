#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Check direct-only reset and PHY events through the stock frame parser."""
import os
from pathlib import Path
import runpy
import shlex
import subprocess
import tempfile

root = Path(__file__).resolve().parent
load = lambda name: runpy.run_path(str(root / name))
decode = load("decode-stock-stop.py")["decode"]
s = load("test-stock-suspend.py")
frame, prefix = s["frame"], s["prefix"]


def dx(name, *values):
    return frame["te"]("dx_" + name, *values)


def exercise(exe):
    def run(events, mutate=lambda x: x, failure=None):
        trace = frame["trace"](prefix + events)
        p = subprocess.run([exe], input=mutate(trace), text=True, capture_output=True, timeout=10)
        if failure:
            assert p.returncode and failure in p.stderr and not p.stdout, p
            return
        assert p.returncode == 0 and "joined=1" in p.stdout, p
        return [r for r in p.stdout.splitlines() if r.startswith("DX ")]

    def reject(rows):
        try:
            decode(rows)
        except ValueError:
            return
        raise AssertionError(rows)

    def reset(caller):
        return [dx(caller), dx("begin"), dx("end")]

    poll = [dx("poll"), dx("limit"), dx("read", 0), dx("status", 1), dx("off"),
            dx("first", 0xfffffffb), dx("second", 0), dx("return", 0)]
    seq = reset("ioctl") + poll + reset("close")
    rows = run(seq)
    a, b, c = decode(rows)
    assert a["caller"] == "ioctl" and c["caller"] == "close"
    assert b["deadline"] and b["core_status"] == 1 and b["phy_rc"] == 0
    assert b["update_rc"] == [0xfffffffb, 0]
    assert decode(run(reset("pm")))[0]["caller"] == "pm"
    failed = [dx("poll"), dx("read", 0xfffffffb), dx("status", 0), dx("off"), dx("return", 0)]
    b = decode(run(failed))[0]
    assert b["core_status"] is None and b["update_rc"] is None and not b["deadline"]
    assert decode(run(poll * 4))[-1]["core_status"] == 1
    assert run(poll * 4 + [dx("poll")]) == ["DX unavailable"]
    reject(run([]))
    for i, line in enumerate(rows):
        reject(rows[:i] + rows[i+1:])
        reject(rows[:i] + [line] + rows[i:])
        reject(rows[:i] + [line.replace("tid=115", "tid=116")] + rows[i+1:])
    reject(run(poll[:5] + poll[6:]))
    reject(run(poll[:4] + reset("pm") + poll[4:]))
    reject(run(poll + [dx("begin")]))
    reject(["DX unavailable"])
    reject([rows[0], rows[1].replace(rows[1].split()[2], rows[0].split()[2]), *rows[2:]])
    run(seq, lambda t: t.replace("gte_dx_status 40 0", "gte_dx_status 40 1"), "profile-te")
    run(seq, lambda t: t.replace("gte_dx_read: (probe) a=0x0", "gte_dx_read: (probe) a=(fault)"), "event")
    print("DX reset, deadline, read error, PHY returns, missing rows, overlap and cap checked")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / "stop"
        subprocess.run([*shlex.split(os.environ.get("CC", "cc")), "-Wall", "-Wextra",
                        "-Werror", "-DFRAME_REPLAY", "-DFRAME_DETAIL",
                        root / "stock-composer-frame.c", "-o", exe], check=True)
        exercise(exe)
