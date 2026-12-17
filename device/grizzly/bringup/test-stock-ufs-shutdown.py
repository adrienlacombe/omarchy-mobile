#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Replay synthetic D1 shutdown records. No tracefs mount or device needed."""
from pathlib import Path
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent


def capture(timeout):
    rows = []

    def emit(name, args="", cpu=3, probe=True):
        site = "(private+0x100 [ufs]) " if probe else ""
        rows.append(f" private-1 [{cpu:03}] d.... 120.{len(rows):06}: {name}: {site}{args}\n")

    def irq(selector, late):
        parent = "dev_name=private@3c272040, hwirq=410, virq=69"
        emit("gia_irq_handler_entry", parent, 0, False)
        emit("irq_handler_entry", "irq=365 name=ufshcd", 0, False)
        emit("uic_enter", "irq=365", 0)
        emit("uic_before_is", "budget=32", 0)
        emit("uic_first_is", "status=0x400", 0)
        emit("uic_irq", "status=0x400 enable=0x171ef5", 0)
        emit("uic_before_ack", "status=0x400 pending=0x400", 0)
        for event in ("after_ack", "lock", "locked", "absent" if late else "present"):
            emit("uic_" + event, "pending=0x400", 0)
        if not late:
            emit("uic_reply", selector + " arg2=0x0 arg3=0x0", 0)
        emit("uic_exit", "handled=1", 0)
        emit("gia_irq_handler_exit", parent, 0, False)

    emit("tracing_mark_write", "grizzly65", probe=False)
    emit("wl_begin")
    for attr in ("8118", "d085"):
        late = timeout and attr == "d085"
        selector = f"cmd=2 arg1=0x{attr}0000"
        if attr == "d085":
            emit("suspend_call", "arg1=0xd0850000 arg3=0x1")
        args = selector + " arg2=0x0 arg3=0x" + str(int(attr == "d085"))
        emit("uic_dispatch", args)
        emit("uic_sent", args)
        if late:
            emit("uic_expired", selector)
        else:
            irq(selector, False)
        ret = "ret=-110" if late else "ret=0"
        for event in ("wait_lock", "clear", "cleared"):
            emit("uic_" + event, selector + " " + ret)
        emit("uic_read_result", args + " " + ret)
        if attr == "d085":
            emit("suspend_ret", ret)
        if late:
            irq(selector, True)
    emit("wl_end")
    return "".join(rows)


with tempfile.TemporaryDirectory() as tmp:
    exe = Path(tmp) / "replay"
    subprocess.run(["cc", "-Wall", "-Wextra", "-Werror", "-DREPLAY",
                    HERE / "stock-ufs-shutdown.c", "-o", exe], check=True)

    def replay(data, ok):
        result = subprocess.run([exe, "365"], input=data, text=True, capture_output=True)
        assert result.returncode == int(not ok), result.stdout
        assert "private" not in result.stdout and "ufshcd" not in result.stdout
        records = result.stdout.splitlines()
        assert len(records) <= 9
        count = 0
        for seq, record in enumerate(records, 1):
            assert len(record) < 960
            count += record.count("|")
            assert record.startswith(f"<6>UFS65 {seq} ")
            assert int(record.split()[3]) == count
        if ok:
            assert count == len(data.splitlines())
            assert " live " in records[0] and " end " in records[-1]
        else:
            assert " end " not in result.stdout
        return result.stdout

    assert "uic_reply cmd=2 arg1=0xd0850000" in replay(capture(False), True)
    trace = capture(True)
    output = replay(trace, True)
    assert output.index("uic_expired") < output.index("suspend_ret ret=-110") < output.index("uic_absent")
    for damaged in (trace[:-3], trace.split("wl_end")[0], trace.replace("irq=365", "irq=364"),
                    trace.replace("wl_end", "LOST EVENTS"), trace.replace("ret=-110", "ret=private"),
                    trace.replace("grizzly65", "wrong"), trace.replace("wl_begin", "wl_end"),
                    trace + trace, trace + "x" * 2048):
        replay(damaged, False)
    print("shutdown replay passed for success, timeout, late IRQ, loss and malformed streams")
