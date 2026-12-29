#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Exercise the offline v101 comparison with synthetic images and newc data."""
import hashlib
from pathlib import Path
import runpy
import tempfile
import subprocess
import sys
from unittest.mock import patch

check = runpy.run_path(str(Path(__file__).with_name("check-v101-build.py")))["check"]


def entry(name, data=b""):
    fields = [0, 0o100755, 0, 0, 1, 0, len(data), 0, 0, 0, 0, len(name) + 1, 0]
    block = b"070701" + b"".join(b"%08x" % x for x in fields) + name.encode() + b"\0"
    return block + bytes(-len(block) % 4) + data + bytes(-len(data) % 4)


def fixture(root, version, count=42):
    images = root / "images"
    images.mkdir(parents=True, exist_ok=True)
    rows = []
    for name in ("boot", "init_boot", "vendor_boot", "vendor_kernel_boot", "dtbo"):
        data = version if name == "init_boot" else name.encode()
        (images / (name + ".img")).write_bytes(data)
        rows.append(f"{hashlib.sha256(data).hexdigest()}  {name}.img\n")
    (images / "SHA256SUMS").write_text("".join(rows))
    (root / "inventory.cpio").write_bytes(
        b"".join(entry(f"f{i}") for i in range(count)) +
        entry("grizzly-inventory/stock-composer-trace.sh", b"script") +
        entry("grizzly-composer/trace-collector", version) +
        entry("init", b"guard") + entry("TRAILER!!!"))


with tempfile.TemporaryDirectory() as tmp:
    old, new = Path(tmp, "old"), Path(tmp, "new")
    fixture(old, b"old")
    fixture(new, b"new")
    check(old, new)

    def rejected(reason, **mode):
        try:
            check(old, new, **mode)
        except ValueError as exc:
            assert reason in str(exc), exc
            return
        raise AssertionError(reason)

    archive = new / "inventory.cpio"
    raw = archive.read_bytes()
    rejected("unexpected archive delta", v104=True)
    both = raw.replace(b"script", b"probes")
    rejected("unrecognized D1 kernel build", v117=True)
    with patch.dict(check.__globals__, D1_BOOT=hashlib.sha256(b"boot").hexdigest()):
        check(old, new, v117=True)
        rejected("conflicting build modes", v112=True, v117=True)
        for edited in (both, raw.replace(b"guard", b"other"), (old / "inventory.cpio").read_bytes()):
            archive.write_bytes(edited)
            rejected("unexpected archive delta", v117=True)
    archive.write_bytes(both)
    check(old, new, v104=True)
    subprocess.run([sys.executable, Path(__file__).with_name("check-v101-build.py"),
                    "--v111", old, new], check=True, stdout=subprocess.PIPE)
    # Even identical old/new kernels must match the pinned build.
    for version in ("--v112", "--v113", "--v114", "--v115", "--v116", "--v117", "--v118", "--v119", "--v120", "--v121", "--v122", "--v123", "--v124", "--v125", "--v126"):
        wrong = subprocess.run([sys.executable, Path(__file__).with_name("check-v101-build.py"),
                                version, old, new], capture_output=True)
        assert wrong.returncode == 1 and b"unrecognized D1 kernel build" in wrong.stderr
    # A probe-changing mode cannot be combined with the collector-only alias.
    conflict = subprocess.run([sys.executable, Path(__file__).with_name("check-v101-build.py"),
                               "--v120", "--v118", old, new], capture_output=True)
    assert conflict.returncode == 2 and b"not allowed with argument" in conflict.stderr
    rejected("unexpected archive delta")
    archive.write_bytes(both.replace(b"guard", b"other"))
    rejected("unexpected archive delta", v104=True)
    archive.write_bytes(raw)
    manifest = new / "images/SHA256SUMS"
    clean = manifest.read_text()
    first = clean.splitlines(keepends=True)[0]
    for bad, reason in ((clean + first, "repeated"), (clean[len(first):], "incomplete"),
                        (clean.replace("boot.img", "wrong.img", 1), "unexpected"),
                        ("g" + clean[1:], "malformed"), (clean + "garbage\n", "malformed")):
        manifest.write_text(bad)
        rejected(reason)
    manifest.write_text(clean)
    (new / "images/boot.img").write_bytes(b"evil")
    rejected("checksum mismatch")
    manifest.write_text(clean.replace(hashlib.sha256(b"boot").hexdigest(),
                                      hashlib.sha256(b"evil").hexdigest()))
    rejected("only init_boot")
    fixture(new, b"new")
    archive = new / "inventory.cpio"
    raw = archive.read_bytes()
    for word in (b"guard", b"script"):
        archive.write_bytes(raw.replace(word, b"x" * len(word)))
        rejected("unexpected archive delta")
    fixture(old, b"old", 41)
    fixture(new, b"new", 41)
    rejected("entry count")
print("v101 through v126 manifest, image and archive controls passed")
