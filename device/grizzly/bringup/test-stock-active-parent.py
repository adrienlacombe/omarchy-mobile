#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Replay v122's first enable separately from its unobserved worker PM path."""
import os
from pathlib import Path
import re
import runpy
import shlex
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parent
base = runpy.run_path(str(root / "test-stock-entry-trace.py"))
paths = base["decoder"]["gets"]["paths"]
runtime = base["decoder"]["gets"]["legacy"]["runtime"]
vblank = runpy.run_path(str(root / "decode-stock-vblank.py"))["with_callers"]
select = lambda rows, *kinds: [r for r in rows if r.startswith(tuple(k + " " for k in kinds))]


def active_parent(events, tid, start, end):
    # Reject even extra events on other tasks and ties at either boundary.
    group = [(us, task, code) for us, task, code in events if start <= us <= end]
    assert [code for _, _, code in group] == "BE4 DE0 DX1 BR0 BA0 BX0".split()
    assert tid > 0 and all(task == tid and start < us < end for us, task, _ in group)
    assert all(a[0] < b[0] for a, b in zip(group, group[1:]))


def verify(rows):
    # This is a regression for a known two-cycle capture. The production
    # decoder still requires three cycles and a complete callback bracket.
    rp = select(rows, "RP", "PV", "LP", "DX")
    power = paths["reset"]["decode"](rp)
    cycles = [p for p in power["votes"]["pairs"] if p["domain"] == "203"]
    assert [p["on"] for p in cycles] == [1, 0, 1, 0] and not any(p["rc"] for p in cycles)
    assert len(power["windows"]) == 2
    for vote, window in zip(cycles[::2], power["windows"]):
        assert window["sync"][0] < vote["send_us"] < vote["reply_us"] < window["sync"][1]
    try:
        paths["decode"](rp + select(rows, "PH", "OP"), v112=True)
    except ValueError as exc:
        assert str(exc) == "expected three successful DSI0 ON/OFF cycles", exc
    else:
        raise AssertionError("two cycles accepted by three-cycle decoder")
    assert select(rows, "GT", "NT", "RS") == ["GT unavailable", "RS unavailable"]
    panel = select(rows, "PH")
    h = re.fullmatch(r"PH on=1 pre=(\d+) post=(\d+) lost=0/(\d+)", panel[0])
    pre, post, lost = map(int, h.groups())
    assert 3 <= pre <= 16 and lost == max(0, post - 32) and len(panel) == 1 + pre + post - lost
    phase = []
    for i, site in enumerate(("pm_vote", "pm_get", "pm_got"), pre - 3):
        m = re.fullmatch(rf"PH {i} us=([1-9]\d*) cpu=[0-7] tid=([1-9]\d*) {site} 0", panel[i+1])
        assert m
        phase.append(tuple(map(int, m.groups())))
    (vote, tid), (start, caller), (end, result) = phase
    assert tid == caller == result and cycles[0]["reply_us"] < vote < start < end < cycles[1]["send_us"]
    events = runtime(select(rows, "RM"))
    active_parent(events, tid, start, end)
    return events, end, cycles[1]["send_us"]


def active_fixture():
    s = base["s"]
    te, entry, ret, status, be, dc = (s[k] for k in ("te", "entry", "ret", "status", "be", "dc"))
    items = base["fixture"]()
    # Omit the early OFF and middle ON. Make the enable hit an active
    # parent. Keep the two reset paths and second enable unchanged.
    off = items.index(s["s"]["pair"](on=0)[0])
    items[off:items.index(te("pm_got", 0))] = [
        te("pm_vote", 0), te("pm_get"), entry(be), entry(dc, 0), ret(dc, 1),
        status(be, "RESUMING"), status(be, "ACTIVE"), ret(be)]
    return items


def synthetic():
    items = active_fixture()
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / "active"
        subprocess.run([*shlex.split(os.environ.get("CC", "cc")), "-Wall", "-Wextra", "-Werror",
                        "-DFRAME_REPLAY", "-DFRAME_DETAIL", "-DFRAME_RESUME_ENTRY",
                        "-DCLOCK114_SYNTHETIC", root / "stock-composer-frame.c", "-o", exe], check=True)
        verify(base["run"](exe, items))

    good = [(i, 1, c) for i, c in enumerate("BE4 DE0 DX1 BR0 BA0 BX0".split(), 1)]
    active_parent(good, 1, 0, 7)
    for i, (us, tid, code) in enumerate(good):
        for replacement in ([], [good[i]] * 2, [(us, 2, code)], [(us, tid, "0E4")],
                            [(0, tid, code)], [(7, tid, code)], [(us, tid, "DX0")]):
            try:
                active_parent(good[:i] + replacement + good[i+1:], 1, 0, 7)
            except AssertionError:
                continue
            raise AssertionError("altered active-parent bracket accepted")
    print("Active-parent enable, two-cycle refusal and six-event mutations passed")


def saved(work):
    trial = work / "grizzly-v122-trial"
    tag = (work / "grizzly-v122-worker" / "tag").read_bytes().strip()
    direct, android = [(trial / f).read_bytes() for f in ("ramoops.local", "latest.local")]
    assert re.fullmatch(rb"[0-9a-f]{32}", tag)
    assert direct.count(b"grizzly-retain: boot " + tag + b" ") == 1
    assert len(direct) >= 65536 and direct[-65536:] in android

    def records(data):
        return re.findall(r"grizzly-composer-exec: (.*)", data.decode(errors="replace"))

    rows = records(direct)
    # DropBox clips the start of the boot log. Require every collector row.
    other = records(android)
    assert other and rows[-len(other):] == other
    families = "RP PV LP DX PH OP GT NT RS RM SL SF ST PU PZ PC VO PO WR frame".split()
    assert select(rows, *families) == select(other, *families)
    assert len([r for r in rows if r.startswith("frame end ") and " joined=1 " in r]) == 1
    assert "Binder profile intact" in other
    events, end, off = verify(rows)
    assert len(events) == 90 and select(rows, "WR") == ["WR unavailable"]
    visible = vblank(select(rows, "PC", "VO"))["events"]
    markers = [e for e in visible if e["site"] in ("pm_worker", "vo_get", "vo_pending")]
    assert [(e["site"], e["value"]) for e in markers] == [
        ("pm_worker", 0), ("vo_get", 0), ("vo_pending", 1)]
    assert len({e["tid"] for e in markers}) == 1 and markers[0]["tid"] > 0
    start, stop, pending = (e["us"] for e in markers)
    assert end < start < stop < pending < off and stop - start == 25
    assert not any(start <= us <= stop for us, _, _ in events)
    # Later index-zero entries are candidates for the shared stack veto.
    # RM does not retain the stack headers or a worker rejection reason.
    entries = [(i, us) for i, (us, _, code) in enumerate(events, 1) if code == "0E4"]
    assert [i for i, _ in entries] == [8, 42, 70]
    assert entries[0][1] < end < pending < entries[1][1] < off < entries[2][1]
    print("v122 both copies: earlier enable had active parent, 25 us worker path remains unknown")


if __name__ == "__main__":
    if not __debug__ or len(sys.argv) > 2:
        sys.exit("Run without -O: test-stock-active-parent.py [PRIVATE_WORK_DIR]")
    synthetic()
    if len(sys.argv) > 1:
        saved(Path(sys.argv[1]))
