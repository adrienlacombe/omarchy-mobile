#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Exercise the v103 saved-log replay against a synthetic 47-line capture.

The real capture is private. This builds the shape the record describes
(one frame bracket around the selected signal, then disable and fake, then
two empty outer pairs), and checks that the replay refuses every one-row
loss, clipping, a moved signal time and a malformed return.
"""
import subprocess
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
TID = 0
IRQ = "frame irq number=387 cpu=0 enter=55.854957 pending=55.854971 bits=1 signal=55.855062 exit=55.855071 ov=unknown p=AAAA"

# Site names in the order the collector prints them, with padding that is
# not part of any send so the frame sits where the real capture had it.
PAD = ["flags", "skip", "arm", "move", "tail", "test"]


def row(order, name, us, value=0, tid=TID):
    # Only the selected bracket is inside the synthetic BE interrupt.
    task, be = (tid, 2) if 10 <= order <= 14 else (115, 0)
    return f"FS {order} us={us} cpu=0 tid={task} be={be} {name} {value:x}"


def capture():
    lines, order = [], 1
    us = 55_854_920

    def pad(count):
        nonlocal order, us
        for k in range(count):
            lines.append(row(order, PAD[k % len(PAD)], us))
            order += 1
            us += 1

    def send(names):
        nonlocal order, us
        for name in names:
            lines.append(row(order, "signal" if name == "SIGNAL" else name, us))
            order += 1
            us += 1

    # Brackets stay contiguous: the replay requires the leaf, the signal and
    # both returns as neighbouring rows.
    pad(9)
    us = 55_855_060
    send(["frame", "plain", "SIGNAL", "plain_end", "frame_end"])
    us = 55_855_080
    pad(6)
    send(["disable", "stamp", "SIGNAL", "stamp_end", "plain_end", "disable_end"])
    pad(6)
    send(["fake", "plain", "SIGNAL", "plain_end", "fake_end"])
    pad(2)
    send(["off", "off_end", "off", "off_end"])
    pad(2)
    first = int(next(l for l in lines if " signal " in l).split()[1])
    return [IRQ,
            f"FS path=frame order={first} cpu=0 tid={TID} be=2 total={len(lines)} cut=0",
            *lines]


def run(binary, lines):
    return subprocess.run([binary], input="\n".join(lines) + "\n",
                          capture_output=True, text=True)


def main():
    good = capture()
    assert len(good) == 47, len(good)
    assert sum(1 for line in good if isinstance(line, str) and line.endswith(" signal 0")) == 3
    with tempfile.TemporaryDirectory() as tmp:
        binary = Path(tmp) / "replay"
        subprocess.run(["cc", "-Wall", "-Wextra", "-Werror",
                        "-fsanitize=address,undefined",
                        HERE / "test-v103-saved.c", "-o", binary], check=True)
        ok = run(binary, good)
        assert ok.returncode == 0, ok.stdout + ok.stderr
        assert ok.stdout.startswith("45 FS rows"), ok.stdout

        def reject(label, changed):
            assert changed != good, label
            result = run(binary, changed)
            if result.returncode != 1 or result.stderr:
                raise AssertionError(f"{label}: {result.returncode} {result.stderr}")

        for drop in range(len(good)):
            reject(f"loss of line {drop + 1}", good[:drop] + good[drop + 1:])
        for before, after in (("55.855062", "55.855061"),
                              ("us=55855062", "us=55855063"),
                              ("plain_end", "plain"), ("cut=0", "cut=1"),
                              ("stamp_end", "plain_end")):
            reject(before, [line.replace(before, after) for line in good])
        reject("second header", good[:2] + good[1:])
        print("47-line synthetic capture passed, 47 losses and 6 malformations rejected")


if __name__ == "__main__":
    main()
