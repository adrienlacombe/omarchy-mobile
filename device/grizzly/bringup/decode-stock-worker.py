#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Check one ordered VO block and its WR diagnostic from a verified capture."""
import argparse
from itertools import islice
import json
from pathlib import Path
import re
import runpy
import sys

vo = runpy.run_path(str(Path(__file__).with_name("decode-stock-vblank.py")))
ROW = re.compile(r"WR tid=([1-9][0-9]{0,9}) us=([1-9][0-9]{0,8}),([1-9][0-9]{0,8}) "
                 r"hops=ESP seq=([A-Z0-9,]{1,47}) end")
PATHS = {
    "BE4,DE0,DR0,0E4,0R0,0A0,0X0,DA0,DX0,BR0,BA0,BX0": "resume",
    "BE4,DE0,DR0,0E4,0X1,DA0,DX0,BR0,BA0,BX0": "already_active",
}
DISABLE = {"vo_cancel", "vo_enabled", "vo_temp", "pc_b", "pc_c", "vo_final_ret"}
REJECTION = re.compile(r"WR unavailable reason=([a-z-]+) n=(0|[1-9][0-9]?) "
                       r"stack=([0-3]) shared=([01]) end")
REASONS = {
    "repeated", "start-task", "overlap", "orphan", "return-task", "get-error",
    "rpm-task", "rpm-format", "limit", "duplicate-entry", "stack-header",
    "stack-depth", "stack-symbol", "open", "vo", "time", "empty", "backend-active",
    "parent-active", "backend", "parent", "duplicate-role", "entry-index",
    "sibling", "no-index", "outer", "stack-short", "shared",
}


def diagnostic(lines):
    """Parse only the rejection record. No VO join or inferred supplier path."""
    rows = list(islice(lines, 2))
    if rows == ["WR unavailable"]:
        raise ValueError("unclassified legacy rejection")
    if len(rows) != 1 or not (m := REJECTION.fullmatch(rows[0])):
        raise ValueError("expected one canonical WR rejection")
    reason = m[1]
    n, stack, shared = map(int, m.groups()[1:])
    if reason not in REASONS or n > 36:
        raise ValueError("unknown reason or invalid WR count")
    if ((reason == "parent-active" and (n != 6 or stack or shared)) or
            (reason == "backend-active" and (n != 2 or stack or shared)) or
            (reason == "empty" and n != 0) or (reason == "limit" and n != 36) or
            (reason == "shared" and not shared)):
        raise ValueError("inconsistent WR rejection")
    return dict(reason=reason, n=n, stack=stack, shared=shared, supplier_path="unavailable",
                pairing="unavailable", ownership="unproven", vote="unproven", drop="unproven")


def worker_bracket(rows, conflict_us=None):
    block = vo["decode"](rows)
    if block["tied_us"]:
        raise ValueError("ambiguous VO order")
    events = block["events"]
    worker = [e for e in events if e["site"] in ("pm_worker", "vo_get", "vo_pending")]
    if [e["site"] for e in worker] != ["pm_worker", "vo_get", "vo_pending"]:
        raise ValueError("expected one ordered worker get and pending check")
    start, result, pending = worker
    tid, begin, end = start["tid"], start["us"], result["us"]
    if not tid or any(e["tid"] != tid for e in worker) or result["value"] != 0:
        raise ValueError("expected a successful single-task worker get")

    # Cross-task observations inside the time bracket do not identify
    # a request, a transfer of ownership or the reason for a release.
    inside = [e for e in events if begin < e["us"] < end and e["site"] in DISABLE]
    if conflict_us is not None and (not begin < conflict_us < end or
                                    any(e["us"] == conflict_us for e in events)):
        raise ValueError("outside worker get or tied with VO")
    return dict(tid=tid, begin_us=begin, end_us=end, pending=pending["value"],
                disable_observations=inside)


CONFLICT = re.compile(r"WC us=([1-9][0-9]{0,8}) cpu=([0-7]) task=(idle|other) "
                      r"role=([BD0123HYM?]) op=([ERAXISPD?]) prior=(0|[1-9][0-9]?) end")


def conflict(lines):
    """Describe the first foreign record without accepting it as a worker event."""
    rows = list(islice(lines, vo["LIMIT"] + 4))
    if not rows or len(rows) > vo["LIMIT"] + 3 or not (m := CONFLICT.fullmatch(rows[-1])):
        raise ValueError("expected one terminal WC record")
    report = diagnostic(rows[-2:-1])
    us, cpu, prior = map(int, m.group(1, 2, 6))
    if report["reason"] != "rpm-task" or prior > report["n"] or (m[4] == "?") != (m[5] == "?"):
        raise ValueError("inconsistent WC record")
    bracket = worker_bracket(rows[:-2], us)
    return dict(**report, **bracket, causal_link="unproven",
                conflict=dict(us=us, cpu=cpu, task=m[3], role=m[4], op=m[5], prior=prior))


def decode(lines):
    rows = list(islice(lines, vo["LIMIT"] + 3))
    if not rows or len(rows) > vo["LIMIT"] + 2 or not (m := ROW.fullmatch(rows[-1])):
        raise ValueError("expected one terminal WR summary")
    tid, begin, end = map(int, m.group(1, 2, 3))
    sequence = m[4]
    if sequence not in PATHS:
        raise ValueError("unrecognized worker resume sequence")
    bracket = worker_bracket(rows[:-1])
    if (tid, begin, end) != (bracket["tid"], bracket["begin_us"], bracket["end_us"]):
        raise ValueError("WR disagrees with worker get")
    return dict(tid=tid, begin_us=begin, end_us=end, pending=bracket["pending"],
                sequence=sequence.split(","), hops="ESP", supplier_path=PATHS[sequence],
                disable_observations=bracket["disable_observations"], pairing="unavailable",
                ownership="unproven", vote="unproven", drop="unproven")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--diagnostic", dest="parse", action="store_const", const=diagnostic,
                      help="read one WR rejection alone, without inferring a supplier path")
    mode.add_argument("--conflict", dest="parse", action="store_const", const=conflict,
                      help="read VO, rejected WR and WC in order, without attributing the conflict")
    parse = parser.parse_args().parse or decode
    try:
        print(json.dumps(parse(line.removesuffix("\n") for line in sys.stdin), indent=2))
    except ValueError as exc:
        sys.exit(f"WR unavailable: {exc}")
