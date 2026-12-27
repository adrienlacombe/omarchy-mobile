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


def stop_ack():
    # The worker clears its flag, requests stop and sees a completion.
    # Even grant two exact, atomic, empty snapshots of accepted bursts.
    # Vary when a single potential request is accepted and answered.
    modes = ("held", "late_ack", "queued", "rearm", "other_reader")
    visible = {mode: set() for mode in modes}
    before_drain = set()
    # The current stop takes effect at freeze. A request can be queued
    # upstream before it reaches the monitored acceptance point (issue).
    events = ("freeze", "queue", "issue", "last", "ack", "sample1", "sample2", "release")
    for order in permutations(events):
        pos = order.index
        if not (pos("ack") < pos("sample1") < pos("sample2") < pos("release")
                and pos("queue") < pos("issue") < pos("last")):
            continue
        safe = pos("last") < pos("release")
        fresh = pos("freeze") < pos("ack")
        accepted = pos("issue") < pos("freeze")
        if fresh and accepted:
            before_drain.add(safe)
        # Compare histories with unchanged balanced counts, no pending
        # burst and no observed error on the monitored path.
        samples = tuple((int(pos("issue") < pos(t)), int(pos("last") < pos(t)))
                        for t in ("sample1", "sample2"))
        if fresh:
            visible["other_reader"].add(safe)  # entirely outside both snapshots
        if samples[0] != samples[1] or samples[0][0] != samples[0][1]:
            continue
        if fresh and accepted:
            visible["held"].add(safe)
        if not fresh and accepted:
            visible["late_ack"].add(safe)  # old completion beats this freeze
        if fresh and pos("queue") < pos("freeze"):
            visible["queued"].add(safe)  # stop gates only queue admission
        if fresh and pos("ack") < pos("queue"):
            visible["rearm"].add(safe)  # producer enabled again after ack
    assert before_drain == {True, False}  # freeze alone leaves accepted debt
    assert visible["held"] == {True}
    for mode in modes[1:]:
        assert visible[mode] == {True, False}, mode


def fabric_cut():
    # Grant a perfect admission gate. One accepted request still needs a
    # response. Another may already be waiting on the upstream side.
    empty = set()
    idle = set()
    qualified = set()
    for queued, cancel, return_open in product((False, True), repeat=3):
        for order in permutations(("response", "consume", "sample", "release", "reopen")):
            pos = order.index
            if not (pos("response") < pos("consume") and
                    pos("sample") < pos("release") < pos("reopen")):
                continue
            # A closed return gate parks the response until reopen.
            if not return_open and pos("response") < pos("reopen"):
                continue
            downstream_empty = pos("response") < pos("sample")
            endpoint_idle = pos("consume") < pos("sample")
            # With no cancellation guarantee the parked request can issue
            # against the old address immediately after reopen.
            replay = queued and not cancel
            safe = pos("consume") < pos("release") and not replay
            if downstream_empty:
                empty.add((endpoint_idle, safe))
            if endpoint_idle:
                idle.add((replay, safe))
            if cancel and endpoint_idle:
                qualified.add((return_open, safe))
    assert (False, False) in empty  # return buffered after downstream drain
    assert idle == {(False, True), (True, False)}
    assert qualified == {(True, True)}  # no progress with return closed


def balanced(before, after, modulus):
    # Only meaningful with a known-empty baseline, one contiguous counting
    # epoch, no more issues, and bounded outstanding count below modulus.
    return (after[0] - before[0] - after[1] + before[1]) % modulus == 0


def credit_limit():
    # A full, enabled limiter can admit a replacement as a reply returns.
    # Even perfect occupancy observations on either side can be identical.
    for cap in range(1, 17):
        outcomes = set()
        for order in permutations(("issue", "reply", "sample")):
            debt = cap
            accepted = False
            for event in order:
                if event == "reply":
                    debt -= 1
                elif event == "issue" and debt < cap:
                    debt += 1
                    accepted = True
                elif event == "sample" and debt == cap:
                    outcomes.add(accepted)
        assert outcomes == {False, True}


def layer_completion():
    # Grant a held freeze and one previously accepted read per front end.
    # A and B represent two distinct layers, one per bank. Each contributes
    # one bit, with no overflow or error. Polling and IRQ delivery consume
    # the same status. The observation includes both consumers.
    histories = {}
    # Hidden identities are (generation, reader). For an uncovered reader
    # the main data stream completes while metadata can still be in flight.
    for mode in ("early", "stale", "uncovered", "terminal"):
        source = (0 if mode == "stale" else 1, "data")
        debt = (1, "metadata" if mode == "uncovered" else "data")
        events = ("last_a", "last_b", "event_a", "event_b", "reuse")
        if source != debt:
            events += ("source_last",)
        for order in permutations(events):
            pos = order.index
            if max(pos("event_a"), pos("event_b")) > pos("reuse"):
                continue
            if pos("last_a") > pos("event_a"):
                continue
            terminal = "last_b" if source == debt else "source_last"
            if mode != "early" and pos(terminal) > pos("event_b"):
                continue
            safe = max(pos("last_a"), pos("last_b")) < pos("reuse")
            for a, b in product(("irq", "poll"), repeat=2):
                observations = tuple((e, a if e == "event_a" else b)
                                     for e in order if e.startswith("event"))
                histories.setdefault((mode, observations), set()).add(safe)
    assert len(histories) == 4 * 2 * 4
    for (mode, _), outcomes in histories.items():
        assert outcomes == ({True} if mode == "terminal" else {False, True})

    # A queued trigger can replay after a perfect completion. Preserve the
    # order of the original request, response and terminal notification.
    for frozen in (False, True):
        outcomes = set()
        for replay in (False, True):
            if frozen and replay:
                continue  # Held inhibition prevents a new acceptance.
            events = ("last", "done", "reuse")
            if replay:
                events += ("new_read", "new_last")
            for order in permutations(events):
                pos = order.index
                if not pos("last") < pos("done") < pos("reuse"):
                    continue
                if replay and not pos("done") < pos("new_read") < pos("new_last"):
                    continue
                outcomes.add(not replay or pos("new_last") < pos("reuse"))
        assert outcomes == ({True} if frozen else {False, True})


def check():
    layer_completion()
    sweep()
    stop_ack()
    fabric_cut()
    credit_limit()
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
    print("DC9400: stop, fabric drain, replay and counter aliases checked")


if __name__ == "__main__":
    check()
