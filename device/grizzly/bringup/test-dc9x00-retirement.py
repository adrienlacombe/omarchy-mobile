#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Counterexamples and conditional drain proof. No device or register access."""
from itertools import permutations, product


def sweep():
    # Grant exact request and final-response accounting. Read each counter
    # once. A stop request may already have returned when a queued read issues.
    outcomes = set()
    frozen = set()
    for order in permutations(("issue", "last", "sample_req", "sample_last", "release")):
        pos = order.index
        if not (pos("issue") < pos("last") and
                pos("sample_req") < pos("sample_last") < pos("release")):
            continue
        req = int(pos("issue") < pos("sample_req"))
        last = int(pos("last") < pos("sample_last"))
        if req == last:
            safe = pos("last") < pos("release")
            outcomes.add(safe)
            if pos("issue") < pos("sample_req"):
                frozen.add(safe)
    assert outcomes == {False, True}
    assert frozen == {True}


def balanced(before, after, modulus):
    # Only meaningful with a known-empty baseline, one contiguous counting
    # epoch, no more issues, and bounded outstanding count below modulus.
    return (after[0] - before[0] - after[1] + before[1]) % modulus == 0


def check():
    sweep()
    # A tiny width exhausts all initial offsets, wraps and allowed backlogs.
    m = 8
    for req, last, issued in product(range(m), range(m), range(3 * m)):
        for pending in range(min(m, issued + 1)):
            end = ((req + issued) % m, (last + issued - pending) % m)
            assert balanced((req, last), end, m) == (pending == 0)

    # Equal raw values with different starting offsets hide one missing last.
    assert (1, 1) == ((0 + 1) % m, (1 + 0) % m)
    assert not balanced((0, 1), (1, 1), m)
    # No progress cannot expose a request already outstanding at baseline.
    assert balanced((1, 0), (1, 0), m)
    # A full modulus of unreturned requests or a counter reset aliases idle.
    assert balanced((0, 0), (m % m, 0), m)

    # Same visible request/response totals, different outstanding mapping.
    # A second reader outside the counter domain can hide even at balance.
    observations = {}
    for completed, extra in product(("old", "new", "both"), (False, True)):
        outstanding = {"old", "new"}
        if completed == "both":
            outstanding.clear()
        else:
            outstanding.remove(completed)
        counts = (2, 2 - len(outstanding))
        if extra:
            outstanding.add("old")
        observations.setdefault(counts, set()).add("old" not in outstanding)
    assert observations == {(2, 1): {False, True}, (2, 2): {False, True}}

    # A final response can precede output drain. Sample after that response.
    shutdowns = set()
    for order in permutations(("last", "sample", "output_done", "power_off")):
        pos = order.index
        if (pos("last") < pos("sample") < pos("power_off") and
                pos("last") < pos("output_done")):
            shutdowns.add(pos("output_done") < pos("power_off"))
    assert shutdowns == {True, False}
    print("DC9400: stale sweep and counter aliases reproduced; bounded drain checked")


if __name__ == "__main__":
    check()
