#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Replay v113 named runtime PM joins and independent sysfs masks offline."""
import json
from pathlib import Path
import re
import runpy
import subprocess
import sys

script = Path(__file__).with_name("decode-stock-supplier.py")
decode = runpy.run_path(str(script))["decode"]
base = runpy.run_path(str(script.with_name("test-stock-on-paths.py")))
ST = "ST pre=31 post=31 stable=31"


def fixture(focused=True):
    rows = base["fixture"](focused)
    rows = base["change"](base["change"](rows, "GRSBXD", "PGRRRUBXD hops=CSP"),
                          "GET", "PGRRRUBAT hops=CSP")
    rows.append("PH on=1 pre=6 post=0 lost=0/0")
    for i, (us, site) in enumerate(zip([210, 215, 225, 226, 227, 228],
            "pm_vote pm_get pm_begin pm_iso pm_end pm_got".split(), strict=True)):
        rows.append(f"PH {i} us={us} cpu={i} tid=31 {site} 0")
    return [re.sub(r"us=([0-9]+)", r"us=\g<1>00", line) for line in rows]


def tokens(send, reply, end):
    return [(send - 100 + i * 10, code) for i, code in enumerate(
        "BE4 DE0 DR0 1E4 1X1 0E4 0R0".split())] + [
        (reply + 10 + i * 10, code) for i, code in enumerate(
        "0A0 0X0 2E4 2R0 2A0 2X0".split())] + [
        (end + 10 + i * 10, code) for i, code in enumerate(
        "DA0 DX0 BR0 BA0 BX0".split())]


def runtime(windows, size=8):
    rows = []
    for tid, events in windows:
        for i in range(0, len(events), size):
            body = ",".join(f"{us:08x}{code}" for us, code in events[i:i + size])
            rows.append(f"tid={tid} events={body}")
    return [f"RM {i}/{len(rows)} {body}" for i, body in enumerate(rows, 1)]


def reject(rows):
    try:
        decode(rows)
    except ValueError:
        return
    raise AssertionError(rows)


def exercise():
    windows = [(21, tokens(12000, 12100, 13600)), (31, tokens(22000, 22100, 22700)),
               (21, tokens(52000, 52100, 53600))]
    rm = runtime(windows)
    for focused in (True, False):
        direct = fixture(focused)
        result = decode(direct + rm + [ST])
        assert result["named_chain_confirmed"]
        assert result["resume_device_identity"] == result["firmware_owner"] == "unproven"
        assert len(result["named_resumes"]) == 3
        for match in result["named_resumes"]:
            assert match["supplier"] == "genpd:0:f600000.dc9x00"
            assert match["siblings"] == ["1", "2"]
    assert decode(direct + rm)["topology"] is None
    for mask in range(32):
        result = decode(direct + rm + [f"ST pre=31 post=31 stable={mask}"])
        assert result["named_chain_confirmed"] == (mask & 3 == 3)
        assert len(result["named_resumes"]) == 3
    for bad in ["ST pre=30 post=31 stable=31", "ST pre=31 post=1 stable=3",
                "ST pre=32 post=0 stable=0", ST + " ", "ST unavailable"]:
        reject(direct + rm + [bad])
    rows = direct + rm + [ST]
    reject(rows + [ST])
    reject(rows + rm)
    for i in range(len(rows) - 1):
        reject(rows[:i] + rows[i + 1:])
    for old, new in [("hops=CSP", "hops=CPS"), ("PGRRRUB", "PGRRRUF"),
                     ("pre=6", "pre=5"), ("lost=0", "lost=1"), ("rp_syncret 0", "rp_syncret 1")]:
        reject([s.replace(old, new) for s in rows])
    for old, new in [("tid=31", "tid=21"), ("tid=21", "tid=0"), ("0E4", "0E0"),
                     ("DE0", "DE4"), ("0R0", "0R1"), ("0X0", "0X-5"),
                     ("0X0", "0X1"), ("0A0", "1A0"), ("BX0", "BX1"),
                     ("2X0", "2X1"), ("1X1", "1X0"), ("0E4", "0E+4"),
                     ("0E4", "0E04"), ("0E4", "HE4"), ("1E4", "2E4"),
                     ("RM 1/", "RM 2/"), ("RM 2/", "RM 02/")]:
        reject(base["change"](rows, old, new, "RM "))
    reject(direct + runtime(windows, 9) + [ST])
    reject(direct + ["RM unavailable"] + [ST])
    for i, (tid, events) in enumerate(windows):
        def replace(seq):
            return direct + runtime(windows[:i] + [(tid, seq)] + windows[i + 1:]) + [ST]
        for j in range(len(events)):
            reject(replace(events[:j] + events[j + 1:]))
        reject(replace(sorted(events + [(events[6][0] + 1, "HE4"),
                                        (events[6][0] + 2, "HX1")])))
        nested = events[:-2] + [(events[-3][0] + 1, "ME4"), (events[-3][0] + 2, "MX1")]
        assert decode(replace(nested + events[-2:]))["named_resumes"][i]["siblings"] == ["1", "2", "M"]
        assert decode(replace(events[:3] + events[5:9] + events[13:]))["named_chain_confirmed"]
    for index, value in [(0, 11800), (1, 11900), (6, 12000), (7, 12100), (8, 12700),
                         (13, 13600), (-1, 14500)]:
        events = windows[0][1].copy()
        events[index] = (value, events[index][1])
        reject(direct + runtime([(21, events)] + windows[1:]) + [ST])
    cli = subprocess.run([sys.executable, str(script)], input="\n".join(rows),
                         text=True, capture_output=True, check=True)
    assert json.loads(cli.stdout)["named_chain_confirmed"]
    print("v113 supplier decoder replay passed")


if __name__ == "__main__":
    exercise()
