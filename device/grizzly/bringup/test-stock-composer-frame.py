#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Replay D1 worker, modeset, frame-start and out-fence evidence without hardware."""
import os
from pathlib import Path
import subprocess
import tempfile

PROFILE = "overrun: 0\ncommit overrun: 0\ndropped events: 0\ngrc_pending 2 0\ngrc_mode 3 0\n--\n"
FENCE = "driver=vs-drm timeline=CRTC:32-Out_ctrl0 context=91 seqno=12"
START = [(101, "hal_init: (hal)"), (110, "client_create: (hal)"), (110, "client_ok: (hal)")]
MODE = [(115, "mode: (hal) id=75"), (115, "submit: (hal) flags=0x400"),
        (115, "grc_mode: (drm) blob=0x100"), (115, "dma_fence_init: " + FENCE)]
RETURN = [(115, "returned: (hal) rc=0")]
IRQ = [(0, "irq_handler_entry: irq=439 name=f600000.dc9x00:dpu_be@80000"),
       (0, "grc_pending: (vs_drm) value=0x1"), (0, "dma_fence_signaled: " + FENCE),
       (0, "irq_handler_exit: irq=439 ret=handled")]


def trace(rows):
    return PROFILE + f"# entries-in-buffer/entries-written: {len(rows)}/{len(rows)}\n" + "".join(
        f"worker-{tid} ( {101 if tid else 0}) [002] d.... 51.{i:06d}: {data}\n"
        for i, (tid, data) in enumerate(rows))


def exercise(binary):
    def run(data, expected=0):
        p = subprocess.run([binary], input=data, text=True, capture_output=True, timeout=15)
        assert p.returncode == expected, (p.returncode, p.stderr, data)
        if expected:
            assert not p.stdout
        return p.stdout

    raw = trace(START + MODE + RETURN + IRQ)
    result = run(raw)
    assert "path=1" in result and "joined=1" in result and len(result.splitlines()) == 5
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
    return result


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        binary = os.getenv("FRAME_TEST_BINARY")
        if not binary:
            binary = Path(tmp) / "frame"
            subprocess.run(["cc", "-Wall", "-Wextra", "-Werror", "-DFRAME_REPLAY",
                            Path(__file__).with_name("stock-composer-frame.c"), "-o", binary], check=True)
        print(exercise(binary), end="")
