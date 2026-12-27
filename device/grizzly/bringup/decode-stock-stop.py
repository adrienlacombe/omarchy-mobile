#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Decode only DX rows after independently verifying the direct trial console."""
import json
import re
import sys

ROW = re.compile(r"DX ([1-9]\d?)/([1-9]\d?) us=(\d{1,9}) cpu=(\d{1,3}) tid=([1-9]\d{0,8}) ([a-z]+) ([0-9a-f]{1,8})")


def decode(lines):
    records = []
    if not 1 <= len(lines) <= 32:
        raise ValueError("missing or excessive DX rows")
    for number, line in enumerate(lines, 1):
        m = ROW.fullmatch(line)
        if not m or int(m[1]) != number or int(m[2]) != len(lines):
            raise ValueError("invalid or incomplete DX set")
        us, cpu, tid = map(int, m.group(3, 4, 5))
        if cpu > 127 or (records and us <= records[-1][0]):
            raise ValueError("invalid CPU or ambiguous order")
        site, value = m[6], int(m[7], 16)
        if site not in ("read", "status", "first", "second", "return") and value:
            raise ValueError("unexpected marker payload")
        records.append((us, tid, site, value))

    result = []
    while records:
        start, task, site, _ = records[0]

        def take(want):
            if not records or records[0][1:3] != (task, want):
                raise ValueError("missing, mixed or overlapping DX sequence")
            us, _, _, val = records.pop(0)
            return us, val

        def next_is(want):
            return bool(records and records[0][2] == want)

        row = dict(start_us=start, tid=task)
        if site in ("close", "ioctl", "pm"):
            take(site)
            begin, _ = take("begin")
            end, _ = take("end")
            row.update(caller=site, reset_begin_us=begin, end_us=end)
        else:
            take("poll")
            limit = next_is("limit")
            if limit:
                take("limit")
            _, rc = take("read")
            _, status = take("status")
            off, _ = take("off")
            updates = None
            if next_is("first"):
                updates = [take("first")[1], take("second")[1]]
            end, ret = take("return")
            row.update(deadline=limit, read_rc=rc, core_status=None if rc else status,
                       off_us=off, update_rc=updates, phy_rc=ret, end_us=end)
        result.append(row)
    return result


if __name__ == "__main__":
    try:
        print(json.dumps(decode(sys.stdin.read().splitlines()), indent=2))
    except ValueError as exc:
        sys.exit(f"DX unavailable: {exc}")
