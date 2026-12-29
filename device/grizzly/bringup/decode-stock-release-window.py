#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Compare same-boot backend puts with independently validated v115-style rows."""
import json
from pathlib import Path
import runpy
import sys

root = Path(__file__).parent
resumes = runpy.run_path(str(root / "decode-stock-resumes.py"))
puts = runpy.run_path(str(root / "decode-stock-puts.py"))["decode"]


def position(ns, start, end):
    # Compare only at the coarser clock precision. Never order tied events.
    us = (ns + 500) // 1000
    return "before" if us < start else "after" if us > end else "inside_or_tied"


def decode(rows):
    direct = [r for r in rows if not r.startswith("PU ")]
    result = resumes["decode"](direct)
    release = puts([r for r in rows if r.startswith("PU ")])
    votes = [v for v in result["votes"]["pairs"] if v["domain"] == "203"]
    samples, pairs = resumes["gets"]["runtime"](direct, votes)
    groups = resumes["gets"]["windows"](direct, samples)
    for put in release["puts"]:
        start, end = put["events"][0]["us"], put["events"][-1]["us"]
        put["get_returns"] = [position(times[-1], start, end) for _, _, _, times, _ in groups]
        put["off_transactions"] = [
            dict(send=position(send, start, end), reply=position(reply, start, end))
            for send, reply in pairs[1::2]]
    return dict(acquisitions=result, releases=release, matching_reference="unproven")


if __name__ == "__main__":
    try:
        print(json.dumps(decode(sys.stdin.read().splitlines()), indent=2))
    except ValueError as exc:
        sys.exit(f"Release comparison unavailable: {exc}")
