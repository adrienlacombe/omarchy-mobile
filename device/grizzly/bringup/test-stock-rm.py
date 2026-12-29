#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Reject ambiguous, malformed and inconsistent RD records."""
from pathlib import Path
import runpy

decode = runpy.run_path(str(Path(__file__).with_name("decode-stock-rm.py")))["diagnostic"]
rm = "RM unavailable"
rd = "RD reason=task get=2 kind=E rows=2 samples=14 task=other event=DD end"


def reject(rows):
    try:
        decode(rows)
    except ValueError:
        return
    raise AssertionError(rows)


assert decode([rm, rd])["ownership"] == "unproven"
for rows in ([], [rm], [rd], [rd, rm], [rm, rd, rd], ["RM 1/1", rd], [rm, rd[:-1]]):
    reject(rows)
for old, new in (("other", "same"), ("DD", "ZD"), ("DD", "D?"), ("=2 ", "=02 "),
                 ("get=2", "get=0"), ("=E", "=-"), ("=14", "=17"), ("=14", "=1"),
                 ("rows=2", "rows=65"), ("get=2", "get=4294967296"), ("=task", "=format"),
                 ("=task", "=nested"), ("=task", "=limit"), ("=task", "=empty")):
    reject([rm, rd.replace(old, new)])
for reason in ("open", "empty", "orphan"):
    index = "1 kind=R" if reason == "open" else "0 kind=-"
    line = f"RD reason={reason} get={index} rows=0 samples=0 task=unknown event=?? end"
    assert decode([rm, line])["reason"] == reason
print("RM rejection pair and consistency checks passed")
