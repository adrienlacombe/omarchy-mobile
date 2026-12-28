#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Replay v114 strict joins with synthetic sub-microsecond timestamps."""
import json
from pathlib import Path
import runpy
import subprocess
import sys

script = Path(__file__).with_name("decode-stock-gets.py")
decode = runpy.run_path(str(script))["decode"]
base = runpy.run_path(str(script.with_name("test-stock-supplier.py")))
tokens = base["tokens"]
TOPO = [base["ST"], "SL pre=31 post=31 stable=31 readable=30,30 enabled=30,30",
        "SF pre=1111 post=1111"]
DENIED = ["ST pre=1 post=1 stable=1", "SL pre=31 post=31 stable=31 readable=0,0 enabled=0,0",
          "SF pre=DDDD post=DDDD"]


def fixture(extra=True, focused=True):
    direct = base["fixture"](focused)
    groups = [(21, tokens(12000, 12100, 13600)), (31, tokens(22000, 22100, 22700)),
              (21, tokens(52000, 52100, 53600))]
    bounds = [("R", "11800,12700,13600,14500"), ("E", "21500,22500,22700,22800"),
              ("R", "51800,52700,53600,54500")]
    if extra:
        groups.insert(2, (21, tokens(26000, 26100, 26700)))
        bounds.insert(2, ("E", "25500,26500,26700,26800"))
        direct = [s.replace("post=0 lost=0/0", "post=6 lost=0/0") for s in direct]
        for j, (us, site) in enumerate(zip([25000, 25500, 26500, 26600, 26700, 26800],
                                          "pm_vote pm_get pm_begin pm_iso pm_end pm_got".split(), strict=True)):
            direct.append(f"PH {6+j} us={us} cpu=1 tid=21 {site} 0")
        for i, line in enumerate(direct):
            if line.startswith("LP "):
                j = int(line.split()[1].split("/")[0])
                direct[i] = line.replace(f"LP {j}/5", f"LP {j+2}/7")
        direct[:0] = ["LP 1/7 us=28000 cpu=1 tid=21 leave 0", "LP 2/7 us=28100 cpu=1 tid=21 left 0"]
    pos = 0
    gt = []
    for j, ((tid, events), (kind, us)) in enumerate(zip(groups, bounds, strict=True), 1):
        gt.append(f"GT {j}/{len(groups)} kind={kind} tid={tid} rm={pos+1},{len(events)} "
                  f"us={us} rc=0,0 ns=1f41f41f41f4")
        pos += len(events)
    nt = [f"NT {i//32+1}/{(pos+43)//32} ns=" + "1f4"*min(32, pos+12-i) for i in range(0, pos+12, 32)]
    return direct + base["runtime"](groups) + gt + nt + TOPO


def reject(rows):
    try:
        decode(rows)
    except ValueError:
        return
    raise AssertionError("incorrectly accepted mutated get stream")


def change(rows, prefix, old, new):
    copy = rows.copy()
    i, = [j for j, line in enumerate(rows) if line.startswith(prefix)]
    copy[i] = rows[i].replace(old, new, 1)
    assert copy != rows
    return copy


def exercise():
    for focused in (True, False):
        for extra in (True, False):
            rows = fixture(extra, focused)
            result = decode(rows)
            assert result["named_chain_confirmed"] and len(result["named_resumes"]) == 3
            assert len(result["no_vote"]) == int(extra)
            assert result["firmware_owner"] == result["resume_device_identity"] == "unproven"
            denied = decode(rows[:-3] + DENIED)
            assert denied["topology"]["structural_chain_stable"] and not denied["named_chain_confirmed"]
            for i in range(len(rows)):
                reject(rows[:i] + rows[i+1:])
    rows = fixture()
    for prefix, old, new in [
            ("ST ", "stable=31", "stable=1"), ("SL ", "30,30", "28,30"),
            ("SF ", "1111", "DDDD"), ("SF ", "1111", "1110"),
            ("GT 1/", "rc=0,0", "rc=1,0"), ("GT 2/", "rm=19", "rm=18"),
            ("GT 3/", "kind=E", "kind=R"), ("GT 3/", "tid=21", "tid=22"),
            ("GT 3/", "25500", "22800"), ("GT 3/", "26500", "26000"),
            ("GT 3/", "1f4", "3e8"), ("GT 4/", "54500", "54501"),
            ("NT 1/", "1f4", "3e8"), ("NT 2/", "1f4", ""),
            ("NT 3/", "3/3", "2/3"), ("RM 7/", "0E4", "1E4"), ("RM 9/", "BX0", "BX1"),
            ("PH 7 ", "tid=21", "tid=31"), ("PH 8 ", "26500", "26501"), ("LP 1/", "28000", "26799"),
            ("PV 8 ", "40100", "51801"), ("OP 2/", "CSP", "CPS")]:
        reject(change(rows, prefix, old, new))
    # As in v113, retain through the selector and clip the later get.
    clipped = [s for s in rows if not s.startswith("PH ")]
    clipped.extend(s.replace("post=6 lost=0/0", "post=44 lost=0/12") for s in rows
                   if s.startswith("PH ") and (s.startswith("PH on=") or int(s.split()[1]) < 6))
    clipped.extend(f"PH {i} us={23000+i} cpu=1 tid=21 pm_active 0" for i in range(6, 37))
    clipped.append("PH 37 us=25000 cpu=1 tid=21 pm_vote 0")
    assert len(decode(clipped)["no_vote"]) == 1
    reject(change(clipped, "PH 37 ", "25000", "25999"))
    zero = ["ST pre=1 post=1 stable=1", "SL pre=31 post=31 stable=31 readable=30,30 enabled=0,0",
            "SF pre=0000 post=0000"]
    assert not decode(rows[:-3] + zero)["named_chain_confirmed"]
    assert not decode(rows[:-3] + ["ST pre=0 post=0 stable=0",
                      "SL pre=0 post=0 stable=0 readable=0,0 enabled=0,0",
                      "SF pre=SSSS post=SSSS"])["topology"]["structural_chain_stable"]
    for line in ["GT unavailable", "NT unavailable reason=raw", "SL bad", "SF ", rows[-1]]:
        reject(rows+[line])
    # Tie the middle reply with index-zero active at microsecond precision.
    tied = change(rows, "RM 4/", f"{22110:08x}0A0", f"{22100:08x}0A0")
    reject(tied)
    row = next(s for s in tied if s.startswith("NT 1/"))
    # First group 18 events. Middle active is event 8 of group 2.
    start = row.index("ns=") + 3 + (18+7)*3
    for value in (0, 499, 501, 999):
        changed = change(tied, "NT 1/", row, row[:start]+f"{value:03x}"+row[start+3:])
        if value > 500:
            m = decode(changed)["named_resumes"][1]
            assert m["active_ns"] - m["reply_ns"] == value - 500
        else:
            reject(changed)
    cli = subprocess.run([sys.executable, str(script)], input="\n".join(rows),
                         text=True, capture_output=True, check=True)
    assert json.loads(cli.stdout)["named_chain_confirmed"]
    print("v114 strict get windows, extra resume, topology masks and nanosecond timing passed")


if __name__ == "__main__":
    exercise()
