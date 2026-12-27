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


def check_sof_anchor():
    # Normalized synthetic ticks. Bounds include clock conversion and
    # quantization. Only compare already validated, unwrapped observations.
    def fresh(sof_low, rise_min, sof_max, pin_lag_max, base_high, *,
              same_event=True, common_fall=True, intact=True):
        if not (same_event and common_fall and intact):
            return False
        if None in (sof_low, rise_min, sof_max, pin_lag_max, base_high):
            return False
        if min(rise_min, sof_max, pin_lag_max) < 0:
            return False
        return sof_low + rise_min - sof_max - pin_lag_max > base_high

    # Perfectly dated SOF, same cycle. The two possible rises are -1 and +1.
    assert not fresh(2, 7, 10, 0, 0)
    assert fresh(4, 7, 10, 0, 0)
    # A one-tick uncertainty in any term erases the entire positive margin.
    for bounds in [(3, 7, 10, 0, 0), (4, 6, 10, 0, 0), (4, 7, 11, 0, 0),
                   (4, 7, 10, 1, 0), (4, 7, 10, 0, 1)]:
        assert not fresh(*bounds)
    assert not fresh(4, 7, 10, None, 0)
    assert not fresh(None, 7, 10, 0, 0)
    # Repeating waveform: borrowing the next cycle's SOF moves a stale
    # rise from -1 to +12 with unchanged relative intervals.
    next_sof = 2 + 13
    assert next_sof + 7 - 10 == 12
    assert not fresh(next_sof, 7, 10, 0, 0, same_event=False)
    assert not fresh(4, 7, 10, 0, 0, common_fall=False)
    assert not fresh(4, 7, 10, 0, 0, intact=False)
    # Even granting one trigger and one corresponding IRQ, both SOFs
    # fit the same request-to-service bracket. Service is an upper bound.
    request, service = 1, 9
    assert request < 2 < 4 < service
    assert not fresh(request, 7, 10, 0, 0)
    assert service + 7 - 10 > 0  # false positive for the first history


def check():
    check_intervals()
    check_sof_anchor()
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
          "relative intervals ambiguous; SOF identity and uncertainty checked")


if __name__ == "__main__":
    check()
