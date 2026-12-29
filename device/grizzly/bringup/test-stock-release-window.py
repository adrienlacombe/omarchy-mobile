#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Require both streams, distinguish tied times and avoid inferring matching puts."""
from pathlib import Path
import runpy
import subprocess
import tempfile

root = Path(__file__).parent
module = runpy.run_path(str(root / "decode-stock-release-window.py"))
r = runpy.run_path(str(root / "test-stock-resumes.py"))
p = runpy.run_path(str(root / "test-stock-puts.py"))
decode = module["decode"]
base = r["base"]["fixture"](focused=True) + r["STACKS"]
pu = p["rows"](p["call"]("r", raw=-11) + p["call"](tid=2))
result = decode(base + pu)
assert result["matching_reference"] == "unproven"
a, b = result["releases"]["puts"]
assert a["get_returns"] == ["after"] * 4
assert a["off_transactions"] == [dict(send="after", reply="after")] * 3
assert a["eagain"] and b["caller"] is None
for ns, expected in [(99499, "before"), (99500, "inside_or_tied"),
                     (102499, "inside_or_tied"), (102500, "after")]:
    assert module["position"](ns, 100, 102) == expected
for bad in (base, pu, base[:-1] + pu, base + pu[:-1], base + ["PU unavailable"]):
    try:
        decode(bad)
    except ValueError:
        continue
    raise AssertionError("accepted incomplete release comparison")
print("Release comparison, tied clocks and independent acquisition checks passed")

# Exercise the C collector and both streams in a single stopped-ring replay.

entry = runpy.run_path(str(root / "test-stock-entry-trace.py"))
te = entry["gets"]["te"]
with tempfile.TemporaryDirectory() as tmp:
    exe = Path(tmp) / "detail"
    subprocess.run(["cc", "-Wall", "-Wextra", "-Werror", "-DFRAME_REPLAY", "-DFRAME_DETAIL",
                    "-DFRAME_RESUME_ENTRY", "-DCLOCK114_SYNTHETIC",
                    root / "stock-composer-frame.c", "-o", exe], check=True)
    items = entry["fixture"]()
    at = items.index(te("rp_fegot", 0)) + 1
    items[at:at] = [te("rp_rs", 1), te("rp_put", 4), te("rp_raw", 0xfffffff5),
                    te("rp_norm", 0), te("rp_re", 0)]
    trace = entry["gets"]["trace"](items)
    out = subprocess.run([exe], input=trace, capture_output=True, text=True, check=True, timeout=15)
    prefixes = entry["decoder"]["PREFIXES"] + ("PU ",)
    rows = [s for s in out.stdout.splitlines() if s.startswith(prefixes)]
    assert "joined=1" in out.stdout and all(len(s) <= 232 for s in rows)
    result = decode(rows + entry["gets"]["links"])
    put, = result["releases"]["puts"]
    assert put["caller"] == "reset" and put["eagain"]
    assert put["get_returns"] == ["before", "after", "after", "after"]
    assert len(result["acquisitions"]["supplier_entry_paths"]) == 4
    # A rejected release does not invalidate independently usable get evidence.
    items.insert(at, te("rp_put", 5, tid=0))
    out = subprocess.run([exe], input=entry["gets"]["trace"](items), capture_output=True,
                         text=True, check=True, timeout=15)
    rows = [s for s in out.stdout.splitlines() if s.startswith(prefixes)] + entry["gets"]["links"]
    assert "joined=1" in out.stdout
    assert len(module["resumes"]["decode"]([s for s in rows if not s.startswith("PU ")])
               ["supplier_entry_paths"]) == 4
    try:
        decode(rows)
    except ValueError as exc:
        assert "rejected reason=tid row=1 site=rp_put" in str(exc), exc
    else:
        raise AssertionError("rejected release included in timing comparison")
    # Canonical idle formatting permits counts only, never release timing.
    idle_trace = entry["gets"]["s"]["frame"]["idle_trace"]
    items.insert(at, te("pc_b", 0, tid=0))
    out = subprocess.run([exe], input=idle_trace(items), capture_output=True,
                         text=True, check=True, timeout=15)
    pc = [s for s in out.stdout.splitlines() if s.startswith("PC ")]
    caller = runpy.run_path(str(root / "decode-stock-callers.py"))["decode"](pc)
    assert caller["total"] == 2 and caller["attribution"] == "unavailable"
    assert caller["idle_hits"]["pc_b"] == caller["task_hits"]["rp_rs"] == 1
    vo = [s for s in out.stdout.splitlines() if s.startswith("VO ")]
    observed = runpy.run_path(str(root / "decode-stock-vblank.py"))["decode"](vo)
    assert observed["ownership"] == "unproven"
    assert any(e["site"] == "pc_b" and e["tid"] == 0 for e in observed["events"])
    rows = [s for s in out.stdout.splitlines() if s.startswith(prefixes + ("PZ ",))]
    diagnostic = runpy.run_path(str(root / "decode-stock-zero.py"))["decode"]
    pair = [s for s in rows if s.startswith(("PU ", "PZ "))]
    assert diagnostic(pair)["idle_hits"] == dict(put=1, raw=0, norm=0)
    direct = [s for s in rows if s not in pair] + entry["gets"]["links"]
    assert len(module["resumes"]["decode"](direct)["supplier_entry_paths"]) == 4
    for extra in (pair, pair[:1], pair[1:], pair + pu, pair + pc, pu + pc, pair + pc + vo, pu + vo):
        try:
            decode(direct + extra)
        except ValueError:
            continue
        raise AssertionError("idle diagnostic authorized a release comparison")
print("Single-ring release and four-get replay passed")
