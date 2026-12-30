#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Compile and exercise the mainline display helpers and threaded TE model."""
import argparse
import os
import runpy
from pathlib import Path
import shlex
import subprocess
import tempfile

root = Path(__file__).resolve().parent
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--v115", type=Path, help="private tagged v115 diagnostic rows")
args = parser.parse_args()
sequence = []
if args.v115:
    decode = runpy.run_path(str(root / "decode-stock-resumes.py"))["decode"]
    paths = decode(args.v115.read_text().splitlines())["supplier_entry_paths"]
    # Lowercase denotes a supplier get without an additional ON.
    sequence = ["".join(p["kind"] if p["vote_observed"] else p["kind"].lower()
                        for p in paths)]

cc = shlex.split(os.environ.get("CC", "cc"))
with tempfile.TemporaryDirectory() as tmp:
    for name in ("panel", "flip", "te-model", "scanout", "vblank", "temporary", "active", "parent-active", "cancel-overlap", "disposition", "owner-race", "producer",
                 "probe", "retry", "worker", "async", "admission", "teardown", "generation", "retained", "debug", "supplier", "continuation", "wake", "registry", "delivery", "rollback", "join", "preput", "lookup", "registration", "manual", "unregister", "cleanup"):
        exe = Path(tmp) / name
        subprocess.run([*cc, "-pthread", "-std=c11", "-Wall", "-Wextra", "-Werror",
                        root / f"test-dc9x00-{name}.c", "-o", exe], check=True)
        subprocess.run([exe], check=True, timeout=30)
        if name == "scanout" and sequence:
            subprocess.run([exe, *sequence], check=True, timeout=30)
            print("Decoded v115 acquisition sequence passed")
print("panel reset, handoff, threaded TE, flip, shared scanout, vblank references, temporary disable, active enable, active parent, cancel overlap, drop evidence, PM producer, probe, retry, worker, async, admission, teardown, generation, retained, debug, supplier, continuation, wake, registry, delivery, rollback, join, preput, lookup, registration, manual, unregister and cleanup tests passed")
