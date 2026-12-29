#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Enumerate one disable against one queued enable. Optional private replay."""
from collections import Counter
from itertools import product
from pathlib import Path
import re
import runpy
import sys

HERE = Path(__file__).parent
PC = runpy.run_path(str(HERE / "decode-stock-callers.py"))["decode"]
VO = runpy.run_path(str(HERE / "decode-stock-vblank.py"))["with_callers"]
PO = runpy.run_path(str(HERE / "decode-stock-pm-outcome.py"))["decode"]
SITES = ("pc_a", "pc_b", "pc_c")


class Replay:
    """Track branch decisions only. A put site carries no proof of a drop."""

    def __init__(self):
        self.pending = self.enabled = False
        self.events = []
        self.calls = Counter()

    def emit(self, site, value=0, idle=False):
        self.events.append((site, value, idle))
        if site in SITES:
            self.calls[site, idle] += 1

    def enable(self, active, queued=True):
        self.emit("vo_dup", int(self.enabled))
        assert not self.enabled  # scope excludes duplicate active enables
        self.emit("pm_active", active)
        if active > 0:
            self.enabled = True
        else:
            self.pending = True
            self.emit("pm_queue")
            self.emit("vo_queue", int(queued))

    def decide(self):
        self.emit("vo_pending", int(self.pending))
        if self.pending:
            self.pending = False
            self.enabled = True
        else:
            self.emit("pc_a")
            self.emit("vo_worker_ret", 0)

    def disable(self, idle, temp=1):
        self.emit("vo_cancel", int(self.pending), idle)
        if self.pending:
            self.pending = False
            return
        self.emit("vo_enabled", int(self.enabled), idle)
        self.enabled = False
        self.emit("vo_temp", temp, idle)
        if temp > 0:
            self.emit("pc_b", idle=idle)
        self.emit("pc_c", idle=idle)
        self.emit("vo_final_ret", 0, idle)

    def race(self, cut, result=0, temp=1, idle=True):
        # Insert disable before get, during get, before lock or after decision.
        self.enable(0)
        steps = [lambda: self.emit("pm_worker"), lambda: self.emit("vo_get", result),
                 self.decide]
        steps.insert(cut, lambda: self.disable(idle, temp))
        for step in steps:
            step()


def history(cut, contexts, result=0, idle_cancel=True):
    r = Replay()
    for idle in contexts[:2]:
        r.enable(1)
        r.disable(idle)
    r.race(cut, result, idle=idle_cancel)
    r.enable(1)
    r.disable(contexts[2])
    return r


def project(r):
    return tuple((r.calls[s, True], r.calls[s, False]) for s in SITES)


def matches_v121(target, events):
    # PC misses the context of a disable that takes no put branch. Vary it
    # independently of the three other disables and the worker get result.
    by_cut = Counter()
    exact = []
    for args in product(range(4), product((False, True), repeat=3), (0, -5), (False, True)):
        r = history(*args)
        if project(r) == target:
            by_cut[args[0]] += 1
            if events == r.events:
                exact.append(args)
    return (by_cut == {0: 4, 1: 4, 2: 4} and len(events) == 34 and
            exact == [(1, (True, True, True), 0, False)])


def test():
    target = ((0, 1), (3, 0), (3, 0))
    for cut, result, idle in product(range(3), (0, -5), (False, True)):
        r = history(cut, (True, True, True), result, idle)
        assert project(r) == target
        assert matches_v121(target, r.events) == (cut == 1 and result == 0 and not idle)
    events = history(1, (True, True, True), idle_cancel=False).events
    assert events[20:23] == [("pm_worker", 0, False), ("vo_cancel", 1, False),
                             ("vo_get", 0, False)]
    assert not matches_v121(target, events[:-1])
    assert not matches_v121(target, events[:21] + events[22:])
    for result in (0, -5):
        for cut in range(4):
            r = history(cut, (True, cut == 3, cut == 3), result)
            assert project(r) == (((0, 1), (1, 2), (1, 2)) if cut < 3 else
                                  ((0, 0), (4, 0), (4, 0)))
            assert not r.enabled and not r.pending
            assert ("vo_pending", int(cut == 3), False) in r.events
            assert ("vo_cancel", int(cut < 3), True) in r.events
    for temp in (-5, 0, 1):
        r = Replay()
        r.race(3, temp=temp)
        assert project(r) == ((0, 0), (int(temp > 0), 0), (1, 0))
    r = Replay()
    r.disable(True)  # warning continued without any matching retained get
    assert project(r) == ((0, 0), (1, 0), (1, 0))
    r = Replay()
    r.enable(-5, queued=False)
    assert r.pending and not r.calls  # queue result alone doesn't run a worker
    r = Replay()
    r.enable(0)
    r.emit("pm_worker")
    r.disable(True)
    r.enable(0)  # a second request can set the same bit
    r.emit("vo_get", 0)
    r.decide()
    assert r.enabled and not r.calls
    r.disable(True)
    # A second queued invocation may see clear without a second cancellation.
    r.emit("pm_worker")
    r.emit("vo_get", 0)
    r.decide()
    assert project(r) == ((0, 1), (1, 0), (1, 0))
    print("Cancellation, worker-first, failed get, warning and pending reuse passed")


def saved(work, version):
    """Regression against specific already verified captures, never a join."""
    base = work / f"grizzly-v{version}-trial"
    tag = (work / f"grizzly-v{version}-puts" / "tag").read_bytes().strip()
    direct, android = [(base / f).read_bytes() for f in ("ramoops.local", "latest.local")]
    assert tag and direct.count(b"grizzly-retain: boot " + tag + b" ") == 1
    assert len(direct) >= 65536 and direct[-65536:] in android

    def rows(data):
        return re.findall(r"grizzly-composer-exec: ((?:PH|PC|VO|PU|PZ|PO) .*)",
                          data.decode(errors="replace"))

    a = rows(direct)
    assert a == rows(android)
    ph = [line for line in a if line.startswith("PH ")]
    assert len(ph) == 42
    assert ph[0] == ("PH on=1 pre=9 post=47 lost=0/15" if version in (119, 121) else
                     "PH on=1 pre=9 post=44 lost=0/12")
    assert [line.split()[-2:] for line in ph if " pm_" in line and
            line.split()[-2] in ("pm_active", "pm_queue", "pm_worker")] == [
        ["pm_active", "1"], ["pm_active", "1"], ["pm_active", "0"],
        ["pm_queue", "0"], ["pm_worker", "0"]]
    block = [line for line in a if line.startswith(("PC ", "VO "))]
    counts = PC(block[:1])
    target = tuple((counts["idle_hits"][s], counts["task_hits"][s]) for s in SITES)
    if version == 121:
        detail = [line for line in a if not line.startswith("PH ")]
        assert detail[2:-1] == block
        outcome = PO(detail[:2] + detail[-1:])
        for site in ("raw", "norm"):
            assert outcome[site]["zero"] == outcome[site]["total"] == 11
        assert outcome["zero_task"]["total"] == 41
        assert outcome["zero_task"]["idle_hits"] == dict(put=6, raw=6, norm=6)
        assert outcome["pairing"] == "unavailable" and outcome["drop"] == "unproven"
        report = VO(block)
        assert not report["tied_us"] and report["caller_counts_checked"]
        events = [(e["site"], e["value"], e["tid"] == 0) for e in report["events"]]
        assert matches_v121(target, events)
        assert report["ownership"] == "unproven" and report["pairing"] == "unavailable"
        print("v121 PC fits 12/128 histories, VO fits one, PO does not prove a drop")
        return
    # The raced disable is idle in the v120 witness. For cancellation its
    # context is invisible to PC. Try every context for the other three.
    matches = [(cut, ctx) for cut in range(4) for ctx in product((False, True), repeat=3)
               if project(history(cut, ctx)) == target]
    cuts = Counter(cut for cut, _ in matches)
    if version == 119:
        assert len(block) == 1 and cuts == {0: 3, 1: 3, 2: 3}
    else:
        report = VO(block)
        events = [(e["site"], e["value"], e["tid"] == 0) for e in report["events"]]
        assert matches == [(3, (True, True, True))] and events == history(*matches[0]).events
        assert report["ownership"] == "unproven" and report["pairing"] == "unavailable"
    print(f"v{version} shared caller counts {target}, examples per cut {dict(cuts)}")


if __name__ == "__main__":
    if not __debug__ or len(sys.argv) > 2:
        sys.exit("Run without -O: test-vblank-cancellation.py [PRIVATE_WORK_DIR]")
    test()
    if len(sys.argv) == 2:
        for version in (119, 120, 121):
            saved(Path(sys.argv[1]), version)
