#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Bounded counterexamples for dating a TE edge from a latched status bit."""
from itertools import permutations


def histories():
    # One physical transition, possibly delayed before the latch, one posted
    # clear and two ordered, side-effect-free observations of the same bit.
    # No reset, replay, loss of power, other producer or synthetic vblank.
    for order in permutations(("edge", "set", "issue", "clear", "base", "a", "b")):
        pos = order.index
        if not (pos("edge") < pos("set") and pos("issue") < pos("clear")
                and pos("base") < pos("a") < pos("b")):
            continue
        pending = False
        samples = []
        for event in order:
            if event == "set":
                pending = True
            elif event == "clear":
                pending = False
            elif event in ("a", "b"):
                samples.append(pending)
        yield order, tuple(samples)


def check_intervals():
    # Synthetic ticks, baseline at zero and service at +9. Grant a coherent
    # tuple tied to one falling edge and exact conversion to baseline ticks.
    # Shift the entire waveform without moving either software timestamp.
    observations = {}
    for fall in (-8, -6):
        rise, sof, next_fall = fall + 7, fall + 10, fall + 13
        assert fall < rise < sof < next_fall < 9 < next_fall + 7
        intervals = (rise - fall, sof - fall, next_fall - fall)
        high_at_service = rise <= 9 < next_fall
        key = (intervals, high_at_service)
        observations.setdefault(key, set()).add(rise > 0)
        # With an independently dated, same-cycle SOF, the offset would
        # recover the rise. The software IRQ time cannot replace SOF.
        assert sof + intervals[0] - intervals[1] == rise
    assert len(observations) == 1
    assert next(iter(observations.values())) == {False, True}


def check():
    check_intervals()
    stock = set()
    posted = set()
    after_clear = set()
    low_high = set()
    for order, (a, b) in histories():
        pos = order.index
        base = pos("base")
        # Ground truth is deliberately hidden from the observer.
        truth = (base < pos("set"), base < pos("edge"))
        if a and pos("clear") < base:
            stock.add(truth)
        if b and base < pos("issue") < pos("b"):
            posted.add(truth)
        if b and base < pos("clear") < pos("b"):
            after_clear.add(truth)
        if not a and b:
            low_high.add(truth)

    # A late handler sees the same bit for both stale and fresh causes.
    ambiguous = {(False, False), (True, False), (True, True)}
    assert stock == ambiguous
    assert posted == ambiguous
    # Both stronger witnesses date the latch, subject to the model. Neither
    # bounds propagation from the pin to the latch.
    assert after_clear == low_high == {(True, False), (True, True)}
    print("TE freshness: early clear and posted issue ambiguous; "
          "relative intervals ambiguous; latch witnesses do not date the pin")


if __name__ == "__main__":
    check()
