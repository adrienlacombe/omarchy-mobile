#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Replay vblank decisions in isolation from clipped PH and mixed releases."""
import os
from pathlib import Path
import re
import runpy
import shlex
import subprocess
import tempfile

root = Path(__file__).resolve().parent
decoder = runpy.run_path(str(root / "decode-stock-vblank.py"))
decode = decoder["decode"]
pu = runpy.run_path(str(root / "test-stock-put-trace.py"))
frame, te, prefix = pu["frame"], pu["te"], pu["prefix"]
bare = ("pm_queue", "pm_worker")
boolean = ("vo_dup", "vo_pending", "vo_cancel", "vo_enabled")
selectors = ("pc_a", "pc_b", "pc_c")
returns = ("pm_active", "vo_get", "vo_temp", "vo_worker_ret", "vo_final_ret")
sites = bare + boolean + selectors + returns + ("vo_queue",)


def exercise(exe):
    def run(rows, change=None, reject=False, tied=False):
        data = frame["idle_trace"](prefix + rows)
        if tied:
            data = re.sub(r"51\.\d{6}:", "51.000000:", data)
            data = data.replace("[002] d.... 51.000000: gte_pc_c", "[005] d.... 51.000000: gte_pc_c")
        if change:
            assert change[0] in data
            data = data.replace(*change)
        p = subprocess.run([exe], input=data, capture_output=True, text=True, timeout=60)
        if reject:
            assert p.returncode == 1 and not p.stdout and "frame unavailable" in p.stderr, p
            return
        assert p.returncode == 0 and "joined=1" in p.stdout, p.stderr
        lines = p.stdout.splitlines()
        pc, = [s for s in lines if s.startswith("PC ")]
        first = lines.index(pc) + 1
        vo = [s for s in lines if s.startswith("VO ")]
        assert vo and lines[first:first+len(vo)] == vo and max(map(len, vo)) < 136
        return vo, [s for s in lines if not s.startswith("VO ")]

    def observe(rows, **kwargs):
        vo, other = run(rows, **kwargs)
        expected = []
        for offset, (tid, data) in enumerate(rows, len(prefix)):
            site = data.split(":")[0].removeprefix("gte_")
            if site not in sites:
                continue
            value = 0 if site in bare else int(data.split("a=")[1], 16)
            if site == "vo_queue":
                value &= 1
            cpu = 5 if kwargs.get("tied") and site == "pc_c" else 2
            us = 51000000 + (0 if kwargs.get("tied") else offset)
            expected.append(f"us={us} cpu={cpu} tid={tid} {site} {value:x}")
        count = len(expected)
        assert vo == [f"VO {i}/{count} {s}" for i, s in enumerate(expected, 1)] + [
            f"VO total={count} profile=7fff end"], vo
        observed = decode(vo)
        pc, = [line for line in other if line.startswith("PC ")]
        if pc.startswith("PC total="):
            assert decoder["with_callers"]([pc] + vo) == dict(observed, caller_counts_checked=True)
        assert observed["total"] == count and observed["ownership"] == "unproven"
        if kwargs.get("tied") and count > 1:
            assert observed["tied_us"] == [51000000]
        return other

    def blocked(rows, why, n, site, **kwargs):
        vo, other = run(rows, **kwargs)
        assert vo == [f"VO unavailable reason={why} row={n} site={site} end"], vo
        try:
            decode(vo)
        except ValueError as exc:
            assert f"{why} at row {n} site {site}" in str(exc)
        else:
            raise AssertionError("unavailable VO accepted")
        return other

    observe([])
    observe([], change=("gte_vo_dup 40 0", "gte_vo_dup 0 0"))
    # Fast enable, temporary disable get, both puts, then a pending enable
    # canceled before its worker decides. No inference from timestamps.
    active = [te("vo_dup", 0), te("pm_active", 1)]
    disable = [te(name, value, tid=0) for name, value in (
        ("vo_cancel", 0), ("vo_enabled", 1), ("vo_temp", 1),
        ("pc_b", 0), ("pc_c", 0), ("vo_final_ret", 0xffffff8d))]
    queued = [te("vo_dup", 0), te("pm_active", 0), te("pm_queue"), te("vo_queue", 1)]
    worker = [te("pm_worker", tid=81), te("vo_get", 0, tid=81)]
    cancelled = [te("vo_cancel", 1, tid=0)]
    release = [te("vo_pending", 0, tid=81), te("pc_a", 0, tid=81), te("vo_worker_ret", 0, tid=81)]
    observe(active + disable + queued + worker + cancelled + release)
    observe(queued + cancelled + worker + release, tied=True)
    observe(queued + worker + [te("vo_pending", 1, tid=81)] + disable, tied=True)
    # A nonpositive temporary result still reaches the final branch.
    observe(active + disable[:2] + [te("vo_temp", 0xffffffea, tid=0)] + disable[4:])
    for value in (0, 1, 0x7fffffff, 0x80000000, 0xffffffff):
        observe([te(s, value) for s in returns + ("vo_queue",)])
    for site in boolean + selectors:
        blocked(active + [te(site, 2)] + disable, "value", 3, site)
    for site in selectors:
        blocked([te(site, 1)], "value", 1, site)
    # More than 32 panel rows after on cannot evict this independent history.
    clipped = observe([te("on")] + [te("ph_state", 0)] * 36 + active + disable)
    assert "PH on=1 pre=0 post=37 lost=0/5" in clipped
    # VO records survive a rejected mixed stream without restoring PU timing.
    mixed = observe(pu["events"] + active + disable + [te("rp_put", 5, tid=0)])
    assert any(line.startswith("PU unavailable reason=tid row=6 ") for line in mixed)
    assert "PZ total=6 hits=1,0,0 end" in mixed
    cap = [te("vo_enabled", 1), te("vo_temp", 1)] * 32
    observe(cap)
    overflow = blocked(cap + [te("pc_b", 0)], "limit", 65, "pc_b")
    assert any(line.startswith("PC total=1 ") for line in overflow)
    blocked([te("vo_dup", 2)] + cap, "value", 1, "vo_dup")
    calls = [te("pc_d", 1), te("pc_e", 1), te("pc_f", 1)] * 32 + [te("pc_b", 0)]
    assert "PC unavailable reason=limit row=97 site=pc_b end" in observe(calls)
    blocked(disable, "format", 1, "vo_cancel", change=(frame["IDLE_PREFIX"], "worker-0 ( 0)"))
    first = f"d.... 51.{len(prefix):06d}: gte_vo_dup"
    blocked(active, "format", 1, "vo_dup", change=(f"[002] {first}", f"[008] {first}"))
    at = f"51.{len(prefix):06d}:"
    blocked(active[:1], "time", 1, "vo_dup", change=(at, "119.999999999:"))
    run(active[:1], change=(at, "120.000000:"), reject=True)
    for site in sites:
        event = te(site) if site in bare else te(site, 0)
        line = f"gte_{site} 40 0\n"
        run([event], change=(line, ""), reject=True)
        run([event], change=(line, f"gte_{site} 0 0\n"), reject=True)
    for site in ("vo_get", "pm_active", "pm_worker", "pc_a"):
        event = te(site) if site in bare else te(site, 0)
        line = f"gte_{site} 40 0\n"
        for bad in (line * 2, f"gte_{site} 40 1\n", f"gte_{site} 40 0 junk\n", f"gte_{site} -1 0\n"):
            run([event], change=(line, bad), reject=True)
        for label in ("()", "probe", "(probe) trailing"):
            run([event], change=(event[1], event[1].replace("(probe)", label)), reject=True)
        for suffix in (" a=(fault)", " b=0x1", " a=0x0 a=0x0", " a=0x100000000", " a=-0",
                       " a=0x0" if site in bare else ""):
            run([event], change=(event[1], f"gte_{site}: (probe)" + suffix), reject=True)
    print("Vblank enable, worker cancellation, disable, strict profile, clipping and cap passed")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / "vblank-trace"
        subprocess.run([*shlex.split(os.environ.get("CC", "cc")), "-Wall", "-Wextra",
                        "-Werror", "-DFRAME_REPLAY", "-DFRAME_DETAIL",
                        root / "stock-composer-frame.c", "-o", exe], check=True)
        exercise(exe)
