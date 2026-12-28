#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Join the v114 collector to its decoder with a synthetic clock."""
from pathlib import Path
import runpy
import subprocess
import tempfile

root = Path(__file__).resolve().parent
s = runpy.run_path(str(root / "test-stock-supplier-trace.py"))
decode = runpy.run_path(str(root / "decode-stock-gets.py"))["decode"]
trace, te = s["frame"]["trace"], s["te"]
links = ["ST pre=31 post=31 stable=31",
         "SL pre=31 post=31 stable=31 readable=30,30 enabled=30,30",
         "SF pre=1111 post=1111"]


def fixture(extra=True, clipped=False, compact=False):
    items = s["events"]()
    at = items.index(te("on_end")) + 1
    if extra:
        enable = items[items.index(te("pm_vote", 0)):items.index(te("pm_got", 0)) + 1]
        # No controller send, stack or reply during the second enable.
        enable = [(tid, name) for tid, name in enable
                  if not name.startswith(("send_mail", "<stack", "recv_result"))]
        if clipped:
            enable = [te("pm_active", 1)] * 32 + enable
        items[at:at] = enable
    if compact:
        items[at:at] = s["s"]["pair"]("200") * 36
    return items


def run(exe, items):
    out = subprocess.run([exe], input=trace(items), capture_output=True,
                         check=True, text=True).stdout.splitlines()
    assert any(line.startswith("frame end ") and "joined=1" in line for line in out)
    rows = [line for line in out if line.startswith(
        ("OP ", "RP ", "DX ", "LP ", "PV ", "PH ", "GT ", "RM ", "NT "))]
    assert all(len(line) <= 232 for line in rows)
    return rows + links


def exercise(exe):
    for extra, clipped in ((False, False), (True, False), (True, True)):
        for compact in (True, False):
            rows = run(exe, fixture(extra, clipped, compact))
            result = decode(rows)
            assert result["named_chain_confirmed"] and len(result["named_resumes"]) == 3
            assert len(result["no_vote"]) == int(extra)
            if clipped:
                assert result["enable_window"]["later_rows_lost"]
    items = fixture()
    for remove in (te("pm_begin"), te("pm_end", 0), te("pm_got", 0)):
        bad = items.copy()
        bad.pop(max(i for i, t in enumerate(items) if t == remove))
        rows = run(exe, bad)
        assert "GT unavailable" in rows
        assert not any(line.startswith("NT ") for line in rows)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / "detail"
        command = ["cc", "-Wall", "-Wextra", "-Werror", "-DFRAME_REPLAY", "-DFRAME_DETAIL",
                   str(root / "stock-composer-frame.c"), "-o", exe]
        subprocess.run(command + ["-DCLOCK114_SYNTHETIC"], check=True)
        exercise(exe)
        subprocess.run(command, check=True)
        partial = run(exe, fixture())
        assert "NT unavailable reason=replay" in partial
        assert sum(line.endswith(" ns=-") for line in partial) == 4
    print("Three and four gets, clipped history, compacted votes and missing boundaries passed")
