#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Join three direct DSI0 ON stacks to independently tagged and frame-checked rows."""
import argparse
import json
from pathlib import Path
import re
import runpy
import sys

reset = runpy.run_path(str(Path(__file__).with_name("decode-stock-reset-power.py")))
ROW = re.compile(r"OP ([1-9][0-9]?)/([1-9][0-9]?) pv=([1-9][0-9]?) us=([1-9][0-9]{0,8}) "
                 r"cpu=(0|[1-9][0-9]{0,2}) tid=([1-9][0-9]{0,8}) depth=([1-9][0-9]{0,2}) "
                 r"path=(-|[a-zA-Z0-9]{1,32})")
ROW112 = re.compile(ROW.pattern + r" hops=(-|C[SP]{2})")
HOPS = {"C": "callback", "S": "supplier", "P": "parent"}
CODES = {
    "G": "genpd_runtime_resume", "P": "genpd_power_on", "C": "__rpm_callback",
    "c": "rpm_callback", "R": "rpm_resume", "U": "__pm_runtime_resume",
    "S": "rpm_get_suppliers", "B": "dc_be_power_get", "F": "dc_fe_power_get",
    "X": "vs_dc_sw_reset", "D": "vs_drm_postclose", "I": "vs_sw_reset_ioctl",
    "A": "vs_crtc_atomic_enable", "M": "vs_dc_pm_runtime_resume",
    "H": "dc_be_pm_runtime_resume", "L": "device_link_add", "W": "pm_runtime_work",
    "T": "drm_atomic_commit", "E": "drm_atomic_helper_commit_modeset_enables",
    "V": "phy_power_on", "N": "phy_init",
}


def phase(window, pair):
    if window["tid"] != pair["sender_tid"]:
        raise ValueError("reset and DSI0 send on different tasks")
    bounds = [("before_be", window["start_us"]), ("be_entry", window["be"][0]),
              ("sync", window["sync"][0])]
    if window["parent"]:
        bounds.extend([("parent", window["parent"][0]), ("after_parent", window["parent"][1])])
    bounds.extend([("be_exit", window["sync"][1]), ("between", window["be"][1]),
                   ("fe", window["fe"][0]), ("after_fe", window["fe"][1]),
                   ("reset", window["reset_begin_us"])])
    for (name, start), (_, end) in zip(bounds, bounds[1:]):
        if start < pair["send_us"] < pair["reply_us"] < end:
            return name
    raise ValueError("DSI0 pair missing, tied or crossing a reset boundary")


def enable_window(lines, pair, lower, upper):
    """Check only the intact pre-enable history. A clipped later tail is separate."""
    header = re.fullmatch(r"PH on=1 pre=(\d+) post=(\d+) lost=0/(\d+)", lines[0])
    if not header:
        raise ValueError("missing or clipped PH prehistory")
    pre, post, lost = map(int, header.groups())
    if not (6 <= pre <= 16 and lost == max(0, post - 32) and len(lines) == 1 + pre + post - lost):
        raise ValueError("inconsistent PH counts")
    notes = []
    for i, line in enumerate(lines[1:]):
        m = re.fullmatch(r"PH (\d+) us=(\d+) cpu=(\d+) tid=(\d+) (\w+) ([0-9a-f]{1,8})", line)
        if not m or int(m[1]) != i or int(m[3]) >= 128:
            raise ValueError("invalid PH sequence")
        us = int(m[2])
        if not 0 < us < 120000000 or (notes and us < notes[-1][0]):
            raise ValueError("invalid PH timing")
        notes.append((us, int(m[4]), m[5], int(m[6], 16)))
    target = notes[pre-6:pre]
    if ([n[2] for n in target] != "pm_vote pm_get pm_begin pm_iso pm_end pm_got".split() or
            any(n[1] != pair["sender_tid"] or n[3] for n in target)):
        raise ValueError("unmatched enable power interval")
    vote, get, begin, iso, end, got = [n[0] for n in target]
    if not lower < vote < get < pair["send_us"] < pair["reply_us"] < begin < iso < end < got < upper:
        raise ValueError("middle vote outside enable get before parent")
    return dict(get_us=get, parent_us=[begin, end], got_us=got, later_rows_lost=lost)


def decode(lines, *, v112=False):
    panel = [s for s in lines if s.startswith("PH ")]
    lines = [s for s in lines if not s.startswith("PH ")]
    direct = [s for s in lines if not s.startswith("OP ")]
    result = reset["decode"](direct)
    windows = result["windows"]
    dx = reset["votes"]["lanes"]["decode_dx"]([s for s in direct if s.startswith("DX ")])
    if len(dx) != 3 or len(windows) != 2 or [r.get("caller") for r in dx] != ["close", None, "close"]:
        raise ValueError("expected two complete postclose resets around PHY shutdown")
    pairs = [p for p in result["votes"]["pairs"] if p["domain"] == "203"]
    if [p["on"] for p in pairs] != [1, 0] * 3 or any(p["rc"] for p in pairs):
        raise ValueError("expected three successful DSI0 ON/OFF cycles")
    first, middle, last = pairs[::2]
    stages = [phase(windows[0], first), "outside_reset", phase(windows[1], last)]
    if stages[2] != result["postclose_on_stage"]:
        raise ValueError("inconsistent postclose stage")
    anchors = result["votes"]["anchors_us"]
    if not (windows[0]["end_us"] < pairs[1]["send_us"] and
            middle["reply_us"] < anchors["poll"] and
            windows[1]["end_us"] < pairs[5]["send_us"]):
        raise ValueError("unexpected inter-reset or final DSI0 timing")

    # The PV decoder already checked numbering, compaction, order and pairing.
    # Check the precise CPU and TID at send. The task can migrate afterwards.
    sends = []
    for line in direct:
        match = reset["votes"]["ROW"].fullmatch(line)
        if match and match.group(5, 6, 7) == ("send", "203", "1"):
            sends.append(tuple(map(int, match.group(1, 2, 3, 4))))
    rows = [s for s in lines if s.startswith("OP ")]
    if len(rows) != len(sends) or len(rows) != 3:
        raise ValueError("missing or excess ON stacks")
    paths = []
    pattern = ROW112 if v112 else ROW
    for i, line in enumerate(rows, 1):
        m = pattern.fullmatch(line)
        if not m or int(m[1]) != i or int(m[2]) != len(rows):
            raise ValueError("invalid or clipped ON stack row")
        pv, us, cpu, tid, depth = map(int, m.group(3, 4, 5, 6, 7))
        if (pv, us, cpu, tid) != sends[i-1]:
            raise ValueError("ON stack does not match the precise PV send")
        codes = "" if m[8] == "-" else m[8]
        if depth > 128 or len(codes) > depth or any(k not in CODES for k in codes):
            raise ValueError("invalid ON stack depth or code")
        path = dict(pv=pv, send_us=us, cpu=cpu, tid=tid, depth=depth,
                    stage=stages[i-1], frames_inner_to_outer=[CODES[k] for k in codes])
        if v112:
            # Only the collector sees raw adjacency and the build-specific offsets.
            # RRR is necessary but never sufficient to reconstruct an unknown hop.
            hops = m[9]
            if hops != "-" and (codes.count("R") != 3 or "RRR" not in codes):
                raise ValueError("resume hops conflict with ON stack")
            path["hops_inner_to_outer"] = None if hops == "-" else [HOPS[k] for k in hops]
        paths.append(path)
    if v112:
        result["resume_device_identity"] = "unproven"
    enable = enable_window(panel, middle, pairs[1]["reply_us"], anchors["poll"]) if panel else None
    return dict(**result, on_paths=paths, enable_window=enable, firmware_owner="unproven")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument("--v112", action="store_true", help="require v112 hop fields on all three ON rows")
    args = parser.parse_args()
    try:
        print(json.dumps(decode(sys.stdin.read().splitlines(), v112=args.v112), indent=2))
    except ValueError as exc:
        sys.exit(f"OP unavailable: {exc}")
