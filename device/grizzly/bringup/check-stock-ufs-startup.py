#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Decode one v86 startup report from a private console or single DropBox entry."""
import argparse
from pathlib import Path
import re


def decode(data):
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
    return rows


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("console", type=Path)
    parser.add_argument("other", nargs="?", type=Path, help="compare another copy")
    parser.add_argument("--output", type=Path, help="create a private decoded log")
    args = parser.parse_args()
    try:
        report = decode(args.console.read_bytes())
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
