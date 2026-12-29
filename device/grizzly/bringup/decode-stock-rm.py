#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Decode only the direct-console RM rejection pair, never a partial resume."""
from itertools import islice
import json
import re
import sys

RD = re.compile(
    r"RD reason=(task|format|limit|nested|start-task|orphan|end-task|end-kind|open|empty)"
    r" get=(0|[1-9][0-9]{0,9}) kind=([ER-]) rows=(0|[1-9][0-9]?)"
    r" samples=(0|[1-9][0-9]{0,2}) task=(same|other|idle|unknown)"
    r" event=([BD0123HYM][EXISRAPD]|\?\?) end")


def diagnostic(rows):
    pair = list(islice(rows, 3))
    if len(pair) != 2 or pair[0] != "RM unavailable" or not (m := RD.fullmatch(pair[1])):
        raise ValueError("expected RM unavailable followed by one complete RD")
    reason, index, kind, count, samples, task, event = m.groups()
    index, count, samples = map(int, (index, count, samples))
    if (index > 0xffffffff or (index == 0) != (kind == "-") or
            (not index and (count or reason not in ("empty", "orphan"))) or
            not count <= samples <= count * 8 or count > 64 or
            count > (samples + 7 * index) // 8):
        raise ValueError("inconsistent RM snapshot")
    tasks = {
        "task": ("other", "idle", "unknown"), "end-task": ("other", "idle", "unknown"),
        "format": ("same", "unknown"), "limit": ("same", "unknown"),
        "start-task": ("idle", "unknown"), "orphan": ("idle", "unknown"),
        "end-kind": ("same", "unknown"), "open": ("unknown",), "empty": ("unknown",),
        "nested": ("same", "other", "idle", "unknown"),
    }
    if (task not in tasks[reason] or
            (reason == "limit" and (count != 64 or event[1] not in "EXRA")) or
            (reason == "format" and event[1] not in "?PD") or
            (reason == "empty" and samples) or
            (reason not in ("task", "format", "limit") and event != "??")):
        raise ValueError("inconsistent RM rejection")
    return dict(reason=reason, get=index, kind=kind, rows=count, samples=samples,
                task=task, event=event, supplier_path="unavailable", ownership="unproven")


if __name__ == "__main__":
    try:
        print(json.dumps(diagnostic(line.rstrip("\n") for line in sys.stdin)))
    except ValueError as exc:
        sys.exit(str(exc))
