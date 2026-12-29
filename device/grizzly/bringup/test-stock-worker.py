#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Synthetic direct-console worker diagnostics, never a cross-boot join."""
import json
from pathlib import Path
import runpy
import subprocess
import sys

script = Path(__file__).with_name("decode-stock-worker.py")
module = runpy.run_path(str(script))
decode, diagnostic = module["decode"], module["diagnostic"]
resume = "BE4,DE0,DR0,0E4,0R0,0A0,0X0,DA0,DX0,BR0,BA0,BX0"
active = "BE4,DE0,DR0,0E4,0X1,DA0,DX0,BR0,BA0,BX0"
summary = "WR tid=123 us=100,200 hops=ESP seq=" + resume + " end"
events = [(90, 0, "vo_cancel", 0), (100, 123, "pm_worker", 0),
          (120, 45, "vo_cancel", 1), (160, 1, "vo_dup", 0),
          (200, 123, "vo_get", 0), (210, 123, "vo_pending", 0),
          (220, 0, "vo_cancel", 0)]


def capture(items, wr=summary):
    n = len(items)
    return [f"VO {i}/{n} us={us} cpu={i % 4} tid={tid} {site} {value:x}"
            for i, (us, tid, site, value) in enumerate(items, 1)] + [
                f"VO total={n} profile=7fff end", wr]


def reject(lines, parse=decode):
    try:
        parse(iter(lines))
    except ValueError:
        return
    raise AssertionError("invalid worker summary accepted")


def cli(lines, *options):
    return subprocess.run([sys.executable, script, *options], input="\n".join(lines) + "\n",
                          capture_output=True, text=True, timeout=10)


def exercise_diagnostic():
    reasons = ("repeated start-task overlap orphan return-task get-error rpm-task rpm-format "
               "limit duplicate-entry stack-header stack-depth stack-symbol open vo time empty "
               "backend-active parent-active backend parent duplicate-role entry-index sibling "
               "no-index outer stack-short shared").split()
    parent = "WR unavailable reason=parent-active n=6 stack=0 shared=0 end"
    for reason in reasons:
        n = {"parent-active": 6, "backend-active": 2, "empty": 0, "limit": 36}.get(reason, 10)
        stack = 0 if reason in ("parent-active", "backend-active", "empty") else 2
        shared = int(reason == "shared")
        row = f"WR unavailable reason={reason} n={n} stack={stack} shared={shared} end"
        result = diagnostic(iter([row]))
        assert result == dict(reason=reason, n=n, stack=stack, shared=shared,
                              supplier_path="unavailable", pairing="unavailable",
                              ownership="unproven", vote="unproven", drop="unproven")
        reject([row])
        reject(capture(events, row))
        reject([row, row], diagnostic)
        if reason in ("parent-active", "backend-active", "empty", "limit"):
            reject([row.replace(f" n={n} ", " n=1 ")], diagnostic)
        if reason in ("parent-active", "backend-active"):
            reject([row.replace("stack=0", "stack=1")], diagnostic)
            reject([row.replace("shared=0", "shared=1")], diagnostic)
    for n in range(len(parent)):
        reject([parent[:n]], diagnostic)
    base = parent.replace("parent-active", "repeated")
    for old, new in (("repeated", "unknown"), ("6", "06"), ("6", "+6"),
                     ("6", "-6"), ("6", "６"), ("6", "37"), ("6", "100"),
                     ("stack=0", "stack=4"), ("stack=0", "stack=00"),
                     ("shared=0", "shared=2"), ("shared=0", "shared=00"),
                     ("repeated", "shared"), (" end", " end "), ("WR", " WR")):
        reject([base.replace(old, new)], diagnostic)
    assert diagnostic([base.replace("stack=0", "stack=3")])["stack"] == 3
    for lines in ([], [summary], capture(events), capture(events, parent),
                  [parent, ""], ["WR unavailable"], ["WR unavailable", parent]):
        reject(lines, diagnostic)
    reject(capture(events, "WR unavailable"))
    good = cli([parent], "--diagnostic")
    assert good.returncode == 0 and json.loads(good.stdout) == diagnostic([parent])
    legacy = cli(["WR unavailable"], "--diagnostic")
    assert legacy.returncode and not legacy.stdout and "unclassified" in legacy.stderr
    bad = cli([parent])
    assert bad.returncode and not bad.stdout
    print("Worker rejection reasons, bounds, clipping and strict mode separation passed")


def exercise_conflict():
    conflict = module["conflict"]
    wr = "WR unavailable reason=rpm-task n=28 stack=3 shared=0 end"
    wc = "WC us=121 cpu=1 task=idle role=B op=I prior=4 end"
    rows = capture(events, wr) + [wc]
    result = conflict(iter(rows))
    assert result["conflict"] == dict(us=121, cpu=1, task="idle", role="B", op="I", prior=4)
    assert (result["tid"], result["begin_us"], result["end_us"], result["pending"]) == (123, 100, 200, 0)
    assert [e["us"] for e in result["disable_observations"]] == [120]
    assert result["causal_link"] == "unproven"
    assert diagnostic([wr]).items() <= result.items()
    reject(rows)
    reject(rows, diagnostic)
    for args in ([], ["--diagnostic"], ["--diagnostic", "--conflict"]):
        refused = cli(rows, *args)
        assert refused.returncode and not refused.stdout
    good = cli(rows, "--conflict")
    assert good.returncode == 0 and json.loads(good.stdout) == result

    for role in "BD0123HYM":
        for op in "ERAXISPD":
            note = wc.replace("role=B op=I", f"role={role} op={op}")
            event = conflict(rows[:-1] + [note])["conflict"]
            assert (event["role"], event["op"]) == (role, op)
    unknown = "WC us=101 cpu=7 task=other role=? op=? prior=0 end"
    assert conflict(rows[:-2] + [wr.replace("n=28 stack=3", "n=0 stack=0"), unknown])[
        "conflict"]["role"] == "?"
    for i in range(len(wc)):
        reject(rows[:-1] + [wc[:i]], conflict)
    for old, new in (("121", "0121"), ("121", "１２１"), ("121", "0"), ("121", "99"),
                     ("121", "100"), ("121", "120"), ("121", "160"), ("121", "200"),
                     ("121", "201"), ("121", "120000000"), ("cpu=1", "cpu=8"),
                     ("cpu=1", "cpu=01"), ("idle", "worker"), ("role=B", "role=4"),
                     ("op=I", "op=N"), ("op=I", "op=?"), ("role=B", "role=?"),
                     ("prior=4", "prior=29"), ("prior=4", "prior=04"), ("prior=4", "prior=-1"),
                     ("prior=4", "prior=４"), ("WC ", " WC "), ("end", "end ")):
        reject(rows[:-1] + [wc.replace(old, new)], conflict)
    for lines in ([], [wc], rows[1:], rows[:-1], rows+[wc], rows+[""], rows[:-2]+[wc, wr],
                  rows[:-1]+[wr, wc], rows[:-2]+[summary, wc], rows[:-3]+[wr, wc],
                  rows[:-2]+[wr.replace("rpm-task", "rpm-format"), wc], rows[:-1]+[wc, summary]):
        reject(lines, conflict)
    for i in (1, 4, 5):
        us, tid, site, value = events[i]
        for replacement in ([], [(us, 124, site, value)], [(us-1, tid, site, value), events[i]]):
            reject(capture(events[:i] + replacement + events[i+1:], wr) + [wc], conflict)
    clean = [events[1], events[4], (210, 123, "vo_pending", 1)]
    reject(capture([(us, 0, site, value) for us, _, site, value in clean], wr) + [wc], conflict)
    reject(capture([clean[0], (200, 123, "vo_get", 1), clean[2]], wr) + [wc], conflict)
    reject(capture([events[0]] * 2 + clean, wr) + [wc], conflict)
    maximum = clean[:1] + [(101+i, 0, "vo_cancel", 0) for i in range(61)] + clean[1:]
    last = wc.replace("121", "199").replace("prior=4", "prior=36")
    full = capture(maximum, wr.replace("n=28", "n=36")) + [last]
    assert conflict(full)["conflict"]["prior"] == 36
    reject(full + [last], conflict)
    reject(full[:-1] + [last.replace("36", "37")], conflict)
    print("Worker conflict-only diagnostics, strict timing, operations and refusal checks passed")


def exercise_sweep():
    sweep = module["sweep"]
    wr = "WR unavailable reason=rpm-task n=28 stack=3 shared=0 end"
    wc = "WC us=150 cpu=0 task=other role=D op=D prior=2 end"
    prefix = capture(events, wr) + [wc]
    success = "seen=3f3f zero=3f done=3f00 other=0 result=1"
    failure = "seen=103f zero=3f done=0 other=1000 result=0"
    sd = [f"SD 1/3 tid=11 us=5-35 disables=0 {success}",
          f"SD 2/3 tid=11 us=70-140 disables=1 {success}",
          f"SD 3/3 tid=12 us=190-215 disables=2 {success}"]
    ws = "WS sweep=2/3 gap_us=10 task=same end"
    rows = prefix + sd + [ws]
    report = module["conflict"](prefix)
    for task in ("same", "different"):
        lines = rows[:-1] + [ws.replace("same", task)]
        expected = dict(**report, sweep=dict(index=2, total=3, gap_us=10, task=task))
        assert sweep(iter(lines)) == expected
        good = cli(lines, "--sweep")
        assert good.returncode == 0 and json.loads(good.stdout) == expected
        for parse in (decode, diagnostic, module["conflict"]):
            reject(lines, parse)
    mixed = cli(rows, "--sweep", "--conflict")
    assert mixed.returncode and not mixed.stdout

    # Valid early exits on unselected sweeps cannot be confused with success.
    for bit in (*range(6), *range(8, 14)):
        last = 1 << bit
        seen = (2 * last - 1) & 0x3f3f
        failed = f"seen={seen:x} zero={seen-last:x} done=0 other={last:x} result=0"
        assert sweep(prefix + [sd[0].replace(success, failed)] + sd[1:] + [ws])
        reject(prefix + [sd[0], sd[1].replace(success, failed), sd[2], ws], sweep)

    for i, row in enumerate(rows):
        reject(rows[:i]+rows[i+1:], sweep)
        reject(rows[:i]+[row]+rows[i:], sweep)
    for i in range(len(ws)):
        reject(rows[:-1]+[ws[:i]], sweep)
    for i, pairs in (
            (-1, (("2/3", "1/3"), ("2/3", "4/3"), ("2/3", "2/2"), ("2/3", "02/3"),
                  ("same", "other"), ("10", "0"), ("10", "010"), ("10", "11"),
                  ("10", "１０"), ("10", "+10"), ("end", "end "))),
            (-2, (("190-", "140-"), ("190-", "139-"), ("190-", "149-"), ("190-", "150-"),
                  ("190-", "160-"), ("215", "120000000"), ("disables=2", "disables=0"),
                  ("disables=2", "disables=131073"), ("3/3", "2/3"), ("3/3", "3/4"))),
            (-3, (("tid=11", "tid=0"), ("tid=11", "tid=123"), ("tid=11", "tid=2147483648"),
                  ("70-", "100-"), ("70-", "101-"), ("70-", "90-"), ("70-", "070-"),
                  ("70-", "140-"), ("70-", "35-"), ("70-", "34-"), ("140 ", "100 "),
                  ("140 ", "150 "), ("140 ", "151 "), ("3f3f", "3F3F"), (success, failure))),
            (-4, (("3f3f", "ffff"), ("3f3f", "3f7f"), ("zero=3f", "zero=3e"),
                  ("done=3f00", "done=3f01"), ("zero=3f", "zero=03f"), ("result=1", "result=0"),
                  ("other=0", "other=1"), ("disables=0", "disables=00"), ("tid=11", "tid=１１"))),
            (-5, (("other", "idle"), ("role=D", "role=B"), ("op=D", "op=S"))),
            (-6, (("shared=0", "shared=1"), ("rpm-task", "rpm-format")))):
        for old, new in pairs:
            mutated = rows.copy()
            assert old in mutated[i]
            mutated[i] = mutated[i].replace(old, new)
            reject(mutated, sweep)
    for bad in ("seen=103f zero=3f done=0 other=1000 result=1",
                "seen=103f zero=3e done=0 other=1001 result=0",
                "seen=103f zero=103e done=0 other=1 result=0",
                "seen=101 zero=1 done=0 other=100 result=0"):
        reject(prefix + [sd[0].replace(success, bad)] + sd[1:] + [ws], sweep)
    # Exact gap agrees, but the selected end ties a VO row.
    reject(prefix + [sd[0], sd[1].replace("-140", "-120"), sd[2], ws.replace("10", "30")], sweep)
    single = prefix + [sd[1].replace("2/3", "1/1"), ws.replace("2/3", "1/1")]
    assert sweep(single)["sweep"]["index"] == 1
    full = capture([(100, 123, "pm_worker", 0)] + [(101+i, 0, "vo_cancel", 0) for i in range(61)]
                   + [(200, 123, "vo_get", 0), (210, 123, "vo_pending", 1)], wr)
    full += [wc.replace("150", "190"), f"SD 1/6 tid=11 us=70-180 disables=0 {success}"]
    full += [f"SD {i}/6 tid=11 us={100*i+20}-{100*i+50} disables=0 {success}" for i in range(2, 7)]
    full += [ws.replace("2/3", "1/6")]
    assert sweep(full)["sweep"]["total"] == 6
    reject([""] + full, sweep)
    print("Worker suspend comparison, ordered sweep masks, timing, clipping and vetoes passed")


def exercise():
    rows = capture(events)
    report = decode(iter(rows))
    assert report["supplier_path"] == "resume" and report["sequence"] == resume.split(",")
    assert report["pending"] == 0 and report["hops"] == "ESP"
    assert (report["tid"], report["begin_us"], report["end_us"]) == (123, 100, 200)
    assert [e["row"] for e in report["disable_observations"]] == [3]
    assert report["ownership"] == report["drop"] == report["vote"] == "unproven"
    assert report["pairing"] == "unavailable"
    good = cli(rows)
    assert good.returncode == 0 and json.loads(good.stdout) == report
    bad = cli(rows[:-1])
    assert bad.returncode and not bad.stdout and "WR unavailable" in bad.stderr

    clean = [events[1], events[4], (210, 123, "vo_pending", 1)]
    other = decode(capture(clean, summary.replace(resume, active)))
    assert other["supplier_path"] == "already_active" and other["pending"] == 1
    assert not other["disable_observations"]
    maximum = clean[:1] + [(101+i, 0, "vo_cancel", 0) for i in range(61)] + clean[1:]
    assert len(decode(capture(maximum))["disable_observations"]) == 61
    reject(capture(maximum + [events[-1]]))

    for lines in ([], [summary], rows[:-1], rows[:-2]+[summary], rows+[summary],
                  [summary]+rows, ["PC total=0"]+rows, rows+[""], rows[1:],
                  rows[:-2]+[rows[-2].replace("7fff", "7ffe"), summary]):
        reject(lines)
    for n in range(len(summary)):
        reject(rows[:-1] + [summary[:n]])
    for old, new in (("tid=123", "tid=0"), ("123", "0123"), ("123", "１２３"),
                     ("123", "124"), ("100", "99"), ("200", "199"), ("100", "0100"),
                     ("ESP", "EPS"), ("ESP", "CSP"), (" end", " end "),
                     ("0E4", "1E4"), ("0X0", "0X1"), ("0R0,0A0", "0A0,0R0"),
                     ("DE0", "DE4"), ("BX0", "BX1"), ("BX0", "BX0,BX0")):
        reject(rows[:-1] + [summary.replace(old, new)])
    for path in (resume, active):
        tokens = path.split(",")
        for i in range(len(tokens)):
            for change in ([], [tokens[i]] * 2):
                wrong = ",".join(tokens[:i] + change + tokens[i+1:])
                reject(rows[:-1] + [summary.replace(resume, wrong)])

    for i in (1, 4, 5):
        us, tid, site, value = events[i]
        reject(capture(events[:i] + events[i+1:]))
        reject(capture(events[:i] + [(us, 124, site, value)] + events[i+1:]))
        reject(capture(events[:i] + [(us-1, tid, site, value)] + events[i:]))
    for value in (1, 0xfffffffb):
        reject(capture([clean[0], (200, 123, "vo_get", value), clean[2]]))
    reject(capture([clean[0], (180, 123, "vo_pending", 1), clean[1]]))
    reject(capture([events[0], events[0]] + clean))
    reject(capture([clean[0], (100, 0, "vo_cancel", 1)] + clean[1:]))
    print("Worker resume and already-active paths, strict VO bracket, ambiguity and clipping passed")


if __name__ == "__main__":
    exercise()
    exercise_diagnostic()
    exercise_conflict()
    exercise_sweep()
