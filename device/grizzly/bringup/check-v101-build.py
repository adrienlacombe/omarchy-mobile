#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Compare two private Grizzly fixture directories offline."""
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


# The return-site classes are specific to the reviewed stock D1 kernel.
D1_BOOT = "7b5537d318aed78fe52538ce9e08c2dd9800bb25a0df501d94a816af5171603a"


def check(old, new, *, v104=False, v112=False, v117=False):
    if sum((v104, v112, v117)) > 1:
        raise ValueError("conflicting build modes")
    before, after = verified_images(old), verified_images(new)
    if {name for name in before if before[name] != after[name]} != {"init_boot.img"}:
        raise ValueError("expected only init_boot.img to change")
    if (v112 or v117) and after["boot.img"] != D1_BOOT:
        raise ValueError("unrecognized D1 kernel build")
    delta["compare"]((old / "inventory.cpio").read_bytes(),
                     (new / "inventory.cpio").read_bytes(),
                     expected=delta["ALLOWED"] if v104 or v112 else {delta["COLLECTOR"]}, count=46)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--v104", "--v105", "--v106", "--v107", "--v108", "--v110", "--v111", action="store_true", help="require both collector and probe script changes from the previous fixture")
    mode.add_argument("--v112", "--v113", "--v114", "--v115", "--v116", "--v119", "--v120", action="store_true", help="require the reviewed D1 boot image and both collector and probe changes")
    mode.add_argument("--v117", "--v118", "--v121", "--v122", "--v123", "--v124", "--v125", "--v126", action="store_true",
                      help="require the reviewed D1 boot image and only a collector change")
    parser.add_argument("old", type=Path)
    parser.add_argument("new", type=Path)
    args = parser.parse_args()
    try:
        check(args.old, args.new, v104=args.v104, v112=args.v112, v117=args.v117)
    except (ValueError, OSError) as exc:
        parser.exit(1, f"build rejected: {exc}\n")
    changes = "collector and probe script" if args.v104 or args.v112 else "collector"
    print(f"Both five-image sets verified. Only init_boot changed, with a new {changes}.")
