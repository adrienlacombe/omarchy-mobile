#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Compare private D1 SYSTEM_LAST_KMSG dumps without printing raw logs."""
import argparse
from pathlib import Path
import re


HEADER = re.compile(rb"^20\d\d-\d\d-\d\d [^\n]* SYSTEM_LAST_KMSG \([^\n]*\)\r?\n", re.M)
TOKEN = re.compile(rb"\btrial=([0-9a-f]{32})\b")
BATCH = re.compile(rb"UFS68 (\d+) (live|data|end|tail) (\d+) trial=[0-9a-f]{32} (.+)")


def records(data):
    entries = HEADER.split(data)[1:]
    if not entries:
        raise ValueError("missing DropBox entries")
    return entries


def check(before, after):
    known = set(TOKEN.findall(before))
    records(before)
    candidates = []
    for entry in records(after):
        lines = [line for line in entry.splitlines() if
                 b"UFS68 " in line or b"grizzly-reset: trial=" in line or
                 (b"timed warm return requested" in line and b"trial=" in line)]
        if not lines:
            continue
        ids = set(TOKEN.findall(b"\n".join(lines)))
        if not ids or any(len(TOKEN.findall(line)) != 1 for line in lines):
            if entry not in before:
                raise ValueError("missing or malformed trial ID")
            continue
        if ids <= known:
            continue
        if len(ids) != 1:
            raise ValueError("mixed trial IDs")
        candidates.append((entry, lines))
    if len(candidates) != 1:
        raise ValueError(f"expected one new trial, found {len(candidates)}")
    entry, lines = candidates[0]
    seq = count = 0
    ended = False
    for line in lines:
        if b"UFS68 " not in line:
            continue
        match = BATCH.search(line)
        if not match:
            raise ValueError("incomplete or malformed collector stream")
        number, state, total, body = match.groups()
        seq += 1
        count += body.count(b"|")
        if (int(number) != seq or seq > 9 or int(total) != count or
                not body.endswith(b"|") or (seq == 1) != (state == b"live") or
                ended != (state == b"tail")):
            raise ValueError("collector sequence, boundary or row count mismatch")
        if state == b"end":
            if b" wl_end idle=" not in body.split(b"|")[-2]:
                raise ValueError("missing checked shutdown boundary")
            ended = True
    if not ended:
        raise ValueError("no checked shutdown boundary")
    if any(b"reboot_returned=" in line or b"wait_errno=" in line for line in lines):
        raise ValueError("timer reported a wait or reboot error")
    if (sum(b"pre_shutdown mode=warm" in line for line in lines) != 1 or
            sum(b"timed warm return requested deadline_s=120 outer_binds_verified=0" in line
                for line in lines) != 1):
        raise ValueError("warm policy or 120-second request unconfirmed")
    return (f"fresh batches={seq} rows={count} "
            f"arm_seen={b'armed deadline_s=120 clock=boottime' in entry} "
            f"restart_seen={b'reboot: Restarting system' in entry} "
            f"context_saved={b'gcdd: context saved' in entry} "
            f"truncated={b'[[TRUNCATED]]' in entry}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("before", type=Path)
    parser.add_argument("after", type=Path)
    args = parser.parse_args()
    try:
        print(check(args.before.read_bytes(), args.after.read_bytes()))
    except ValueError as exc:
        parser.exit(1, f"inconclusive: {exc}\n")
