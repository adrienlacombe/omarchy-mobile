#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Replay the D1 pre/post device-link checks on synthetic directory trees."""
import os
from pathlib import Path
import shlex
import subprocess
from tempfile import TemporaryDirectory

HERE = Path(__file__).resolve().parent
DC = "f600000.dc9x00"
BE = DC + ":dpu_be@80000"
HARNESS = r"""
#include "stock-composer-topology.h"
static void emit(const char *s) { puts(s); }
static struct st_snapshot sample(const char *path)
{
    int fd = open(path, O_RDONLY | O_DIRECTORY);
    struct st_snapshot s = st_capture(fd);
    if (fd >= 0) close(fd);
    return s;
}
int main(int argc, char **argv)
{
    if (argc != 2) return 1;
    struct st_snapshot a = sample(argv[1]);
    puts("ready");
    fflush(stdout);
    if (getchar() != 'x') return 1;
    st_report(a, sample(argv[1]), emit);
    return 0;
}
"""


def tree(root):
    platform = root / "bus/platform/devices"
    genpd = root / "bus/genpd/devices"
    dc = root / "devices" / DC
    be = dc / BE
    for p in (platform, genpd, be):
        p.mkdir(parents=True)
    (platform / DC).symlink_to(dc)
    (platform / BE).symlink_to(be)
    domains = []
    for i in range(4):
        name = f"genpd:{i}:{DC}"
        supplier = root / "devices" / name
        link = root / "devices" / f"link{i}"
        supplier.mkdir()
        link.mkdir()
        (genpd / name).symlink_to(supplier)
        (dc / ("supplier:genpd:" + name)).symlink_to(link)
        (supplier / ("consumer:platform:" + DC)).symlink_to(link)
        (link / "consumer").symlink_to(dc)
        (link / "supplier").symlink_to(supplier)
        (link / "runtime_pm").write_bytes(b"1\n")
        domains.append((supplier, link))
    return dc, be, domains


def exercise(exe):
    def replay(change=None, post=31, stable=None, missing=False):
        with TemporaryDirectory() as temporary:
            root = Path(temporary) / "fake"
            if not missing:
                dc, be, domains = tree(root)
            with subprocess.Popen([exe, root], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                  text=True) as p:
                assert p.stdout.readline() == "ready\n", p.wait(timeout=10)
                if change:
                    change(dc, be, domains)
                line = p.communicate("x", timeout=10)[0]
                assert p.returncode == 0
            pre = 0 if missing else 31
            if stable is None:
                stable = pre & post
            assert line == f"ST pre={pre} post={post} stable={stable}\n", line

    replay()
    replay(post=0, missing=True)

    def redirect(path, target):
        path.rename(path.with_suffix(".orig"))
        path.symlink_to(target)

    def replace(path):
        old = path.with_suffix(".old")
        path.rename(old)
        path.mkdir()
        for f in old.iterdir():
            f.rename(path / f.name)

    for i in range(4):
        mask = 31 ^ (2 << i)
        replay(lambda d, b, pairs: replace(pairs[i][0]), stable=mask)
        replay(lambda d, b, pairs: replace(pairs[i][1]), stable=mask)
        replay(lambda d, b, pairs: redirect(pairs[i][1] / "consumer", b), mask)
        replay(lambda d, b, pairs: redirect(pairs[i][1] / "supplier", pairs[i-1][0]), mask)
        replay(lambda d, b, pairs: redirect(pairs[i][0] / ("consumer:platform:" + DC),
                                             pairs[i-1][1]), mask)
        replay(lambda d, b, pairs: redirect(d / f"supplier:genpd:genpd:{i}:{DC}",
                                             d / "absent"), mask)
    for data in (b"", b"0\n", b"1", b"1\n0", b"1 \n"):
        replay(lambda d, b, pairs: (pairs[0][1] / "runtime_pm").write_bytes(data), 29)
    replay(lambda d, b, pairs: redirect(pairs[0][1] / "runtime_pm",
                                        pairs[1][1] / "runtime_pm"), 29)
    replay(lambda d, b, pairs: replace(d), stable=0)
    replay(lambda d, b, pairs: replace(b), stable=30)
    replay(lambda d, b, pairs: redirect(d.parents[1] / "bus/platform/devices" / BE,
                                        pairs[0][0]), 28)
    replay(lambda d, b, pairs: redirect(d.parents[1] / "bus/genpd/devices" / f"genpd:1:{DC}",
                                        pairs[0][0]), 25)


if __name__ == "__main__":
    with TemporaryDirectory() as tmp:
        exe = Path(tmp) / "grizzly-sysfs-replay"
        subprocess.run([*shlex.split(os.environ.get("CC", "cc")), "-Wall", "-Wextra",
                        "-Werror", "-I", HERE, "-x", "c", "-", "-o", exe],
                       input=HARNESS, text=True, check=True)
        exercise(exe)
    print("Topology parent, reciprocal links, PM flags, absent sysfs and changed identities passed")
