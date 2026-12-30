#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Print a numeric timeline from a matching pair of v127 console copies."""

import argparse
import re
from pathlib import Path

PREFIX = "grizzly-stock-inventory: UFS UIC trace "
CMD = "cmd arg1"
ARGS = CMD + " arg2 arg3"
FIELDS = {
    "dispatch": ARGS,
    "sent": ARGS,
    "read_result": ARGS + " ret",
    "power_result": "ret",
    "irq": "status enable " + CMD,
    "reply": ARGS,
    "power_irq": CMD + " pending",
    "resumed": CMD + " left",
    "expired": CMD,
    "clear": CMD + " ret",
    "cleared": CMD + " ret",
    "signal": CMD,
    "signalled": CMD + " pending",
    "absent": "pending",
}


def require(ok, msg):
    if not ok:
        raise ValueError(msg)


def extract(text, tag):
    marker = "grizzly-retain: boot "
    boot = [line.partition(marker)[2] for line in text.splitlines() if marker in line]
    require(len(boot) == 1 and re.fullmatch(tag + r" [^ ]+", boot[0]), "missing or ambiguous boot")
    require(text.find(marker) < text.find(PREFIX), "trace predates boot")
    return boot, [line.partition(PREFIX)[2] for line in text.splitlines() if PREFIX in line]


def decode(first, second, tag):
    require(re.fullmatch(r"[a-f0-9]{32}", tag), "invalid tag")
    boot, rows = extract(first, tag)
    require((boot, rows) == extract(second, tag), "console mismatch")
    n = len(rows) - 3
    require(0 < n <= 128 and rows[0] == "armed before factory ufs.ko load", "missing trace")
    require(rows[-1] == "profile probes=14 missed=0", "wrong profile")
    result = []
    lanes = 0
    for row in rows[1:-2]:
        match = re.fullmatch(r"([0-9]+)\.([0-9]{6}) uic_([a-z_]+) (.+)", row)
        require(match, "malformed timestamp or event")
        sec, us, event, body = match.groups()
        require(event in FIELDS, "unknown event")
        values = {}
        for field in body.split():
            key, _, value = field.partition("=")
            require(key not in values, "duplicate field")
            fmt = r"0x[0-9a-fA-F]{1,8}" if key not in ("cmd", "left", "ret") else r"-?[0-9]+"
            require(re.fullmatch(fmt, value), "malformed value")
            values[key] = int(value, 0)
        require(list(values) == FIELDS[event].split(), "wrong event fields")
        if "cmd" in values:
            cmd, attr = values["cmd"], values["arg1"]
            if event == "irq" and cmd == 0:
                # v121 recorded cmd=0 with arg1=2. Neither value proves a
                # valid command pointer. Never assign this IRQ to a waiter.
                del values["arg1"]
                event = "irq_unassigned"
            elif attr == 0x15710000:
                require(
                    cmd == 2 and event in ("dispatch", "sent", "irq", "reply", "power_irq"),
                    "unexpected power wait",
                )
            else:
                require(
                    event != "power_irq"
                    and (
                        (cmd == 1 and attr in (0x15870000, 0x15860000))
                        or (cmd == 2 and attr in (0x15800000, 0x15600000))
                    ),
                    "unsupported attribute",
                )
            lanes += event == "dispatch" and attr == 0x15600000
        if event in ("absent", "signalled"):
            require(values["pending"] & 0x400, "missing completion bit")
        if event in ("irq", "irq_unassigned"):
            require(values["status"] & 0x470, "unexpected interrupt status")
        stamp = int(sec) * 1000000 + int(us)
        require(not result or stamp >= result[-1][0], "time regression")
        result.append((stamp, event, values))
    require(
        lanes
        and rows[-2]
        == f"summary entries={n}/{n} matches={n} omitted=0 malformed=0 lost=0 lane_dispatch={lanes}",
        "incomplete trace",
    )
    return result


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    for name in ("direct", "copy", "tag"):
        p.add_argument(name, type=Path)
    args = p.parse_args()
    try:
        timeline = decode(
            args.direct.read_text(errors="replace"),
            args.copy.read_text(errors="replace"),
            args.tag.read_text().strip(),
        )
    except ValueError as exc:
        p.exit(1, f"inconclusive: {exc}\n")
    print("time_us event fields (equal timestamps unordered, no inferred command ownership)")
    for stamp, event, data in timeline:
        print(
            stamp,
            event,
            *[f"{k}={v if k in ('cmd', 'left', 'ret') else hex(v)}" for k, v in data.items()],
        )
