#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Use the production clock reader on a mock ring during the full WX replay."""
import os
from pathlib import Path
import re
import runpy
import shlex
import subprocess
import tempfile

root = Path(__file__).resolve().parent
trace = runpy.run_path(str(root / "test-stock-parent-suspend.py"))["trace"]
record = re.compile(r"^.*?-(\d+)\s+\(.*?\)\s+\[(\d+)\]\s+\S+ (\d+)\.(\d{6}): ([^: ]+)", re.M)


def group(name):
    for prefix, family in (("rpm_", "rpm"), ("kernel_stack", "ftrace"), ("irq_", "irq"),
                           ("dma_fence_", "dma_fence"), ("send_mail_", "power_controller"),
                           ("recv_result_", "power_controller"), ("hal_", "grizzly_binder"),
                           ("client_", "grizzly_binder")):
        if name.startswith(prefix):
            return family
    return "grizzly_frame"


def exercise(tmp):
    # Use a relative fixture directory. Only the normal rendering uses stdin.
    source = (root / "stock-composer-frame.c").read_text()
    hook = '#include "stock-composer-gets.h"'
    assert source.count(hook) == 1
    source = source.replace(hook, '''#undef RING
#define RING "ring"
#undef FRAME_REPLAY
#include "stock-composer-clock.h"
#define FRAME_REPLAY 1
''' + hook)
    exe = tmp / "frame"
    subprocess.run([*shlex.split(os.environ.get("CC", "cc")), "-Wall", "-Wextra", "-Werror",
                    "-DFRAME_REPLAY", "-DFRAME_DETAIL", "-DFRAME_RESUME_ENTRY",
                    "-I", root, "-x", "c", "-", "-o", exe], input=source, text=True, check=True)
    ring = tmp / "ring"
    (ring / "options").mkdir(parents=True)
    (ring / "tracing_on").write_text("0\n")
    (ring / "options/context-info").write_text("1\n")
    raw = ring / "options/raw"
    raw.write_text("0\n")
    splice = runpy.run_path(str(root / "test-stock-wx-trace.py"))["splice"]
    for active, tokens in ((False, "E4R0A0X0"), (True, "E4X1"), (True, None)):
        text = trace(active, True, 127, v128=True)
        if tokens is None:
            # Put a foreign return and a skipped worker return in the same
            # displayed microsecond. Neither may enter the worker samples.
            extra = [f"worker-{tid} ( 101) [001] d.... 55.989135: rpm_return_int: "
                     "rpm_idle+0x4/0x80:f600000.dc9x00 ret=0" for tid in (127, 123)]
            text = splice(text, "55.989135:", "55.989135:", extra)
        rows = []
        ids = {}
        for m in record.finditer(text):
            tid, cpu, sec, us, name = m.groups()
            if name == "<stack":
                name = "kernel_stack"
            key = ids.setdefault(name, 10 + len(ids))
            path = ring / "events" / group(name) / name
            path.mkdir(parents=True, exist_ok=True)
            (path / "format").write_text(f"name: {name}\nID: {key}\nformat:\n")
            rows.append(f"{tid} {int(cpu)} {sec}{us}000 type: {key}\n")
        header = f"# entries-in-buffer/entries-written: {len(rows)}/{len(rows)}\n"
        assert header in text
        # The worker role-0 entry and the following stack header can round
        # to a single microsecond. Only a strictly ordered raw pair qualifies.
        us = 989152 if tokens else 989135
        anchor = 55_000_000_000 + us * 1000
        i, = [j for j, r in enumerate(rows) if f" {anchor+1000} " in r]
        assert f" {anchor} " in rows[i-1]
        text = text.replace(f"55.{us+1}:", f"55.{us}:")
        for delta in (1, 0, -1, 500):
            sample = rows[i].replace(str(anchor+1000), str(anchor+delta))
            (ring / "trace").write_text(header + "".join(rows[:i] + [sample] + rows[i+1:]))
            p = subprocess.run([exe], cwd=tmp, input=text, capture_output=True,
                               text=True, timeout=10, check=True)
            assert not p.stderr and raw.read_text() == "0\n"
            assert "WR unavailable reason=rpm-task" in p.stdout
            if delta != 1:
                assert "NT unavailable reason=raw-time" in p.stdout
                assert "WX " not in p.stdout and "WF " not in p.stdout
            elif tokens:
                assert p.stdout.count("WX ") == 1 and f"tokens={tokens} end" in p.stdout
            else:
                assert "WX unavailable reason=foreign foreign=2 end" in p.stdout
                assert "WF events=FDD.2FDI02LDI02 end" in p.stdout


if __name__ == "__main__":
    if not __debug__:
        raise SystemExit("Run without -O")
    with tempfile.TemporaryDirectory() as work:
        exercise(Path(work))
    print("WX stack and WF skipped returns require distinct ordered raw timestamps")
