#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Mutation checks against private archives. No changes written to either."""

import runpy
import sys
from pathlib import Path

m = runpy.run_path(str(Path(__file__).with_name("check-v127-build.py")))
old, new = map(Path, sys.argv[1:])
m["check"](old, new)
a, b = [(d / "inventory.cpio").read_bytes() for d in (old, new)]
t, u = map(m["tag"], (old, new))
mutations = [(b, t), (b.replace(u, t, 1), u)]
for marker in (
    b"delay=120\n",
    b'stock_nv_guard "$bb"',
    b"uic_absent",
    b"uic_expired",
    b"RD reason=%s",
    b"UFS UIC trace",
    b"probes=14 missed=0",
):
    assert marker in b
    mutations.append((b.replace(marker, b"X" * len(marker), 1), u))
for data, token in mutations:
    try:
        m["verify_delta"](a, data, t, token)
    except ValueError:
        continue
    raise AssertionError("mutation accepted")
print(f"Verified both builds and rejected all {len(mutations)} mutations")
