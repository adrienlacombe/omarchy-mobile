#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Compare direct RP, PV, LP and DX rows after independent boot and frame validation."""
import json
from pathlib import Path
import re
import runpy
import sys

votes = runpy.run_path(str(Path(__file__).with_name("decode-stock-votes.py")))
ROW = re.compile(r"RP ([1-9]\d?)/([1-9]\d?) us=([1-9]\d{0,8}) cpu=(\d{1,3}) tid=([1-9]\d{0,8}) "
                 r"(rp_be|rp_sync|pm_begin|pm_end|rp_syncret|rp_begot|rp_fe|rp_fegot) ([0-9a-f]{1,8})")


def decode(lines):
    direct = [s for s in lines if not s.startswith("RP ")]
    result = votes["decode"](direct)
    dx = votes["lanes"]["decode_dx"]([s for s in direct if s.startswith("DX ")])
    call = next(r for r in dx if "off_us" in r)  # Lane decoder requires exactly one.
    if (call["deadline"] or call["read_rc"] or call["core_status"] or
            call["update_rc"] != [0, 0] or call["phy_rc"]):
        raise ValueError("unsuccessful or incomplete PHY shutdown sequence")
    resets = [r for r in dx if r.get("caller") in ("close", "ioctl")]
    rp = [s for s in lines if s.startswith("RP ")]
    if not 1 <= len(rp) <= 32:
        raise ValueError("missing or excessive reset power capture")
    records = []
    for i, line in enumerate(rp, 1):
        m = ROW.fullmatch(line)
        if not m or int(m[1]) != i or int(m[2]) != len(rp):
            raise ValueError("invalid or clipped reset power rows")
        us, cpu, tid = map(int, m.group(3, 4, 5))
        name, value = m[6], int(m[7], 16)
        if cpu >= 128 or us >= 120000000 or (records and us <= records[-1][0]):
            raise ValueError("ambiguous time or invalid CPU")
        if value and (name not in ("rp_begot", "rp_fegot", "rp_syncret") or value >= 2**31):
            raise ValueError("failed power get, resume error or unexpected payload")
        records.append((us, tid, name, value))

    windows = []
    for reset in resets:
        def take(want):
            if not records or records[0][1:3] != (reset["tid"], want):
                raise ValueError("missing or mixed reset power interval")
            us, _, _, rc = records.pop(0)
            if not reset["start_us"] < us < reset["reset_begin_us"]:
                raise ValueError("power request outside caller interval")
            return us, rc

        be, _ = take("rp_be")
        sync, _ = take("rp_sync")
        parent = None
        if records and records[0][2] == "pm_begin":
            parent = [take("pm_begin")[0], take("pm_end")[0]]
        ret, sync_rc = take("rp_syncret")
        got, be_rc = take("rp_begot")
        fe, _ = take("rp_fe")
        done, fe_rc = take("rp_fegot")
        windows.append(dict(**reset, be=[be, got], sync=[sync, ret], parent=parent,
                            fe=[fe, done], results=[sync_rc, be_rc, fe_rc]))
    if records:
        raise ValueError("uncorrelated reset power rows")
    target = next((w for w in windows if w["reset_begin_us"] ==
                   result["anchors_us"].get("next_reset")), None)
    if not target or target["caller"] != "close" or target["start_us"] <= result["anchors_us"]["phy_return"]:
        raise ValueError("no subsequent postclose reset")
    pairs = [p for p in result["pairs"] if p["domain"] == "203"]
    prior = [p for p in pairs if p["reply_us"] < target["start_us"]]
    if (not prior or prior[-1]["send_us"] <= call["end_us"] or
            prior[-1]["on"] or prior[-1]["rc"]):
        raise ValueError("no successful DSI0 OFF between PHY return and postclose")
    hits = []
    for pair in pairs:
        a, b = pair["send_us"], pair["reply_us"]
        if b < target["start_us"] or a > target["reset_begin_us"]:
            continue
        if not (target["start_us"] < a < b < target["reset_begin_us"] and
                pair["on"] and not pair["rc"] and pair["sender_tid"] == target["tid"]):
            raise ValueError("conflicting vote during postclose")
        bounds = [("before_be", target["start_us"]), ("be_entry", target["be"][0]),
                  ("sync", target["sync"][0])]
        if target["parent"]:
            bounds.extend([("parent", target["parent"][0]), ("after_parent", target["parent"][1])])
        bounds.extend([("be_exit", target["sync"][1]), ("between", target["be"][1]),
                       ("fe", target["fe"][0]), ("after_fe", target["fe"][1]),
                       ("reset", target["reset_begin_us"])])
        for (stage, start), (_, end) in zip(bounds, bounds[1:]):
            if start < a < b < end:
                hits.append(stage)
                break
        else:
            raise ValueError("vote ties or crosses a power boundary")
    if len(hits) != 1:
        raise ValueError("need exactly one matching DSI0 ON")
    return dict(votes=result, windows=windows, postclose_on_stage=hits[0],
                physical_reset_requirement="unproven")


if __name__ == "__main__":
    try:
        print(json.dumps(decode(sys.stdin.read().splitlines()), indent=2))
    except ValueError as exc:
        sys.exit(f"RP unavailable: {exc}")
