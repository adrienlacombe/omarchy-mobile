#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Validate a separate WX observation without changing the worker veto."""
from itertools import product
import json
from pathlib import Path
import runpy

suite = runpy.run_path(str(Path(__file__).with_name("test-stock-worker.py")))
module, capture, events, cli = (suite[k] for k in ("module", "capture", "events", "cli"))
overlap = module["overlap"]
wr = "WR unavailable reason=rpm-task n=28 stack=3 shared=0 end"
wc = "WC us=150 cpu=0 task=other role=D op=D prior=2 end"
sd = "SD 1/1 tid=11 us=70-140 disables=0 seen=3f3f zero=3f done=3f00 other=0 result=1"
ws = "WS sweep=1/1 gap_us=10 task=same end"
prefix = capture(events, wr) + [wc, sd, ws]
wx = "WX entry=20 roles=7f tokens=E4R0A0X0 end"


def reject(rows):
    suite["reject"](rows, overlap)


def check(before, note, **result):
    rows = before + [note]
    report = overlap(iter(rows))
    assert report == dict(**module["sweep"](before), wx=result)
    assert report["supplier_path"] == report["pairing"] == "unavailable"
    assert report["ownership"] == report["vote"] == report["drop"] == report["causal_link"] == "unproven"
    for parser in ("decode", "diagnostic", "conflict", "sweep"):
        suite["reject"](rows, module[parser])
    for i, row in enumerate(rows):
        reject(rows[:i] + rows[i+1:])
        reject(rows[:i] + [row] + rows[i:])
    for end in range(len(note)):
        reject(before + [note[:end]])


def shapes():
    # Enumerate feasible positions independently by building all sibling widths.
    for count in range(7):
        mask = (1 << (count + 1)) - 1
        for tokens, width in (("E4R0A0X0", 4), ("E4X1", 2)):
            feasible = {(8 + width + sum(widths), 4 + sum(widths[:i]))
                        for widths in product((2, 4), repeat=count) for i in range(count + 1)}
            for n in range(10, 37, 2):
                block = capture(events, wr.replace("n=28", f"n={n}")) + [wc, sd, ws]
                for entry in range(2, 31, 2):
                    rows = block + [f"WX entry={entry} roles={mask:02x} tokens={tokens} end"]
                    if (n, entry) in feasible:
                        assert overlap(rows)["wx"] == dict(entry=entry, roles=f"{mask:02x}", tokens=tokens)
                    else:
                        reject(rows)
    # The independent v128 gets had five roles. Assuming the same membership
    # for the worker would incorrectly rule out its two-sample shortcut.
    check(prefix, "WX entry=8 roles=4f tokens=E4R0A0X0 end", entry=8, roles="4f", tokens="E4R0A0X0")
    reject(prefix + ["WX entry=8 roles=4f tokens=E4X1 end"])


def exercise():
    for task in ("same", "different"):
        block = prefix[:-1] + [ws.replace("same", task)]
        check(block, wx, entry=20, roles="7f", tokens="E4R0A0X0")
        check(block, "WX entry=22 roles=7f tokens=E4X1 end", entry=22, roles="7f", tokens="E4X1")
    for reason in ("task", "damage", "order", "shape", "foreign"):
        for n in ((2, 255) if reason == "foreign" else (1,)):
            check(prefix, f"WX unavailable reason={reason} foreign={n} end", reason=reason, foreign=n)
    for reason, count in (("foreign", "0"), ("foreign", "1"), ("foreign", "256"),
                          ("task", "01"), ("damage", "2"), ("shape", "+1"), ("other", "1")):
        reject(prefix + [f"WX unavailable reason={reason} foreign={count} end"])
    rows = prefix + [wx]
    for old, new in (("entry=20", "entry=19"), ("entry=20", "entry=020"), ("entry=20", "entry=２0"),
                     ("7f", "7F"), ("7f", "ff"), ("7f", "7e"), ("7f", "07f"), ("7f", "01"),
                     ("E4R0A0X0", "E4X0"), (" end", " end "), ("stack=3", "stack=2"),
                     ("shared=0", "shared=1"), ("prior=2", "prior=3"), ("n=28", "n=27"),
                     ("gap_us=10", "gap_us=11"), ("task=other", "task=idle"),
                     ("tid=11", "tid=123"), ("vo_get 0", "vo_get 1")):
        bad = [row.replace(old, new) for row in rows]
        assert bad != rows
        reject(bad)
    damaged = [r.replace("prior=2", "prior=3") for r in prefix]
    reject(damaged + ["WX unavailable reason=shape foreign=1 end"])
    check(damaged, "WX unavailable reason=order foreign=1 end", reason="order", foreign=1)
    # 64 VO, one VO total, WR, WC, six SD, WS and WX fill the input bound.
    full = capture(events + [(us, 0, "vo_cancel", 0) for us in range(221, 278)], wr)
    full += [wc, sd.replace("1/1", "1/6")]
    full += [sd.replace("1/1", f"{i}/6").replace("70-140", f"{i*200}-{i*200+1}") for i in range(2, 7)]
    full += [ws.replace("1/1", "1/6"), wx]
    assert len(full) == 75 and overlap(full)["wx"]["roles"] == "7f"
    reject(full + [wx])
    reject(rows[:-2] + [wx, ws])
    reject(rows + [""])
    reject(rows[:-1] + ["WX unavailable reason=task foreign=1 tokens=E4X1 end"])
    for args in ([], ["--sweep"], ["--overlap", "--sweep"]):
        p = cli(rows, *args)
        assert p.returncode and not p.stdout
    p = cli(rows, "--overlap")
    assert not p.returncode and json.loads(p.stdout) == overlap(rows)
    print("WX membership, positions, bounded failures, companions and strict WR separation passed")


if __name__ == "__main__":
    if not __debug__:
        raise SystemExit("Run without -O")
    shapes()
    exercise()
