#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Decode v114 direct rows after independent boot, profile and frame checks."""
import json
from pathlib import Path
import re
import runpy
import sys

legacy = runpy.run_path(str(Path(__file__).with_name("decode-stock-supplier.py")))
paths = legacy["paths"]
lanes = paths["reset"]["votes"]["lanes"]
MASK = legacy["MASK"]
LINKS = re.compile(rf"SL pre={MASK} post={MASK} stable={MASK} readable={MASK},{MASK} enabled={MASK},{MASK}")


def topology(rows):
    strict = legacy["topology"]([r for r in rows if r.startswith("ST ")])
    links = [r for r in rows if r.startswith("SL ")]
    if not strict or len(links) != 1 or not (m := LINKS.fullmatch(links[0])):
        raise ValueError("missing or malformed topology samples")
    pre, post, stable, ra, rb, ea, eb = map(int, m.groups())
    if (stable & ~(pre & post) or (ra | rb) & 1 or ra & ~pre or rb & ~post or
            ea & ~ra or eb & ~rb or strict["pre"] != (pre & 1 | ea) or
            strict["post"] != (post & 1 | eb) or strict["stable"] != (stable & (1 | (ea & eb)))):
        raise ValueError("contradictory link or runtime PM flags")
    stages = [r for r in rows if r.startswith("SF ")]
    if len(stages) != 1 or not (m := re.fullmatch(r"SF pre=([SLDOR01]{4}) post=([SLDOR01]{4})", stages[0])):
        raise ValueError("missing or malformed topology stages")
    for statuses, structure, readable, enabled in ((m[1], pre, ra, ea), (m[2], post, rb, eb)):
        for i, status in enumerate(statuses):
            bit = 2 << i
            if (bool(structure & bit) != (status != "S") or
                    bool(readable & bit) != (status in "01") or bool(enabled & bit) != (status == "1")):
                raise ValueError("inconsistent topology stage")
    return dict(stages=list(m.groups()), pre=pre, post=post, stable=stable, readable=[ra, rb], enabled=[ea, eb],
                structural_chain_stable=(stable & 3) == 3, strict=strict)


def stamp(us, residual):
    value = int(residual, 16)
    if value >= 1000 or not 0 < us < 120000000:
        raise ValueError("invalid sub-microsecond time")
    return 1000 * us - 500 + value


def ordered(times):
    if any(a >= b for a, b in zip(times, times[1:])):
        raise ValueError("tied or inverted timestamps")


def runtime(lines, votes):
    rm = [s for s in lines if s.startswith("RM ")]
    if not 1 <= len(rm) <= 64:
        raise ValueError("missing or excessive runtime PM rows")
    events = []
    for i, line in enumerate(rm, 1):
        m = legacy["ROW"].fullmatch(line)
        if not m or int(m[1]) != i or int(m[2]) != len(rm):
            raise ValueError("invalid runtime PM sequence")
        tokens = m[4].split(",")
        if len(tokens) > 8:
            raise ValueError("excess runtime PM events in row")
        for token in tokens:
            field = legacy["TOKEN"].fullmatch(token)
            if not field:
                raise ValueError("invalid runtime PM token")
            events.append((int(field[1], 16), int(m[3]), token[8:]))

    # Offsets follow all RM events first and then all 12 DSI0 vote endpoints.
    count = len(events) + len(votes) * 2
    nt = [s for s in lines if s.startswith("NT ")]
    if len(nt) != (count + 31) // 32:
        raise ValueError("missing or incomplete nanosecond timing")
    offsets = []
    for i, line in enumerate(nt, 1):
        n = min(count - len(offsets), 32)
        m = re.fullmatch(rf"NT {i}/{len(nt)} ns=([0-9a-f]{{{n * 3}}})", line)
        if not m:
            raise ValueError("bad nanosecond row")
        offsets.extend(re.findall("...", m[1]))
    stamps = iter(offsets)
    timed = [(stamp(us, next(stamps)), tid, code) for us, tid, code in events]
    ordered([ns for ns, _, _ in timed])
    pairs = [(stamp(p["send_us"], next(stamps)), stamp(p["reply_us"], next(stamps))) for p in votes]
    ordered([ns for pair in pairs for ns in pair])
    return timed, pairs


GET = re.compile(r"GT ([1-8])/([1-8]) kind=([RE]) tid=([1-9][0-9]{0,8}) "
                 r"rm=([1-9][0-9]{0,2}),([1-9][0-9]{0,2}) "
                 r"us=([1-9][0-9]{0,8}(?:,[1-9][0-9]{0,8}){3}) rc=0,0 ns=([0-9a-f]{12})")


def windows(lines, events):
    rows = [s for s in lines if s.startswith("GT ")]
    if len(rows) not in (3, 4):
        raise ValueError("expected three or four complete gets")
    groups = []
    pos = last = 0
    for i, line in enumerate(rows, 1):
        m = GET.fullmatch(line)
        if not m or int(m[1]) != i or int(m[2]) != len(rows):
            raise ValueError("invalid get or unsuccessful return")
        tid, start, count = map(int, m.group(4, 5, 6))
        if start != pos + 1 or pos + count > len(events):
            raise ValueError("clipped or conflicting RM range")
        batch = events[pos:pos+count]
        pos += count
        us = list(map(int, m[7].split(",")))
        times = [stamp(u, r) for u, r in zip(us, re.findall("...", m[8]), strict=True)]
        ordered([last, *times])
        last = times[-1]
        if (batch[0][0] <= times[0] or batch[-1][0] >= last or
                any(t != tid or ns in times for ns, t, _ in batch)):
            raise ValueError("get boundary, task or time conflict")
        groups.append((m[3], tid, us, times, batch))
    if pos != len(events) or "".join(g[0] for g in groups) not in ("RER", "REER"):
        raise ValueError("unassociated events or unexpected get kinds")
    return groups


def no_vote(group, pairs, lines):
    _, tid, us, (start, begin, end, stop), batch = group
    if not pairs[2][1] < start < stop < pairs[3][0]:
        raise ValueError("extra get outside the second DSI0 ON interval")
    reads = lanes["decode"]([s for s in lines if s.startswith(("LP ", "DX "))])["reads"]
    leaves = [r for r in reads if r["operation"] == "leave"]
    if leaves and (len(leaves) != 1 or leaves[0]["tid"] != tid or us[-1] >= leaves[0]["start_us"]):
        raise ValueError("unmatched extra get and lane exit")

    # No vote or stack is fabricated for this get. Check complete index-zero
    # resume, sibling groups and reverse return order around the callback.
    seq = [code for _, _, code in batch]
    if seq[:3] != ["BE4", "DE0", "DR0"]:
        raise ValueError("missing extra backend and parent resume")
    pos = 3
    siblings = []
    seen = False
    while pos < len(seq) and batch[pos][0] < begin:
        role = seq[pos][0]
        if role not in "0123HYM" or role in siblings or (role == "0" and seen):
            raise ValueError("unknown or repeated extra supplier")
        suffix = ["E4", "R0", "A0", "X0"]
        if role == "0":
            seen = True
        else:
            siblings.append(role)
            if seq[pos:pos+2] == [role + "E4", role + "X1"]:
                suffix = ["E4", "X1"]
        if seq[pos:pos+len(suffix)] != [role + k for k in suffix]:
            raise ValueError("incomplete extra supplier")
        pos += len(suffix)
    if (not seen or seq[pos:] != ["DA0", "DX0", "BR0", "BA0", "BX0"] or
            not batch[pos-1][0] < begin < end < batch[pos][0]):
        raise ValueError("incomplete extra parent or backend return")
    return dict(tid=tid, get_us=us[0], got_us=us[-1], siblings=siblings,
                vote_observed=False, domain_owner="unproven")


def decode(lines):
    direct = [s for s in lines if not s.startswith(("ST ", "SL ", "SF ", "GT ", "RM ", "NT "))]
    result = paths["decode"](direct, v112=True)
    links = topology(lines)
    votes = [p for p in result["votes"]["pairs"] if p["domain"] == "203"]
    events, pairs = runtime(lines, votes)
    gets = windows(lines, events)
    enable = result["enable_window"]
    first, last = result["windows"]
    if (not enable or first["results"][0] or last["results"][0] or
            not first["end_us"] < enable["get_us"] < enable["got_us"] < last["start_us"]):
        raise ValueError("missing, competing or failed acquisitions")
    if not first["parent"] or not last["parent"]:
        raise ValueError("absent reset parent callback")
    boundaries = [[w["sync"][0], *w["parent"], w["sync"][1]] for w in (first, last)]
    boundaries.insert(1, [enable["get_us"], *enable["parent_us"], enable["got_us"]])

    # PH is already validated by v112. A clipped post history must still
    # match the visible prefix, including any visible callback boundaries.
    panel = []
    for line in direct:
        if line.startswith("PH ") and not line.startswith("PH on="):
            _, _, stamp_us, _, task, site, value = line.split()
            panel.append((int(stamp_us[3:]), int(task[4:]), site, int(value, 16)))
    retained = [row for row in panel if row[2] in ("pm_get", "pm_got")]
    expected = [(us[j], tid, site, 0) for kind, tid, us, _, _ in gets if kind == "E"
                for j, site in ((0, "pm_get"), (-1, "pm_got"))]
    if retained != expected[:len(retained)] or (not enable["later_rows_lost"] and retained != expected):
        raise ValueError("get disagrees with visible panel history")
    if len(gets) == 4:
        _, tid, us, _, _ = gets[2]
        if us[-1] >= result["votes"]["anchors_us"]["poll"]:
            raise ValueError("extra get after shutdown poll")
        extra_sites = ("pm_get", "pm_begin", "pm_end", "pm_got")
        visible = [row for row in panel if us[0] <= row[0] <= us[-1] and row[2] in extra_sites]
        target = [(ts, tid, site, 0) for ts, site in zip(us, extra_sites)]
        if (visible != target[:len(visible)] or
                (len(visible) < len(target) and target[len(visible)][0] < panel[-1][0])):
            raise ValueError("extra get contradicts retained panel rows")
    extra = [no_vote(gets[2], pairs, direct)] if len(gets) == 4 else []

    named = []
    for i, group in enumerate([gets[0], gets[1], gets[-1]]):
        _, tid, us, (start, begin, end, stop), batch = group
        path = result["on_paths"][i]
        if (us != boundaries[i] or tid != path["tid"] or stop >= pairs[2*i+1][0] or
                (i and start <= pairs[2*i-1][1])):
            raise ValueError("get disagrees with parent, sender or OFF boundary")
        # v113's ordered join is unit-independent. Pass *all* operands in ns,
        # relabel the result and restore its rounded microsecond fields.
        send, reply = pairs[2*i]
        match = legacy["match_window"](batch.copy(), path, dict(send_us=send, reply_us=reply),
                                      [start, stop], [begin, end])
        for key in ("entry", "resuming", "active", "return"):
            ns = match[key + "_us"]
            match[key + "_ns"] = ns
            match[key + "_us"] = (ns + 500) // 1000
        named.append(dict(**match, send_ns=send, reply_ns=reply))
    return dict(**result, named_resumes=named, no_vote=extra, topology=links,
                named_chain_confirmed=links["strict"]["chain_stable"])


if __name__ == "__main__":
    try:
        print(json.dumps(decode(sys.stdin.read().splitlines()), indent=2))
    except ValueError as exc:
        sys.exit(f"Get evidence unavailable: {exc}")
