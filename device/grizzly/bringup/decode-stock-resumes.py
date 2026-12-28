#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Join v115 supplier stacks after independent boot, profile and frame checks."""
import json
from pathlib import Path
import runpy
import sys

gets = runpy.run_path(str(Path(__file__).with_name("decode-stock-gets.py")))
PREFIXES = tuple(key + " " for key in "OP PV RP LP DX PH RM ST SL SF GT NT RS".split())


def decode(lines):
    if any(not s.startswith(PREFIXES) for s in lines):
        raise ValueError("unexpected diagnostic row")
    stacks = [s for s in lines if s.startswith("RS ")]
    result = gets["decode"]([s for s in lines if not s.startswith("RS ")])
    if not result["topology"]["structural_chain_stable"]:
        raise ValueError("unstable parent or index-zero supplier structure")
    if len(stacks) != 4 or len(result["no_vote"]) != 1:
        raise ValueError("expected four get windows with four resume stacks")

    # Recover the exact RM ordinal and ns times even for the vote-free get.
    # v114 already checked successful nesting, ON stacks and every OFF bound.
    votes = [p for p in result["votes"]["pairs"] if p["domain"] == "203"]
    events, _ = gets["runtime"](lines, votes)
    groups = gets["windows"](lines, events)
    paths = []
    offset = 0
    for i, (row, group) in enumerate(zip(stacks, groups, strict=True), 1):
        kind, tid, _, times, batch = group
        index = [j for j, (_, _, code) in enumerate(batch) if code == "0E4"]
        if len(index) != 1:
            raise ValueError("missing or duplicate index-zero entry")
        j = index[0]
        rm = offset + j + 1
        offset += len(batch)
        # Only the collector can verify raw adjacency and the outlined site.
        # E4, callback stacks and sysfs flags cannot substitute for ESP.
        if row != f"RS {i}/4 tid={tid} rm={rm} hops=ESP":
            raise ValueError("resume stack disagrees with index-zero entry")
        entry, resuming, active, returned = [ns for ns, _, _ in batch[j:j+4]]
        paths.append(dict(get=i, kind=kind, tid=tid, rm=rm,
                          supplier=gets["legacy"]["SUPPLIER"],
                          hops_inner_to_outer=["entry", "supplier", "parent"],
                          entry_ns=entry, resuming_ns=resuming, active_ns=active,
                          return_ns=returned, parent_begin_ns=times[1],
                          vote_observed=i != 3))

    # Leave strict snapshot confirmation and ownership fields untouched.
    return dict(**result, supplier_entry_paths=paths)


if __name__ == "__main__":
    try:
        print(json.dumps(decode(sys.stdin.read().splitlines()), indent=2))
    except ValueError as exc:
        sys.exit(f"Resume evidence unavailable: {exc}")
