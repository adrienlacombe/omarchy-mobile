#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Replay the private packed UIC helper with synthetic tracefs, optionally using saved public-field rows."""

import argparse
import os
import re
import runpy
import subprocess as sp
import tempfile
from pathlib import Path

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("helper", type=Path)
parser.add_argument("logs", nargs="*", type=Path)
args = parser.parse_args()
busy = os.environ.get("BUSYBOX", "busybox")
names = re.findall(r"^    stock_ufs_uic_add (uic_\w+) ", args.helper.read_text(), re.MULTILINE)
assert len(set(names)) == len(names) == 14
profile = [f"{n} 3 0" for n in names]
lane = "cmd=2 arg1=0x15600000"
events = [
    "uic_dispatch " + lane + " arg2=0x0 arg3=0x2",
    "uic_sent " + lane + " arg2=0x0 arg3=0x2",
    "uic_resumed " + lane + " left=0",
    "uic_expired " + lane,
    "uic_clear " + lane + " ret=-110",
    "uic_cleared " + lane + " ret=-110",
    "uic_read_result " + lane + " arg2=0x0 arg3=0x2 ret=-110",
    "uic_irq status=0x400 enable=0x470 cmd=0 arg1=0x0",
    "uic_absent pending=0x400",
]
gear = "cmd=1 arg1=0x15870000"
events += [
    "uic_signal " + gear,
    "uic_signalled " + gear + " pending=0x400",
    "uic_resumed " + gear + " left=20",
]
test = [f"2.{i:06d} {s}" for i, s in enumerate(events)]
shell = """
set -eu
. "$1"
ufs_trace_bb=$2
ufs_trace_instance=$PWD
ufs_trace_mount=$PWD
stock_inventory_log() { echo "$*"; }
stock_ufs_uic_trace_dump
"""
decode = runpy.run_path(str(Path(__file__).with_name("decode-stock-uic-window.py")))["decode"]
tag = "a" * 32


def check_pair(output, rows):
    text = "grizzly-retain: boot " + tag + " replay\n"
    text += "grizzly-stock-inventory: UFS UIC trace armed before factory ufs.ko load\n"
    text += "".join("grizzly-stock-inventory: " + line + "\n" for line in output.splitlines())
    result = decode(text, text, tag)
    assert len(result) == len(rows)
    for row, (_, event, data) in zip(rows, result):
        if " uic_irq " in row and " cmd=0 " in row:
            assert event == "irq_unassigned" and "arg1" not in data
    for bad in (
        text.replace("missed=0", "missed=1"),
        text.replace("lost=0", "lost=1"),
        text.replace("cmd=2", "cmd=5", 1),
        text.replace("probes=14", "probes=7"),
        text.replace(tag, "b" * 32),
        text + text,
        text.replace("cmd=2", "cmd=2 cmd=2", 1),
        text.replace("uic_dispatch", "uic_other", 1),
    ):
        try:
            decode(bad, bad, tag)
        except ValueError:
            continue
        raise AssertionError("invalid timeline accepted")
    try:
        decode(text, text.replace("replay", "other"), tag)
    except ValueError:
        return
    raise AssertionError("different boot IDs accepted")


def replay(rows, accept=True, stats=profile, counts=None, loss=False):
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        n = len(rows)
        data = ["# entries-in-buffer/entries-written: " + (counts or f"{n}/{n}")]
        if loss:
            data.append("LOST EVENTS")
        for r in rows:
            t, e, body = r.split(" ", 2)
            data.append(f"private-task-2 [000] d... {t}: {e}: (private-site) {body}")
        (root / "trace").write_text("\n".join(data) + "\n")
        (root / "kprobe_profile").write_text("\n".join(stats) + "\n")
        p = sp.run(
            [busy, "sh", "-c", shell, "test", str(args.helper.resolve()), busy],
            check=False,
            cwd=root,
            text=True,
            capture_output=True,
        )
        assert (p.returncode == 0) == accept, (p.returncode, p.stderr, p.stdout[-180:])
        assert (root / "tracing_on").read_text() == "0\n" and "private-" not in p.stdout
        if accept:
            check_pair(p.stdout, rows)
            assert p.stdout.splitlines()[:-2] == ["UFS UIC trace " + r for r in rows]
            assert p.stdout.endswith("UFS UIC trace profile probes=14 missed=0\n")


replay(test)
replay(test[:1] * 128)
replay(test[:1] * 129, False)
replay(test[1:], False)
replay(test, False, profile[:-1])
replay(test, False, profile[:-1] + profile[:1])
replay(test, False, profile[:-1] + ["uic_absent 3 1"])
replay(test, False, profile[:-1] + ["uic_absent 3 bad"])
replay(test, False, counts="12/14")
replay(test, False, counts="13/13")
replay(test, False, loss=True)
replay(test + ["3.000000 uic_other ret=1"], False)
replay(test + ["3.000000 uic_irq secret=private-name"], False)
for path in args.logs:
    rows = re.findall(
        r"grizzly-stock-inventory: UFS UIC trace (\d+\.\d+ uic_.*)",
        path.read_text(errors="replace"),
    )
    assert rows
    replay(rows)
print(
    f"PASS synthetic timing rows, bounds and integrity, {len(args.logs)} saved streams under a synthetic 14-probe profile"
)

# Mock the stock release and the initial "ufs not loaded" check only.
# Tracefs writes target an isolated temporary directory on every path.
arm = """
set -eu
. "$1"
bbmock() {
    case "$1" in
      uname) echo 6.12.81-android16-6-gf5369e7496cb-ab16467452-4k ;;
      awk) [ "$3" = /proc/modules ] || exit 3 ;;
      *) exit 4 ;;
    esac
}
ufs_trace_bb=bbmock
ufs_trace_mount=$PWD
ufs_trace_events=$PWD/instance/events
ufs_uic_probes=
rc=0
stock_ufs_uic_trace_enable || rc=$?
echo "$rc"
stock_ufs_uic_trace_remove
"""
for i in range(len(names) + 1):
    if i < len(names) and names[i] == "uic_power_result":
        continue  # Unfiltered wrapper has no filter write to fail.
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        events = root / "kprobe_events"
        events.touch()
        paths = [root / "instance/events/grizzly_uic" / n for n in names]
        for j, path in enumerate(paths):
            path.mkdir(parents=True)
            if j == i and names[j] != "uic_power_result":
                (path / "filter").mkdir()
        result = sp.run(
            [busy, "sh", "-c", arm, "test", str(args.helper.resolve())],
            cwd=root,
            text=True,
            capture_output=True,
            check=True,
        )
        assert result.stdout.strip() == ("0" if i == len(names) else "1")
        lines = events.read_text().splitlines()
        seen = names[: i + 1]
        assert [x.split()[0] for x in lines[: len(seen)]] == ["p:grizzly_uic/" + n for n in seen]
        assert lines[len(seen) :] == ["-:grizzly_uic/" + n for n in seen]
        assert all((p / "enable").read_text() == "0\n" for p in paths[: len(seen)])
        assert all(not (p / "enable").exists() for p in paths[len(seen) :])
        if i == len(names):
            filters = {
                n: (p / "filter").read_text()
                for n, p in zip(names, paths)
                if (p / "filter").is_file()
            }
            for n in ("resumed", "expired", "clear", "cleared", "signal", "signalled"):
                f = filters["uic_" + n]
                assert "0x15710000" not in f
                assert all(x in f for x in ("0x15870000", "0x15860000", "0x15800000", "0x15600000"))
            assert filters["uic_absent"].strip() == "pending & 0x400"
print("PASS all filters and partial registration cleanup")
