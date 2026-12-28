#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Check bounded v113 runtime PM events after independent boot and frame validation."""
import json
from pathlib import Path
import re
import runpy
import sys

paths = runpy.run_path(str(Path(__file__).with_name("decode-stock-on-paths.py")))
ROW = re.compile(r"RM ([1-9][0-9]?)/([1-9][0-9]?) tid=([1-9][0-9]{0,8}) events=(.+)")
TOKEN = re.compile(r"([0-9a-f]{8})([BD0123HYM][ERAX])(0|-?[1-9][0-9]{0,9})")
MASK = r"(0|[1-9]|[12][0-9]|3[01])"
TOPOLOGY = re.compile(rf"ST pre={MASK} post={MASK} stable={MASK}")
DC = "f600000.dc9x00"
BE = DC + ":dpu_be@80000"
SUPPLIER = "genpd:0:" + DC


def topology(rows):
    if not rows:
        return None
    match = TOPOLOGY.fullmatch(rows[0])
    if len(rows) != 1 or not match:
        raise ValueError("invalid or duplicate topology record")
    pre, post, stable = map(int, match.groups())
    if stable & ~(pre & post):
        raise ValueError("stable topology exceeds endpoint observations")
    # Bit 0 checks the physical parent, bit 1 the index-zero runtime PM link.
    return dict(pre=pre, post=post, stable=stable, chain_stable=(stable & 3) == 3)


def runtime(rows):
    if not 1 <= len(rows) <= 64:
        raise ValueError("missing or excessive runtime PM capture")
    events = []
    for i, line in enumerate(rows, 1):
        m = ROW.fullmatch(line)
        if not m or int(m[1]) != i or int(m[2]) != len(rows):
            raise ValueError("missing or malformed runtime PM row")
        tokens = m[4].split(",")
        if len(tokens) > 8:
            raise ValueError("excess runtime PM events in row")
        for token in tokens:
            field = TOKEN.fullmatch(token)
            if not field:
                raise ValueError("invalid runtime PM token")
            us = int(field[1], 16)
            if not 0 < us < 120000000 or (events and events[-1][0] >= us):
                raise ValueError("ambiguous runtime PM event ordering")
            events.append((us, int(m[3]), token[8:]))
    return events


def match_window(events, path, pair, bounds, parent):
    start, end = bounds
    send, reply = pair["send_us"], pair["reply_us"]
    if not parent or not start < send < reply < parent[0] < parent[1] < end:
        raise ValueError("missing or crossed parent callback")
    if (path["hops_inner_to_outer"] != ["callback", "supplier", "parent"] or
            "GRRRUB" not in "".join(CODES[name] for name in path["frames_inner_to_outer"])):
        raise ValueError("incomplete backend CSP stack")

    # A parent can resume before the child reports RESUMING. Join by sender
    # task across CPU migration. The controller reply may use another task.
    rows = []
    while events and events[0][0] < end:
        us, tid, code = events.pop(0)
        if us <= start or tid != path["tid"]:
            raise ValueError("runtime PM event outside matching task or interval")
        rows.append((us, code))
    rows += [(send, "send"), (reply, "reply"), (parent[0], "begin"), (parent[1], "end")]
    rows.sort()
    if len({us for us, _ in rows}) != len(rows):
        raise ValueError("runtime PM tie at vote or parent boundary")

    def take(*codes):
        times = []
        for code in codes:
            if not rows or rows[0][1] != code:
                raise ValueError(f"unmatched runtime PM sequence at {code}")
            times.append(rows.pop(0)[0])
        return times

    take("BE4", "DE0", "DR0")
    siblings = []

    def peers():
        # A sibling may already be active (return 1 without a transition).
        while rows and rows[0][1][0] in "123HYM":
            role = rows[0][1][0]
            if role in siblings:
                raise ValueError("repeated sibling resume")
            siblings.append(role)
            take(role + "E4")
            if rows and rows[0][1] == role + "X1":
                take(role + "X1")
            else:
                take(role + "R0", role + "A0", role + "X0")

    peers()
    entry, resuming, _, _, active, returned = take("0E4", "0R0", "send", "reply", "0A0", "0X0")
    peers()
    take("begin", "end", "DA0", "DX0", "BR0")
    # The backend may acquire its own distinct suppliers after parent return.
    peers()
    take("BA0", "BX0")
    if rows:
        raise ValueError("unexpected runtime PM tail")
    return dict(pv=path["pv"], backend=BE, parent=DC, supplier=SUPPLIER,
                entry_us=entry, resuming_us=resuming, active_us=active,
                return_us=returned, siblings=siblings)


CODES = {name: code for code, name in paths["CODES"].items()}


def decode(lines):
    direct = [s for s in lines if not s.startswith(("RM ", "ST "))]
    result = paths["decode"](direct, v112=True)
    topo = topology([s for s in lines if s.startswith("ST ")])
    events = runtime([s for s in lines if s.startswith("RM ")])
    enable = result["enable_window"]
    if not enable:
        raise ValueError("missing enable window")
    first, last = result["windows"]
    if first["results"][0] or last["results"][0]:
        raise ValueError("reset resume result conflicts with backend transition")
    brackets = [(first["sync"], first["parent"]),
                ([enable["get_us"], enable["got_us"]], enable["parent_us"]),
                (last["sync"], last["parent"])]
    if not first["end_us"] < enable["get_us"] < enable["got_us"] < last["start_us"]:
        raise ValueError("overlapping acquisition windows")
    pairs = [p for p in result["votes"]["pairs"] if p["domain"] == "203" and p["on"]]
    result["named_resumes"] = [
        match_window(events, path, pair, bounds, parent)
        for path, pair, (bounds, parent) in zip(result["on_paths"], pairs, brackets, strict=True)]
    if events:
        raise ValueError("unassociated runtime PM events")
    result["topology"] = topo
    result["named_chain_confirmed"] = bool(topo and topo["chain_stable"])
    # The inherited device identity and firmware owner fields remain unproven.
    return result


if __name__ == "__main__":
    try:
        print(json.dumps(decode(sys.stdin.read().splitlines()), indent=2))
    except ValueError as exc:
        sys.exit(f"Supplier unavailable: {exc}")
