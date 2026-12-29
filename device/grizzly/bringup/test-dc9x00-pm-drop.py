#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""Host replay of pinned Linux runtime PM accounting with simulated callbacks."""
import hashlib
import os
from pathlib import Path
import shlex
import subprocess
import sys
import tempfile

REV = "228a3870510e1213a6d0335da8438a49ca09bef1"


def source(path, digest):
    data = subprocess.check_output(
        ["git", "--no-lazy-fetch", "-C", sys.argv[1], "show", f"{REV}:{path}"])
    if hashlib.sha256(data).hexdigest() != digest:
        sys.exit(f"Unexpected source for {path}")
    return data.decode().splitlines()


def lines(src, first, last):
    return "\n".join(src[first - 1:last]) + "\n"


if len(sys.argv) != 2:
    sys.exit("Usage: test-dc9x00-pm-drop.py LOCAL_LINUX_REPOSITORY")

runtime = source("drivers/base/power/runtime.c",
                 "3ba6c4baf1adeaa90043f46db08dfc9df2809209b4e29386e9148d26da827a9a")
header = source("include/linux/pm_runtime.h",
                "1c1383101d72ce3028df6d9ad3640c2020a041f5c1820b1698d1657b648b04f6")

# Single-threaded branch replay. The atomic shim records the decrement
# result before any downstream action, independently of the final count.
src = r"""
#include <assert.h>
#include <errno.h>
#include <stdbool.h>
#ifdef NDEBUG
#error Assertions required
#endif
struct device {
    struct {
        int usage_count, runtime_error, disable_depth, ignore_children, child_count;
        int deferred_resume, runtime_status, request_pending, request, irq_safe;
    } power;
};
enum { RPM_ACTIVE, RPM_SUSPENDING, RPM_SUSPENDED, RPM_REQ_RESUME };
static int decrements, last, restored, downstream, inject_get, resume_rc;
static int sub(int n, int *p) { decrements++; return last = (*p -= n); }
#define atomic_sub_return sub
#define atomic_inc(p) (++*(p))
#define atomic_read(p) (*(p))
#define atomic_inc_not_zero(p) (*(p) ? (++*(p), 1) : 0)
#define atomic_add_unless(p,n,x) do { if (*(p) != (x)) *(p) += (n); } while (0)
#define dev_warn(...) (++restored)
#define __dev_pm_qos_resume_latency(d) 1
#define trace_rpm_usage(...) ((void)0)
#define might_sleep_if(x) ((void)(x))
#define spin_lock_irqsave(l,f) ((f) = 0)
#define spin_unlock_irqrestore(l,f) ((void)(f))
"""
src += lines(header, 18, 24)
src += lines(runtime, 271, 295)
src += r"""
int pm_runtime_get_if_active(struct device *dev);
static int policy(struct device *d, int flags)
{
    (void)flags;
    downstream++;
    if (inject_get)
        assert(pm_runtime_get_if_active(d) == 1);
    return rpm_check_suspend_allowed(d);
}
#define rpm_idle policy
#define rpm_suspend policy
#define rpm_resume(d,f) (resume_rc)
"""
for start, end in [(1079, 1096), (1111, 1133), (1149, 1171), (1185, 1201),
                   (1228, 1249), (1261, 1264)]:
    src += lines(runtime, start, end)
for start, end in [(131, 134), (516, 527), (537, 540), (549, 552),
                   (677, 680), (705, 708)]:
    src += lines(header, start, end)

src += r"""
static void replay(int (*put)(struct device *))
{
    struct device d = {0};
    decrements = restored = downstream = inject_get = 0;
    assert(put(&d) == -EINVAL);
    assert(last == -1 && restored == 1 && !downstream && !d.power.usage_count);

    d.power.runtime_error = 1;
    d.power.usage_count = 1;
    assert(put(&d) == -EINVAL);
    assert(last == 0 && restored == 1 && downstream == 1 && !d.power.usage_count);
    d.power.runtime_error = 0;

    d.power.usage_count = 2;
    assert(put(&d) == 0 && last == 1 && downstream == 1);
    assert(put(&d) == 0 && last == 0 && downstream == 2);
    assert(decrements == 4);

    /* A peer gets between the decrement and the policy check. A retry
     * would consume the peer's reference despite identical counts. */
    d.power.usage_count = inject_get = 1;
    assert(put(&d) == -EAGAIN && last == 0 && d.power.usage_count == 1);
    inject_get = 0;
    assert(put(&d) == 0 && d.power.usage_count == 0);
    assert(decrements == 6 && restored == 1);

    /* Same 1 -> 2 -> 1 -> 0 with either an owned or unrelated first
     * reference. Only the former permits the second put. */
    for (int owned = 0; owned <= 1; owned++) {
        /* Either a worker transferred its get or only a peer got active. */
        resume_rc = 0;
        if (owned)
            assert(pm_runtime_resume_and_get(&d) == 0);
        else
            assert(pm_runtime_get_if_active(&d) == 1);
        assert(d.power.usage_count == 1);
        assert(pm_runtime_get_if_active(&d) == 1 && d.power.usage_count == 2);
        assert(put(&d) == 0 && d.power.usage_count == 1);
        assert(put(&d) == 0 && d.power.usage_count == 0);
    }
    assert(decrements == 10 && restored == 1);
}
int main(void)
{
    struct device d = {0};
    replay(pm_runtime_put_sync);
    replay(pm_runtime_put_sync_suspend);
    d.power.disable_depth = 1;
    assert(pm_runtime_get_if_active(&d) == -EINVAL && !d.power.usage_count);
    d.power.disable_depth = 0;
    d.power.runtime_status = RPM_SUSPENDED;
    assert(!pm_runtime_get_if_active(&d) && !d.power.usage_count);
    d.power.runtime_status = RPM_ACTIVE;
    resume_rc = -EIO;
    assert(pm_runtime_resume_and_get(&d) == -EIO && !d.power.usage_count);
    resume_rc = 1;
    assert(!pm_runtime_resume_and_get(&d) && d.power.usage_count == 1);
    pm_runtime_put(&d);
    assert(!d.power.usage_count);
    pm_runtime_put_noidle(&d);
    assert(!d.power.usage_count);
    return 0;
}
"""
# Control: the PM-disabled inline resume stub also normalizes to zero.
stub = r"""
#include <assert.h>
#include <errno.h>
#ifdef NDEBUG
#error Assertions required
#endif
struct device { int count; };
"""
for start, end in [(18, 24), (261, 272), (281, 284), (302, 302), (516, 527),
                   (537, 540), (677, 680), (705, 708)]:
    stub += lines(header, start, end)
stub += r"""
int main(void)
{
    struct device d = {0};
    assert(pm_runtime_resume_and_get(&d) == 0);
    assert(pm_runtime_get_if_active(&d) == -EINVAL);
    assert(pm_runtime_put_sync(&d) == -ENOSYS);
    assert(pm_runtime_put_sync_suspend(&d) == -ENOSYS);
    return 0;
}
"""

with tempfile.TemporaryDirectory() as tmp:
    for label, code, flags in [("pm-drop", src, []),
                               ("pm-stubs", stub, ["-Wno-unused-parameter"])]:
        exe = Path(tmp) / label
        subprocess.run([*shlex.split(os.environ.get("CC", "cc")), "-std=c11",
                        "-Wall", "-Wextra", "-Werror", *flags, "-x", "c", "-", "-o", exe],
                       input=code, text=True, check=True)
        subprocess.run([exe], check=True, timeout=10)
        print(f"{label} passed at {REV[:12]}")
