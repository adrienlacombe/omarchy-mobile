#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Check bounded conflict detail. All WF records, even with saved v129 input, are synthetic."""
import json
from pathlib import Path
import runpy
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parent
copies = runpy.run_path(str(root / "test-stock-wx-copies.py"))
paired, suite = copies["paired"], copies["suite"]
module = suite["module"]
foreign, reject = module["foreign"], suite["suite"]["reject"]
block = suite["prefix"] + ["WX unavailable reason=foreign foreign=2 end"]


def line(events):
    return "WF events=" + events + " end"


def check(before, wf):
    rows = before + [wf]
    report = foreign(iter(rows))
    assert report == dict(**module["overlap"](before), wf=report["wf"])
    assert report["supplier_path"] == report["pairing"] == "unavailable"
    assert all(report[k] == "unproven" for k in ("ownership", "vote", "drop", "causal_link"))
    for parser in ("decode", "diagnostic", "conflict", "sweep", "overlap"):
        reject(rows, module[parser])
    for i in range(len(rows)):
        reject(rows[:i] + rows[i+1:], foreign)
        reject(rows[:i+1] + rows[i:], foreign)
    for end in range(len(wf)):
        reject(before + [wf[:end]], foreign)
    return report["wf"]


def exercise():
    wf = line("LBI-0FDD.2L0S02OHX1s")
    assert check(block, wf) == dict(skipped=2, events=[
        dict(task="L", role="B", op="I", result="-", prior=0),
        dict(task="F", role="D", op="D", result=".", prior=2),
        dict(task="L", role="0", op="S", result="0", prior=2),
        dict(task="O", role="H", op="X", result="1", prior=28)])
    for reason in ("task", "format", "damage", "order", "limit"):
        assert check(block, f"WF unavailable reason={reason} end") == dict(reason=reason)
    for role in "BD0123HYM":
        for op in "ERAXISPD":
            for value in "01+-" if op in "XIS" else ".":
                rows = block + [line(f"FDD.2F{role}{op}{value}a")]
                assert foreign(rows)["wf"]["events"][1] == dict(
                    task="F", role=role, op=op, result=value, prior=10)

    # Maximal VO, six SD rows and both exclusion budgets in one block.
    full = suite["capture"](suite["events"] + [(us, 0, "vo_cancel", 0) for us in range(221, 278)],
                            suite["wr"].replace("n=28", "n=36"))
    full += [suite["wc"], suite["sd"].replace("1/1", "1/6")]
    full += [suite["sd"].replace("1/1", f"{i}/6").replace("70-140", f"{i*200}-{i*200+1}")
             for i in range(2, 7)]
    full += [suite["ws"].replace("1/1", "1/6"), block[-1].replace("foreign=2", "foreign=16")]
    assert len(full) == 75
    details = "FDD.2" + "FMI+a"*15 + "LYS-_"*8
    summary = check(full, line(details))
    assert len(summary["events"]) == 24 and summary["skipped"] == 8
    assert summary["events"][-1]["prior"] == 36
    for extra in ("", "FI", "FDD.2", "ODD.2FDD.2", "LDD.2FDD.2ODD.2", "FDD.3FDD.3",
                  "FDD.2ODD.1", "FDD.2FDD.t", "FDD.2FDD.A", "FDD.2FDD.３", "FDD.2FDD.2 ",
                  "FDD.2FDD.2FDD.2", "FDD.2L0S12", "FDD.2FDD.2" + "L0I02"*9,
                  "FDD.2F0X.2", "FDD.2F0S.2", "FDD.2F0I.2", "FDD.2F0E02",
                  "FDD.2QDD.2", "FDD.2O?D.2", "FDD.2OD?.2", "FDD.2ODX22",
                  "FDD.2LBX02FDD.2", "FDD.2FDD.2LBS01", "FDD.2"*25):
        reject(block + [line(extra)], foreign)
    for wx in (suite["wx"], "WX unavailable reason=task foreign=1 end"):
        reject(block[:-1] + [wx, wf], foreign)
    for count in (17, 255):
        large = block[:-1] + [block[-1].replace("foreign=2", f"foreign={count}")]
        assert check(large, "WF unavailable reason=limit end") == dict(reason="limit")
        reject(large + ["WF unavailable reason=task end"], foreign)
        reject(large + [line("FDD.2"*count)], foreign)
    empty = [r.replace("n=28", "n=0").replace("prior=2", "prior=0") for r in block]
    reject(empty + [line("FDD.0FDI00")], foreign)
    assert foreign([r.replace("stack=3", "stack=0") for r in empty] +
                   [line("FDD.0FDI00")])["wf"]["skipped"] == 0
    for old, new in (("stack=3", "stack=1"), ("stack=3", "stack=2"),
                     ("role=D", "role=B"), ("op=D", "op=A"), ("prior=2", "prior=1"),
                     ("shared=0", "shared=1"), ("gap_us=10", "gap_us=11"),
                     ("foreign=2", "foreign=3"), ("vo_get 0", "vo_get 1"),
                     ("FDD.2", "FDD02"), ("FDD.2", "FBD.2"), ("FDD.2", "FDR.2")):
        rows = [r.replace(old, new) for r in block + [wf]]
        assert rows != block + [wf]
        reject(rows, foreign)
    for note in ("WF unavailable reason=bad end", "WF unavailable reason=limit events= end",
                 "WF unavailable reason=order end ", wf+"\n"):
        reject(block + [note], foreign)
    cli = suite["cli"]
    for args in ([], ["--overlap"], ["--foreign", "--overlap"]):
        p = cli(block + [wf], *args)
        assert p.returncode and not p.stdout
    p = cli(block + [wf], "--foreign")
    assert not p.returncode and json.loads(p.stdout) == foreign(block + [wf])


def check_copies():
    counts = ",".join(["0"]*18)
    wf = line("FDD.2LBI-2ODX13")
    for record in (wf, "WF unavailable reason=format end"):
        rows = ["frame end events=100 joined=1", f"PC total=0 profile=3ffff idle={counts} task={counts} end",
                *block, record, "Binder profile intact"]
        label, tag = copies["label"], copies["tag"]
        tail = b"x"*65536 + b"\n" + b"".join(label + r.encode() + b"\n" for r in rows)
        direct = copies["prefix"] + tail
        result = paired(direct, tail, tag, foreign=True)
        assert result == dict(**foreign(block + [record]), matching_tail=True, caller_counts_checked=True)

        def refuse(a, b, key=tag, **kwargs):
            try:
                paired(a, b, key, foreign=True, **kwargs)
            except ValueError:
                return
            raise AssertionError("invalid paired WF accepted")
        refuse(direct, tail, tag[:-1])
        refuse(direct, tail + tail[-65536:])
        refuse(direct, tail, overlap=True)
        copies["reject"](direct, tail, tag)
        raw = label + record.encode() + b"\n"
        for old, new in ((raw, b""), (raw, raw*2), (raw, raw+label+b"WF\n"),
                         (raw, label+b"other\n"+raw),
                         (label+b"WX ", label+b"other\n"+label+b"WX "),
                         (b"joined=1", b"joined=0"), (b"PC total=", b"PC bad="),
                         (b"Binder profile intact", b"Binder profile lost")):
            assert old in direct and old in tail
            refuse(direct.replace(old, new), tail.replace(old, new))
            refuse(direct, tail.replace(old, new))


def saved(work):
    trial = work / "grizzly-v129-retry"
    label = copies["label"]
    wf = line("FDD.2" + "LBI-2"*8 + "O0I02"*11)
    with tempfile.TemporaryDirectory() as tmp:
        files = [Path(tmp) / name for name in ("ramoops.local", "latest.local")]
        for f in files:
            f.write_bytes((trial / f.name).read_bytes())
        cmd = [sys.executable, root / "decode-stock-parent-window.py", "--foreign", "--copies",
               *files, work / "grizzly-v129-worker/tag"]
        assert subprocess.run(cmd, capture_output=True, timeout=15).returncode
        for f in files:
            data = f.read_bytes()
            wx, = [r for r in data.splitlines(keepends=True) if label+b"WX " in r]
            f.write_bytes(data.replace(wx, wx + wx.split(label)[0] + label + wf.encode() + b"\n"))
        result = subprocess.run(cmd, capture_output=True, timeout=15, check=True)
        assert json.loads(result.stdout)["wf"]["skipped"] == 8
        for f in files:
            data = f.read_bytes()
            assert b"cut=0" in data
            f.write_bytes(data.replace(b"cut=0", b"cut=1"))
        assert subprocess.run(cmd, capture_output=True, timeout=15).returncode
    print("Saved v129 refused without WF, temporary synthetic extension and retention checked")


if __name__ == "__main__":
    if not __debug__ or len(sys.argv) > 2:
        sys.exit("Run without -O: test-stock-wf.py [PRIVATE_WORK_DIR]")
    exercise()
    check_copies()
    print("WF event bounds, WR veto, WX and WC consistency, CLI and paired copies passed")
    if len(sys.argv) == 2:
        saved(Path(sys.argv[1]))
