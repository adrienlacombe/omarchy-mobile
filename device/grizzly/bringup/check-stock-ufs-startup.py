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


def decode(data, require_accounting=False, require_history=False):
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
    if not ended or len(rows) < 4 or rows[-1] != b"timing profile probes=21 missed=0":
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
    history = require_history or any(b"entry_age_us=" in row for row in rows)
    if history or require_accounting or any(b"requested_us=" in row for row in rows):
        check_accounting(rows[:-3], int(summary[3]))
    if history:
        check_history(rows[:-3], int(summary[3]))
    return rows


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("console", type=Path)
    parser.add_argument("other", nargs="?", type=Path, help="compare another copy")
    parser.add_argument("--output", type=Path, help="create a private decoded log")
    parser.add_argument("--require-accounting", action="store_true", help="require v87 CPU 0 phase totals")
    parser.add_argument("--require-history", action="store_true", help="require v89 idle ages at every send")
    args = parser.parse_args()
    try:
        report = decode(args.console.read_bytes(), args.require_accounting, args.require_history)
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
