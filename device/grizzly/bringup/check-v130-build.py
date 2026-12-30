#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Check the packed v129 to v130 delta and both bounded WF messages."""
import argparse
from pathlib import Path
import runpy

prior = runpy.run_path(str(Path(__file__).with_name("check-v129-build.py")))
formats = (b"WF events=%s end", b"WF unavailable reason=%s end")


def markers(old, new):
    if any(fmt in old or new.count(fmt) != 1 for fmt in formats):
        raise ValueError("expected both WF formats only in the new collector")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("old", "new", "rebuilt"):
        parser.add_argument(name, type=Path)
    parser.add_argument("--negative", action="store_true")
    args = parser.parse_args()
    rebuilt = args.rebuilt.read_bytes()
    prior["prior"]["check"](args.old, args.new, rebuilt, args.negative)
    old = (args.old / "inventory.cpio").read_bytes()
    if any(old.count(fmt) != 1 or rebuilt.count(fmt) != 1 for fmt in prior["formats"]):
        raise ValueError("missing or duplicate WX format")
    markers(old, rebuilt)
    if args.negative:
        for fmt in formats:
            for a, b in ((old + fmt, rebuilt), (old, rebuilt.replace(fmt, b"")), (old, rebuilt + fmt)):
                try:
                    markers(a, b)
                except ValueError:
                    continue
                raise AssertionError("accepted changed WF markers")
        print("Six WF marker mutations rejected")
    print("Both manifests, packed inventories, UIC helper and rebuilt WF collector passed")
