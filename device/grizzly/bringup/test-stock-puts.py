#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Replay direct PU rows with migration, interleaving and broken boundaries."""
import json
from pathlib import Path
import runpy
import subprocess
import sys

script = Path(__file__).with_name("decode-stock-puts.py")
decode = runpy.run_path(str(script))["decode"]


def call(kind="", tid=1, flags=4, raw=0):
    norm = 0 if raw == -11 else raw
    events = [("put", flags), ("raw", raw), ("norm", norm)]
    if kind:
        events = [(kind + "s", 0), *events, (kind + "e", norm)]
    return [(tid, name, value) for name, value in events]


def rows(events):
    return [f"PU {i}/{len(events)} us={100 + i // 2} cpu={i % 8} tid={tid} "
            f"rp_{name} {value & 0xffffffff:x}"
            for i, (tid, name, value) in enumerate(events, 1)]


def reject(lines):
    try:
        decode(lines)
    except ValueError:
        return
    raise AssertionError(f"accepted malformed PU evidence: {lines[:5]}")


def exercise():
    reset = call("r", raw=-11)
    disable = call("d", tid=2, flags=5, raw=-5)
    off = call("o", raw=1)
    other = call(tid=3)
    # The first opener is not the first put. Order the output by actual issue.
    mixed = rows(reset[:1] + disable[:2] + reset[1:3] + other +
                 reset[3:] + off + disable[2:] + call())
    data = decode(iter(mixed))
    puts = data["puts"]
    assert data["ownership"] == data["physical_shutdown"] == "unproven"
    assert data["failed"] and data["eagain_count"] == 1 and data["unattributed_count"] == 2
    assert [p["caller"] for p in puts] == ["disable", "reset", None, "power_off", None]
    assert [p["caller_rc"] for p in puts] == [-5, 0, None, 1, None]
    assert [p["failed"] for p in puts] == [True, False, False, False, False]
    assert [p["raw_rc"] for p in puts] == [-5, -11, 0, 1, 0]
    assert puts[0]["asynchronous"] and not puts[1]["asynchronous"]
    assert [e["row"] for e in puts[1]["events"]] == [1, 4, 5, 9, 10]
    assert [e["cpu"] for e in puts[1]["events"]] == [1, 4, 5, 1, 2]
    assert not decode(rows(reset))["failed"]
    assert decode(rows(call(raw=-2147483648)))["failed"]
    assert decode(rows(other * 32))["unattributed_count"] == 32
    reject(rows(other * 33))
    reject([])
    reject(["PU unavailable"])
    marker = ("PU unavailable reason=tid row=1 site=rp_put cpu=1 us=55736018 "
              "flags=5 profile=007 hits=1,1,1,0,0,0,0,0,0")
    for item in (marker, marker[:-1], marker.replace("007", "003"),
                 marker.replace("tid", "limit"), marker.replace("rp_put", "rp_other")):
        reject([item])
        reject([item] + mixed)
        reject(mixed + [item])
    bad = subprocess.run([sys.executable, str(script)], input=marker + "\n",
                         text=True, capture_output=True)
    assert bad.returncode and not bad.stdout and "rejected reason=tid row=1" in bad.stderr
    reject(mixed + ["PU unavailable"])
    for j in range(len(mixed)):
        reject(mixed[:j] + mixed[j+1:])
        reject(mixed[:j] + [mixed[j]] + mixed[j:])

    valid = rows(reset)
    assert decode([valid[0].replace("us=100", "us=0"), *valid[1:-1],
                   valid[-1].replace("us=102", "us=119999999")])
    for i, before, after in [
            (0, "PU ", " PU "), (0, "1/5", "1/4"), (1, "2/5", "2/6"),
            (0, "rp_rs 0", "rp_rs 1"), (1, "rp_put 4", "rp_put 0"),
            (1, "rp_put 4", "rp_put 6"), (1, "rp_put 4", "rp_put 000000004"),
            (2, "fffffff5", "fffffffF"), (2, "fffffff5", "0xfffffff5"),
            (2, "fffffff5", "fffffff6"), (3, "rp_norm 0", "rp_norm fffffff5"),
            (4, "rp_re 0", "rp_re 1"), (4, "rp_re", "rp_de"),
            (3, "tid=1", "tid=2"), (2, "tid=1", "tid=0"),
            (1, "cpu=2", "cpu=8"), (4, "us=102", "us=120000000"),
            (1, "us=101", "us=99"), (1, "rp_put", "rp_extra")]:
        assert before in valid[i]
        reject(valid[:i] + [valid[i].replace(before, after)] + valid[i+1:])
    for batch in (reset, disable, off, other):
        for j in range(len(batch)):
            reject(rows(batch[:j] + batch[j+1:]))
            reject(rows(batch[:j] + [batch[j]] + batch[j:]))
    reject(rows(reset[:1] + call("o") + reset[1:]))
    reject(rows(reset[:2] + call() + reset[2:]))
    reject(rows(reset[:1] + call() + call() + reset[-1:]))
    cli = subprocess.run([sys.executable, str(script)], input="\n".join(mixed),
                         text=True, capture_output=True, check=True)
    assert json.loads(cli.stdout) == data
    bad = subprocess.run([sys.executable, str(script)], input="PU unavailable\n",
                         text=True, capture_output=True)
    assert bad.returncode and not bad.stdout and "PU unavailable" in bad.stderr
    print("PU migration, signed returns, normalization, unbracketed puts and invalid joins passed")


if __name__ == "__main__":
    exercise()
