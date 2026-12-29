#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Replay v120 direct decision records and reject incomplete evidence."""
import json
from pathlib import Path
import runpy
import subprocess
import sys

script = Path(__file__).with_name("decode-stock-vblank.py")
decode = runpy.run_path(str(script))["decode"]


def capture(events):
    n = len(events)
    lines = [f"VO {i}/{n} us={us} cpu={cpu} tid={tid} {site} {value & 0xffffffff:x}"
             for i, (us, cpu, tid, site, value) in enumerate(events, 1)]
    return lines + [f"VO total={n} profile=7fff end"]


def reject(lines, message=""):
    try:
        decode(iter(lines))
    except ValueError as exc:
        assert message in str(exc), exc
        return
    raise AssertionError(f"accepted invalid VO data {lines}")


def cli(rows, *args):
    return subprocess.run([sys.executable, script, *args], input="\n".join(rows) + "\n",
                          capture_output=True, text=True, timeout=10)


def exercise():
    assert decode(capture([]))["events"] == []
    # The worker may start before the queue return. Ties across CPUs and
    # a reused task do not match a queue attempt to a worker invocation.
    events = [(1, 7, 42, "vo_dup", 0), (2, 7, 42, "pm_active", 0),
              (3, 7, 42, "pm_queue", 0), (3, 1, 41, "pm_worker", 0),
              (3, 7, 42, "vo_queue", 1), (4, 1, 41, "vo_get", -22),
              (4, 1, 0, "vo_cancel", 1), (5, 5, 41, "vo_pending", 0),
              (6, 5, 41, "pc_a", 0), (7, 5, 41, "vo_worker_ret", -115),
              (8, 2, 42, "pm_active", 1), (9, 3, 0, "vo_cancel", 0),
              (10, 3, 0, "vo_enabled", 0), (11, 3, 0, "vo_temp", 1),
              (12, 3, 0, "pc_b", 0), (13, 3, 0, "pc_c", 0),
              (14, 3, 0, "vo_final_ret", 0)]
    rows = capture(events)
    report = decode(iter(rows))
    assert report["total"] == len(events)
    assert report["ownership"] == "unproven" and report["pairing"] == "unavailable"
    assert report["idle_rows"] == [7, 12, 13, 14, 15, 16, 17]
    assert report["tied_us"] == [3, 4]
    assert [(e["us"], e["cpu"], e["tid"], e["site"], e["value"])
            for e in report["events"]] == events
    assert [e["decision"] for e in report["events"]] == [
        "enable_saw_clear", "enable_get_if_active_zero", "queue_site", "worker_get_site",
        "queue_true", "worker_get_negative", "disable_saw_pending", "worker_saw_clear",
        "worker_put_site", "worker_put_return_negative", "enable_get_if_active_positive",
        "disable_saw_clear", "disable_saw_disabled", "disable_get_if_active_positive",
        "first_disable_put_site", "second_disable_put_site", "second_disable_put_return_zero"]
    # Preserve totals while swapping sites or idle and task buckets.
    def pc(idle, task):
        zeros = ",0" * 15
        return f"PC total=3 profile=3ffff idle={idle}{zeros} task={task}{zeros} end"

    valid = pc("0,1,1", "1,0,0")
    checked = cli([valid] + rows, "--with-callers")
    assert checked.returncode == 0 and json.loads(checked.stdout) == dict(report, caller_counts_checked=True)
    for bad_rows in (rows, [valid, valid] + rows, rows + [valid],
                     [pc("0,2,0", "1,0,0")] + rows, [pc("1,1,0", "0,0,1")] + rows):
        result = cli(bad_rows, "--with-callers")
        assert result.returncode and not result.stdout
    good = cli(rows)
    assert good.returncode == 0 and json.loads(good.stdout) == report
    bad = cli(rows + [rows[-1]])
    assert bad.returncode and not bad.stdout and "VO unavailable" in bad.stderr

    def one(name, value):
        return capture([(119999999, 7, 2147483647, name, value)])

    for site in ("vo_dup", "vo_pending", "vo_cancel", "vo_enabled", "vo_queue"):
        labels = {decode(one(site, bit))["events"][0]["decision"] for bit in (0, 1)}
        assert len(labels) == 2
        reject(one(site, 2))
        reject(one(site, -1))
    for site in ("pc_a", "pc_b", "pc_c", "pm_worker", "pm_queue"):
        reject(one(site, 1))
    for site in ("pm_active", "vo_get", "vo_temp", "vo_worker_ret", "vo_final_ret"):
        for value in (0, 1, -1, -115, -11, 2147483647, -2147483648):
            assert decode(one(site, value))["events"][0]["value"] == value

    assert decode(capture([events[0]] * 64))["total"] == 64
    reject(capture([events[0]] * 65))
    reject(capture(events[::-1]))
    reject(capture([(120000000, 0, 42, "vo_get", 0)]))
    for i in range(len(rows)):
        reject(rows[:i])
        reject(rows[:i] + rows[i+1:])
        reject(rows[:i+1] + rows[i:])
    reject([rows[1], rows[0], *rows[2:]])
    for old, new in (("1/17", "01/17"), ("1/17", "1/18"), ("us=1 ", "us=0 "),
                     ("tid=42", "tid=042"), ("tid=42", "tid=-1"), ("tid=42", "tid=2147483648"),
                     ("cpu=7", "cpu=8"), ("cpu=7", "cpu=７"), ("us=1 ", "us=120000000 "),
                     ("vo_dup 0", "vo_dup 00"), ("vo_dup 0", "vo_dup 0x0"),
                     ("vo_dup 0", "vo_dup 0 "), ("vo_dup", "vo_dupx"), ("pc_a", "pc_d"),
                     ("ffffffea", "FFFFFFEA"), ("ffffffea", "100000000"), ("ffffffea", "-22"),
                     ("7fff", "7ffe"), ("7fff", "07fff"), ("total=17", "total=16"),
                     (" end", ""), (" end", " end ")):
        data = "\n".join(rows)
        assert old in data
        reject(data.replace(old, new, 1).split("\n"))
    for reason in ("time", "limit", "format", "value"):
        ordinal = 65 if reason == "limit" else 64
        line = f"VO unavailable reason={reason} row={ordinal} site=vo_dup end"
        reject([line], f"{reason} at row {ordinal} site vo_dup")
        invalid = 64 if reason == "limit" else 65
        reject([line.replace(str(ordinal), str(invalid))], "invalid VO rejection")
        reject([line.replace("vo_dup", "vo_unknown")], "invalid VO rejection")
        reject([line] + rows)
    reject(["VO unavailable reason=value row=1 site=vo_queue end"], "invalid VO rejection")
    reject(["VO unavailable reason=value row=1 site=pc_a end"], "value at row 1 site pc_a")
    print("Vblank decisions, signed results, ties, capacity, clipping and failures passed")


if __name__ == "__main__":
    exercise()
