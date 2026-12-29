#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Decode aggregate return classes from one independently verified idle rejection."""
from itertools import islice
import json
from pathlib import Path
import re
import runpy
import sys

zero = runpy.run_path(str(Path(__file__).with_name("decode-stock-zero.py")))
FIELDS = ("total", "zero", "positive", "again", "inval", "othernegative")
COUNT = r"(?:0|[1-9][0-9]?)"
VECTOR = rf"{COUNT}(?:,{COUNT}){{5}}"
SUMMARY = re.compile(rf"PO raw=({VECTOR}) norm=({VECTOR}) end")


def decode(lines):
    rows = list(islice(lines, 4))
    if len(rows) != 3:
        raise ValueError("expected exactly PU, PZ and PO in order")
    diagnostic = zero["decode"](rows[:2])
    # PU counts all observed hits, whereas PZ counts only idle hits.
    marker = zero["pu"]["DIAG"].fullmatch(rows[0])
    hits = dict(zip(zero["pu"]["SITES"], map(int, marker[8].split(","))))
    summary = SUMMARY.fullmatch(rows[2])
    if not summary:
        raise ValueError("invalid PO summary")
    report = dict(zero_task=diagnostic, pairing="unavailable", ownership="unproven",
                  drop="unproven")
    # These are independent site observations. Neither a shared task nor
    # a one-to-one normalization mapping is established by the totals.
    for site, vector in zip(("raw", "norm"), summary.groups()):
        counts = list(map(int, vector.split(",")))
        if counts[0] != sum(counts[1:]) or counts[0] > 96:
            raise ValueError(f"inconsistent PO {site} counts")
        report[site] = dict(zip(FIELDS, counts))
    if report["raw"]["total"] + report["norm"]["total"] > 96:
        raise ValueError("PO capacity exceeded")
    for site in ("raw", "norm"):
        if report[site]["total"] != hits[site]:
            raise ValueError(f"PO {site} disagrees with PU")
    return report


if __name__ == "__main__":
    try:
        print(json.dumps(decode(line.removesuffix("\n") for line in sys.stdin), indent=2))
    except ValueError as exc:
        sys.exit(f"PO unavailable: {exc}")
