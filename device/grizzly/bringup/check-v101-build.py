#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Offline v100 to v101 or v103 to v104 or v104 to v105 or v105 to v106 or v106 to v107 or v107 to v108 or v109 to v110 or v110 to v111 comparison of two private fixture directories."""
import argparse
import hashlib
from pathlib import Path
import re
import runpy

HERE = Path(__file__).resolve().parent
delta = runpy.run_path(str(HERE / "check-initramfs-delta.py"))
IMAGES = runpy.run_path(str(HERE / "check-slot-b.py"))["IMAGE_FILES"]


def verified_images(bundle):
    root = bundle / "images"
    hashes = {}
    for line in (root / "SHA256SUMS").read_bytes().splitlines():
        match = re.fullmatch(rb"([0-9a-f]{64})  ([a-z_]+\.img)", line)
        if not match:
            raise ValueError("malformed checksum row")
        digest, name = (s.decode() for s in match.groups())
        if name not in IMAGES or name in hashes:
            raise ValueError("unexpected or repeated image")
        hashes[name] = digest
    if hashes.keys() != IMAGES:
        raise ValueError("incomplete image set")
    for name, digest in hashes.items():
        path = root / name
        if path.is_symlink() or not path.is_file() or not path.stat().st_size:
            raise ValueError(f"invalid image: {name}")
        with path.open("rb") as stream:
            if hashlib.file_digest(stream, "sha256").hexdigest() != digest:
                raise ValueError(f"checksum mismatch: {name}")
    return hashes


def check(old, new, *, v104=False):
    before, after = verified_images(old), verified_images(new)
    if {name for name in before if before[name] != after[name]} != {"init_boot.img"}:
        raise ValueError("expected only init_boot.img to change")
    delta["compare"]((old / "inventory.cpio").read_bytes(),
                     (new / "inventory.cpio").read_bytes(),
                     expected=delta["ALLOWED"] if v104 else {delta["COLLECTOR"]}, count=46)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--v104", "--v105", "--v106", "--v107", "--v108", "--v110", "--v111", action="store_true", help="require both collector and probe script changes from the previous fixture")
    parser.add_argument("old", type=Path)
    parser.add_argument("new", type=Path)
    args = parser.parse_args()
    try:
        check(args.old, args.new, v104=args.v104)
    except (ValueError, OSError) as exc:
        parser.exit(1, f"build rejected: {exc}\n")
    changes = "collector and probe script" if args.v104 else "collector"
    print(f"Both five-image sets verified. Only init_boot changed, with a new {changes}.")
