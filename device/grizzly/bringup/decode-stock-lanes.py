#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Decode a complete LP and DX set from an independently checked direct console."""
import json
from pathlib import Path
import re
import runpy
import sys

decode_dx = runpy.run_path(str(Path(__file__).with_name("decode-stock-stop.py")))["decode"]
ROW = re.compile(r"LP ([1-9]\d?)/([1-9]\d?) us=(\d{1,9}) cpu=(\d{1,3}) tid=([1-9]\d{0,8}) ([a-z]+) ([0-9a-f]{1,8})")


def decode(lines):
    lp = [line for line in lines if line.startswith("LP ")]
    dx = [line for line in lines if line.startswith("DX ")]
    if not 1 <= len(lp) <= 32 or len(lp) + len(dx) != len(lines):
        raise ValueError("expected only complete LP and DX sets")
    calls = [r for r in decode_dx(dx) if "off_us" in r]
    if len(calls) != 1:
        raise ValueError("need exactly one DX power-off call")
    call = calls[0]
    records = []
    for i, line in enumerate(lp, 1):
        m = ROW.fullmatch(line)
        if not m or int(m[1]) != i or int(m[2]) != len(lp):
            raise ValueError("incomplete LP set")
        us, cpu, tid = map(int, m.group(3, 4, 5))
        site, value = m[6], int(m[7], 16)
        if cpu >= 128 or not 0 < us < 120000000:
            raise ValueError("bad CPU or time")
        if records and (us < records[-1][0] or
                        (us == records[-1][0] and (cpu, tid) != records[-1][1:3])):
            raise ValueError("ambiguous time")
        if site in ("enter", "leave", "direct", "after", "end", "poll") and value:
            raise ValueError("bad marker")
        records.append((us, cpu, tid, site, value))

    samples, hops, paths = [], [], []
    active = None
    route = None
    pending = []
    while records:
        us, cpu, tid, site, value = records.pop(0)
        if active is not None and tid != active:
            raise ValueError("overlapping tasks")
        if site == "hop":
            if value > 1:
                raise ValueError("bad frequency change observation")
            hops.append(dict(us=us, tid=tid, tested_bit=value))
        elif site in ("enter", "leave"):
            if active:
                if "exit_rc" in paths[-1] or "disable" in paths[-1]:
                    raise ValueError("late transition")
                pending.append(site)
            observed = None
            if records and records[0][3] == "sample":
                stamp, _, owner, _, mask = records.pop(0)
                if owner != tid or mask & ~0x1f1f:
                    raise ValueError("unscoped lane sample")
                observed = dict(us=stamp, stop_mask=mask & 31, ulps_active_not=mask >> 8)
            if not records:
                raise ValueError("unfinished read")
            _, _, task, end, rc = records.pop(0)
            if task != tid or end != {"enter": "entered", "leave": "left"}[site]:
                raise ValueError("mixed read bracket")
            if rc and observed is not None:
                raise ValueError("sample on failed read")
            samples.append(dict(operation=site, tid=tid, start_us=us, rc=rc, sample=observed))
        elif site == "state" and active is None and value <= 3:
            active = tid
            pending = []
            paths.append(dict(state=value, start_us=us, tid=tid))
        elif site == "exitrc" and active and paths[-1]["state"] in (2, 3) and "exit_rc" not in paths[-1]:
            expected = ["enter", "leave"] if paths[-1]["state"] == 3 else ["leave"]
            if pending != expected and not (value and pending == expected[:-1]):
                raise ValueError("exit result conflicts with read sites")
            paths[-1]["exit_rc"] = value
        elif site in ("direct", "after") and active and route is None:
            current = paths[-1]
            if ((site == "after") != ("exit_rc" in current) or
                    (site == "direct" and current["state"] not in (1, 3))):
                raise ValueError("inconsistent disable branch")
            if site == "direct" and (current["state"] != 1 or pending):
                raise ValueError("unexpected transition before direct disable")
            if tid != call["tid"] or len(records) < 2:
                raise ValueError("missing DX correlation")
            for marker, time_key, expected in (("poll", "start_us", 0), ("return", "end_us", call["phy_rc"])):
                stamp, _, task, label, result = records.pop(0)
                if (stamp, task, label, result) != (call[time_key], tid, marker, expected):
                    raise ValueError("DX disagreement")
            route = site
            current["disable"] = site
        elif site == "end" and active:
            if "disable" not in paths[-1] and (
                    "exit_rc" in paths[-1] or paths[-1]["state"] not in (0, 3)
                    or (pending and (paths[-1]["state"] != 3 or pending != ["enter"]))):
                raise ValueError("missing disable")
            paths[-1]["end_us"] = us
            active = None
        else:
            raise ValueError("unpaired or conflicting event")
    if active or route is None:
        raise ValueError("incomplete suspend")
    return dict(route=route, paths=paths, reads=samples, frequency_changes=hops,
                power_call=call, physical_shutdown="unproven")


if __name__ == "__main__":
    try:
        print(json.dumps(decode(sys.stdin.read().splitlines()), indent=2))
    except ValueError as exc:
        sys.exit(f"LP unavailable: {exc}")
