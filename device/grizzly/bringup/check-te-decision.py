#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Report observations from one tagged v99 ramoops console, direct or relayed.

Pass --require-tag PATH pointing to the independent private build tag file.
Replay the production retention checks, including CRC on re-entry. Direct
console records have no stored CRC. Neither format authenticates the device.
"""
import argparse
import json
import re
import runpy
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
decode = runpy.run_path(str(HERE / "decode-stock-composer-te.py"))["decode"]


def verified(data, tag):
    if not re.fullmatch("[0-9a-f]{32}", tag) or tag == "0" * 32:
        raise ValueError("invalid expected trial tag")
    with tempfile.TemporaryDirectory() as tmp:
        binary = Path(tmp) / "retain"
        subprocess.run(["cc", "-DRETAIN_REPLAY", "-DFRAME_CAPTURE",
                        f'-DRETAIN_TRIAL="{tag}"', HERE / "stock-composer-retain.c",
                        "-o", binary], check=True)
        replay = subprocess.run([binary], input=data, capture_output=True, timeout=15)
    if replay.returncode != 2:
        raise ValueError("trial identity, retention or frame integrity failed")
    rows = [line.split(" ", 3)[3] for line in replay.stdout.decode().splitlines()[1:-1]]
    prefix = "grizzly-composer-exec: "
    frame = [line.removeprefix(prefix) for line in rows if line.startswith(prefix + "frame ")]
    if (len(frame) != 8 or "joined=1" not in frame[-1].split() or
            "cut=0" not in frame[4].split() or " blobs=1 fences=1" not in frame[1] or
            "timeline=CRTC:" not in frame[2] or prefix + "Binder profile intact" not in rows or
            sum(line.endswith(" complete=1") for line in rows) != 2):
        raise ValueError("incomplete profile or frame join")
    raw = re.findall(rb"(?m)^\[ *[0-9.]+\]\[ *T[0-9]+\] grizzly-composer-exec: (.*)$", data)
    if [line.decode() for line in raw if line.startswith(b"frame ")] not in ([], frame):
        raise ValueError("unexpected frame evidence")
    details = []
    for line in raw:
        if line.startswith(b"TE "):
            match = re.fullmatch(rb"TE (\d+\.\d{6}) cpu=(\d+) tid=\d+ (\w+) [0-9a-f]+ [0-9a-f]+", line)
            if not match or len(details) >= 32:
                raise ValueError("invalid TE detail")
            details.append(tuple(x.decode() for x in match.groups()))
    field = frame[0].partition(" te=")[2]
    return decode(field) if field else {"unavailable": "missing"}, details


def classify(row, details):
    if "unavailable" in row:
        return "unavailable"
    cpus = {}
    for time, cpu, _ in details:
        if cpus.setdefault(time, cpu) != cpu:
            return "ambiguous"
    if row["flags"] & 0xf8:
        return "ambiguous"
    if row["result"].endswith("get-error"):
        return row["result"]
    if row["result"] in ("immediate-change", "queued-change"):
        return "count-changed"
    if not row["reads"]:
        return "unobserved"
    # No pre-clear bit value, caller identity or one-to-one event linkage.
    # Preserve all counters in JSON without guessing a cause from totals.
    if not row["irq_reads"]:
        return "outside-sample-only"
    return "timeout-with-irq-sample"


def self_test():
    assert "flags" in runpy.run_path(str(HERE / "decode-stock-composer-te.py"))["FIELDS"]
    row = dict(result="queued-change", flags=0, reads=1, irq_reads=0)
    assert classify(row, []) == "count-changed"
    for flag in (8, 16, 32, 64, 128):
        assert classify(dict(row, flags=flag), []) == "ambiguous"
    assert classify(row, [("1", "0", "read"), ("1", "1", "clear")]) == "ambiguous"
    assert classify(dict(row, result="timeout"), [("1", "0", "clear")]) == "outside-sample-only"


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--self-test", action="store_true")
    parser.add_argument("--require-tag", type=Path)
    parser.add_argument("--json", action="store_true")
    parser.add_argument("console", type=Path, nargs="?")
    args = parser.parse_args()
    if args.self_test:
        self_test()
        sys.exit(0)
    if not args.require_tag:
        parser.error("--require-tag PATH is required")
    try:
        data = args.console.read_bytes() if args.console else sys.stdin.buffer.read()
        row, details = verified(data, args.require_tag.read_text().strip())
        verdict = classify(row, details)
        print(json.dumps(dict(verdict=verdict, row=row, sites=[d[2] for d in details]))
              if args.json else verdict)
    except (ValueError, OSError, subprocess.SubprocessError) as error:
        sys.exit(f"unusable: {error}")
