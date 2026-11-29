#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Replay bounded stock-init exec traces without touching a phone."""

from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory


SOURCE = Path(__file__).with_name("stock-composer-exec-trace.c")
GOOD = """\
# tracer: nop
# entries-in-buffer/entries-written: 4/4
init-1 [000] d.... 30.100: enter: (do_execveat_common+0x0/0x2c4) filename="/system/bin/init"
init-1 [000] d..1. 30.110: exit: (__arm64_sys_execve+0x40/0x58 <- do_execveat_common) result=0
init-101 [000] d.... 31.100: enter: (do_execveat_common+0x0/0x2c4) filename="/system/bin/init"
init-101 [000] d..1. 31.110: exit: (__arm64_sys_execve+0x40/0x58 <- do_execveat_common) result=-2
"""


def replay(binary, directory, name, content):
    path = directory / name
    path.write_text(content)
    return subprocess.run([binary, "replay", path], capture_output=True, text=True)


def main():
    with TemporaryDirectory() as temporary:
        directory = Path(temporary)
        binary = directory / "collector"
        subprocess.run(["cc", "-std=gnu11", "-Wall", "-Wextra", "-Werror",
                        "-DTRACE_REPLAY", SOURCE, "-o", binary], check=True)
        good = replay(binary, directory, "good", GOOD)
        assert good.returncode == 0, good.stderr
        assert "first failed init exec tid=101 path=/system/bin/init ret=-2" in good.stdout
        assert "argv" not in good.stdout and "envp" not in good.stdout

        lost = replay(binary, directory, "lost", GOOD.replace("4/4", "3/4"))
        assert lost.returncode != 0 and not lost.stdout
        missing = replay(binary, directory, "missing", GOOD.replace(
            "# entries-in-buffer/entries-written: 4/4\n", ""))
        assert missing.returncode != 0 and not missing.stdout
        overflow = replay(binary, directory, "overflow", GOOD + "x" * 1024 + "\n")
        assert overflow.returncode != 0 and not overflow.stdout
        deleted = replay(binary, directory, "deleted", GOOD.replace(
            'filename="/system/bin/init"', 'filename="/system/bin/init (deleted)"'))
        assert deleted.returncode == 0 and "path=/system/bin/init (deleted)" in deleted.stdout
    print("Composer exec trace replay and loss checks passed")


if __name__ == "__main__":
    main()
