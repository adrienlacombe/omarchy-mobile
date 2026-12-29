#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Check v125 task comparisons without relaxing worker rejection."""
from pathlib import Path
import os
import re
import runpy
import shlex
import subprocess
import tempfile

root = Path(__file__).resolve().parent
parent = runpy.run_path(str(root / "test-stock-parent-suspend.py"))
trace, worker = parent["trace"], parent["worker"]


def insert(text, before, extra):
    header = re.search(r"entries-written: (\d+)/([0-9]+)", text)
    n = int(header[1]) + len(extra)
    lines = text.replace(header[0], f"entries-written: {n}/{n}").splitlines()
    pos = next((i for i, line in enumerate(lines) if before in line), len(lines))
    return "\n".join(lines[:pos] + extra + lines[pos:]) + "\n"


def exercise(exe):
    def run(text, task=None, index=1, total=1, gap=10):
        p = subprocess.run([exe], input=text, capture_output=True, text=True, timeout=15)
        assert p.returncode == 0 and not p.stderr and "joined=1" in p.stdout, p.stderr
        rows = [r for r in p.stdout.splitlines() if r.startswith(("VO ", "WR ", "WC ", "SD ", "WS "))]
        ws = [r for r in rows if r.startswith("WS ")]
        if task is None:
            assert not ws, ws
            return
        assert ws == [f"WS sweep={index}/{total} gap_us={gap} task={task} end"], rows[-4:]
        report = worker["sweep"](rows)
        assert report["sweep"] == dict(index=index, total=total, gap_us=gap, task=task)
        assert report["supplier_path"] == "unavailable" and report["ownership"] == "unproven"
        assert report["causal_link"] == "unproven"
        parent["suite"]["rejected"]([r for r in rows if r.startswith(("VO ", "WR "))])

    for active in (True, False):
        for cancel in (True, False):
            run(trace(active, cancel, None))
            run(trace(active, cancel, 127), "same")
            run(trace(active, cancel, 128), "different")
    text = trace()
    for old, new in (("55.987456", "55.987691"), ("55.988335", "55.988325"),
                     ("RPM_SUSPENDED", "RPM_ACTIVE"),
                     ("dc9x00 status=RPM_SUSPENDED", "dc9x00:dpu_be@80000 status=RPM_SUSPENDED"),
                     ("worker-127", "worker-127junk"), ("worker-127", "worker-0127"),
                     ("worker-127", "worker-123"), ("worker-127", "          <idle>-0"),
                     ("gte_vo_get: (probe) a=0x0", "gte_vo_get: (probe) a=0x1"),
                     ("gte_vo_pending:", "gte_vo_get:")):
        assert old in text
        run(text.replace(old, new))
    lines = text.splitlines()
    sample = next(l for l in lines if "RPM_SUSPENDED" in l)
    def event(site, us):
        line = next(l for l in lines if "55." in l and f"gte_{site}:" in l)
        return re.sub(r"55\.\d{6}:", f"55.{us:06d}:", line)
    run(text.replace(sample, sample.replace("worker-127", "worker-127bad")))
    run(text.replace(sample, sample.replace("worker-127 ( 101)", "          <idle>-0       (-------)")))
    run(text.replace(sample, sample.replace("worker-127 ", "worker-127     ")), "same")
    # The first mismatch wins, even with a later, more convenient task.
    other = sample.replace("worker-127", "worker-128").replace("988335", "988334")
    run(insert(text, sample, [other]), "different", gap=9)
    run(insert(text, sample, [other.replace("SUSPENDED", "ACTIVE")]))
    run(insert(text, sample, [event("sd_begin", 988330)]))
    run(insert(text, "gte_vo_get:", [event("pm_worker", 989000)]))
    run(insert(text, sample, [event("vo_cancel", 988335)]))
    run(insert(text, sample, [event("vo_cancel", 988325)]))
    # A later open sweep or malformed layer must suppress the comparison.
    run(insert(text, "end-of-file", [event("sd_begin", 991000)]))
    run(text.replace("gte_sd_layer: (probe) a=0xd", "gte_sd_layer: (probe) a=0xb"))
    group = [l for l in lines if "55." in l and ("gte_sd_" in l or "gte_reset:" in l)]
    assert len(group) == 18
    def sweep(us, tid):
        return [re.sub(r"55\.\d{6}:", f"55.{us+i:06d}:", l.replace("worker-127", f"worker-{tid}"))
                for i, l in enumerate(group)]
    # Reconstruct the five-row shape. Later matching IDs must not bias selection.
    five = insert(text.replace("gte_sd_layer 40 0", "gte_sd_layer 96 0"), "gte_sd_begin:", sweep(986000, 128))
    five = insert(five, "end-of-file", sweep(991000, 128) + sweep(992000, 127) + sweep(993000, 128))
    run(five, "same", 2, 5)
    run(five.replace(sample, sample.replace("worker-127", "worker-128")), "different", 2, 5)
    run(insert(five, "end-of-file", sweep(994000, 127) + sweep(995000, 127)))
    print("Sweep identity, first mismatch, strict times, later damage and capacity passed")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / "sweep"
        subprocess.run([*shlex.split(os.environ.get("CC", "cc")), "-Wall", "-Wextra",
                        "-Werror", "-DFRAME_REPLAY", "-DFRAME_DETAIL", "-DFRAME_RESUME_ENTRY",
                        "-DCLOCK114_SYNTHETIC", root / "stock-composer-frame.c", "-o", exe], check=True)
        exercise(exe)
