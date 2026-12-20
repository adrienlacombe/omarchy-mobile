#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Decode one combined startup report from a private console or single DropBox entry."""
import argparse
from pathlib import Path
import re
import runpy


idle_history = runpy.run_path(str(Path(__file__).with_name("check-stock-ufs-idle.py")))["idle_history"]


def check_accounting(rows, lanes):
    """Check that the time partitions cover every lane, including expiry."""
    phases = [[] for _ in range(lanes)]
    splits = 0
    for row in rows:
        if not row.startswith(b"phase "):
            continue
        fields = dict(item.split(b"=", 1) for item in row.split()[1:])
        if len(fields) != len(row.split()) - 1:
            raise ValueError("duplicate phase field")

        def number(key):
            value = fields.get(key, b"")
            if not value.isdigit():
                raise ValueError("missing or invalid phase counter")
            return int(value)

        lane = number(b"lane")
        if not 1 <= lane <= lanes:
            raise ValueError("invalid lane")
        part = fields.get(b"part")
        phases[lane - 1].append(part)
        totals = [number(k) for k in (b"requested_us", b"outside_us", b"unknown_us")]
        if sum(totals) != number(b"duration_us"):
            raise ValueError("CPU 0 phase duration mismatch")
        if b"expiry_us" in fields or b"before_us" in fields:
            before = fields.get(b"before_us", b"").split(b",")
            if (part != b"post_parent" or len(before) != 3 or
                    any(not v.isdigit() or int(v) > limit for v, limit in zip(before, totals)) or
                    sum(map(int, before)) != number(b"expiry_us")):
                raise ValueError("invalid post-parent expiry split")
            splits += 1
        if part == b"expired_wait":
            splits += 1
    for parts in phases:
        if parts not in ([b"pre_parent", b"post_parent"],
                         [b"pre_parent", b"expired_wait", b"post_parent"]):
            raise ValueError("missing or out-of-order phase")
    if splits != sum(b" uic_expired " in row for row in rows):
        raise ValueError("expiry count mismatch")


def check_history(rows, lanes):
    states = []
    initial = []
    for row in rows:
        if b" uic_sent " in row:
            stamp = re.match(rb"(\d+)\.(\d{6}) cpu=", row)
            if not stamp:
                raise ValueError("invalid send timestamp")
            state, _, _ = idle_history(row, int(stamp[1])*1000000 + int(stamp[2]))
            if re.search(rb" arg1=0x15[68]00000 ", row):
                states.append({-2: b"unknown", -1: b"awake"}.get(state, str(state).encode()))
        if row.startswith(b"phase ") and b" part=pre_parent " in row:
            initial.append(dict(item.split(b"=", 1) for item in row.split()[1:]).get(b"idle_start"))
    if len(states) != lanes or states != initial:
        raise ValueError("lane send and initial state disagree")


def check_ipi(row, lane, offsets, total, strict):
    """Check dispatch-relative time and tie order against retained waiter edges."""
    match = re.fullmatch(
        rb"ipi lane=(\d+) mask=(\d+) invalid=(\d+) count=(\d+) omitted=(\d+)"
        rb"((?: (?:(?:send|above|below):\d+|(?:entry|exit):[012])@\d+/\d+)*)", row)
    if not match:
        raise ValueError("unexpected IPI summary")
    number, mask, invalid, count, omitted = map(int, match.groups()[:5])
    edges = match[6].split()
    if (number != lane or mask > 15 or len(edges) != min(count, 12) or
            omitted != count - len(edges)):
        raise ValueError("invalid IPI accounting")
    if strict and (mask != 15 or invalid or omitted or total > 12):
        raise ValueError("incomplete IPI or waiter coverage")
    enabled = {b"send": 1, b"entry": 2, b"exit": 4, b"above": 8, b"below": 8}
    last = prior = 0
    for edge in edges:
        kind, _, stamp = edge.partition(b"@")
        us, before = map(int, stamp.split(b"/"))
        if (not mask & enabled[kind.split(b":")[0]] or
                us < last or not prior <= before <= total):
            raise ValueError("invalid IPI source or sequence")
        for index, offset in enumerate(offsets):
            if index >= 4:
                index += total - len(offsets)
            if (index < before and offset > us) or (index >= before and offset < us):
                raise ValueError("IPI and waiter order disagree")
        last, prior = us, before
    return last


def check_waiters(rows, lanes, require_ipi=False):
    """Match the two CPUs independently. The waiter can resume inside complete()."""
    events = {}
    count = 0
    summary = None
    expect_ipi = require_ipi or any(row.startswith(b"ipi ") for row in rows)
    ipi_end = None
    for row in rows:
        if row.startswith(b"ipi "):
            if summary is None or ipi_end is not None:
                raise ValueError("orphan or duplicate IPI summary")
            ipi_end = check_ipi(row, lane, offsets, total, require_ipi)
            continue
        if row.startswith(b"waiter "):
            match = re.fullmatch(
                rb"waiter lane=(\d+) tid=[1-9]\d* send_cpu=(\d+) result_cpu=(\d+) "
                rb"moved=([01]) count=(\d+) omitted=(\d+)((?: (?:out:[01]|in:6|"
                rb"(?:wake|waking|move|irq|end|idle):\d+)@\d+)*)", row)
            if not match or not events or summary is not None:
                raise ValueError("unexpected waiter summary")
            lane, sender, result, moved, total, skipped = map(int, match.groups()[:6])
            offsets = [int(edge.split(b"@")[1]) for edge in match[7].split()]
            if (lane != count + 1 or len(offsets) != min(total, 12) or
                    skipped != total - len(offsets) or offsets != sorted(offsets) or
                    (not moved and (sender != result or b" move:" in row))):
                raise ValueError("invalid waiter edge accounting")
            summary = sender, result, moved, max(offsets, default=0)
            continue
        match = re.match(rb"(\d+)\.(\d{6}) cpu=(\d+) uic_(\w+) cmd=2 arg1=(0x15[68]00000) ", row+b" ")
        if not match:
            continue
        stamp = int(match[1])*1000000 + int(match[2])
        cpu, name = int(match[3]), match[4]
        if name == b"dispatch":
            if events:
                raise ValueError("overlapping waiter windows")
            attr, origin = match[5], stamp
        if not events and name != b"dispatch":
            raise ValueError("orphan waiter event")
        if match[5] != attr or name in events or (events and stamp < last):
            raise ValueError("unordered or mismatched waiter event")
        events[name] = cpu
        last = stamp
        if name != b"read_result":
            continue
        order = list(events)
        required = b"dispatch sent resumed wait_lock clear cleared read_result".split()
        signal = b"reply signal signalled".split()
        if (not summary or [k for k in order if k in required] != required or
                (b"reply" in events or row.endswith(b" ret=0")) and
                ([k for k in order if k in signal] != signal or
                 len({events[k] for k in signal}) != 1) or
                (b"reply" not in events and any(k in events for k in signal))):
            raise ValueError("incomplete waiter sequence")
        if expect_ipi and (ipi_end is None or ipi_end > stamp - origin):
            raise ValueError("missing or out-of-window IPI summary")
        ipi_end = None
        sender, result, moved, offset = summary
        if (events[b"sent"] != sender or result != cpu or offset > stamp-origin or
                (not moved and any(events[k] != cpu for k in required))):
            raise ValueError("waiter CPU or timestamp mismatch")
        count += 1
        events.clear()
        summary = None
    if count != lanes or events or summary:
        raise ValueError("missing waiter window")


def decode(data, require_accounting=False, require_history=False, require_waiter=False, require_ipi=False):
    rows = []
    seq = 0
    ended = False
    for line in data.splitlines():
        if b"UFS86 " not in line:
            continue
        match = re.fullmatch(rb"(\d+) (data|end) (\d+) ([ -~]{1,870})", line.split(b"UFS86 ", 1)[1])
        if not match or ended or int(match[1]) != seq + 1:
            raise ValueError("invalid or out-of-order startup batch")
        seq += 1
        parts = match[4].split(b"|")
        if parts.pop() or not all(parts):
            raise ValueError("incomplete startup row")
        rows.extend(parts)
        if int(match[3]) != len(rows):
            raise ValueError("startup row count mismatch")
        ended = match[2] == b"end"
    waiter = require_ipi or require_waiter or any(row.startswith((b"waiter ", b"ipi ")) or b" uic_resumed " in row for row in rows)
    profile = b"24" if waiter else b"21"
    if not ended or len(rows) < 4 or rows[-1] != b"timing profile probes=" + profile + b" missed=0":
        raise ValueError("missing final batch or invalid probe profile")
    route = re.fullmatch(rb"delivery leaf=([1-9]\d*) paired=([1-9]\d*) closed=\2", rows[-3])
    summary = re.fullmatch(
        rb"timing entries=([1-9]\d*)/\1 parsed=\1 selected=(\d+) malformed=0 lost=0 lanes=([1-4]) complete=1",
        rows[-2])
    if not route or not summary or not 1 <= int(summary[2]) <= 192:
        raise ValueError("incomplete startup capture or unpaired route")
    events = sum(bool(re.match(rb"\d+\.\d+ cpu=", row)) for row in rows[:-3])
    if events != int(summary[2]):
        raise ValueError("startup event count mismatch")
    history = waiter or require_history or any(b"entry_age_us=" in row for row in rows)
    if history or require_accounting or any(b"requested_us=" in row for row in rows):
        check_accounting(rows[:-3], int(summary[3]))
    if history:
        check_history(rows[:-3], int(summary[3]))
    if waiter:
        check_waiters(rows[:-3], int(summary[3]), require_ipi)
    return rows


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("console", type=Path)
    parser.add_argument("other", nargs="?", type=Path, help="compare another copy")
    parser.add_argument("--output", type=Path, help="create a private decoded log")
    parser.add_argument("--require-accounting", action="store_true", help="require v87 CPU 0 phase totals")
    parser.add_argument("--require-history", action="store_true", help="require v89 idle ages at every send")
    parser.add_argument("--require-ipi", action="store_true", help="require v91 filters and untruncated windows")
    parser.add_argument("--require-waiter", action="store_true", help="require v90 sender and completion evidence")
    args = parser.parse_args()
    try:
        report = decode(args.console.read_bytes(), args.require_accounting, args.require_history, args.require_waiter, args.require_ipi)
        if args.other and report != decode(args.other.read_bytes()):
            raise ValueError("startup copies differ")
        if args.output:
            import os
            with os.fdopen(os.open(args.output, os.O_CREAT | os.O_EXCL | os.O_WRONLY, 0o600), "wb") as out:
                for row in report:
                    out.write(b"UFS UIC " + row + b"\n")
        print(*(row.decode("ascii") for row in report[-3:]), sep="\n")
    except ValueError as error:
        parser.error(str(error))
