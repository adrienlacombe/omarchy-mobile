#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Replay the D1 reader's snapshot and live checks on synthetic files only."""
from itertools import permutations
import json
import os
from pathlib import Path
import shlex
import subprocess
from tempfile import TemporaryDirectory

SOURCE = Path(__file__).with_name("stock-nv-reader.c")
TARGETS = {
    0: {1: ("persist", 262144), 5: ("protect_f", 40960), 6: ("protect_s", 40960),
        7: ("nvdata", 409600), 8: ("nvram", 188416), 9: ("modemdp", 2048),
        22: ("modem_a", 2840576), 32: ("modem_b", 2840576)},
    3: {1: ("devinfo", 16)},
}


def build(root):
    # Compile production functions without Linux device I/O, even on macOS.
    source = SOURCE.read_text()
    code = source[source.index("enum entry_kind"):source.index("/* Fixed stage names")]
    code += source[source.index("static bool decimal"):source.index("static bool trusted_ram_file")]
    code += source[source.index("static FILE *open_sysfs"):source.index("static bool block_fd_matches")]
    prefix = json.dumps(str(root / "devices") + "/")
    code = code.replace('"/sys/devices/", 13', f'{prefix}, sizeof({prefix}) - 1')
    probe = root / "probe.c"
    probe.write_text(r'''
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#define MAX_ENTRIES 512
#define BLOCK_CLASS "class"
#define MOUNTINFO "mountinfo"
''' + code + r'''
int main(int argc, char **argv)
{
    for (int i = 1; i < argc; ++i)
        if (entry_count == MAX_ENTRIES || !snapshot_row(argv[i]))
            return 1;
    return snapshot_paths() && (!getenv("CHECK_LIVE") || inventory_live()) ? 0 : 1;
}
''')
    subprocess.run([*shlex.split(os.environ.get("CC", "cc")), "-Wall", "-Wextra", "-Werror",
                    str(probe), "-o", str(root / "probe")], check=True)


def topology(order, host=0):
    for lun, letter in enumerate(order):
        disk = "sd" + letter
        path = (f"platform/3c2d0000.ufs/host{host}/target{host}:0:0/"
                f"{host}:0:0:{lun}/block/{disk}")
        yield "parent", "-", disk, 0, path
        for part, (label, sectors) in TARGETS.get(lun, {}).items():
            yield "target", label, disk + str(part), sectors, f"{path}/{disk}{part}"
        if lun == 0:
            yield "other", "-", disk + "2", 0, f"{path}/{disk}2"


def exercise(root):
    def rows(order, host=0):
        return [f"{kind} {label} {name} 8:{i} {size} {root}/devices/{path}"
                for i, (kind, label, name, size, path) in enumerate(topology(order, host))]

    def check(lines, good=False, live=False):
        env = os.environ.copy()
        env.pop("CHECK_LIVE", None)
        if live:
            env["CHECK_LIVE"] = "1"
        p = subprocess.run(["./probe", *lines], cwd=root, env=env, capture_output=True)
        assert p.returncode == (0 if good else 1) and not p.stderr, (p, lines)

    for order in permutations("abcde"):
        check(rows(order), True)
    check(rows("abcde", 12)[::-1], True)
    original = rows("cbade")  # v108 LUN 0 enumerated as sdc, devinfo stayed on sdd.
    for i in range(len(original)):
        if not original[i].startswith("other "):
            check(original[:i] + original[i+1:])
    for old, new in (("3c2d0000.ufs", "other.ufs"), ("host0/", "host1/"),
                     ("target0:0:0", "target0:1:0"), ("0:0:0:3/block", "0:0:0:2/block"),
                     ("0:0:0:4/block", "0:0:0:5/block"), ("sdc22", "sdc23"),
                     ("sdd1", "sdd2"), ("262144", "262145"), ("nvdata", "nvram"),
                     ("modem_a", "unknown"), ("8:1 ", "8:0 "), ("sdc5", "sdc05"),
                     ("block/sdc/sdc7", "block/sda/sdc7")):
        changed = [s.replace(old, new) for s in original]
        assert changed != original
        check(changed)
    for old, new in (("platform/", "other/"), ("host0/", "host9/"),
                     ("target0:0:0", "target9:0:0"), ("sdd1", "sdd3")):
        check([s.replace(old, new) if "/block/sdd" in s else s for s in original])
    for a, b in ((0, 1), (2, 3)):
        def swap(s):
            return s.replace(f":{a}/block", ":x/block").replace(
                f":{b}/block", f":{a}/block").replace(":x/block", f":{b}/block")
        check(list(map(swap, original)))

    block = root / "class"
    block.mkdir()
    mounts = root / "mountinfo"
    mounts.write_text("1 0 0:1 / / ro - rootfs none ro\n")
    for row in original:
        kind, label, name, dev, size, path = row.split()
        node = Path(path)
        node.mkdir(parents=True)
        (node / "holders").mkdir()
        (block / name).symlink_to(node)
        major, minor = dev.split(":")
        fields = f"DEVNAME={name}\nMAJOR={major}\nMINOR={minor}\n"
        if kind == "parent":
            fields += "DEVTYPE=disk\n"
        else:
            fields += f"DEVTYPE=partition\nPARTNAME={label}\n"
            (node / "partition").write_text(name[3:] + "\n")
        (node / "uevent").write_text(fields)
        (node / "dev").write_text(dev + "\n")
        (node / "size").write_text(size + "\n")
        (node / "ro").write_text("1\n")
    check(original, True, True)
    for path, data in ((mounts, "2 1 8:1 / /mnt ro - ext4 none ro\n"),
                       (block/"sdc"/"ro", "0\n"), (block/"sdc1"/"ro", "0\n"),
                       (block/"sdc1"/"partition", "2\n"), (block/"sdd1"/"size", "17\n"),
                       (block/"sdc1"/"dev", "8:90\n"), (block/"sdc1"/"uevent", "PARTNAME=nvram\n")):
        old = path.read_text()
        path.write_text(data)
        check(original, live=True)
        path.write_text(old)
    check(original, True, True)
    (block/"sdc1"/"holders"/"busy").touch()
    check(original, live=True)
    print("All 120 disk assignments, invalid snapshots and live NV guard checks passed")


if __name__ == "__main__":
    with TemporaryDirectory() as tmp:
        root = Path(tmp).resolve()
        build(root)
        exercise(root)
