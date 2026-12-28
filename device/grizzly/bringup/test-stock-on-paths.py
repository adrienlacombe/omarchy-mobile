#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Test direct DSI0 ON row joins without needing a device or private capture."""
import json
from pathlib import Path
import runpy
import subprocess
import sys

script = Path(__file__).with_name("decode-stock-on-paths.py")
module = runpy.run_path(str(script))
decode = module["decode"]


def fixture(focused=True):
    rows = []
    sends = []

    def notes(kind, seq):
        for i, (us, site) in enumerate(seq, 1):
            rows.append(f"{kind} {i}/{len(seq)} us={us} cpu=1 tid=21 {site}")

    notes("DX", [(100, "close 0"), (180, "begin 0"), (190, "end 0"),
                 (310, "poll 0"), (311, "read 0"), (312, "status 0"), (313, "off 0"),
                 (314, "first 0"), (315, "second 0"), (316, "return 0"),
                 (500, "close 0"), (580, "begin 0"), (590, "end 0")])
    notes("LP", [(300, "state 1"), (301, "direct 0"), (310, "poll 0"),
                 (316, "return 0"), (320, "end 0")])
    notes("RP", [(base + n * 9, site + " 0") for base in (100, 500)
                 for n, site in enumerate(("rp_be", "rp_sync", "pm_begin", "pm_end",
                                            "rp_syncret", "rp_begot", "rp_fe", "rp_fegot"), 1)])
    votes = []
    for i, us in enumerate([120, 200, 220, 400, 520, 600]):
        if not focused:
            votes.extend([(us-4, 17, "send 200 1 0"), (us-3, 18, "reply 200 1 0")])
        on = 1 - i % 2
        tid = 31 if us == 220 else 21
        if on:
            sends.append((len(votes) + 1, us, tid))
        votes.extend([(us, tid, f"send 203 {on} 0"), (us+1, 41, f"reply 203 {on} 0")])
    rows.append("PV dsi0=12 total=84 events=12,12,16,16,12,16,0" if focused else "PV count=24")
    for i, (us, tid, body) in enumerate(votes, 1):
        rows.append(f"PV {i} us={us} cpu=2 tid={tid} {body}")
    for i, (pv, us, tid) in enumerate(sends, 1):
        path = "GET" if i == 2 else "GRSBXD"
        rows.append(f"OP {i}/3 pv={pv} us={us} cpu=2 tid={tid} depth=9 path={path}")
    return rows


def reject(rows, *, v112=False):
    try:
        decode(rows, v112=v112)
    except ValueError:
        return
    raise AssertionError(rows)


def change(rows, old, new, kind="OP "):
    out = [s.replace(old, new) if s.startswith(kind) else s for s in rows]
    assert out != rows
    return out


def check_hops(rows, panel):
    legacy = change(change(rows, "GRSBXD", "PGRRRUBXD"), "GET", "PGRRRUBAT")
    assert "hops_inner_to_outer" not in decode(legacy)["on_paths"][0]
    reject(legacy, v112=True)
    tagged = legacy[:-3] + [line + " hops=" + hops for line, hops in
                            zip(legacy[-3:], ("CSP", "CPS", "-"), strict=True)]
    reject(tagged)
    result = decode(tagged + panel, v112=True)
    assert result["resume_device_identity"] == result["firmware_owner"] == "unproven"
    assert result["enable_window"]["parent_us"] == [225, 227]
    assert [p["hops_inner_to_outer"] for p in result["on_paths"]] == [
        ["callback", "supplier", "parent"], ["callback", "parent", "supplier"], None]
    for pair, kind in (("CSS", "supplier"), ("CPP", "parent")):
        same = decode(change(tagged, "CSP", pair), v112=True)
        assert same["on_paths"][0]["hops_inner_to_outer"] == ["callback", kind, kind]
    for pos in (-1, -2, -3):
        mixed = tagged.copy()
        mixed[pos] = legacy[pos]
        reject(mixed, v112=True)
        reject(mixed)
    for hops in ("", "CS", "CSPP", "CPX", "csp", "SCP", "C-S", "CSP hops=-", "CSP "):
        reject(change(tagged, "CSP", hops), v112=True)
    for bad in ("-", "GRR", "RGRR", "RRRR", "RRRGR"):
        reject(change(tagged, "PGRRRUBAT", bad), v112=True)
        unknown = change(change(tagged, "CPS", "-"), "PGRRRUBAT", bad)
        assert decode(unknown, v112=True)["on_paths"][1]["hops_inner_to_outer"] is None
    for i in range(len(tagged)):
        reject(tagged[:i] + tagged[i+1:], v112=True)
    return tagged


def cli(rows, *args):
    return subprocess.run([sys.executable, str(script), *args], input="\n".join(rows),
                          capture_output=True, text=True)


def exercise():
    for focused in (True, False):
        rows = fixture(focused)
        result = decode(rows)
        assert result["enable_window"] is None
        panel = ["PH on=1 pre=6 post=0 lost=0/0"] + [
            f"PH {i} us={us} cpu={i} tid=31 {site} 0"
            for i, (us, site) in enumerate(zip([210, 215, 225, 226, 227, 228],
                "pm_vote pm_get pm_begin pm_iso pm_end pm_got".split(), strict=True))]
        assert decode(rows + panel)["enable_window"]["parent_us"] == [225, 227]
        for i in range(len(panel)):
            reject(rows + panel[:i] + panel[i+1:])
        for old, new in (("tid=31", "tid=21"), ("us=225", "us=221"),
                         ("lost=0", "lost=1"), ("pm_end 0", "pm_end 1"), ("pm_get", "pm_queue")):
            reject(rows + change(panel, old, new, "PH "))
        paths = result["on_paths"]
        assert [p["pv"] for p in paths] == ([1, 5, 9] if focused else [3, 11, 19])
        assert [p["stage"] for p in paths] == ["sync", "outside_reset", "sync"]
        assert paths[1]["frames_inner_to_outer"] == [
            "genpd_runtime_resume", "drm_atomic_helper_commit_modeset_enables", "drm_atomic_commit"]
        assert result["firmware_owner"] == result["physical_reset_requirement"] == "unproven"
        for i in range(len(rows)):
            reject(rows[:i] + rows[i+1:])
        reject(rows + ["OP unavailable"])
        reject(rows + [rows[-1]])
        reject(rows[:-2] + [rows[-1], rows[-2]])
        for old, new in (("2/3", "1/3"), ("2/3", "2/4"), ("cpu=2", "cpu=1"),
                         ("tid=31", "tid=33"), ("us=220", "us=221"),
                         ("depth=9", "depth=2"), ("depth=9", "depth=129"),
                         ("GET", "GZ"), ("GET", "G" * 33), ("GET", "GET junk")):
            reject(change(rows, old, new))
        for us, other in [(120, 127), (120, 126), (220, 190), (520, 527)]:
            # Keep OP and both PV endpoints mutually consistent at a crossed or tied boundary.
            shifted = [r.replace(f"us={us} ", f"us={other} ").replace(
                f"us={us+1} ", f"us={other+1} ") if r.startswith(("PV ", "OP ")) else r for r in rows]
            reject(shifted)
        for i in (0, 1, 2):
            reject(change(rows, f'pv={paths[i]["pv"]} ', f'pv={paths[i]["pv"]+1} '))
        reject(change(rows, "reply 203 1 0", "reply 203 1 -1", "PV "))
        reject(change(rows, "reply 203 0 0", "reply 203 0 -1", "PV "))
        wrong = change(rows, "tid=21 send 203 1", "tid=34 send 203 1", "PV ")
        reject(change(wrong, "tid=21", "tid=34"))
        assert decode(change(rows, "GET", "-"))["on_paths"][1]["frames_inner_to_outer"] == []
        tagged = check_hops(rows, panel)
    assert json.loads(cli(tagged, "--v112").stdout) == decode(tagged, v112=True)
    assert json.loads(cli(rows).stdout) == decode(rows)
    for failed in (cli(tagged), cli(rows, "--v112"), cli(tagged, "--v11")):
        assert failed.returncode and not failed.stdout
    print("DSI0 ON paths, timing, compaction, v111/v112 separation and resume hop checks passed")


if __name__ == "__main__":
    exercise()
