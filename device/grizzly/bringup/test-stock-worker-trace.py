#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Replay a worker get beside four independent reset/enable windows."""
import os
from pathlib import Path
import runpy
import shlex
import subprocess
import tempfile

root = Path(__file__).resolve().parent
base = runpy.run_path(str(root / "test-stock-entry-trace.py"))
gets, s, stack, sites, control = (base[k] for k in ("gets", "s", "stack", "sites", "control"))
te, entry, status, ret, be, dc, supplier, peer = (
    s[k] for k in ("te", "entry", "status", "ret", "be", "dc", "supplier", "peer"))
worker = runpy.run_path(str(root / "decode-stock-worker.py"))
decode = worker["decode"]
prefix = base["fixture"]()
queued = [te("vo_dup", 0), te("pm_active", 0), te("pm_queue"), te("vo_queue", 1)]
start = te("pm_worker", tid=123)
end = te("vo_get", 0, tid=123)


def fixture(active=False):
    middle = [ret(supplier, 1)] if active else [
        status(supplier, "RESUMING"), status(supplier, "ACTIVE"), ret(supplier)]
    rows = [start, entry(be), entry(dc, 0), status(dc, "RESUMING"), entry(peer),
            ret(peer, 1), entry(supplier), stack([control, *sites, "private_name"]),
            *middle, status(dc, "ACTIVE"), ret(dc), status(be, "RESUMING"),
            status(be, "ACTIVE"), ret(be), end, te("vo_pending", 0),
            te("pc_a", 0), te("vo_worker_ret", 0)]
    worker = [(123, data) for _, data in rows]
    worker.insert(2, te("vo_cancel", 1, tid=128))
    return worker


def run(exe, items, baseline=True, migrate=None, initial=prefix):
    text = gets["trace"](initial + queued + items)
    if migrate is not None:
        src = f"[002] d.... 51.{len(prefix)+len(queued)+migrate:06d}:"
        assert text.count(src) == 1
        text = text.replace(src, src.replace("[002]", "[003]"))
    p = subprocess.run([exe], input=text, capture_output=True, text=True, timeout=15, check=True)
    assert not p.stderr and "joined=1" in p.stdout
    assert all(x not in p.stdout for x in ("private_name", "rpm_resume", "genpd:", "+0x", "/0x"))
    lines = p.stdout.splitlines()
    if baseline:
        rows = [r for r in lines if r.startswith(base["decoder"]["PREFIXES"])]
        result = base["decoder"]["decode"](rows + gets["links"])
        assert [p["vote_observed"] for p in result["supplier_entry_paths"]] == [True, True, False, True]
    return [r for r in lines if r.startswith(("VO ", "WR "))]


def worker_rows(exe, active=False):
    return run(exe, fixture(active))


def exercise(exe):
    def reject(items, reason=None, **kwargs):
        rows = run(exe, items, **kwargs)
        diag = worker["diagnostic"]([r for r in rows if r.startswith("WR ")])
        assert reason is None or diag["reason"] == reason, (reason, diag)
        try:
            decode(rows)
        except ValueError:
            pass
        else:
            raise AssertionError(rows)
        return diag

    def bracket(events):
        return [start, *((123, data) for _, data in events), end, te("vo_pending", 1, tid=123)]

    parent = [entry(be), entry(dc, 0), ret(dc, 1), status(be, "RESUMING"),
              status(be, "ACTIVE"), ret(be)]
    for events, kind in ((parent, "parent-active"), ([entry(be), ret(be, 1)], "backend-active"),
                         ([], "empty")):
        d = reject(bracket(events), kind)
        assert d["n"] == len(events) and not d["stack"] and not d["shared"]
        for i, event in enumerate(events):
            for replacement in ([], [event, event], [ret(be, -22)]):
                mutated = events[:i] + replacement + events[i+1:]
                assert reject(bracket(mutated))["reason"] not in ("parent-active", "backend-active")
            if i:
                swapped = events.copy()
                swapped[i-1], swapped[i] = swapped[i], swapped[i-1]
                assert reject(bracket(swapped))["reason"] not in ("parent-active", "backend-active")
            wrong = bracket(events)
            wrong[i+1] = (124, event[1])
            reject(wrong, "rpm-task")
    reject([start, entry(be), te("vo_get", 0xfffffffb, tid=124)], "rpm-task")
    reject(bracket(parent * 7), "limit")
    reject([start, te("vo_pending", 2, tid=123), end], "vo")
    reject(bracket([entry(be), entry(dc, 0), status(dc, "RESUMING"),
                    status(dc, "ACTIVE"), ret(dc), *parent[3:]]), "no-index")

    # The skipped callback poisons GT. A later index-zero entry then
    # sees an unadvanced get and sets the shared veto, even for a
    # complete worker observed before that later entry.
    earlier = runpy.run_path(str(root / "test-stock-active-parent.py"))["active_fixture"]()
    cut = earlier.index(te("pm_got", 0)) + 1
    assert not reject(bracket([]), "empty", initial=earlier[:cut], baseline=False)["shared"]
    assert reject(bracket([]), "empty", initial=earlier, baseline=False)["shared"]
    assert reject(bracket(parent), "parent", initial=earlier, baseline=False)["shared"]
    for active in (False, True):
        valid = fixture(active)
        rows = run(exe, valid, initial=earlier[:cut], baseline=False)
        assert decode(rows)["supplier_path"] == ("already_active" if active else "resume")
        veto = reject(valid + earlier[cut:], "shared", initial=earlier[:cut], baseline=False)
        assert veto["shared"] and veto["stack"] == 3
        later = earlier.index(base["entry"], cut)
        # Stop just before the next index-zero entry, then include it
        # and its correct stack. The open GT bracket alone is insufficient.
        prior = run(exe, valid + earlier[cut:later], initial=earlier[:cut], baseline=False)
        assert decode(prior)["supplier_path"] == decode(rows)["supplier_path"]
        reject(valid + earlier[cut:later+2], "shared", initial=earlier[:cut], baseline=False)
    damaged = prefix.copy()
    damaged.pop(next(i for i, (_, data) in enumerate(prefix) if data.startswith("<stack")))
    assert reject(fixture(), "shared", initial=damaged, baseline=False)["shared"]
    assert reject(bracket(parent), "parent", initial=damaged, baseline=False)["shared"]
    assert not any(r.startswith("WR ") for r in run(exe, []))
    for active in (False, True):
        items = fixture(active)
        rows = worker_rows(exe, active)
        seq = "0X1" if active else "0R0,0A0,0X0"
        us = 51000000 + len(prefix) + len(queued)
        expected = (f"WR tid=123 us={us},{us + items.index(end)} hops=ESP seq="
                    f"BE4,DE0,DR0,0E4,{seq},DA0,DX0,BR0,BA0,BX0 end")
        assert [r for r in rows if r.startswith("WR ")] == [expected], rows
        report = decode(rows)
        assert report["supplier_path"] == ("already_active" if active else "resume")
        assert [e["site"] for e in report["disable_observations"]] == ["vo_cancel"]
        assert report["pending"] == 0 and report["drop"] == "unproven"
        reject(items * 2, "repeated")
        reject([start] + items)
        reject(items + [end])
        # Every projected transition is required, even when ESP alone matches.
        for j, (_, data) in enumerate(items):
            if data.startswith("rpm_") and supplier + " flags-" not in data:
                reject(items[:j] + items[j+1:])
        reject(items[:1] + [(123, entry(be, 0)[1])] + items[2:])
        reject(items[:1] + [(123, entry("private_name")[1])] + items[2:])
        reject(items[1:])
        reject(items[:items.index(end)])
        for bad in (te("vo_get", 0, tid=124), te("vo_get", 1, tid=123),
                    te("vo_get", 0xfffffffb, tid=123)):
            reject([bad if item == end else item for item in items])
        i = next(j for j, (_, data) in enumerate(items) if data.startswith("<stack"))
        before, after = items[:i], items[i+1:]
        reject(before + after, "stack-header", baseline=False)
        reject(before + [stack(sites + ["private_name"] * 126, tid=123)] + after,
               "stack-depth", baseline=False)
        reject(before + [items[i], before[-1], items[i]] + after, "duplicate-entry")
        reject(before + [stack(sites, tid=124)] + after, baseline=False)
        reject(items, migrate=i, baseline=False)
        assert run(exe, items, migrate=i+1) == rows
        for bad in (sites[::-1], sites[:2], [sites[0], "private_name", *sites[1:]],
                    [sites[0].replace("+0x20", "+0x24"), *sites[1:]]):
            reject(before + [stack(bad, tid=123)] + after)
        # Either order of overlap with an atomic enable makes WR unavailable.
        at = next(i for i, (_, data) in enumerate(prefix) if data.startswith("gte_pm_get:"))
        for pos in (at, at+1):
            reject([start] + prefix[pos:] + items[1:], initial=prefix[:pos], baseline=False)
        # Even unreported siblings must have a unique, complete, successful group.
        peer_at = items.index((123, entry(peer)[1]))
        left, right = items[:peer_at], items[peer_at+2:]
        sibling = items[peer_at:peer_at+2]
        # Check full nesting and refuse an extra sibling.
        peers = [peer, "genpd:2:" + dc, "genpd:3:" + dc, "f190000.disp_smmu",
                 "f7d8000.dsi2host", "f7c0000.dw_mipi_cdphy"]
        full = []
        for name in peers:
            group = [entry(name), status(name, "RESUMING"), status(name, "ACTIVE"), ret(name)]
            full.extend((123, data) for _, data in group)
        fit = full[:20]
        if active:
            fit.extend([(123, entry(peers[-1])[1]), (123, ret(peers[-1], 1)[1])])
        assert decode(run(exe, left + fit + right))["sequence"] == report["sequence"]
        assert decode(run(exe, left + full + right))["sequence"] == report["sequence"]
        reject(left + full + full[:4] + right)
        for invalid in (sibling[:1], sibling[1:], sibling * 2, sibling * 17,
                        [sibling[0], (123, ret(peer, -22)[1])], [entry(peer), sibling[1]]):
            reject(left + invalid + right)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / "worker"
        subprocess.run([*shlex.split(os.environ.get("CC", "cc")), "-Wall", "-Wextra",
                        "-Werror", "-DFRAME_REPLAY", "-DFRAME_DETAIL", "-DFRAME_RESUME_ENTRY",
                        "-DCLOCK114_SYNTHETIC", root / "stock-composer-frame.c", "-o", exe], check=True)
        exercise(exe)
    print("Worker resume, active supplier, sibling validation, stack pairing and independent gets passed")
