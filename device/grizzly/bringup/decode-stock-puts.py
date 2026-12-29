#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Decode direct PU rows after independent boot, profile and frame validation."""
import json
import re
import sys
from typing import NamedTuple

ROW = re.compile(r"PU ([1-9][0-9]?)/([1-9][0-9]?) us=(0|[1-9][0-9]{0,8}) "
                 r"cpu=([0-7]) tid=([1-9][0-9]{0,9}) rp_(put|raw|norm|[rdo][se]) "
                 r"([0-9a-f]{1,8})")
CALLERS = {"rs": "reset", "ds": "disable", "os": "power_off"}


class Event(NamedTuple):
    row: int
    us: int
    cpu: int
    probe: str
    value: int


def decode(lines):
    streams = {}
    last_us = -1
    total = 0
    for i, line in enumerate(lines, 1):
        m = ROW.fullmatch(line)
        if i == 1 and m:
            total = int(m[2])
        if not m or int(m[1]) != i or int(m[2]) != total or not i <= total <= 96:
            raise ValueError(f"invalid or unavailable PU row {i}")
        us, cpu, tid = map(int, m.group(3, 4, 5))
        if not last_us <= us < 120000000 or tid > 0x7fffffff:
            raise ValueError(f"invalid timestamp or tid at PU row {i}")
        last_us = us
        value = int(m[7], 16)
        if value >= 1 << 31:
            value -= 1 << 32
        streams.setdefault(tid, []).append(Event(i, us, cpu, m[6], value))
    if not total or i != total:
        raise ValueError("missing or clipped PU capture")

    # Preserve collector order even at equal microseconds. Never pair by CPU
    # or by nearest timestamp. An unrelated task can run during a call.
    puts = []
    for tid, stream in streams.items():
        while stream:
            start = stream[0]
            caller = CALLERS.get(start.probe)
            probes = ["put", "raw", "norm"]
            if caller:
                if start.value:
                    raise ValueError(f"unexpected caller payload at PU row {start.row}")
                probes = [start.probe, *probes, start.probe[0] + "e"]
            events = stream[:len(probes)]
            if [x.probe for x in events] != probes:
                raise ValueError(f"incomplete, nested or mixed PU call at row {start.row}")
            del stream[:len(probes)]
            put, raw, norm = events[1:-1] if caller else events
            if put.value not in (4, 5):
                raise ValueError(f"unexpected runtime PM flags at PU row {put.row}")
            if norm.value != (0 if raw.value == -11 else raw.value):
                raise ValueError(f"inconsistent normalized result at PU row {norm.row}")
            if caller and events[-1].value != norm.value:
                raise ValueError(f"caller result mismatch at PU row {events[-1].row}")
            puts.append(dict(tid=tid, caller=caller, put_row=put.row, put_us=put.us,
                             flags=put.value, asynchronous=put.value == 5,
                             raw_rc=raw.value, normalized_rc=norm.value,
                             caller_rc=events[-1].value if caller else None,
                             eagain=raw.value == -11, failed=norm.value < 0,
                             events=[x._asdict() for x in events]))
    puts.sort(key=lambda p: p["put_row"])
    return dict(puts=puts, failed=any(p["failed"] for p in puts),
                eagain_count=sum(p["eagain"] for p in puts),
                unattributed_count=sum(p["caller"] is None for p in puts),
                ownership="unproven", physical_shutdown="unproven")


if __name__ == "__main__":
    try:
        print(json.dumps(decode(sys.stdin.read().splitlines()), indent=2))
    except ValueError as exc:
        sys.exit(f"PU unavailable: {exc}")
