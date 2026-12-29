#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Replay v118 idle observations without attributing a mixed release stream."""
import os
from pathlib import Path
import runpy
import shlex
import subprocess
import tempfile

root = Path(__file__).resolve().parent
pu = runpy.run_path(str(root / "test-stock-put-trace.py"))
frame, te, prefix = pu["frame"], pu["te"], pu["prefix"]
reset, helper = pu["events"], pu["helper"]
idle = [te("rp_put", 5, tid=0), te("rp_raw", 0xfffffff5, tid=0), te("rp_norm", 0, tid=0)]


def exercise(exe):
    def replay(rows, expected=None, *, change=None, reject=False, early=False):
        data = frame["idle_trace"](rows + prefix if early else prefix + rows)
        if change:
            old, new = change
            assert old in data
            data = data.replace(old, new)
        result = subprocess.run([exe], input=data, text=True, capture_output=True, timeout=15)
        if reject:
            assert result.returncode == 1 and not result.stdout and "frame unavailable" in result.stderr
            return
        assert result.returncode == 0 and "joined=1" in result.stdout, result.stderr
        detail = [s for s in result.stdout.splitlines() if s.startswith(("PU ", "PZ "))]
        assert detail and all(len(s) < 136 for s in detail)
        if expected is None:
            assert all(s.startswith("PU ") for s in detail), detail
            return detail
        marker, note = detail
        assert marker.startswith("PU unavailable reason=tid "), marker
        assert note == "PZ " + expected + " end", note
        try:
            pu["decode"]([marker])
        except ValueError as exc:
            if early:
                assert " us=0 " in marker and str(exc) == "inconsistent PU rejection"
            else:
                assert str(exc).startswith("rejected reason=tid "), exc
        else:
            raise AssertionError("mixed trace yielded a release")
        return marker

    # No extra diagnostic for successful or previously rejected non-TID streams.
    assert pu["decode"](replay(reset))["puts"][0]["caller"] == "reset"
    assert "reason=empty " in replay([])[0]
    bad = te("rp_put", 3)
    assert "reason=flags " in replay([bad] + idle)[0]
    assert "reason=limit " in replay(helper * 32 + idle)[0]

    # Different idle counts are observable even when PU freezes at the same row.
    # These synthetic histories have the v117 hit pattern, not reconstructed calls.
    tail = (reset + [te("rp_ds"), *helper, te("rp_de", 0)] +
            [te("rp_os"), *helper, te("rp_oe", 0)] + helper * 5)
    mixed = reset + idle + tail
    first = replay(mixed + helper, "total=41 hits=1,1,1")
    assert "row=6 site=rp_put " in first and first.endswith("hits=11,11,11,2,2,1,1,1,1")
    assert replay(mixed + idle, "total=41 hits=2,2,2") == first
    assert replay(mixed + [bad, *helper[1:]], "unavailable reason=flags row=39") == first

    # Counts are observations, never complete or normalized calls.
    replay(idle, "total=3 hits=1,1,1")
    replay(idle[1:] + idle[1:2], "total=3 hits=0,2,1")
    replay([idle[2]], "total=1 hits=0,0,1")
    replay(reset[:2] + idle + reset[2:], "total=8 hits=1,1,1")
    replay(helper * 31 + idle, "total=96 hits=1,1,1")
    replay(idle + helper * 31 + [bad], "unavailable reason=limit row=97")
    replay(idle + [bad] + helper * 31, "unavailable reason=flags row=4")
    replay([te("rp_put", 6, tid=0)], "unavailable reason=flags row=1")

    # A numeric parse of zero cannot certify the exact idle task fields.
    canonical = frame["IDLE_PREFIX"]
    for malformed in ("worker-0 ( 0)", canonical.replace("-0 ", "-0junk "),
                      canonical.replace("(-------)", "(broken)")):
        replay(reset + idle, "unavailable reason=format row=6", change=(canonical, malformed))
    for site in ("rs", "re", "ds", "de", "os", "oe"):
        caller = te("rp_" + site, *(() if site.endswith("s") else (0,)), tid=0)
        replay(idle + [caller], "unavailable reason=caller row=4")
    replay([caller], "unavailable reason=format row=1", change=(canonical, "worker-0 ( 0)"))

    # A rounded timestamp can exceed the detail bound even before raw expiry.
    replay(idle, "unavailable reason=time row=1", early=True,
           change=("51.000000:", "0.000000001:"))
    at = f"51.{len(prefix) + len(idle):06d}:"
    replay(idle + [bad], "unavailable reason=time row=4", change=(at, "119.999999999:"))
    replay(idle + [bad], change=(at, "120.000000:"), reject=True)
    total = len(prefix) + len(idle)
    replay(idle, change=(f"buffer/entries-written: {total}/{total}",
                         f"buffer/entries-written: {total}/{total+1}"), reject=True)
    for change in (("gte_rp_put 40 0", "gte_rp_put 40 1"),
                   ("gte_rp_raw 40 0", "gte_rp_raw 0 0"),
                   ("gte_rp_norm 40 0\n", ""),
                   ("gte_rp_norm: (probe) a=0x0", "gte_rp_norm: (probe) a=(fault)"),
                   ("gte_rp_norm: (probe) a=0x0\n", "")):
        replay(idle, change=change, reject=True)
    print("Idle counts, first obstacle, shared cap, unchanged PU rejection and frame integrity passed")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / "zero-trace"
        subprocess.run([*shlex.split(os.environ.get("CC", "cc")), "-Wall", "-Wextra",
                        "-Werror", "-DFRAME_REPLAY", "-DFRAME_DETAIL",
                        root / "stock-composer-frame.c", "-o", exe], check=True)
        exercise(exe)
