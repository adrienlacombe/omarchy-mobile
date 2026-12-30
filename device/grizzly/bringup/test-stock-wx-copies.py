#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Paired-copy checks. All WX rows here are synthetic, including on v128."""
from pathlib import Path
import json
import runpy
import subprocess
import tempfile
import sys

root = Path(__file__).resolve().parent
paired = runpy.run_path(str(root / "decode-stock-parent-window.py"))["paired"]
suite = runpy.run_path(str(root / "test-stock-wx.py"))
tag = b"a"*32
prefix = b"grizzly-retain: boot " + tag + b" " + b"b"*32 + b"\n"
label = b"grizzly-composer-exec: "
wx = label + suite["wx"].encode() + b"\n"


def reject(direct, copy, key):
    try:
        paired(direct, copy, key, overlap=True)
    except ValueError:
        return
    raise AssertionError("accepted inconsistent copies")


def check(direct, copy, key):
    reject(direct, copy, key)
    for row in (wx, label + b"WX unavailable reason=foreign foreign=2 end\n"):
        def insert(blob):
            assert blob.count(label + b"WS ") == 1
            end = blob.index(b"\n", blob.index(label + b"WS ")) + 1
            return blob[:end] + row + blob[end:]
        a, b = map(insert, (direct, copy))
        result = paired(a, b, key, overlap=True)
        assert result["matching_tail"] and result["caller_counts_checked"]
        assert result["supplier_path"] == result["pairing"] == "unavailable"
        assert result["ownership"] == result["drop"] == result["vote"] == "unproven"
        assert result["wx"] == (dict(entry=20, roles="7f", tokens="E4R0A0X0") if row == wx
                                else dict(reason="foreign", foreign=2))
        reject(a, copy, key)
        reject(a, b, key[:-1])
        reject(a, b + a[-65536:], key)
        for old, new in ((row, row*2), (row, label+b"other\n"+row),
                         (b"joined=1", b"joined=0"), (b"PC total=", b"PC bad="),
                         (b"Binder profile intact", b"Binder profile lost")):
            assert old in a and old in b
            reject(a.replace(old, new), b.replace(old, new), key)


if __name__ == "__main__":
    if not __debug__ or len(sys.argv) > 2:
        sys.exit("Run without -O: test-stock-wx-copies.py [PRIVATE_WORK_DIR]")
    counts = ",".join(["0"]*18)
    rows = ["frame end events=100 joined=1", f"PC total=0 profile=3ffff idle={counts} task={counts} end",
            *suite["prefix"], "Binder profile intact"]
    tail = b"x"*65536 + b"\n" + b"".join(label + r.encode() + b"\n" for r in rows)
    check(prefix + tail, tail, tag)
    print("Paired WX evidence, mismatches and clipped copies checked")
    if len(sys.argv) == 2:
        work = Path(sys.argv[1])
        trial = work / "grizzly-v128-trial"
        check((trial / "ramoops.local").read_bytes(), (trial / "latest.local").read_bytes(),
              (work / "grizzly-v128-worker/tag").read_bytes().strip())
        # Exercise the CLI and the retention verifier against private copies.
        with tempfile.TemporaryDirectory() as tmp:
            files = []
            for name in ("ramoops.local", "latest.local"):
                data = (trial / name).read_bytes()
                ws, = [r for r in data.splitlines(keepends=True) if label+b"WS " in r]
                f = Path(tmp) / name
                f.write_bytes(data.replace(ws, ws + ws.split(label)[0] + wx))
                files.append(f)
            cmd = [sys.executable, root / "decode-stock-parent-window.py", "--overlap", "--copies",
                   *files, work / "grizzly-v128-worker/tag"]
            result = subprocess.run(cmd, capture_output=True, timeout=15, check=True)
            assert json.loads(result.stdout)["wx"]["tokens"] == "E4R0A0X0"
            for f in files:
                data = f.read_bytes()
                assert b"cut=0" in data
                f.write_bytes(data.replace(b"cut=0", b"cut=1"))
            assert subprocess.run(cmd, capture_output=True, timeout=15).returncode
        print("Saved v128 copies rejected without WX, synthetic additions checked in memory")
