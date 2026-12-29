#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Decode one PC row from a verified direct capture, independently of PU/PZ."""
from itertools import islice
import json
import re
import sys

# Probe labels in v119 wire order. Numbered sites distinguish branches in
# the same D1 vs_drm.ko function, not the order of events in any one trace.
ROLES = {
    "pc_a": "vblank_enable_worker",
    "pc_b": "vblank_disable_first",
    "pc_c": "vblank_disable_second",
    "pc_d": "crtc_debugfs",
    "pc_e": "ltm_histogram_ioctl",
    "pc_f": "dc_bind_1",
    "pc_g": "dc_bind_2",
    "pc_h": "dc_unbind",
    "pc_i": "sscd_payload_1",
    "pc_j": "sscd_payload_2",
    "pc_k": "sscd_payload_3",
    "pc_l": "register_dump",
    "pc_m": "writeback_irq_disable",
    "pc_n": "backend_bind",
    "pc_o": "writeback_bind",
    "rp_rs": "software_reset",
    "rp_ds": "atomic_disable",
    "rp_os": "enter_power_off",
}
COUNT = r"(?:0|[1-9][0-9]?)"
VECTOR = rf"{COUNT}(?:,{COUNT}){{17}}"
SUMMARY = re.compile(rf"PC total=({COUNT}) profile=3ffff idle=({VECTOR}) task=({VECTOR}) end")
BLOCKED = re.compile(r"PC unavailable reason=(limit|time|selector|format) "
                     r"row=([1-9][0-9]?) site=(pc_[a-o]|rp_[rdo]s) end")


def decode(lines):
    rows = list(islice(lines, 2))
    if len(rows) != 1:
        raise ValueError("expected exactly one PC record")
    blocked = BLOCKED.fullmatch(rows[0])
    if blocked:
        reason, ordinal, site = blocked.groups()
        if int(ordinal) > 97 or (reason == "limit") != (ordinal == "97"):
            raise ValueError("invalid PC failure ordinal")
        raise ValueError(f"{reason} at row {ordinal} site {site} ({ROLES[site]})")
    parsed = SUMMARY.fullmatch(rows[0])
    if not parsed:
        raise ValueError("invalid PC summary")
    total = int(parsed[1])
    idle, task = (dict(zip(ROLES, map(int, field.split(",")))) for field in parsed.groups()[1:])
    if total > 96 or sum(idle.values()) + sum(task.values()) != total:
        raise ValueError("inconsistent PC counts")
    # A branch hit establishes neither a matched helper event nor a PM put.
    return dict(total=total, roles=ROLES.copy(), idle_hits=idle, task_hits=task,
                attribution="unavailable")


if __name__ == "__main__":
    try:
        print(json.dumps(decode(line.removesuffix("\n") for line in sys.stdin), indent=2))
    except ValueError as exc:
        sys.exit(f"PC unavailable: {exc}")
