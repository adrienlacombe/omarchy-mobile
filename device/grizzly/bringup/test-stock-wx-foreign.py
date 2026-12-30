#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Can the v129 rejection distinguish supplier activity from overlapping returns?"""
import os
from pathlib import Path
import re
import runpy
import shlex
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parent
suite = runpy.run_path(str(root / "test-stock-wx-trace.py"))
worker = suite["worker"]


def projection(report):
    assert report["reason"] == "rpm-task" and report["shared"] == 0
    assert report["n"] == 18 and report["stack"] == 3
    assert report["supplier_path"] == report["pairing"] == "unavailable"
    assert all(report[k] == "unproven" for k in ("ownership", "vote", "drop", "causal_link"))
    assert not report["disable_observations"] and report["pending"] == 0
    start = report["begin_us"]
    c = report["conflict"]
    return (report["end_us"] - start, c["us"] - start, c["cpu"], c["task"],
            c["role"], c["op"], c["prior"], report["sweep"]["gap_us"],
            report["sweep"]["task"], report["wx"])


expected = (455, 280, 1, "other", "D", "D", 2, 11, "same",
            {"reason": "foreign", "foreign": 12})


def fixture(active, groups, extra, idle=False):
    # Synthetic event contents. Match relative worker timing, not the whole boot.
    text = suite["trace"](active, False, 127, v128=True)
    lines = text.splitlines()
    parent, = [r for r in lines if "55.989135:" in r]
    peer = [r for r in lines if "55." in r and "genpd:1:" in r]
    assert len(peer) == 4
    short = [peer[0], peer[-1].replace("ret=0", "ret=1")]
    # Eight outer samples, ten supplier samples. Vary full vs shortcut groups.
    full = 5 - groups - int(not active)
    assert 0 <= full < groups
    siblings = []
    for i, name in enumerate(("genpd:1:f600000.dc9x00", "genpd:2:f600000.dc9x00",
                              "genpd:3:f600000.dc9x00", "f190000.disp_smmu")[:groups-1]):
        siblings.extend(r.replace("genpd:1:f600000.dc9x00", name)
                        for r in (peer if i < full else short))
    text = suite["splice"](text, "55.989135:", ": rpm_resume: genpd:0:",
                           [*extra, parent, *siblings])

    if idle:
        # A same-task idle return can occur before the resume return.
        marker, = [r for r in text.splitlines() if "55." in r and
                   re.search(r"rpm_return_int: rpm_resume\+[^:]+:f600000\.dc9x00 ret=", r)]
        skip = marker.replace("rpm_resume+", "rpm_idle+").replace("ret=0", "ret=-11")
        assert "ret=-11" in skip
        text = suite["splice"](text, marker, marker, [skip])

    def timing(match):
        t = int(match[1]) - 987691
        if t < -125:
            t -= 800
        elif t == -125:
            t = -723
        elif t >= 3024:
            t -= 3024 - 455
        elif t >= 1443:
            t -= 1443 - 280
        elif t > 2:
            t -= 1430 - 269
        return f"55.{987691+t:06d}:"
    return re.sub(r"55\.(\d{6}):", timing, text)


def exercise(exe):
    def run(text):
        p = subprocess.run([exe], input=text, capture_output=True, text=True,
                           timeout=60, check=True)
        assert not p.stderr and "joined=1" in p.stdout
        rows = [r for r in p.stdout.splitlines()
                if r.startswith(("VO ", "WR ", "WC ", "SD ", "WS ", "WX "))]
        return rows, worker["overlap"](rows)

    dc = "f600000.dc9x00"
    # Model only the filtered return sites. No claim these are actual D1 calls.
    def event(op, role, task=127):
        return (f"worker-{task} ( 101) [001] d.... 55.989135: rpm_return_int: "
                f"rpm_{op}+0x4/0x80:{role} ret=0")
    returns = [event(op, name) for name in (*(f"genpd:{i}:{dc}" for i in range(1, 4)),
                                             "f190000.disp_smmu", f"genpd:0:{dc}")
               for op in ("idle", "suspend")] + [event("suspend", dc)]
    other = [event("idle", "f7d8000.dsi2host", 128), *returns[1:]]
    damaged = [*returns[:-1], returns[-1].replace("ret=0", "ret=?")]
    histories = []
    for groups in (3, 4, 5):
        for active in (False, True):
            if groups == 5 and not active:
                continue
            # One foreign status is the positive control for each local sequence.
            _, control = run(fixture(active, groups, []))
            assert control["wx"]["tokens"] == ("E4X1" if active else "E4R0A0X0")
            for extra in (returns, other, damaged):
                rows, report = run(fixture(active, groups, extra))
                assert projection(report) == expected
                histories.append(rows)
    assert len(histories) == 15 and all(rows == histories[0] for rows in histories)
    _, single = run(fixture(True, 5, [], idle=True))
    assert single["wx"] == {"reason": "damage", "foreign": 1}
    mixed, _ = run(fixture(True, 5, returns, idle=True))
    assert mixed == histories[0]
    for count in (11, 13):
        _, report = run(fixture(True, 5, (returns * 2)[:count-1]))
        assert report["wx"] == {"reason": "foreign", "foreign": count}
    print("Five single-conflict controls and 16 identical rejected projections, counts 11/13 distinguished")


if __name__ == "__main__":
    if not __debug__ or len(sys.argv) > 2:
        raise SystemExit("Run without -O, with optional private work directory")
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / "foreign"
        subprocess.run([*shlex.split(os.environ.get("CC", "cc")), "-Wall", "-Wextra",
                        "-Werror", "-DFRAME_REPLAY", "-DFRAME_DETAIL", "-DFRAME_RESUME_ENTRY",
                        "-DCLOCK114_SYNTHETIC", root / "stock-composer-frame.c", "-o", exe], check=True)
        exercise(exe)
    if len(sys.argv) == 2:
        work = Path(sys.argv[1])
        trial = work / "grizzly-v129-retry"
        paired = runpy.run_path(str(root / "decode-stock-parent-window.py"))["paired"]
        result = paired((trial / "ramoops.local").read_bytes(), (trial / "latest.local").read_bytes(),
                        (work / "grizzly-v129-worker/tag").read_bytes().strip(), overlap=True)
        assert result["sweep"]["index"] == 2 and result["sweep"]["total"] == 5
        assert projection(result) == expected
        print("Saved paired v129 retry matches the selected fields")
        resume = runpy.run_path(str(root / "decode-stock-resumes.py"))
        start, end = result["begin_us"], result["end_us"]
        for file in ("ramoops.local", "latest.local"):
            rows = re.findall(r"grizzly-composer-exec: (.*)", (trial / file).read_text(errors="replace"))
            paths = resume["decode"]([r for r in rows if r.startswith(resume["PREFIXES"])])
            assert [v["vote_observed"] for v in paths["supplier_entry_paths"]] == [True, True, False, True]
            gets = [list(map(int, r.split(" us=")[1].split()[0].split(",")))
                    for r in rows if r.startswith("GT ")]
            assert len(gets) == 4 and gets[1][-1] < start < end < gets[2][0]
            votes = [v for v in paths["votes"]["pairs"] if v["domain"] == "203"]
            assert len(votes) == 6 and all(v["reply_us"] < start or v["send_us"] > end for v in votes)
            phases = [r for r in rows if r.startswith("PH ")]
            assert "lost=0/15" in phases[0]
            for row, offset, cpu, site in zip(phases[-2:], (0, 315), (4, 0), ("pm_worker", "pm_begin")):
                assert row.endswith(f' us={start+offset} cpu={cpu} tid={result["tid"]} {site} 0')
        print("Independent gets and vote pairs outside worker window. Clipped phase prefix agrees.")
