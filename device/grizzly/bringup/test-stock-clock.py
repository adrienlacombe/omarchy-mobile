#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Replay the production second-render parser against a synthetic private ring."""
import os
from pathlib import Path
import shlex
import subprocess
from tempfile import TemporaryDirectory

HERE = Path(__file__).resolve().parent
HARNESS = r"""
#include "stock-composer-record.h"
#define RING "ring"
#include "stock-composer-clock.h"

int main(int argc, char **argv)
{
    (void)parse_fence;
    (void)parse_record;
    (void)argv;
    clock114_reset();
    struct record r = {.cpu = 2, .tid = 115, .time = 55.599942};
    const char *names[] = {"mode", "s", "grc_A", "gte_pm_get", "rpm_resume",
                           "rpm_status", "rpm_return_int", "hal_init", "send_mail_mbfs",
                           "recv_result_mbfs", "regmap_reg_read", "irq_handler_entry",
                           "dma_fence_signaled", "mode"};
    for (unsigned i = 0; i < sizeof(names)/sizeof(names[0]); ++i) {
        strcpy(r.event, names[i]);
        r.cpu = i % 4;
        r.tid = i == 9 ? 31 : 115;
        clock114_note(&r, i == 1);
    }
    if (argc > 1)
        for (unsigned i = 0; i < CLOCK114_LIMIT; ++i)
            clock114_note(&r, false);
    if (clock114_ns(1)) return 1;
    const char *why = clock114_read();
    printf("%s %llu %llu %llu %llu\n", why ?: "ok", clock114_ns(0),
           clock114_ns(1), clock114_ns(14), clock114_ns(15));
    clock114_reset();
    return !!clock114_ns(1);
}
"""

EVENTS = [
    "grizzly_frame/mode", "ftrace/kernel_stack", "grizzly_frame/grc_A",
    "grizzly_frame/gte_pm_get", "rpm/rpm_resume", "rpm/rpm_status",
    "rpm/rpm_return_int", "grizzly_binder/hal_init", "power_controller/send_mail_mbfs",
    "power_controller/recv_result_mbfs", "regmap/regmap_reg_read",
    "irq/irq_handler_entry", "dma_fence/dma_fence_signaled",
]
HEADER = "# tracer: nop\n# entries-in-buffer/entries-written: 14/14   #P:8\n#\n"
ROWS = [f"{31 if i == 9 else 115} {i % 4} {55599941500 + i} type: {10 + i % 13}\n"
        for i in range(14)]
ROWS[-1] = ROWS[-1].replace("55599941513", "55599942499")
TRACE = HEADER + "".join(ROWS)


def test(root):
    ring = root / "ring"
    (ring / "options").mkdir(parents=True)
    (ring / "tracing_on").write_text("0\n")
    (ring / "options/context-info").write_text("1\n")
    raw = ring / "options/raw"
    raw.write_text("0\n")
    for i, name in enumerate(EVENTS):
        target = ring / "events" / name
        target.mkdir(parents=True)
        (target / "format").write_text(f"name: {target.name}\nID: {10 + i}\nformat:\n")
    src = root / "test.c"
    src.write_text(HARNESS)
    exe = root / "clock-replay"
    subprocess.run([*shlex.split(os.environ.get("CC", "cc")), "-I", str(HERE),
                    "-Wall", "-Wextra", "-Werror", str(src), "-o", str(exe)], check=True)

    def replay(reason, text=TRACE, extra=()):
        (ring / "trace").write_text(text)
        before = raw.read_text()
        result = subprocess.run([str(exe), *extra], cwd=root, capture_output=True,
                                text=True, check=True, timeout=5)
        times = "0 55599941500 55599942499 0" if reason == "ok" else "0 0 0 0"
        assert result.stdout == f"{reason} {times}\n", result.stdout
        assert raw.read_text() == before
        assert (ring / "trace").read_text() == text

    replay("ok")
    replay("limit", extra=["excess"])
    replay("raw-count", TRACE.removeprefix(HEADER))
    replay("raw-header", TRACE.replace("14/14", "14/15"))
    replay("raw-header", HEADER + TRACE)
    replay("raw-count", TRACE + ROWS[0])
    replay("raw-count", TRACE.removesuffix(ROWS[-1]))
    replay("raw-line", TRACE[:-1])
    replay("raw-line", HEADER + "CPU:0 [LOST 1 EVENTS]\n")
    replay("raw-format", TRACE.replace("type:", "name:"))
    replay("raw-event", TRACE.replace("type: 11", "type: 10"))
    replay("raw-event", TRACE.replace("type: 13", "type: 12"))
    replay("raw-event", TRACE.replace("31 1 ", "115 1 "))
    replay("raw-event", TRACE.replace("31 1 ", "31 2 "))
    replay("raw-event", TRACE.replace("type: 18\n", "type: 18 extra\n"))
    for old, new in [("41501", "41500"), ("41500", "41499"),
                     ("42499", "42500"), ("41508", "41506")]:
        replay("raw-time", TRACE.replace(old, new))
    for name in ("tracing_on", "options/context-info", "options/raw"):
        f = ring / name
        original = f.read_text()
        f.write_text("1\n" if original == "0\n" else "0\n")
        replay("options")
        f.write_text(original)
    f = ring / "events/ftrace/kernel_stack/format"
    for data in ("name: s\nID: 11\n", "name: kernel_stack\nID: 10\n",
                 "name: kernel_stack\nID: 0\n", "name: kernel_stack\nID: 11 extra\n"):
        f.write_text(data)
        replay("format")


if __name__ == "__main__":
    with TemporaryDirectory() as tmp:
        test(Path(tmp))
    print("Private raw rendering, event identity, stack header, rounding, loss and restoration passed")
