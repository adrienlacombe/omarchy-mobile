#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Exercise the production vote parser and LP/DX comparison offline."""
import os
from pathlib import Path
import runpy
import shlex
import subprocess
import tempfile

root = Path(__file__).resolve().parent
s = runpy.run_path(str(root / "test-stock-lanes.py"))
decode = runpy.run_path(str(root / "decode-stock-votes.py"))["decode"]
frame, prefix, dx, lp = (s[k] for k in ("frame", "prefix", "dx", "lp"))
power = [lp("state", 1), lp("direct"), dx("poll"), dx("read", 0), dx("status", 0),
         dx("off"), dx("first", 0), dx("second", 0), dx("return", 0), lp("end")]
reset = [dx("close"), dx("begin"), dx("end")]


def pair(domain="203", on=0, rc=0):
    return [(115, f"send_mail_mbfs: 0x{domain}:name en:{on}"),
            (30, f"recv_result_mbfs: 0x{domain}:name en:{on} (res:{rc})")]


def reject(rows):
    try:
        decode(rows)
    except ValueError:
        return
    raise AssertionError(rows)


def exercise(exe):
    def run(events, bad=False):
        p = subprocess.run([exe], input=frame["trace"](prefix + events), text=True,
                           capture_output=True, timeout=10)
        if bad:
            assert p.returncode and "event" in p.stderr and not p.stdout, p
            return
        assert p.returncode == 0 and "joined=1" in p.stdout, p
        return [r for r in p.stdout.splitlines() if r.startswith(("PV ", "LP ", "DX "))]

    send, reply = pair()
    assert decode(run(power))["pairs"] == []
    rows = run(pair(on=1) + power + [send] + pair("200", rc=-5) + [reply] + reset + pair("8"))
    d = decode(rows)
    assert d["physical_isolation"] == "unproven"
    a, b, c, e = d["pairs"]
    assert a["relative_us"]["poll"][1] < 0 and b["rc"] == -5
    assert c["same_sender_as_poll"] and c["relative_us"]["phy_return"][0] > 0
    assert c["relative_us"]["next_reset"][1] < 0 < e["relative_us"]["next_reset"][0]
    for i in range(len(rows)):
        reject(rows[:i] + rows[i+1:])
    reject([r.replace(f'us={c["send_us"]}', f'us={d["anchors_us"]["phy_return"]}')
            if r.startswith("PV ") else r for r in rows])
    for seq in ([send], [reply], [send, send, reply, reply], [send, pair(on=1)[1]],
                [send, pair("204")[1]], pair()*33):
        reject(run(power + seq))
    assert len(decode(run(power + pair()*32))["pairs"]) == 32
    for bad in (pair("206")[0], pair(on=2)[0], pair(rc=2147483648)[1],
                (30, reply[1] + " junk"), (30, reply[1].split(" (")[0])):
        run(power + [bad], True)
    print("PV timing, overlap, errors, loss, domain, cap and absence checked")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / "votes"
        subprocess.run([*shlex.split(os.environ.get("CC", "cc")), "-Wall", "-Wextra",
                        "-Werror", "-DFRAME_REPLAY", "-DFRAME_DETAIL",
                        root / "stock-composer-frame.c", "-o", exe], check=True)
        exercise(exe)
