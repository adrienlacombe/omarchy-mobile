#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Replay D1 worker, modeset, frame-start and out-fence evidence without hardware."""
import os
from pathlib import Path
import subprocess
import tempfile

PROFILE = "overrun: 0\ncommit overrun: 0\ndropped events: 0\ngrc_pending 2 0\ngrc_mode 3 0\n--\n"
SITES = "ECHLDBSPAMNORTXFWGVIZ"
PROFILE = PROFILE.replace("--", "".join(f"grc_{code} 40 0\n" for code in SITES) + "--")
FENCE = "driver=vs-drm timeline=CRTC:32-Out_ctrl0 context=91 seqno=12"
START = [(101, "hal_init: (hal)"), (110, "client_create: (hal)"), (110, "client_ok: (hal)")]
MODE = [(115, "mode: (hal) id=75"), (115, "submit: (hal) flags=0x400"),
        (115, "grc_mode: (drm) blob=0x100"), (115, "dma_fence_init: " + FENCE)]
RETURN = [(115, "returned: (hal) rc=0")]
IRQ = [(0, "irq_handler_entry: irq=439 name=f600000.dc9x00:dpu_be@80000"),
       (0, "grc_pending: (vs_drm) value=0x1"), (0, "dma_fence_signaled: " + FENCE),
       (0, "irq_handler_exit: irq=439 ret=handled")]


def vblank(tid, path):
    return [(tid, f"grc_{path}: (vs_drm)"),
            (tid, "grc_V: (vs_drm) arg=0xb6000 val=0x1"),
            (tid, "grc_G: (vs_drm)")]


def overflow_irq(word=0):
    return [IRQ[0], (0, "grc_I: (vs_drm)"), IRQ[1],
            (0, "grc_A: (vs_drm) arg=0x80008 val=0x1"),
            (0, f"grc_Z: (vs_drm) word={word:#x} status=0x1 offset=0x80014 one=0x0 two=0x0"),
            *IRQ[2:]]


def trace(rows):
    return PROFILE + f"# entries-in-buffer/entries-written: {len(rows)}/{len(rows)}\n" + "".join(
        f"worker-{tid} ( {101 if tid else 0}) [002] d.... 51.{i:06d}: {data}\n"
        for i, (tid, data) in enumerate(rows))


IDLE_G = (0, "grc_G: (vs_drm)")
IDLE_PREFIX = "          <idle>-0       (-------)"


def idle_trace(rows):
    return trace(rows).replace("worker-0 ( 0)", IDLE_PREFIX)


def exercise(binary):
    def run(data, expected=0):
        p = subprocess.run([binary], input=data, text=True, capture_output=True, timeout=15)
        assert p.returncode == expected, (p.returncode, p.stderr, data)
        if expected:
            assert not p.stdout
        return p.stdout

    raw = trace(START + MODE + RETURN + IRQ)
    result = run(raw)
    assert "path=1" in result and "joined=1" in result and len(result.splitlines()) == 8
    assert "context=91 seqno=12" in result and "0x100" not in result
    blocking = trace(START + MODE + IRQ + RETURN)
    assert "joined=1" in run(blocking)
    # v94 sampled both TE bits alongside frame-start before ioctl return.
    mixed = run(blocking.replace("value=0x1", "value=0x06000001"))
    assert "bits=100663297 joined=1" in mixed
    for status in ("0x06000000", "0x06000002"):
        assert "joined=0" in run(blocking.replace("value=0x1", "value=" + status))
    for before, after in (("flags=0x400", "flags=0x500"), ("rc=0", "rc=-22"),
                          ("id=75", "id=0"), ("value=0x1", "value=0x2"),
                          ("ret=handled", "ret=unhandled"), ("flags=0x400", "flags=0x0")):
        assert "joined=0" in run(raw.replace(before, after))
    for before, after in (("seqno=12", "seqno=13"), ("context=91", "context=92"),
                          ("CRTC:32", "CRTC:33"), ("Out_ctrl0", "Out_ctrl1")):
        assert "joined=0" in run(raw.replace(before, after, 1))
    assert "joined=0" in run(trace(START + MODE + MODE[-1:] + RETURN + IRQ))
    assert "joined=0" in run(trace(START + MODE + RETURN + IRQ[:1] + IRQ[2:]))
    assert "joined=0" in run(trace(START + MODE + RETURN + IRQ[:-1]))
    assert "joined=0" in run(trace(START + MODE + RETURN + MODE + RETURN + IRQ).replace("seqno=12", "seqno=2", 1))
    # Two distinct IRQs can share the same printed microsecond. The
    # handled exit from the second must never close the first signal.
    tied = trace(START + MODE + RETURN + IRQ + IRQ[:1] + IRQ[-1:])
    for i in range(9, 14):
        tied = tied.replace(f"51.{i:06d}", "51.000008")
    assert "joined=0" in run(tied.replace("ret=handled", "ret=unhandled", 1))
    assert "joined=1" in run(tied)

    # Select by submission order even when two workers return out of
    # order. A successful earlier call wins even if its fence is absent.
    earlier = [(121, data.replace("seqno=12", "seqno=11")) for _, data in MODE]
    overlap = trace(START + earlier + MODE + RETURN + [(121, RETURN[0][1])] + IRQ)
    for i in range(5, 9):
        overlap = overlap.replace(f"51.{i:06d}", "51.000004")
    prior = run(overlap)
    assert "mode tid=121" in prior and "seqno=11" in prior and "joined=0" in prior
    earlier_signal = "signaled: " + FENCE.replace("seqno=12", "seqno=11")
    assert "joined=1" in run(overlap.replace("signaled: " + FENCE, earlier_signal))
    failed = trace(START + earlier + MODE + RETURN + [(121, "returned: (hal) rc=-22")] + IRQ)
    assert "joined=1" in run(failed)
    assert "joined=0" in run(trace(START + earlier + MODE + RETURN + IRQ))

    # A fence match alone cannot establish client success or the
    # earliest observed frame-start. Preserve those distinctions.
    prior_irq = run(trace(START + IRQ[:2] + IRQ[-1:] + MODE + RETURN + IRQ))
    assert "first=51.000004" in prior_irq and "pending=51.000012" in prior_irq and "joined=1" in prior_irq
    failed_client = run(raw.replace("client_ok", "client_error_b"))
    assert "path=3" in failed_client and "joined=1" in failed_client
    before_client = run(trace(START[:1] + MODE + RETURN + IRQ + START[1:]))
    assert "start=51.000010" in before_client and "pending=51.000007" in before_client
    assert "path=0" in run(raw.replace("worker-110", "worker-111", 1))
    assert "path=2" in run(raw.replace("client_ok", "client_error_a"))
    for bad in (raw[:-1], raw.replace("dropped events: 0", "dropped events: 1"), raw + "LOST EVENTS\n", raw.replace("2 0\n", "2 1\n"),
                raw.replace("irq=439", "irq=440"), raw.replace("12/12", "12/13"),
                raw.replace("worker-115 ( 101)", "worker-115 ( 103)", 1),
                raw.replace("flags=0x400", "flags=(fault)")):
        run(bad, 1)
    # Synthesize both D1 callers, shadow, pre-trigger clear and ISR W1C.
    writes = [(115, f"grc_{code}: (vs_drm) arg=0x{reg:x} val=0x1")
              for code, reg in zip("HLDBSPMNORTX", (0, 0x58000, 0x8c000, 0x8c004,
                                                0xb606c, 0x80008, 0xd4004, 0xd4004,
                                                0xb6000, 0xb6000, 0xb6004, 0xd403c))]
    enable = [(115, "grc_E: (vs_drm) arg=0x0")]
    commit = [(115, "grc_C: (vs_drm) arg=0x0")]
    ack = [(0, "grc_A: (vs_drm) arg=0x80008 val=0x6000001")]
    def sequence(extra):
        return trace(START + enable + MODE + extra + IRQ[:2] + ack + IRQ[2:] + RETURN)

    events = enable + writes[:5] + commit + writes[5:]
    stream = sequence(events)
    ops = run(stream).splitlines()[4:7]
    assert "prior=1 cut=0" in ops[0]
    tokens = [word for line in ops for word in line.split()[2:] if "=" not in word]
    assert "".join(t[0] for t in tokens) == "EHLDBSCPMNORTXQA"
    assert all(t[1] == "s" for t in tokens[:-2])
    assert tokens[-1].startswith("Ai") and tokens[-1].endswith("800081")
    assert tokens[-2].startswith("Qi")
    assert [int(t[2:10], 16) for t in tokens] == [51000008+i for i in (*range(14), 15, 16)]
    clipped = run(sequence(events * 3))
    assert "cut=1" in clipped and "Ai" in clipped and "Qi" in clipped
    assert "cut=1" in run(stream.replace("seqno=12", "seqno=13", 1))
    # Exceed the internal bound before the signal, then after it.
    flood = writes[:1] * 1025
    assert "cut=1" in run(sequence(flood).replace("grc_H 40", "grc_H 1025"))
    late = trace(START + MODE + IRQ + RETURN + flood).replace("grc_H 40", "grc_H 1025")
    assert "cut=0" in run(late)
    assert "Cx" in run(stream.replace("worker-115 ( 101) [002] d.... 51.000014", "worker-111 ( 101) [002] d.... 51.000014"))
    for bad in (stream.replace("grc_E 40 0", "grc_E 40 1"),
                stream.replace("grc_H 40 0", "grc_H 0 0"),
                stream.replace("grc_C 40 0", "grc_E 40 0"),
                stream.replace("grc_A 40 0\n", ""),
                stream.replace("arg=0x80008", "arg=(fault)"),
                stream.replace("arg=0x58000", "arg=0x12345678")):
        run(bad, 1)
    # Callback identity follows the calling thread, not Composer or the CPU.
    direct, worker = vblank(115, "F"), vblank(491, "W")
    combined = direct[:1] + worker[:1] + direct[1:] + worker[1:] + direct[1:2]
    base = START + worker + MODE + combined
    valid = trace(base + overflow_irq() + RETURN)
    report = run(valid.replace("worker-491 ( 101)", "worker-491 ( 491)"))
    assert "vb=0,1,0/1,1,1 last=W" in report and " Fs" in report
    assert " Wx" in report and " Vs" in report and "ov=00000000@" in report
    assert "joined=1" in report and "ov=unknown" in result
    assert "vb=0,0,0/0,0,0" in run(trace(START + MODE + direct[:1] + direct[2:] + IRQ + RETURN))
    for word in (1, 2, 0x80000001, 0xffffffff):
        assert f"ov={word:08x}@" in run(trace(START + MODE + overflow_irq(word) + RETURN))
    mixed = valid.replace("value=0x1", "value=0x6000001").replace("80008 val=0x1", "80008 val=0x6000001")
    assert "ov=unknown" in run(mixed)
    assert "ov=00000000@" in run(mixed.replace("status=0x1", "status=0x6000001"))
    for bad in ("offset=0x83014", "one=0x1", "two=0x1", "status=0x2"):
        field = bad.split("=")[0]
        old = next(x for x in valid.split() if x.startswith(field + "="))
        assert "ov=unknown" in run(valid.replace(old, bad))
    bracket = overflow_irq()
    for i in (1, 3, 4):
        for replacement in ([], [bracket[i]] * 2, [(99, bracket[i][1])]):
            changed = bracket[:i] + replacement + bracket[i+1:]
            assert "ov=unknown" in run(trace(START + MODE + changed + RETURN))
    foreign = bracket[:5] + bracket[-1:] + bracket[:4] + bracket[5:]
    assert "ov=unknown" in run(trace(START + MODE + foreign + RETURN))
    moved = "".join(line.replace("[002]", "[003]") if "grc_Z:" in line else line
                    for line in valid.splitlines(keepends=True))
    assert "ov=unknown" in run(moved)
    for bad in (valid.replace("word=0x0", "word=(fault)"),
                valid.replace("arg=0xb6000", "arg=0xb6004"),
                valid.replace("grc_Z 40 0", "grc_Z 40 1"),
                valid.replace("grc_I 40 0\n", "")):
        run(bad, 1)
    # Report the first failed predicate without leaking any raw fields.
    def rejection(data, reason):
        p = subprocess.run([binary], input=data, text=True, capture_output=True, timeout=15)
        assert p.returncode == 1 and not p.stdout
        assert p.stderr == f"frame unavailable reason={reason}\n", p.stderr

    rejection(valid.replace("word=0x0", "word=(fault)"), "event-Z")
    rejection(valid.replace("arg=0xb6000", "arg=0xb6004"), "event-V")
    rejection(trace(START + direct[:1] * 2), "event-F")
    rejection(valid.replace("grc_Z 40 0", "grc_Z 40 1"), "profile-miss")
    rejection(valid.replace("grc_Z 40 0", "grc_Z 0 0"), "profile-hits")
    rejection(valid.replace("grc_Z 40 0\n", ""), "profile-missing")
    rejection(valid.replace("grc_Z 40 0", "grc_Z bad"), "profile-fields")
    rejection(valid.replace("grc_Z 40 0", "grc_Z 40 0\ngrc_Z 40 0"), "profile-duplicate")
    rejection(trace([]), "hal")
    rejection(raw.replace("entries-written:", "other:"), "header")
    rejection(raw.replace("entries-written: ", "entries-written: 9"), "entries")
    rejection(raw.replace("51.000001", "120.000000"), "time")
    rejection(raw + "private\n", "parse")
    rejection(raw + "LOST EVENTS\n", "lost")
    rejection(raw + "truncated", "short-line")
    broken = valid.replace("word=0x0", "word=(fault)").replace("grc_Z 40 0", "grc_Z 40 1")
    rejection(broken, "event-Z")
    rejection(broken.replace("dropped events: 0", "dropped events: 1"), "dropped")
    rejection(broken.replace("commit overrun: 0", "commit overrun: 1"), "commit-overrun")
    rejection(broken.replace("overrun: 0", "overrun: 1", 1), "overrun")
    rejection(broken.replace("overrun: 0\n", "overrun: 0\noverrun: 0\n", 1), "stats-duplicate")
    rejection(broken.replace("dropped events: 0\n", ""), "stats-missing")
    # Only an exact idle G with no live callback can be counted.
    def with_idle(extra):
        return idle_trace(START + MODE + extra + overflow_irq() + RETURN)

    isolated = with_idle([IDLE_G])
    control = isolated.replace(IDLE_PREFIX + " [002] d.... 51.000007: grc_G",
                               "worker-712 ( 712) [002] d.... 51.000007: grc_G")
    assert control != isolated
    assert run(isolated) == run(control).rstrip() + " idleG=1\n"
    assert "vb=0,0,0/0,0,1" in run(with_idle([IDLE_G, direct[1]]))
    repeated = with_idle([IDLE_G, IDLE_G]).replace(IDLE_PREFIX + " [002]", IDLE_PREFIX + " [003]", 1)
    assert run(repeated).endswith(" idleG=2\n")
    for prefix in ("worker-0 ( 0)", IDLE_PREFIX.replace("0 ", "0x "),
                   IDLE_PREFIX.replace("-------", "      1"), IDLE_PREFIX.replace("-------", "unknown"),
                   IDLE_PREFIX.lstrip(), IDLE_PREFIX.replace("-0", "-00")):
        rejection(isolated.replace(IDLE_PREFIX, prefix, 1), "idle-format")
    for path in (direct, worker):
        for i in (1, 2):
            conflict = with_idle(path[:i] + [IDLE_G] + path[i:])
            rejection(conflict, "idle-active")
            rejection(conflict.replace(IDLE_PREFIX + " [002]", IDLE_PREFIX + " [003]", 1), "idle-active")
            rejection(conflict.replace(IDLE_PREFIX, "worker-0 ( 0)", 1), "idle-format")
        rejection(with_idle(path[:1] + path), "event-" + path[0][1][4])
    for code in "FWV":
        rejection(isolated.replace("grc_G:", "grc_" + code + ":"), "event-" + code)
    rejection(isolated.replace("grc_G 40 0", "grc_G 0 0"), "profile-hits")
    rejection(isolated.replace("grc_G 40 0", "grc_G 40 1"), "profile-miss")
    rejection(isolated.replace("grc_G 40 0\n", ""), "profile-missing")
    rejection(isolated.replace("dropped events: 0", "dropped events: 1"), "dropped")
    rejection(isolated.replace("word=0x0", "word=(fault)"), "event-Z")
    for i in range(len(bracket) + 1):
        inside = idle_trace(START + MODE + bracket[:i] + [IDLE_G] + bracket[i:] + RETURN)
        summary = run(inside)
        assert "joined=1" in summary and "ov=00000000@" in summary and summary.endswith(" idleG=1\n")
    return result


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        binary = os.getenv("FRAME_TEST_BINARY")
        if not binary:
            binary = Path(tmp) / "frame"
            subprocess.run(["cc", "-Wall", "-Wextra", "-Werror", "-DFRAME_REPLAY",
                            Path(__file__).with_name("stock-composer-frame.c"), "-o", binary], check=True)
        print(exercise(binary), end="")
