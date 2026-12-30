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


SD = re.compile(r"SD ([1-6])/([1-6]) tid=([1-9][0-9]{0,9}) us=([1-9][0-9]{0,8})-([1-9][0-9]{0,8}) "
                r"disables=(0|[1-9][0-9]{0,5}) seen=([1-9a-f][0-9a-f]{0,3}) "
                r"zero=(0|[1-9a-f][0-9a-f]{0,3}) done=(0|[1-9a-f][0-9a-f]{0,3}) "
                r"other=(0|[1-9a-f][0-9a-f]{0,3}) result=([01])")
WS = re.compile(r"WS sweep=([1-6])/([1-6]) gap_us=([1-9][0-9]{0,8}) task=(same|different) end")


def check_layers(m):
    # The sweep visits layers 0..5 and 8..13 in order and stops at
    # the first "other" decision. The three outcomes partition seen.
    seen, zero, done, other = (int(x, 16) for x in m.group(7, 8, 9, 10))
    last = 1 << (seen.bit_length() - 1)
    if (seen != ((2 * last - 1) & 0x3f3f) or seen != (zero | done | other)
            or zero & done or (zero | done) & other):
        raise ValueError("invalid SD layer masks")
    success = m[11] == "1"
    if (success and (seen != 0x3f3f or other)) or (not success and other != last):
        raise ValueError("invalid SD layer result")


def sweep(lines):
    """Compare numeric task IDs only. No causal or ownership inference."""
    # Up to 64 VO events, VO total, WR, WC, six SD rows and WS.
    limit = vo["LIMIT"] + 10
    rows = list(islice(lines, limit + 1))
    if not rows or len(rows) > limit or not (ws := WS.fullmatch(rows[-1])):
        raise ValueError("expected one terminal WS comparison")
    index, total, gap = map(int, ws.group(1, 2, 3))
    if index > total:
        raise ValueError("invalid WS index")
    block = rows[:-total-1]
    report = conflict(block)
    wc = report["conflict"]
    if report["shared"] or (wc["task"], wc["role"], wc["op"]) != ("other", "D", "D"):
        raise ValueError("expected a non-idle foreign parent suspended status without shared veto")
    times = {e["us"] for e in vo["decode"](block[:-2])["events"]}
    times.add(wc["us"])
    previous = disables = 0
    for i, row in enumerate(rows[-total-1:-1], 1):
        m = SD.fullmatch(row)
        if not m or int(m[1]) != i or int(m[2]) != total:
            raise ValueError("missing, reordered or invalid SD row")
        tid, start, end, count = map(int, m.group(3, 4, 5, 6))
        if (tid > 0x7fffffff or not disables <= count <= 131072 or
                not previous < start < end < 120000000 or start in times or end in times):
            raise ValueError("invalid SD task, disables or ambiguous time")
        check_layers(m)
        if i == index:
            if (m[11] != "1" or tid == report["tid"] or
                    not start < report["begin_us"] < end < wc["us"] or wc["us"] - end != gap):
                raise ValueError("WS does not match the overlapping successful suspend sweep")
        elif i > index and start <= wc["us"]:
            raise ValueError("intervening suspend sweep")
        previous, disables = end, count
    return dict(**report, sweep=dict(index=index, total=total, gap_us=gap, task=ws[4]))


WX = re.compile(r"WX entry=([1-9][0-9]?) roles=([0-7][0-9a-f]) tokens=(E4R0A0X0|E4X1) end")
WX_UNAVAILABLE = re.compile(r"WX unavailable reason=(foreign|task|damage|order|shape) "
                            r"foreign=([1-9][0-9]{0,2}) end")


def overlap(lines):
    """Retain role-0 tokens only as observations alongside a rejected worker get."""
    limit = vo["LIMIT"] + 11  # Full sweep input followed by exactly one WX.
    rows = list(islice(lines, limit + 1))
    if not rows or len(rows) > limit:
        raise ValueError("missing or oversized overlap block")
    report = sweep(rows[:-1])
    if m := WX_UNAVAILABLE.fullmatch(rows[-1]):
        reason, foreign = m[1], int(m[2])
        if foreign > 255 or (reason == "foreign") != (foreign > 1):
            raise ValueError("inconsistent WX foreign count")
        if reason == "shape" and report["conflict"]["prior"] != 2:
            raise ValueError("WX shape rejection requires a correctly positioned conflict")
        return dict(**report, wx=dict(reason=reason, foreign=foreign))
    if not (m := WX.fullmatch(rows[-1])):
        raise ValueError("expected one terminal WX diagnostic")
    entry, roles, tokens = int(m[1]), int(m[2], 16), m[3]
    if report["stack"] != 3 or report["conflict"]["prior"] != 2 or not roles & 1:
        raise ValueError("WX requires three matched hops, a conflict after DE0 and role 0")

    # Three outer samples precede the supplier groups, five follow. Each
    # sibling contributes two or four samples and cannot straddle role 0.
    before = entry - 4
    after = report["n"] - 8 - before - len(tokens) // 2
    siblings = roles.bit_count() - 1
    if (before % 2 or after % 2 or
            not any(2 * k <= before <= 4 * k and 2 * (siblings - k) <= after <= 4 * (siblings - k)
                    for k in range(siblings + 1))):
        raise ValueError("impossible WX entry, role mask or sample count")
    return dict(**report, wx=dict(entry=entry, roles=m[2], tokens=tokens))


WF = re.compile(r"WF events=([a-zA-Z0-9_+.-]{10,120}) end")
WF_EVENT = re.compile(r"([FOL])([BD0123HYM])([ERAXISPD])([01+.-])([0-9a-z_])")
WF_UNAVAILABLE = re.compile(r"WF unavailable reason=(limit|task|format|order|damage) end")
PRIOR = "0123456789abcdefghijklmnopqrstuvwxyz_"


def foreign(lines):
    """Describe selected conflicts and skipped worker returns without joining them."""
    limit = vo["LIMIT"] + 12  # Full overlap input followed by exactly one WF.
    rows = list(islice(lines, limit + 1))
    if not rows or len(rows) > limit:
        raise ValueError("missing or oversized foreign block")
    report = overlap(rows[:-1])
    if report["wx"].get("reason") != "foreign":
        raise ValueError("WF requires multiple foreign records")
    count = report["wx"]["foreign"]
    if m := WF_UNAVAILABLE.fullmatch(rows[-1]):
        if count > 16 and m[1] != "limit":
            raise ValueError("WF foreign overflow requires a limit rejection")
        return dict(**report, wf=dict(reason=m[1]))
    if count > 16 or not (m := WF.fullmatch(rows[-1])) or len(m[1]) % 5:
        raise ValueError("expected one bounded WF summary")

    if report["stack"] not in (0, 3) or (report["stack"] and not report["n"]):
        raise ValueError("WF detail with incomplete or unanchored worker stack")
    events = []
    previous = seen = skipped = 0
    wc = report["conflict"]
    for i in range(0, len(m[1]), 5):
        event = WF_EVENT.fullmatch(m[1][i:i+5])
        if not event:
            raise ValueError("invalid WF event")
        task, role, op, result, position = event.groups()
        prior = PRIOR.index(position)
        if not previous <= prior <= report["n"] or (op in "XIS") != (result != "."):
            raise ValueError("invalid WF position or result")
        if task == "L":
            if op not in "IS" or skipped == 8:
                raise ValueError("unexpected skipped worker return")
            skipped += 1
        else:
            if not seen and (task, role, op, prior) != ("F", wc["role"], wc["op"], wc["prior"]):
                raise ValueError("WF first conflict disagrees with WC")
            seen += 1
        previous = prior
        events.append(dict(task=task, role=role, op=op, result=result, prior=prior))
    if count != seen:
        raise ValueError("WF foreign count disagrees with WX")
    return dict(**report, wf=dict(events=events, skipped=skipped))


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
    mode.add_argument("--sweep", dest="parse", action="store_const", const=sweep,
                      help="read VO, rejected WR, WC, all SD rows and WS for task comparison")
    mode.add_argument("--overlap", dest="parse", action="store_const", const=overlap,
                      help="read the complete sweep block and WX, retaining the WR rejection")
    mode.add_argument("--foreign", dest="parse", action="store_const", const=foreign,
                      help="read the complete overlap block and WF, retaining both rejections")
    parse = parser.parse_args().parse or decode
    try:
        print(json.dumps(parse(line.removesuffix("\n") for line in sys.stdin), indent=2))
    except ValueError as exc:
        sys.exit(f"WR unavailable: {exc}")
