#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Offline v126 to v127 comparison. Supply the two private bundle directories."""

import argparse
import re
import runpy
from pathlib import Path

here = Path(__file__).resolve().parent
checks = runpy.run_path(str(here / "check-v101-build.py"))
delta = checks["delta"]
window = runpy.run_path(str(here / "build-stock-uic-window.py"))
UIC = "grizzly-inventory/stock-ufs-uic-trace.sh"


def tag(bundle):
    raw = (bundle.parent / "tag").read_bytes()
    if not re.fullmatch(rb"[0-9a-f]{32}\n", raw):
        raise ValueError("invalid trial tag")
    return raw[:-1]


def verify_delta(a, b, old_tag, new_tag):
    delta["compare"](a, b, expected={UIC, delta["COLLECTOR"]}, count=46)
    # The pinned toolchain emits the tag twice in the collector.
    if (
        old_tag == new_tag
        or a.count(old_tag) != 2
        or b.count(new_tag) != 2
        or new_tag in a
        or old_tag in b
    ):
        raise ValueError("expected a unique fresh trial tag")
    original = delta["inventory"](a)
    current = delta["inventory"](b)
    if original[UIC][1].hex() != window["BASE"] or current[UIC][1].hex() != (
        "be99aadd76a5e435423265c83e08a821ef061f6ed19a02b19ea9ee798c5fa31a"
    ):
        raise ValueError("unexpected UIC script")
    if int(current[UIC][0][14:22], 16) & 0o170000 != 0o100000:
        raise ValueError("UIC script must be regular")
    # After reversing the tag, every byte in the collector must match.
    delta["compare"](a, b.replace(new_tag, old_tag), expected={UIC}, count=46)


def check(old, new):
    before, after = map(checks["verified_images"], (old, new))
    if after["boot.img"] != checks["D1_BOOT"]:
        raise ValueError("wrong D1 boot image")
    if {n for n in before if before[n] != after[n]} != {"init_boot.img"}:
        raise ValueError("only init_boot may change")
    verify_delta(
        (old / "inventory.cpio").read_bytes(),
        (new / "inventory.cpio").read_bytes(),
        tag(old),
        tag(new),
    )


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("old", type=Path)
    parser.add_argument("new", type=Path)
    args = parser.parse_args()
    check(args.old, args.new)
    print("Both manifests, D1 boot, exact UIC helper and tag-only collector change verified")
