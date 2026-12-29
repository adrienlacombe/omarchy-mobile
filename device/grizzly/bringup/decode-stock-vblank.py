#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Decode only ordered VO rows from one independently verified direct capture."""
import argparse
from itertools import islice
from pathlib import Path
import runpy
import json
import re
import sys

LIMIT = 64
ROW = re.compile(r"VO ([1-9][0-9]?)/([1-9][0-9]?) us=([1-9][0-9]{0,8}) "
                 r"cpu=([0-7]) tid=(0|[1-9][0-9]{0,9}) ([a-z_]+) (0|[1-9a-f][0-9a-f]{0,7})")
END = re.compile(r"VO total=(0|[1-9][0-9]?) profile=7fff end")
BLOCKED = re.compile(r"VO unavailable reason=(limit|time|format|value) "
                     r"row=([1-9][0-9]?) site=([a-z_]+) end")

# Each label describes a single probe. Neither the pending bit nor a
# matching TID establishes a generation, an acquired reference or a drop.
BITS = {
    "vo_dup": ("enable_saw_clear", "enable_saw_enabled"),
    "vo_queue": ("queue_false", "queue_true"),
    "vo_pending": ("worker_saw_clear", "worker_saw_pending"),
    "vo_cancel": ("disable_saw_clear", "disable_saw_pending"),
    "vo_enabled": ("disable_saw_disabled", "disable_saw_enabled"),
}
MARKERS = {
    "pm_queue": "queue_site",
    "pm_worker": "worker_get_site",
    "pc_a": "worker_put_site",
    "pc_b": "first_disable_put_site",
    "pc_c": "second_disable_put_site",
}
RESULTS = {
    "pm_active": "enable_get_if_active",
    "vo_get": "worker_get",
    "vo_temp": "disable_get_if_active",
    "vo_worker_ret": "worker_put_return",
    "vo_final_ret": "second_disable_put_return",
}
SITES = BITS.keys() | MARKERS.keys() | RESULTS.keys()
CHECKED_VALUES = (BITS.keys() - {"vo_queue"}) | {"pc_a", "pc_b", "pc_c"}


def observation(site, value):
    if site in BITS and value in (0, 1):
        return BITS[site][value]
    if site in MARKERS and value == 0:
        return MARKERS[site]
    if site in RESULTS:
        sign = "negative" if value < 0 else "positive" if value > 0 else "zero"
        return f"{RESULTS[site]}_{sign}"
    raise ValueError("invalid VO site or payload")


def decode(lines):
    rows = list(islice(lines, LIMIT + 2))
    if len(rows) == 1 and (blocked := BLOCKED.fullmatch(rows[0])):
        reason, number, site = blocked.groups()
        # The queue result is already a bit, and bare markers have no argument.
        if (site not in SITES or int(number) > LIMIT + 1 or
                (reason == "limit") != (int(number) == LIMIT + 1) or
                (reason == "value" and site not in CHECKED_VALUES)):
            raise ValueError("invalid VO rejection")
        raise ValueError(f"{reason} at row {number} site {site}")
    end = rows and END.fullmatch(rows[-1])
    if not end or int(end[1]) != len(rows) - 1 or len(rows) > LIMIT + 1:
        raise ValueError("missing, clipped or conflicting VO summary")

    events = []
    tied_us = []
    last_us = 0
    for i, line in enumerate(rows[:-1], 1):
        m = ROW.fullmatch(line)
        if not m or int(m[1]) != i or m[2] != end[1]:
            raise ValueError(f"invalid VO row {i}")
        us, cpu, tid = map(int, m.group(3, 4, 5))
        if not last_us <= us < 120000000 or tid > 0x7fffffff:
            raise ValueError(f"invalid timestamp or tid at VO row {i}")
        if us == last_us and (not tied_us or tied_us[-1] != us):
            tied_us.append(us)
        last_us = us
        site, value = m[6], int(m[7], 16)
        if value >= 1 << 31:
            value -= 1 << 32
        events.append(dict(row=i, us=us, cpu=cpu, tid=tid, site=site, value=value,
                           decision=observation(site, value)))
    return dict(total=len(events), events=events, tied_us=tied_us,
                idle_rows=[e["row"] for e in events if not e["tid"]],
                ownership="unproven", pairing="unavailable")


def with_callers(lines):
    """Check only the three shared projections, never inferred event pairs."""
    rows = iter(lines)
    caller = runpy.run_path(str(Path(__file__).with_name("decode-stock-callers.py")))
    counts = caller["decode"]([next(rows, "")])
    report = decode(rows)
    for site in ("pc_a", "pc_b", "pc_c"):
        for bucket, idle in (("idle_hits", True), ("task_hits", False)):
            hits = sum(e["site"] == site and (e["tid"] == 0) == idle
                       for e in report["events"])
            if hits != counts[bucket][site]:
                raise ValueError(f"PC and VO disagree on {site} {bucket}")
    return dict(report, caller_counts_checked=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--with-callers", action="store_true",
                        help="require the preceding PC summary and check shared branch counts")
    parse = with_callers if parser.parse_args().with_callers else decode
    try:
        print(json.dumps(parse(line.removesuffix("\n") for line in sys.stdin), indent=2))
    except ValueError as exc:
        sys.exit(f"VO unavailable: {exc}")
