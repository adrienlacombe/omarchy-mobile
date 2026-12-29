#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Replay v116 direct release evidence and v117 failures with the unchanged frame join."""
import os
import re
from pathlib import Path
import runpy
import shlex
import subprocess
import tempfile

root = Path(__file__).resolve().parent
frame = runpy.run_path(str(root / "test-stock-composer-frame.py"))
decode = runpy.run_path(str(root / "decode-stock-puts.py"))["decode"]
te = frame["te"]
prefix = frame["START"] + frame["MODE"] + frame["overflow_irq"]() + frame["RETURN"]
helper = [te("rp_put", 5), te("rp_raw", 0xfffffff5), te("rp_norm", 0)]
events = [te("rp_rs", 1), *helper, te("rp_re", 0)]


def exercise(exe):
    def run(rows, change=None, transform=None):
        data = frame["trace"](prefix + rows)
        if transform:
            data = transform(data)
        if change:
            assert change[0] in data
            data = data.replace(*change)
        result = subprocess.run([exe], input=data, text=True, capture_output=True,
                                timeout=10)
        output = result.stdout
        pu = [line for line in output.splitlines() if line.startswith("PU ")]
        if change:
            assert result.returncode == 1 and not output and "frame unavailable" in result.stderr
        else:
            assert result.returncode == 0 and "joined=1" in output
        return pu

    assert decode(run(events))["puts"][0]["caller"] == "reset"
    assert decode(run(helper * 32))["unattributed_count"] == 32

    def rejected(rows, reason, row, site, counts, flags=0, transform=None, mask="1ff"):
        lines = run(rows, transform=transform)
        line, = lines
        cpu = 2 if row else 0
        us = 51000000 + len(prefix) + row - 1 if row else 0
        if reason == "time":
            us = 120000000
        assert line == (f"PU unavailable reason={reason} row={row} site={site} "
                        f"cpu={cpu} us={us} flags={flags:x} profile={mask} hits={counts}"), line
        assert len(line) < 136
        try:
            decode(lines)
        except ValueError as exc:
            if row:
                assert str(exc).startswith("rejected reason=" + reason), exc
            else:
                assert ("no profile hits" if mask == "000" else "profile hits only") in str(exc)
        else:
            raise AssertionError("diagnostic counted as a release")
        return line

    zeros = "0,0,0,0,0,0,0,0,0"
    rejected([], "empty", 0, "-", zeros)
    def profile_only(name):
        return lambda text: re.sub(
            r"(gte_rp_(?:put|raw|norm|[rdo][se])) 40 0",
            lambda m: f"{m[1]} {int(m[1] == 'gte_' + name)} 0", text)

    rejected([], "empty", 0, "-", zeros, mask="000", transform=profile_only(""))
    # Pin each position independently of the C enum and host decoder.
    for index, suffix in enumerate(("put", "raw", "norm", "rs", "re", "ds", "de", "os", "oe")):
        name = "rp_" + suffix
        flags = 5 if suffix == "put" else 0
        args = (1,) if suffix in ("rs", "ds", "os") else (flags,)
        counts = ",".join(str(int(i == index)) for i in range(9))
        rejected([te(name, *args, tid=0)], "tid", 1, name, counts, flags,
                 transform=profile_only(name), mask=f"{1 << index:03x}")

    rejected(helper * 32 + events, "limit", 97, "rp_rs", "33,33,33,1,1,0,0,0,0")
    rejected([te("rp_put", 3)] + events, "flags", 1, "rp_put", "2,1,1,1,1,0,0,0,0", 3)
    idle = [te("rp_put", 5, tid=0), te("rp_raw", 0, tid=0), te("rp_norm", 0, tid=0)]
    rejected(events + idle + helper * 32 + [te("rp_put", 0)], "tid", 6,
             "rp_put", "35,34,34,1,1,0,0,0,0", 5)
    rejected([te("rp_put", 4)], "time", 1, "rp_put", "1,0,0,0,0,0,0,0,0", 4,
             transform=lambda s: s.replace(f"51.{len(prefix):06d}:", "119.999999999:"))
    rejected([te("rp_raw", 0, tid=0)] * 105, "tid", 1, "rp_raw", "0,99,0,0,0,0,0,0,0",
             transform=lambda s: s.replace("gte_rp_raw 40 0", "gte_rp_raw 105 0"))
    run([te("rp_put", 4)], (f"51.{len(prefix):06d}:", "120.000000:"))
    for change in (("gte_rp_raw 40 0", "gte_rp_raw 40 1"),
                   ("gte_rp_rs 40 0\n", ""), ("gte_rp_norm 40 0", "gte_rp_norm 0 0"),
                   ("gte_rp_put: (probe) a=0x5", "gte_rp_put: (probe) a=(fault)")):
        run(events, change)
    print("PU collector, frame join, profile, invalid values and 96-row cap passed")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / "put"
        subprocess.run([*shlex.split(os.environ.get("CC", "cc")), "-Wall", "-Wextra",
                        "-Werror", "-DFRAME_REPLAY", "-DFRAME_DETAIL",
                        root / "stock-composer-frame.c", "-o", exe], check=True)
        exercise(exe)
