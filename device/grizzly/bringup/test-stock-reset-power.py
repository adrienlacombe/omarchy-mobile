#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Replay postclose power gets, parent resume and DSI0 votes."""
import os
from pathlib import Path
import runpy
import shlex
import subprocess
import tempfile

root = Path(__file__).resolve().parent
s = runpy.run_path(str(root / "test-stock-votes.py"))
decode = runpy.run_path(str(root / "decode-stock-reset-power.py"))["decode"]
frame, prefix, dx, pair = (s[k] for k in ("frame", "prefix", "dx", "pair"))
te = frame["te"]
sites = [dx("close"), te("rp_be"), te("rp_sync"), te("pm_begin"), te("pm_end", 0),
         te("rp_syncret", 0), te("rp_begot", 0), te("rp_fe"), te("rp_fegot", 0),
         dx("begin"), dx("end")]


def reject(lines):
    try:
        decode(lines)
    except ValueError:
        return
    raise AssertionError(lines)


def exercise(exe):
    def run(events):
        p = subprocess.run([exe], input=frame["trace"](prefix + events), text=True,
                           capture_output=True, timeout=15, check=True)
        assert "joined=1" in p.stdout
        return [r for r in p.stdout.splitlines() if r.startswith(("PV ", "LP ", "DX ", "RP "))]

    def sequence(index=3, on=None):
        return sites[:index] + (pair(on=1) if on is None else on) + sites[index:]

    power = s["power"] + pair()
    for i, stage in enumerate(("before_be", "be_entry", "sync", "parent", "after_parent",
                               "be_exit", "between", "fe", "after_fe"), 1):
        assert decode(run(power + sequence(i)))["postclose_on_stage"] == stage
    good = run(sequence() + power + pair("200") * 40 + sequence() + pair())
    result = decode(good)
    assert result["votes"]["scope"] == "dsi0_only" and result["postclose_on_stage"] == "sync"
    assert len(result["windows"]) == 2 and result["physical_reset_requirement"] == "unproven"
    for i in range(len(good)):
        reject(good[:i] + good[i+1:])
    for name in ("pm_end", "rp_begot", "rp_fegot", "rp_syncret"):
        failed = [r.replace(name + " 0", name + " fffffffb") for r in good]
        assert failed != good
        reject(failed)
    for invalid in ([], pair(rc=-5), pair() + pair(on=1)):
        reject(run(s["power"] + invalid + sequence()))
    reject(run([dx("first", 1) if r == dx("first", 0) else r for r in power] + sequence()))
    single = run(power + sequence())
    sync = next(r.split()[2] for r in single if " rp_sync " in r)
    tied = [r.replace(r.split()[2], sync) if " send 203 1 " in r else r for r in single]
    reject(tied)
    warm = sites[:3] + pair(on=1) + sites[5:]
    assert decode(run(power + warm))["windows"][0]["parent"] is None
    send, reply = pair(on=1)
    for wrong in ([], pair(), pair(on=1, rc=-5), pair(on=1)*2, [(99, send[1]), reply]):
        reject(run(power + sequence(on=wrong)))
    reject(run(power + sites[:3] + [send, sites[3], reply] + sites[4:]))
    reject(run(power + sequence()[:-2] + [te("rp_be")] + sites[-2:]))
    reject(run(power + sequence()[:2] + [te("rp_sync", tid=88)] + sequence()[3:]))
    reject(run(power + sequence()[:-1]))
    assert len(decode(run(sites*3 + power + sequence()))["windows"]) == 4
    clipped = run(sites*4 + power + sequence())
    assert "RP unavailable" in clipped
    reject(clipped)
    print("Reset power intervals, sender, boundary crossing, negative returns, loss and cap passed")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / "reset-power"
        subprocess.run([*shlex.split(os.environ.get("CC", "cc")), "-Wall", "-Wextra",
                        "-Werror", "-DFRAME_REPLAY", "-DFRAME_DETAIL",
                        root / "stock-composer-frame.c", "-o", exe], check=True)
        exercise(exe)
