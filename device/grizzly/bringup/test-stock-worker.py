#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Synthetic direct-console worker diagnostics, never a cross-boot join."""
import json
from pathlib import Path
import runpy
import subprocess
import sys

script = Path(__file__).with_name("decode-stock-worker.py")
decode = runpy.run_path(str(script))["decode"]
resume = "BE4,DE0,DR0,0E4,0R0,0A0,0X0,DA0,DX0,BR0,BA0,BX0"
active = "BE4,DE0,DR0,0E4,0X1,DA0,DX0,BR0,BA0,BX0"
summary = "WR tid=123 us=100,200 hops=ESP seq=" + resume + " end"
events = [(90, 0, "vo_cancel", 0), (100, 123, "pm_worker", 0),
          (120, 45, "vo_cancel", 1), (160, 1, "vo_dup", 0),
          (200, 123, "vo_get", 0), (210, 123, "vo_pending", 0),
          (220, 0, "vo_cancel", 0)]


def capture(items, wr=summary):
    n = len(items)
    return [f"VO {i}/{n} us={us} cpu={i % 4} tid={tid} {site} {value:x}"
            for i, (us, tid, site, value) in enumerate(items, 1)] + [
                f"VO total={n} profile=7fff end", wr]


def reject(lines):
    try:
        decode(iter(lines))
    except ValueError:
        return
    raise AssertionError("invalid worker summary accepted")


def cli(lines):
    return subprocess.run([sys.executable, script], input="\n".join(lines) + "\n",
                          capture_output=True, text=True, timeout=10)


def exercise():
    rows = capture(events)
    report = decode(iter(rows))
    assert report["supplier_path"] == "resume" and report["sequence"] == resume.split(",")
    assert report["pending"] == 0 and report["hops"] == "ESP"
    assert (report["tid"], report["begin_us"], report["end_us"]) == (123, 100, 200)
    assert [e["row"] for e in report["disable_observations"]] == [3]
    assert report["ownership"] == report["drop"] == report["vote"] == "unproven"
    assert report["pairing"] == "unavailable"
    good = cli(rows)
    assert good.returncode == 0 and json.loads(good.stdout) == report
    bad = cli(rows[:-1])
    assert bad.returncode and not bad.stdout and "WR unavailable" in bad.stderr

    clean = [events[1], events[4], (210, 123, "vo_pending", 1)]
    other = decode(capture(clean, summary.replace(resume, active)))
    assert other["supplier_path"] == "already_active" and other["pending"] == 1
    assert not other["disable_observations"]
    maximum = clean[:1] + [(101+i, 0, "vo_cancel", 0) for i in range(61)] + clean[1:]
    assert len(decode(capture(maximum))["disable_observations"]) == 61
    reject(capture(maximum + [events[-1]]))

    for lines in ([], [summary], rows[:-1], rows[:-2]+[summary], rows+[summary],
                  [summary]+rows, ["PC total=0"]+rows, rows+[""], rows[1:],
                  rows[:-2]+[rows[-2].replace("7fff", "7ffe"), summary]):
        reject(lines)
    for n in range(len(summary)):
        reject(rows[:-1] + [summary[:n]])
    for old, new in (("tid=123", "tid=0"), ("123", "0123"), ("123", "１２３"),
                     ("123", "124"), ("100", "99"), ("200", "199"), ("100", "0100"),
                     ("ESP", "EPS"), ("ESP", "CSP"), (" end", " end "),
                     ("0E4", "1E4"), ("0X0", "0X1"), ("0R0,0A0", "0A0,0R0"),
                     ("DE0", "DE4"), ("BX0", "BX1"), ("BX0", "BX0,BX0")):
        reject(rows[:-1] + [summary.replace(old, new)])
    for path in (resume, active):
        tokens = path.split(",")
        for i in range(len(tokens)):
            for change in ([], [tokens[i]] * 2):
                wrong = ",".join(tokens[:i] + change + tokens[i+1:])
                reject(rows[:-1] + [summary.replace(resume, wrong)])

    for i in (1, 4, 5):
        us, tid, site, value = events[i]
        reject(capture(events[:i] + events[i+1:]))
        reject(capture(events[:i] + [(us, 124, site, value)] + events[i+1:]))
        reject(capture(events[:i] + [(us-1, tid, site, value)] + events[i:]))
    for value in (1, 0xfffffffb):
        reject(capture([clean[0], (200, 123, "vo_get", value), clean[2]]))
    reject(capture([clean[0], (180, 123, "vo_pending", 1), clean[1]]))
    reject(capture([events[0], events[0]] + clean))
    reject(capture([clean[0], (100, 0, "vo_cancel", 1)] + clean[1:]))
    print("Worker resume and already-active paths, strict VO bracket, ambiguity and clipping passed")


if __name__ == "__main__":
    exercise()
