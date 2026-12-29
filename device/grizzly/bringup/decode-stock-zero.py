#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Inspect two ordered diagnostics from one independently verified direct capture."""
from itertools import islice
import json
from pathlib import Path
import re
import runpy
import sys

pu = runpy.run_path(str(Path(__file__).with_name("decode-stock-puts.py")))
HELPERS = ("put", "raw", "norm")
COUNT = r"(?:0|[1-9][0-9]?)"
SUMMARY = re.compile(rf"PZ total=([1-9][0-9]?) hits=({COUNT}),({COUNT}),({COUNT}) end")
BLOCKED = re.compile(r"PZ unavailable reason=(format|caller|flags|time|limit) row=([1-9][0-9]?) end")


def decode(lines):
    pair = list(islice(lines, 3))
    if len(pair) != 2:
        raise ValueError("expected one PU rejection followed by one PZ diagnostic")
    marker, summary = pair
    match = pu["DIAG"].fullmatch(marker)
    if not match or match[1] != "tid" or not pu["diagnostic"](marker).startswith("rejected reason=tid "):
        raise ValueError("missing or inconsistent PU task rejection")
    _, row, site, cpu, us, flags, mask, counts = match.groups()
    row, cpu, us, flags = int(row), int(cpu), int(us), int(flags, 16)
    hits = list(map(int, counts.split(",")))
    canonical = (f"PU unavailable reason=tid row={row} site={site} cpu={cpu} us={us} "
                 f"flags={flags:x} profile={mask} hits=" + ",".join(map(str, hits)))
    if canonical != marker:
        raise ValueError("noncanonical PU rejection")

    blocked = BLOCKED.fullmatch(summary)
    if blocked:
        raise ValueError(f"zero-task diagnostic unavailable: {blocked[1]} at row {blocked[2]}")
    parsed = SUMMARY.fullmatch(summary)
    if not parsed:
        raise ValueError("invalid PZ summary")
    total, *idle = map(int, parsed.groups())
    helper = site.removeprefix("rp_")
    if helper not in HELPERS or cpu > 7 or us >= 120000000:
        raise ValueError("invalid first zero-task helper")
    if helper == "put" and flags not in (4, 5):
        raise ValueError("invalid first put flags")
    if total != sum(hits) or total > 96 or any(n > h for n, h in zip(idle, hits)):
        raise ValueError("inconsistent PZ event counts")
    # The first rejection is the first zero-task event. Earlier ordinals
    # cannot contribute to any idle count. Counts need not form calls.
    if not idle[HELPERS.index(helper)] or row - 1 + sum(idle) > total:
        raise ValueError("PZ counts conflict with first rejection")
    return dict(total=total, idle_hits=dict(zip(HELPERS, idle)),
                first=dict(row=row, site=site, cpu=cpu, us=us, flags=flags),
                attribution="unavailable")


if __name__ == "__main__":
    try:
        print(json.dumps(decode(line.rstrip("\n") for line in sys.stdin), indent=2))
    except ValueError as exc:
        sys.exit(f"PZ unavailable: {exc}")
