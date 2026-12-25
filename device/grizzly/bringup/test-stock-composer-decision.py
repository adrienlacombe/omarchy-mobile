#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Drive the real formatter, retention replay and v99 decision CLI together."""
import json
import runpy
import subprocess
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
suite = runpy.run_path(str(HERE / "test-stock-composer-frame.py"))
relay = runpy.run_path(str(HERE / "test-stock-composer-retain.py"))
console = relay["console"]
tag = relay["TAG"]

with tempfile.TemporaryDirectory() as tmp:
    binary = Path(tmp) / "frame"
    validator = Path(tmp) / "retain"
    expected = Path(tmp) / "tag"
    expected.write_text(tag)
    subprocess.run(["cc", "-DFRAME_REPLAY", "-DFRAME_DETAIL",
                    HERE / "stock-composer-frame.c", "-o", binary], check=True)
    subprocess.run(["cc", "-DRETAIN_REPLAY", "-DFRAME_CAPTURE", f'-DRETAIN_TRIAL="{tag}"',
                    HERE / "stock-composer-retain.c", "-o", validator], check=True)

    def packet(events):
        trace = suite["trace"](suite["START"] + suite["MODE"] + events +
                               suite["overflow_irq"]() + suite["RETURN"])
        rows = subprocess.check_output([binary], input=trace, text=True).splitlines()
        return console(relay["fixture_rows"]() + [relay["EXEC"] + line for line in rows] +
                       [relay["EXEC"] + f"{name} hits=1 written=1 reported=1 complete=1"
                        for name in ("Binder", "BinderRetry")])

    def check(data, verdict=None):
        p = subprocess.run(["python3", HERE / "check-te-decision.py", "--json",
                            "--require-tag", expected], input=data, capture_output=True)
        if verdict is None:
            assert p.returncode == 1 and p.stderr.startswith(b"unusable:"), p.stderr
            return
        assert p.returncode == 0, p.stderr
        result = json.loads(p.stdout)
        assert result["verdict"] == verdict, result
        return result

    direct = packet(suite["PANEL"] + [suite["te"]("clear", 0x80008, 0x2000000)] + suite["TIMEOUT"])
    assert "clear" in check(direct, "unobserved")["sites"]
    check(packet(suite["PANEL"][:-1] + [suite["te"]("base", 1, 2)] +
                 suite["TIMEOUT"][2:]), "count-changed")
    p = subprocess.run([validator], input=direct, capture_output=True)
    assert p.returncode == 2
    copy = console([relay["BOOT"] + "c"*32] +
                   [line.removeprefix("<6>") for line in p.stdout.decode().splitlines()])
    assert not check(copy, "unobserved")["sites"]
    for bad in (copy[:-4], copy.replace(b"row 0 ", b"row 1 "),
                copy.replace(b"hits=1", b"hits=2"), direct + direct,
                direct.replace(tag.encode(), b"d"*32), direct.replace(b"joined=1", b"joined=10"),
                direct.replace(b"cut=0", b"cut=1"), direct.replace(b"profile intact", b"profile incomplete"),
                direct.replace(b"complete=1", b"complete=0"), direct.replace(b"frame mode", b"missing"),
                b"grizzly-retain: row 999 frame end joined=10 te=invalid\n"):
        check(bad)
print("Tagged direct and relayed consoles, CRC, incomplete and conflicting evidence checked")
