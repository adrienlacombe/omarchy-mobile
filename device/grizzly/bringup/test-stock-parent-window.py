#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Replay synthetic WM histories. Optional saved rows predate the WM collector."""
import json
from pathlib import Path
import re
import runpy
import subprocess
import sys

script = Path(__file__).with_name("decode-stock-parent-window.py")
module = runpy.run_path(str(script))
decode = module["decode"]


def wm(events):
    seq = "".join(f"{us:08x}{kind}" for us, kind in events)
    return f"WM n={len(events)} seq={seq} end"


def capture():
    rows = []
    for i, site in enumerate(module["SITES"]):
        value = int(site in ("vo_pending", "vo_enabled", "vo_temp"))
        tid = 21 if i < 3 else 0
        rows.append(f"VO {i+1}/9 us={100+i*10} cpu=1 tid={tid} {site} {value}")
    return rows + [
        "VO total=9 profile=7fff end",
        "WR unavailable reason=parent-active n=6 stack=0 shared=0 end",
        "SD 1/2 tid=15 us=30-40 disables=0 seen=3f3f zero=3f3f done=0 other=0 result=1",
        "SD 2/2 tid=19 us=200-230 disables=1 seen=3f3f zero=3f3f done=0 other=0 result=1",
        wm([(50, "R"), (60, "A"), (190, "P"), (235, "D")]),
    ]


def reject(rows):
    try:
        decode(iter(rows))
    except ValueError:
        return
    raise AssertionError("accepted ambiguous parent window")


def exercise():
    rows = capture()
    report = decode(iter(rows))
    assert report["supplier_path"] == "unavailable"
    assert report["ownership"] == report["drop"] == "unproven"
    assert report["worker_reason"] == "parent-active"
    assert report["sweep"] == dict(index=2, start_us=200, end_us=230)
    assert report["final_to_sweep_us"] == 20
    assert report["parent_statuses"] == [
        dict(status=state, us=us, from_worker_us=us-100, from_final_us=us-180, from_sweep_us=us-200)
        for state, us in zip(("resuming", "active", "suspending", "suspended"), (50, 60, 190, 235))]
    for n in (1, 16, 20):
        tail = wm([(301+i, "RAPD"[i % 4]) for i in range(n)])
        assert len(decode(rows[:-1]+[tail])["parent_statuses"]) == n
    for i in range(len(rows)):
        reject(rows[:i] + rows[i+1:])
        reject(rows[:i+1] + rows[i:])
        if i:
            reject(rows[:i-1] + [rows[i], rows[i-1]] + rows[i+1:])
    for i, old, new in (
            (0, "tid=21", "tid=0"), (1, "tid=21", "tid=22"), (1, "get 0", "get 1"),
            (2, "pending 1", "pending 0"), (3, "cancel 0", "cancel 1"),
            (4, "enabled 1", "enabled 0"), (5, "temp 1", "temp 0"),
            (5, "temp 1", "temp ffffffff"), (6, "cpu=1", "cpu=2"),
            (6, "pc_b", "pc_c"), (7, "tid=0", "tid=1"), (8, "ret 0", "ret 1"),
            (8, "180", "170"), (9, "7fff", "7ffe"), (10, "parent-active", "rpm-task"),
            (10, "n=6", "n=5"), (10, "stack=0", "stack=1"), (10, "shared=0", "shared=1"),
            (11, "30-40", "30-111"), (11, "30-40", "30-205"), (11, "disables=0", "disables=2"),
            (12, "200-230", "180-230"), (12, "200-230", "175-230"), (12, "2/2", "2/3"),
            (12, "done=0", "done=1"), (12, "result=1", "result=0"),
            (13, "n=4", "n=04"), (13, "n=4", "n=3"), (13, "32R", "32X"),
            (13, "3cA", "3CA"), (13, " end", " end extra")):
        bad = rows.copy()
        bad[i] = bad[i].replace(old, new)
        assert bad != rows
        reject(bad)
    for us in (0, 30, 40, 100, 105, 110, 150, 180, 200, 230, 120000000):
        reject(rows[:-1] + [wm([(us, "A")])])
    for tail in ("WM unavailable", wm([]), wm([(300+i, "R") for i in range(21)]),
                 wm([(300, "R"), (300, "A")]), wm([(301, "P"), (300, "D")])):
        reject(rows[:-1] + [tail])
    reject(rows[:11] + [rows[11].replace("1/2", "1/1"), rows[-1]])
    # An otherwise valid failed sweep cannot be skipped to reach success.
    reject(rows[:11] + [rows[11].replace("1/2", "1/3"),
                        "SD 2/3 tid=11 us=182-186 disables=1 seen=1 zero=0 done=0 other=1 result=0",
                        rows[12].replace("2/2", "3/3"), rows[-1]])
    for site in ("vo_cancel", "pm_worker", "vo_dup"):
        reject([r.replace("/9 ", "/10 ").replace("total=9 ", "total=10 ") for r in rows[:9]]
               + [f"VO 10/10 us=191 cpu=1 tid=21 {site} 0", "VO total=10 profile=7fff end"]
               + rows[10:])
    for ok in (True, False):
        text = "\n".join(rows if ok else rows[:-1]) + "\n"
        result = subprocess.run([sys.executable, script], input=text, capture_output=True,
                                text=True, timeout=10)
        if ok:
            assert not result.returncode and json.loads(result.stdout) == report
        else:
            assert result.returncode and result.stderr.startswith("WM unavailable")
    print("Parent timing, bounds, rejection and CLI checks passed")


def copies():
    zero = ["0"] * 18
    idle = zero.copy()
    idle[1:3] = ["1", "1"]
    pc = f"PC total=2 profile=3ffff idle={','.join(idle)} task={','.join(zero)} end"
    tag = b"a"*32
    prefix = b"grizzly-retain: boot " + tag + b" " + b"b"*32 + b"\n"
    blob = prefix + b" "*65536 + b"\n" + b"".join(
        b"grizzly-composer-exec: " + r.encode() + b"\n" for r in [pc, *capture(), "Binder profile intact"])
    paired = module["paired"]
    tail = blob[-65536:]
    assert paired(blob, tail, tag)["caller_counts_checked"]
    for a, b in [(prefix+blob, tail), (blob, tail[1:]), (blob, tail*2),
                 (blob.replace(tag, b"c"*32), tail)] + [
                     (blob.replace(x, y), tail.replace(x, y)) for x, y in (
                         (b"0,1,1", b"1,0,1"), (b"Binder profile intact", b"lost"),
                         (b"WM n=", b"WC n="), (b"WM n=", b"WM unavailable n="))]:
        try:
            paired(a, b, tag)
        except ValueError:
            continue
        raise AssertionError("accepted damaged console pair")


def saved(work):
    for name, gap in (("v125-trial", 33), ("v125-retry", 28), ("v127-trial", 72)):
        trial = work / ("grizzly-" + name)
        tag = (work / ("grizzly-" + name.split("-")[0] + "-worker") / "tag").read_bytes().strip()
        a, b = [(trial / f).read_bytes() for f in ("ramoops.local", "latest.local")]
        assert re.fullmatch(rb"[0-9a-f]{32}", tag)
        assert a.count(b"grizzly-retain: boot ") == a.count(b"grizzly-retain: boot " + tag + b" ") == 1
        assert len(a) >= 65536 and a[-65536:] in b
        direct, copy = [re.findall(r"grizzly-composer-exec: (.*)", s.decode(errors="replace"))
                        for s in (a, b)]
        assert copy and direct[-len(copy):] == copy
        for records in (direct, copy):
            assert "Binder profile intact" in records
            vo = module["worker"]["vo"]["with_callers"](
                [r for r in records if r.startswith(("PC ", "VO "))])
            assert vo["caller_counts_checked"] and not vo["tied_us"]
            rows = [r for r in records if r.startswith(("VO ", "WR ", "SD ", "WM "))]
            reject(rows)
            end = next(e["us"] for e in vo["events"] if e["site"] == "vo_pending")
            final = next(e["us"] for e in vo["events"] if e["site"] == "vo_final_ret" and e["us"] > end)
            for delta in (-1, 1, gap+1):
                report = decode(rows + [wm([(final+delta, "P")])])
                assert report["final_to_sweep_us"] == gap
                assert report["parent_statuses"][0]["from_sweep_us"] == delta-gap
                assert report["supplier_path"] == "unavailable"
        # Exercise the actual console framing with one simulated status.
        marker = re.findall(rb"(?m)^.*?grizzly-composer-exec: SD [1-6]/[1-6] .*$", a)[-1]
        updated = marker + b"\n" + marker.split(b"SD ")[0] + wm([(final+1, "P")]).encode()
        pair = module["paired"](a.replace(marker, updated), b.replace(marker, updated), tag)
        assert pair["final_to_sweep_us"] == gap and pair["caller_counts_checked"]
        print(name, "both saved copies, synthetic WM only, final to sweep", gap, "us")


if __name__ == "__main__":
    if not __debug__ or len(sys.argv) > 2:
        sys.exit("Run without -O: test-stock-parent-window.py [PRIVATE_WORK_DIR]")
    exercise()
    copies()
    if len(sys.argv) == 2:
        saved(Path(sys.argv[1]))
