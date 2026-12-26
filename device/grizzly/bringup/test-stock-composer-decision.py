#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Drive the real formatter, retention replay and v99 decision CLI together."""
import base64
import re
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

    def packet(events, irq=None, *, separate_irq=False):
        trace = suite["trace"](suite["START"] + suite["MODE"] + events +
                               (suite["overflow_irq"]() if irq is None else irq) + suite["RETURN"])
        if separate_irq:
            trace = trace.replace("worker-0 ( 0) [002]", "worker-0 ( 0) [000]")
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

    # A TE leaf can enclose an exact fence match without proving scanout.
    te = suite["te"]
    rising = [(tid, line.replace("439", "440").replace("value=0x1", "value=0x2000000")
               .replace("val=0x1", "val=0x2000000"))
              for tid, line in suite["overflow_irq"]()]
    rising[4] = te("be", tid=0)
    sample = packet(suite["PANEL"] + rising + suite["TIMEOUT"], [])
    check(sample)
    def be(data, valid=True):
        proc = subprocess.run(["python3", HERE / "check-te-decision.py", "--be-only",
                               "--require-tag", expected], input=data, capture_output=True)
        if not valid:
            assert proc.returncode == 1 and proc.stderr.startswith(b"unusable:")
            return
        assert proc.returncode == 0, proc.stderr
        result = json.loads(proc.stdout)
        assert result["verdict"] == "diagnostic-only"
        return result["row"]

    obs = be(sample)
    assert obs["edge"] == obs["signal"] == {"irq": 440, "route": "rising"}
    assert obs["dispatch_after_ack"] and obs["same_invocation"]
    assert obs["signal_us"] > obs["first_te_read_us"] > 0
    relayed = subprocess.run([validator], input=sample, capture_output=True)
    assert relayed.returncode == 2
    saved = console([relay["BOOT"] + "c"*32] +
                    [line.removeprefix("<6>") for line in relayed.stdout.decode().splitlines()])
    assert be(saved) == obs
    check(saved)
    packed = re.search(rb" p=([A-Za-z0-9_-]{20})", sample)[1]
    raw = base64.urlsafe_b64decode(packed)
    legacy = sample.replace(b" p=" + packed, b" b=" + raw[:9].hex().encode())
    assert be(legacy) == dict(obs, progress=None)
    assert obs["progress"]["wait"]["entries"] == ["rising"]
    assert obs["progress"]["wait"]["open"] is None
    assert obs["progress"]["after_until_enable"] == {"unavailable": "missing"}

    # v102 shape. The count changes during rising dispatch, but the
    # matching fence signals after IRQ exit. Producer identity is lost.
    wake = suite["PANEL"] + rising[:5] + [
        te("rise", 0, 1, 1, tid=0), te("select_r", 1, tid=0),
        te("call_r", 0, tid=0), te("update", 0, tid=0),
        te("add", 0, 1, tid=0), te("wake", 0, tid=0),
        te("compare", 1, 2), te("ret_r", 1, tid=0), rising[-1],
        te("finish", 1), *suite["TIMEOUT"][2:]]
    late = packet(wake, [(115, rising[-2][1])], separate_irq=True)
    assert late == packet(wake, [(116, rising[-2][1])], separate_irq=True)
    check(late)
    outside = be(late)
    assert outside["te_result"] == "queued-change"
    assert outside["progress"]["wait"]["open"] == {"route": "rising", "stage": "dispatch"}
    assert outside["signal"] == {"irq": 0, "route": "outside"}
    assert not outside["same_invocation"] and outside["signal_us"] > outside["first_te_read_us"]
    assert be(packet(wake, [], separate_irq=True))["signal"]["route"] == "absent"
    for bad in (saved[:-4], saved.replace(packed, b"A"*20),
                legacy.replace(b"01b8b01b8b", b"01b8b01b9b"),
                legacy.replace(b"01b8b", b"01b8f"), sample.replace(b"complete=1", b"complete=0"),
                sample.replace(packed, packed[:-1]),
                sample.replace(packed, base64.urlsafe_b64encode(raw[:9] + b"\xff"*6))):
        be(bad, False)

    direct = packet(suite["PANEL"] + [suite["te"]("clear", 0x80008, 0x2000000)] + suite["TIMEOUT"])
    assert "clear" in check(direct, "unobserved")["sites"]
    check(packet(suite["PANEL"][:-1] + [suite["te"]("base", 1, 2)] +
                 suite["TIMEOUT"][2:]), "count-changed")
    # Corrupt only the direct detail site, leaving the frame and tag intact.
    assert b" clear " in direct
    for name in (b"Clear", b"unknown", b"9lear", b"clear_extra_long"):
        check(direct.replace(b" clear ", b" " + name + b" ", 1))
    failed = packet([te("panel"), te("outer", 1)] +
                    [te("clear", 0x80008, 0x2000000)] * 40)
    clipped = check(failed, "panel-get-error")
    assert clipped["row"]["flags"] & 128 and len(clipped["sites"]) == 32
    assert be(failed)["te_result"] == "panel-get-error"
    for status in ("missing", "limit", "invalid"):
        token = b"" if status == "missing" else b" te=" + status.encode()
        degraded, count = re.subn(rb" te=[A-Za-z0-9_-]{40}", token, direct)
        assert count == 1
        diag = be(degraded)
        assert diag["te_result"] is None and diag["te_status"] == status
        assert diag["progress"] == be(direct)["progress"]
        check(degraded, "unavailable")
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
