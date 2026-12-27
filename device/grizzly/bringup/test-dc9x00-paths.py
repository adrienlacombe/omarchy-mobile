#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Compile and exercise the mainline display helpers and threaded TE model."""
import os
from pathlib import Path
import shlex
import subprocess
import tempfile

root = Path(__file__).resolve().parent
cc = shlex.split(os.environ.get("CC", "cc"))
with tempfile.TemporaryDirectory() as tmp:
    for name in ("panel", "flip", "te-model", "scanout"):
        exe = Path(tmp) / name
        subprocess.run([*cc, "-pthread", "-std=c11", "-Wall", "-Wextra", "-Werror",
                        root / f"test-dc9x00-{name}.c", "-o", exe], check=True)
        subprocess.run([exe], check=True, timeout=30)
print("panel reset, handoff, threaded TE, flip and shared scanout tests passed")
