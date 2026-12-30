#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Compare rejected worker evidence with a parent window or overlap diagnostic."""
import argparse
from itertools import islice
import json
from pathlib import Path
import re
import runpy
import sys

worker = runpy.run_path(str(Path(__file__).with_name("decode-stock-worker.py")))
LIMIT = worker["vo"]["LIMIT"] + 9  # VO total, WR, up to six SD rows and WM
WM = re.compile(r"WM n=([1-9]|1[0-9]|20) seq=((?:[0-9a-f]{8}[RAPD]){1,20}) end")
STATUS = {"R": "resuming", "A": "active", "P": "suspending", "D": "suspended"}
SITES = ("pm_worker", "vo_get", "vo_pending", "vo_cancel", "vo_enabled",
         "vo_temp", "pc_b", "pc_c", "vo_final_ret")


def decode(lines):
    rows = list(islice(lines, LIMIT + 1))
    if not rows or len(rows) > LIMIT or not (wm := WM.fullmatch(rows[-1])):
        raise ValueError("expected one terminal WM summary")
    if len(wm[2]) != 9 * int(wm[1]):
        raise ValueError("WM count mismatch")
    index = next((i for i, line in enumerate(rows) if line.startswith("WR ")), None)
    if index is None or worker["diagnostic"]([rows[index]])["reason"] != "parent-active":
        raise ValueError("expected parent-active rejection")
    bracket = worker["worker_bracket"](rows[:index])
    events = worker["vo"]["decode"](rows[:index])["events"]
    begin = bracket["begin_us"]
    offset = next(i for i, event in enumerate(events) if event["site"] == "pm_worker")
    window = events[offset:offset + len(SITES)]
    if tuple(e["site"] for e in window) != SITES:
        raise ValueError("expected contiguous worker and disable observations")
    disable = window[3:]
    if (bracket["pending"] != 1 or disable[0]["value"] or not disable[1]["value"]
            or disable[2]["value"] <= 0 or disable[-1]["value"]
            or len({(e["cpu"], e["tid"]) for e in disable}) != 1):
        raise ValueError("inconsistent pending, disable or return records")
    final = disable[-1]["us"]
    times = {e["us"] for e in events}
    sweeps = rows[index+1:-1]
    previous = disables = 0
    selected = None
    for i, row in enumerate(sweeps, 1):
        m = worker["SD"].fullmatch(row)
        if not m or int(m[1]) != i or int(m[2]) != len(sweeps):
            raise ValueError("incomplete or reordered SD records")
        worker["check_layers"](m)
        tid, start, end, count = map(int, m.group(3, 4, 5, 6))
        if (tid > 0x7fffffff or not disables <= count <= 131072 or
                not previous < start < end < 120000000 or start in times or end in times):
            raise ValueError("invalid SD fields or ambiguous time")
        times.update((start, end))
        previous, disables = end, count
        if end < begin or selected is not None:
            continue
        if start <= final or m[11] != "1" or any(final < e["us"] < end for e in events):
            raise ValueError("overlapping or unsuccessful next sweep")
        selected = dict(index=i, start_us=start, end_us=end)
    if selected is None:
        raise ValueError("no following SD sweep")

    statuses = []
    last = 0
    for i in range(0, len(wm[2]), 9):
        us = int(wm[2][i:i+8], 16)
        if not last < us < 120000000 or us in times:
            raise ValueError("invalid, tied or unordered parent status")
        # A foreign status inside the get would have vetoed WR. A local
        # parent status would contradict the exact six-sample shortcut.
        if begin < us < bracket["end_us"]:
            raise ValueError("parent status inside parent-active get")
        last = us
        statuses.append(dict(status=STATUS[wm[2][i+8]], us=us, from_worker_us=us-begin,
                             from_final_us=us-final, from_sweep_us=us-selected["start_us"]))
    # The statuses have no ownership identity. Keep WR rejected even when
    # every observed status fits the ordering of a successful suspend.
    return dict(supplier_path="unavailable", ownership="unproven", drop="unproven",
                worker_reason="parent-active", markers_us={e["site"]: e["us"] for e in window},
                sweep=selected, final_to_sweep_us=selected["start_us"]-final,
                parent_statuses=statuses)


def paired(direct, copy, tag, *, overlap=False, foreign=False):
    """Allow a clipped Android copy only with the exact retained 64 KiB tail."""
    if overlap and foreign:
        raise ValueError("choose one diagnostic mode")
    marker = b"grizzly-retain: boot "
    if (not re.fullmatch(rb"[0-9a-f]{32}", tag) or direct.count(marker) != 1
            or not re.search(marker + tag + rb" [0-9a-f]{32}$", direct, re.M)
            or len(direct) < 65536 or copy.count(direct[-65536:]) != 1):
        raise ValueError("unverified trial or mismatched console tail")
    direct_rows, copy_rows = [
        re.findall(r"grizzly-composer-exec: (.*)", blob.decode(errors="replace"))
        for blob in (direct, copy)]
    if not copy_rows or direct_rows[-len(copy_rows):] != copy_rows:
        raise ValueError("collector suffix mismatch")
    prefixes = ("PC ", "VO ", "WR ", "WC ", "WS ", "SD ", "WM ", "WX ", "WF")
    a, b = [[r for r in rows if r.startswith(prefixes)] for rows in (direct_rows, copy_rows)]
    if (not a or a != b or not a[0].startswith("PC ")
            or any(rows.count("Binder profile intact") != 1 for rows in (direct_rows, copy_rows))):
        raise ValueError("missing or inconsistent evidence")
    worker["vo"]["with_callers"]([r for r in a if r.startswith(("PC ", "VO "))])
    if overlap or foreign:
        suffix = a[-3:] if foreign else a[-2:]
        for rows in (direct_rows, copy_rows):
            ends = [r for r in rows if r.startswith("frame end ")]
            if (len(ends) != 1 or [v for v in ends[0].split() if v.startswith("joined=")] != ["joined=1"]
                    or any(r.startswith("frame unavailable") for r in rows)):
                raise ValueError("missing or ambiguous frame join")
            if not any(rows[i:i+len(suffix)] == suffix for i, row in enumerate(rows) if row.startswith("WS ")):
                raise ValueError("missing adjacent overlap diagnostics")
        report = worker["foreign" if foreign else "overlap"](a[1:])
    else:
        report = decode(a[1:])
    return dict(report, caller_counts_checked=True, matching_tail=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument("--copies", type=Path, nargs=3, metavar=("DIRECT", "COPY", "TAG_FILE"))
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--foreign", action="store_true", help="check a WF observation in both copies")
    mode.add_argument("--overlap", action="store_true", help="check a WX observation in both copies")
    args = parser.parse_args()
    if (args.overlap or args.foreign) and not args.copies:
        parser.error("overlap diagnostics require --copies")
    try:
        if args.copies:
            direct, copy, tag = args.copies
            data, expected = direct.read_bytes(), tag.read_bytes().strip()
            if args.overlap or args.foreign:
                decision = runpy.run_path(str(Path(__file__).with_name("check-te-decision.py")))
                decision["verified"](data, expected.decode("ascii"))
            report = paired(data, copy.read_bytes(), expected, overlap=args.overlap, foreign=args.foreign)
        else:
            report = decode(line.removesuffix("\n") for line in sys.stdin)
        print(json.dumps(report, indent=2))
    except (OSError, ValueError) as exc:
        kind = "WF" if args.foreign else "WX" if args.overlap else "WM"
        sys.exit(f"{kind} unavailable: {exc}")
