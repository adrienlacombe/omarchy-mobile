#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Verify the v127 to v128 collector-only change against a separate rebuild."""
import argparse
import hashlib
from pathlib import Path
import runpy
import struct
import subprocess

prior = runpy.run_path(str(Path(__file__).with_name("check-v127-build.py")))
checks, delta = prior["checks"], prior["delta"]
UIC = bytes.fromhex("be99aadd76a5e435423265c83e08a821ef061f6ed19a02b19ea9ee798c5fa31a")


def unpack(image, packed, archive):
    # D1 v4 init_boot with no kernel, 4096-byte first page.
    if (len(image) < 4096 or image[:8] != b"ANDROID!" or
            struct.unpack_from("<I", image, 40)[0] != 4 or
            struct.unpack_from("<I", image, 20)[0] != 1584):
        raise ValueError("unexpected init_boot header")
    kernel, size = struct.unpack_from("<II", image, 8)
    ramdisk = image[4096:4096 + size]
    if (kernel or len(ramdisk) != size or not packed or not ramdisk.endswith(packed)
            or subprocess.check_output(["lz4", "-dc"], input=packed) != archive):
        raise ValueError("inventory not backed by init_boot ramdisk")
    return ramdisk[:-len(packed)]


def verify(a, b, old_tag, tag, rebuilt):
    collector = delta["COLLECTOR"]
    delta["compare"](a, b, expected={collector}, count=46)
    current = delta["inventory"](b)
    if current[prior["UIC"]][1] != UIC:
        raise ValueError("unexpected UIC diagnostic")
    if (old_tag == tag or a.count(old_tag) != 2 or tag in a or old_tag in b
            or b.count(tag) != 2 or rebuilt.count(tag) != 2):
        raise ValueError("incorrect trial tag")
    if (current[collector][1] != hashlib.sha256(rebuilt).digest()
            or b"WM n=%u seq=%s end" not in rebuilt or b"WM unavailable" not in rebuilt):
        raise ValueError("collector mismatch")


def check(old, new, rebuilt, negative=False):
    a, b = map(checks["verified_images"], (old, new))
    if (a["boot.img"] != checks["D1_BOOT"] or
            {k for k in a if a[k] != b[k]} != {"init_boot.img"}):
        raise ValueError("expected only a D1 init_boot change")
    archives = [(d / "inventory.cpio").read_bytes() for d in (old, new)]
    images = [((d / "images/init_boot.img").read_bytes(), (d / "inventory.cpio.lz4").read_bytes(), raw)
              for d, raw in zip((old, new), archives)]
    if unpack(*images[0]) != unpack(*images[1]):
        raise ValueError("changed ramdisk prefix")
    tags = list(map(prior["tag"], (old, new)))
    verify(*archives, *tags, rebuilt)
    if negative:
        def refuse(fn, *args):
            try:
                fn(*args)
            except ValueError:
                return
            raise AssertionError("accepted mutation")
        image, packed, raw = images[1]
        refuse(unpack, image[:4096], packed, raw)
        refuse(unpack, image, packed, raw[:-1])
        refuse(verify, *archives, *tags, rebuilt[:-1])
        refuse(verify, *archives, tags[0], tags[0], rebuilt)
        for marker in (b"delay=120\n", b'stock_nv_guard "$bb"', b"uic_expired",
                       b"probes=14 missed=0", b"RD reason=", b"WM n=", b"WR unavailable", tags[1]):
            if marker not in raw:
                raise ValueError("missing mutation target")
            refuse(verify, archives[0], raw.replace(marker, b"X"*len(marker), 1), *tags, rebuilt)
        print("12 negative controls rejected")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("old", "new", "rebuilt"):
        parser.add_argument(name, type=Path)
    parser.add_argument("--negative", action="store_true")
    args = parser.parse_args()
    check(args.old, args.new, args.rebuilt.read_bytes(), args.negative)
    print("Both manifests, packed inventories, UIC helper and rebuilt collector passed")
