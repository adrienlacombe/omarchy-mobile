#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Observe the synthetic worker ledger before it disappears at report exit."""
import os
from pathlib import Path
import re
import runpy
import shlex
import subprocess
import tempfile

root = Path(__file__).resolve().parent
parent = runpy.run_path(str(root / "test-stock-parent-suspend.py"))
# Only inspect an unmodified rejected window. Never clear the first error.
inspect = r"""
    printf("AUDIT %u %u %u\n", audit_foreign, malformed, skipped);
    if (w.wr.entry.rm && w.wr.entry.rm <= w.wr.count) {
        unsigned i = w.wr.entry.rm - 1;
        printf("TEST entry=%u tokens=", i + 1);
        for (; i < w.wr.count && w.wr.samples[i].role == '0'; i++)
            printf("%c%d", w.wr.samples[i].kind, w.wr.samples[i].value);
        puts("");
    }
"""


def exercise(exe):
    def replay(text, counts="1 0 0"):
        p = subprocess.run([exe], input=text, capture_output=True, text=True,
                           timeout=15)
        assert p.returncode == 0 and not p.stderr and "joined=1" in p.stdout, p.stderr
        rows = p.stdout.splitlines()
        assert [r for r in rows if r.startswith("AUDIT ")] == ["AUDIT " + counts]
        parent["suite"]["rejected"]([r for r in rows if r.startswith(("VO ", "WR "))])
        assert sum(r.startswith("WS ") for r in rows) == 1
        return [r for r in rows if r.startswith(("WR ", "WC ", "WS ", "TEST "))]

    for foreign in (127, 128):
        histories = []
        for active in (False, True):
            text = parent["trace"](active, True, foreign, v128=True)
            rows = replay(text)
            note, = [r for r in rows if r.startswith("TEST ")]
            assert note == ("TEST entry=22 tokens=E4X1" if active else
                            "TEST entry=20 tokens=E4R0A0X0")
            histories.append([r for r in rows if r != note])
            # Insert after the first veto but before the next worker record.
            # Make room without changing WC, VO or sweep timestamps.
            lines = text.splitlines(keepends=True)
            i, = [j for j, r in enumerate(lines) if "55.989134: rpm_status:" in r]
            h, = [j for j, r in enumerate(lines) if r.startswith("# entries-in-buffer/")]
            lines[h] = re.sub(r"\d+", lambda m: str(int(m[0])+1), lines[h])
            for j in range(i+1, len(lines)):
                if "gte_vo_get:" in lines[j]:
                    break
                lines[j] = re.sub(r"55\.(989[0-9]{3}):", lambda m: f"55.{int(m[1])+1}:", lines[j])
            extra = lines[i].replace("55.989134:", "55.989135:")
            local = extra.replace(f"worker-{foreign}", "worker-123")
            events = (extra, local.replace("RPM_SUSPENDED", "INVALID"),
                      local.split("rpm_status:")[0] +
                      "rpm_return_int: rpm_suspend+0x4/0x80:f600000.dc9x00 ret=0\n")
            for event, counts in zip(events, ("2 0 0", "1 1 0", "1 0 1"), strict=True):
                assert replay("".join(lines[:i+1] + [event] + lines[i+1:]), counts) == rows
        assert histories[0] == histories[1]
    print("Two supplier shapes distinguished across four synthetic ledgers, twelve hidden-event collisions reproduced")


if __name__ == "__main__":
    if not __debug__:
        raise SystemExit("Run without -O")
    source = (root / "stock-composer-frame.c").read_text()
    # Count branches in the host copy only. Check each insertion site is unique.
    hooks = (
        ("static bool rpm_note(", "static unsigned audit_foreign, malformed, skipped;\n{}"),
        ("wr_conflict(&w->wr, r);", "audit_foreign++, {}"),
        ("if (!rpm_parse(r, &sample, false)) {", "{}\n        malformed += worker;"),
        ("if (sample.kind == 'I' || sample.kind == 'S')", "{}\n        skipped += worker;\n    {}"),
        ("        report_worker(&w, emit);", "{}" + inspect),
    )
    for key, patch in hooks:
        assert source.count(key) == 1
        source = source.replace(key, patch.replace("{}", key))
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / "inspect"
        subprocess.run([*shlex.split(os.environ.get("CC", "cc")), "-Wall", "-Wextra", "-Werror",
                        "-DFRAME_REPLAY", "-DFRAME_DETAIL", "-DFRAME_RESUME_ENTRY",
                        "-DCLOCK114_SYNTHETIC", "-I", root, "-x", "c", "-", "-o", exe],
                       input=source, text=True, check=True)
        exercise(exe)
