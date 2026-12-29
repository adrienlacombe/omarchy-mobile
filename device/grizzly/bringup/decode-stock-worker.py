#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Check one ordered VO block and its WR diagnostic from a verified capture."""
from itertools import islice
import json
from pathlib import Path
import re
import runpy
import sys

vo = runpy.run_path(str(Path(__file__).with_name("decode-stock-vblank.py")))
ROW = re.compile(r"WR tid=([1-9][0-9]{0,9}) us=([1-9][0-9]{0,8}),([1-9][0-9]{0,8}) "
                 r"hops=ESP seq=([A-Z0-9,]{1,47}) end")
PATHS = {
    "BE4,DE0,DR0,0E4,0R0,0A0,0X0,DA0,DX0,BR0,BA0,BX0": "resume",
    "BE4,DE0,DR0,0E4,0X1,DA0,DX0,BR0,BA0,BX0": "already_active",
}
DISABLE = {"vo_cancel", "vo_enabled", "vo_temp", "pc_b", "pc_c", "vo_final_ret"}


def decode(lines):
    rows = list(islice(lines, vo["LIMIT"] + 3))
    if not rows or len(rows) > vo["LIMIT"] + 2 or not (m := ROW.fullmatch(rows[-1])):
        raise ValueError("expected one terminal WR summary")
    tid, begin, end = map(int, m.group(1, 2, 3))
    sequence = m[4]
    if sequence not in PATHS:
        raise ValueError("unrecognized worker resume sequence")
    block = vo["decode"](rows[:-1])
    if block["tied_us"]:
        raise ValueError("ambiguous VO order")
    events = block["events"]
    worker = [e for e in events if e["site"] in ("pm_worker", "vo_get", "vo_pending")]
    if [e["site"] for e in worker] != ["pm_worker", "vo_get", "vo_pending"]:
        raise ValueError("expected one ordered worker get and pending check")
    start, result, pending = worker
    if (any(e["tid"] != tid for e in worker) or start["us"] != begin or
            result["us"] != end or result["value"] != 0):
        raise ValueError("WR disagrees with worker get")
    # Cross-task observations inside the time bracket do not identify
    # a request, a transfer of ownership or the reason for a release.
    inside = [e for e in events if begin < e["us"] < end and e["site"] in DISABLE]
    return dict(tid=tid, begin_us=begin, end_us=end, pending=pending["value"],
                sequence=sequence.split(","), hops="ESP", supplier_path=PATHS[sequence],
                disable_observations=inside, pairing="unavailable", ownership="unproven",
                vote="unproven", drop="unproven")


if __name__ == "__main__":
    try:
        print(json.dumps(decode(line.removesuffix("\n") for line in sys.stdin), indent=2))
    except ValueError as exc:
        sys.exit(f"WR unavailable: {exc}")
