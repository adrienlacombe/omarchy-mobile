#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Replay v115 supplier entry joins with and without readable sysfs flags."""
import json
from pathlib import Path
import runpy
import subprocess
import sys

script = Path(__file__).with_name("decode-stock-resumes.py")
decode = runpy.run_path(str(script))["decode"]
base = runpy.run_path(str(script.with_name("test-stock-gets.py")))
change = base["change"]
STACKS = ["RS 1/4 tid=21 rm=6 hops=ESP", "RS 2/4 tid=31 rm=24 hops=ESP",
          "RS 3/4 tid=21 rm=42 hops=ESP", "RS 4/4 tid=21 rm=60 hops=ESP"]


def reject(rows):
    try:
        decode(rows)
    except ValueError:
        return
    raise AssertionError("incorrectly accepted supplier entry evidence")


def exercise():
    for focused in (True, False):
        rows = base["fixture"](focused=focused)
        assert decode(rows + STACKS)["named_chain_confirmed"]
        denied = rows[:-3] + base["DENIED"] + STACKS
        result = decode(denied)
        assert not result["named_chain_confirmed"]
        assert result["resume_device_identity"] == result["firmware_owner"] == "unproven"
        paths = result["supplier_entry_paths"]
        assert "".join(p["kind"] for p in paths) == "REER"
        assert [p["vote_observed"] for p in paths] == [True, True, False, True]
        assert [p["rm"] for p in paths] == [6, 24, 42, 60]
        assert len(result["named_resumes"]) == len(result["on_paths"]) == 3
        for p in paths:
            assert p["entry_ns"] < p["resuming_ns"] < p["active_ns"] < p["return_ns"] < p["parent_begin_ns"]
            assert p["supplier"] == "genpd:0:f600000.dc9x00"
        assert paths[2]["entry_ns"] == 25950000
        for i in range(len(denied)):
            reject(denied[:i] + denied[i+1:])

    reject(rows)
    reject(base["fixture"](extra=False) + STACKS)
    reject(rows + STACKS[::-1])
    reject(rows + STACKS[:2] + [STACKS[0], STACKS[-1]])
    for line in ["RS unavailable", "RS", STACKS[-1], " RS malformed"]:
        reject(denied + [line])
    for i in range(1, 5):
        for old, new in [("/4", "/3"), ("tid=", "tid=0"), ("rm=", "rm=0"),
                         ("ESP", "-"), ("ESP", "CSP"), ("ESP", "EPS"), ("ESP", "ESP ")]:
            reject(change(denied, f"RS {i}/", old, new))
    for prefix, old, new in [
            ("RS 3/", "tid=21", "tid=31"), ("RS 3/", "rm=42", "rm=6"),
            ("RS 3/", "rm=42", "rm=43"), ("RS 3/", "rm=42", "rm=40"),
            ("SL ", "stable=31", "stable=29"), ("GT 3/", "rc=0,0", "rc=0,1"),
            ("RM 7/", "0E4", "0E0"), ("RM 8/", "0X0", "0X1"), ("OP 2/", "CSP", "ESP")]:
        reject(change(denied, prefix, old, new))
    cli = subprocess.run([sys.executable, str(script)], input="\n".join(denied),
                         text=True, capture_output=True, check=True)
    assert json.loads(cli.stdout) == result
    print("v115 four entry stacks, vote-free enable, independent flag checks and invalid joins passed")


if __name__ == "__main__":
    exercise()
