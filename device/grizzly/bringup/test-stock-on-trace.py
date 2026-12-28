#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Replay DSI0 stack headers and multiline records through the frame collector."""
import os
from pathlib import Path
import runpy
import shlex
import subprocess
import tempfile

root = Path(__file__).resolve().parent
s = runpy.run_path(str(root / "test-stock-reset-power.py"))
frame, prefix, sites, pair = (s[k] for k in ("frame", "prefix", "sites", "pair"))
power = s["s"]["power"]
decoder = runpy.run_path(str(root / "decode-stock-on-paths.py"))
codes = decoder["CODES"]


def stack(symbols, marker="<stack trace>", tid=115):
    return tid, marker + "".join("\n => " + name for name in symbols)


def vote(on, symbols, marker="<stack trace>"):
    send, reply = pair(on=on)
    return [send, stack(symbols, marker), reply]


def events(pressure=False):
    first = vote(1, ["genpd_runtime_resume", "rpm_resume+0x100/0x200",
                     "dc_be_power_get+0x4/0x60 [vs_drm]", "vs_dc_sw_reset"])
    middle = vote(1, ["device_link_add", "drm_atomic_commit"], "kernel_stack: <stack trace>")
    last = vote(1, ["rpm_get_suppliers", "__rpm_callback", "dc_be_power_get"])
    off = vote(0, ["pm_runtime_work"])
    noise = pair("200") * 36 if pressure else []
    return (sites[:3] + first + sites[3:] + off + middle + noise +
            power + off + sites[:3] + last + sites[3:] + off)


def exercise(exe):
    def run(items, edit=lambda x: x, bad=False):
        text = edit(frame["trace"](prefix + items))
        p = subprocess.run([exe], input=text, capture_output=True, text=True, timeout=15)
        assert not any(token in p.stdout + p.stderr for token in
                       ("private_name", "vs_drm", "rpm_resume", "deadbeef", "=>", "+0x", "/0x"))
        if bad:
            assert p.returncode == 1 and not p.stdout and "frame unavailable" in p.stderr, p
            return
        assert p.returncode == 0 and not p.stderr and "joined=1" in p.stdout, p
        return [r for r in p.stdout.splitlines() if r.startswith(("OP ", "PV ", "LP ", "DX ", "RP "))]

    def paths(items, **kwargs):
        return [r for r in run(items, **kwargs) if r.startswith("OP ")]

    def refused(items, **kwargs):
        assert paths(items, **kwargs) == ["OP unavailable"]

    for compact in (False, True):
        result = decoder["decode"](run(events(compact)), v112=True)
        assert all(p["hops_inner_to_outer"] is None for p in result["on_paths"])
        assert [p["pv"] for p in result["on_paths"]] == [1, 5, 9]
        assert [p["stage"] for p in result["on_paths"]] == ["sync", "outside_reset", "sync"]
        assert [p["frames_inner_to_outer"] for p in result["on_paths"]] == [
            [codes[x] for x in path] for path in ("GRBX", "LT", "SCB")]
        assert (result["votes"]["scope"] == "dsi0_only") == compact

    # Only an unbroken run of core frames can qualify recursion. An
    # unknown symbol can disappear from path= but still breaks adjacency.
    callback, supplier, parent = [f"rpm_resume+0x{pc}/0x7e0"
                                  for pc in ("1e8", "728", "328")]
    triplet = [callback, supplier, parent]
    for a, first in (("S", supplier), ("P", parent)):
        for b, second in (("S", supplier), ("P", parent)):
            syms = ["genpd_runtime_resume", callback, first, second, "dc_be_power_get"]
            line, = paths(vote(1, syms))
            assert line.endswith(f" path=GRRRB hops=C{a}{b}"), line
    for invalid in (
        triplet[:2], triplet[1:], triplet[::-1], triplet * 2,
        [callback, "private_name", supplier, parent],
        [callback, supplier, "[FTRACE TRAMPOLINE]", parent],
        [callback, supplier, "dc_be_power_get", parent],
        ["rpm_resume", *triplet], [*triplet, "rpm_resume"],
        [*triplet, "private_name", parent],
        [parent, "private_name", *triplet], [callback, callback, parent],
        [callback, supplier, callback],
    ):
        line, = paths(vote(1, invalid))
        assert line.endswith(" hops=-"), line
    for i, original in enumerate(triplet):
        for invalid in ("rpm_resume", original + " [module]", original + ".cold",
                        original.replace("/0x7e0", "/0x7e4"), original.split("/")[0],
                        original.replace("rpm_resume", "rpm_resume_alias"),
                        original.replace("8/", "4/")):
            syms = triplet.copy()
            syms[i] = invalid
            line, = paths(vote(1, syms))
            assert line.endswith(" hops=-"), line

    # Exercise all three sends with different classes. Missing middle
    # evidence must not inherit a class from a previous send or OFF stack.
    for compact in (False, True):
        sample = events(compact)
        repl = iter([triplet, triplet, [callback, "private_name", supplier, parent],
                     triplet, [callback, parent, supplier], triplet])
        sample = [stack(next(repl), text.splitlines()[0]) if "<stack trace>" in text
                  else (tid, text) for tid, text in sample]
        joined = decoder["decode"](run(sample), v112=True)
        assert [p["hops_inner_to_outer"] for p in joined["on_paths"]] == [
            ["callback", "supplier", "parent"], None, ["callback", "parent", "supplier"]]
        assert joined["resume_device_identity"] == "unproven"

    # Check every symbol against the independent decoder map, including repeated frames.
    names = list(codes.values())
    assert paths(vote(1, names))[0].endswith(" path=" + "".join(codes) + " hops=-")
    unknown = ["private_name", "rpm_resume_later", "deadbeef",
               "[FTRACE TRAMPOLINE]", "private_name.rpm_resume", "not_rpm_resume",
               "rpm_resume+0xf", "rpm_resume+0xa/0x2 invalid", "rpm_resume [bad",
               "rpm_resume+0x10000000000000000/0x20000000000000000"]
    assert paths(vote(1, unknown))[0].endswith(f" depth={len(unknown)} path=- hops=-")
    on = vote(1, ["rpm_resume"])
    off = vote(0, ["private_name"])
    send, header, reply = on
    assert paths(on + off)[0].endswith(" depth=1 path=R hops=-")
    assert len(paths(on * 16)) == 16
    refused(on * 17)
    assert paths(vote(1, ["rpm_resume"]*32))[0].endswith(" path=" + "R"*32 + " hops=-")
    refused(vote(1, ["rpm_resume"]*33))
    assert paths(vote(1, ["private_name"]*128))[0].endswith(" depth=128 path=- hops=-")
    refused(vote(1, ["private_name"]*129))
    refused(on + vote(0, ["private_name"]*129))
    refused(on + [off[0], off[-1]])
    refused([send, reply])
    refused([send, stack([]), reply])
    refused([send, (116, header[1]), reply])
    refused([send, reply, header])
    refused(on + [header])
    refused([send, send, header, reply])
    refused(on + off * 32)
    refused([send])
    refused([send, stack([""]), reply])

    def change_cpu(index):
        def edit(text):
            source = f"[002] d.... 51.{len(prefix)+index:06d}:"
            assert text.count(source) == 1
            return text.replace(source, source.replace("[002]", "[003]"))
        return edit

    refused(on, edit=change_cpu(1))
    # A DSI0 send in slot 64 may move during compaction on another CPU
    # before its stack header arrives. Attach to the moved record only.
    aux = pair("8")
    crossing = pair("200") * 31 + [aux[0], send, aux[1], header, reply]
    refused(crossing)
    moved, = paths(crossing, edit=change_cpu(64))
    assert moved.startswith("OP 1/1 pv=1 ") and moved.endswith(" depth=1 path=R hops=-")
    # These are not legitimate matching send contexts, even if a kernel
    # stack follows an earlier send with identical symbols.
    refused(on + pair("200") + [header])
    refused([(0, send[1]), stack(["rpm_resume"], tid=0), reply])
    run(on, edit=lambda x: x.replace("<stack trace>", "<stack trace>x"), bad=True)
    run(on, edit=lambda x: x.replace("<stack trace>", "s: x"), bad=True)
    # A stack's continuation lines are not extra tracefs ring entries.
    total = len(prefix) + 3
    run(on, edit=lambda x: x.replace(f"{total}/{total}", f"{total+1}/{total+1}"), bad=True)
    run(on, edit=lambda x: x + " => private_name\n", bad=True)
    run(on, edit=lambda x: x.replace(" => rpm_resume", " => LOST EVENTS"), bad=True)
    run(on, edit=lambda x: x.replace(" => rpm_resume", " => " + "x"*1024), bad=True)
    run(on, edit=lambda x: x.replace("dropped events: 0", "dropped events: 1"), bad=True)
    print("DSI0 ON replay passed raw hop adjacency, return sites, both headers, compaction, three paths, identity, caps and loss")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / "on-trace"
        subprocess.run([*shlex.split(os.environ.get("CC", "cc")), "-Wall", "-Wextra",
                        "-Werror", "-DFRAME_REPLAY", "-DFRAME_DETAIL",
                        root / "stock-composer-frame.c", "-o", exe], check=True)
        exercise(exe)
