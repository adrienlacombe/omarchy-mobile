#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Order AP votes against an independently tagged and joined direct frame."""
import json
from pathlib import Path
import re
import runpy
import sys

lanes = runpy.run_path(str(Path(__file__).with_name("decode-stock-lanes.py")))
DOMAINS = ("8", "200", "201", "202", "203", "204", "205")
FOCUSED = re.compile(r"PV dsi0=([0-9]{1,2}) total=([0-9]{2,6}) events=([0-9]{1,6}(?:,[0-9]{1,6}){6})")
ROW = re.compile(r"PV ([1-9]\d?) us=([1-9]\d{0,8}) cpu=(\d{1,3}) tid=(\d{1,9}) "
                 r"(send|reply) (8|20[0-5]) ([01]) (-?\d{1,10})")


def decode(lines):
    pv = [s for s in lines if s.startswith("PV ")]
    path = [s for s in lines if s.startswith(("LP ", "DX "))]
    if len(pv) + len(path) != len(lines) or not pv or len(pv) > 65:
        raise ValueError("missing or clipped vote capture")
    counts = None
    if m := FOCUSED.fullmatch(pv[0]):
        counts = dict(zip(DOMAINS, map(int, m[3].split(","))))
        total = int(m[2])
        if not (64 < total <= 131072 and sum(counts.values()) == total
                and counts["203"] == int(m[1]) == len(pv) - 1):
            raise ValueError("inconsistent DSI0 capture")
    elif pv[0] != f"PV count={len(pv)-1}":
        raise ValueError("missing or clipped vote capture")
    call = lanes["decode"](path)["power_call"]
    resets = [r for r in lanes["decode_dx"]([s for s in path if s.startswith("DX ")])
              if "caller" in r and r["start_us"] > call["end_us"]]
    anchors = dict(poll=call["start_us"], off=call["off_us"], phy_return=call["end_us"])
    if resets:
        anchors["next_reset"] = resets[0]["reset_begin_us"]
    pending, pairs = {}, []
    last = 0
    for i, line in enumerate(pv[1:], 1):
        m = ROW.fullmatch(line)
        if not m or int(m[1]) != i:
            raise ValueError("invalid vote row")
        us, cpu, tid = map(int, m.group(2, 3, 4))
        op, domain, on, rc = m[5], m[6], int(m[7]), int(m[8])
        if counts is not None and domain != "203":
            raise ValueError("foreign vote in DSI0 capture")
        if not last < us < 120000000 or cpu >= 128 or us in anchors.values() or not -2**31 <= rc < 2**31:
            raise ValueError("ambiguous time or invalid value")
        last = us
        if op == "send":
            if domain in pending or rc:
                raise ValueError("overlap or unexpected request result")
            pending[domain] = (on, us, tid)
        else:
            if domain not in pending or pending[domain][0] != on:
                raise ValueError("unmatched reply")
            _, start, sender = pending.pop(domain)
            pairs.append(dict(domain=domain, on=on, rc=rc, send_us=start, reply_us=us,
                              sender_tid=sender, same_sender_as_poll=bool(sender and sender == call["tid"]),
                              relative_us={k: [start-v, us-v] for k, v in anchors.items()}))
    if pending:
        raise ValueError("missing reply")
    return dict(anchors_us=anchors, pairs=pairs, physical_isolation="unproven",
                scope="dsi0_only" if counts is not None else "all_domains",
                domain_events=counts)


if __name__ == "__main__":
    try:
        print(json.dumps(decode(sys.stdin.read().splitlines()), indent=2))
    except ValueError as exc:
        sys.exit(f"PV unavailable: {exc}")
