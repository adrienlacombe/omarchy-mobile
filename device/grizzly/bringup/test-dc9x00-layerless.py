#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""Host-only checks for the D1 blender candidate and final DSI drain."""
import hashlib
from itertools import permutations
import os
from pathlib import Path
import shlex
import subprocess
import sys
import tempfile


def bandwidth():
    # Saved full-resolution 120 Hz timing, active payload only.
    width, height, hz = 1280, 2856, 120
    assert 497640000 == 1430 * 2900 * hz
    slices, chunk_bytes = 2, 640
    assert width == slices * 640 and height % 24 == 0
    compressed = height * slices * chunk_bytes * 8 * hz
    capacity = 4 * 1390 * 10**6
    raw = width * height * 24 * hz
    assert compressed == width * height * 8 * hz
    assert compressed < capacity < raw
    print(f"Active bits/s: compressed {compressed}, lane ceiling {capacity}, RGB {raw}")


def drain():
    # One final compressed packet and one panel command. Grant a perfect
    # host idle sample and no other work. Each source can have a delayed
    # arrival. Host completion and physical lane stop are distinct.
    results = {k: set() for k in ("host", "pixels", "commands", "both", "link")}
    for order in permutations(("pixel", "pixel_done", "cmd", "cmd_done",
                               "sample", "lanes_stopped", "off")):
        pos = order.index
        if not (pos("pixel") < pos("pixel_done") and pos("cmd") < pos("cmd_done")
                and pos("sample") < pos("off")):
            continue
        last = max(pos("pixel_done"), pos("cmd_done"))
        if pos("lanes_stopped") < last:
            continue
        if any(pos(src) < pos("sample") < pos(src + "_done") for src in ("pixel", "cmd")):
            continue
        # The observer knows only which inputs have been closed and
        # delivered before sampling. The actual history determines safety.
        fed = pos("pixel") < pos("sample")
        sealed = pos("cmd") < pos("sample")
        complete = last < pos("off")
        stopped = pos("lanes_stopped") < pos("off")
        results["host"].add(complete)
        if fed:
            results["pixels"].add(complete)
        if sealed:
            results["commands"].add(complete)
        if fed and sealed:
            results["both"].add((complete, stopped))
            if pos("sample") < pos("lanes_stopped") < pos("off"):
                results["link"].add((complete, stopped))
    for k in ("host", "pixels", "commands"):
        assert results[k] == {False, True}
    assert results["both"] == {(True, False), (True, True)}
    assert results["link"] == {(True, True)}
    print("Delayed pixels, panel commands and physical lane stop checked")


# Public source only. The poll stub supplies final values or a read error
# without touching hardware. Power operations record calls only.
STUBS = r"""
#include <assert.h>
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
typedef uint8_t u8;
typedef uint16_t u16;
struct device { int x; };
struct dc_hw { struct device *dev; };
struct vs_dc { struct dc_hw hw; };
struct dc_hw_size { u16 width, height; };
struct vs_display_info { bool bld_size; int min_scale, max_scale; };
struct vs_crtc { bool bld_size_prop; };
struct vs_crtc_state { bool bld_size_changed; uint32_t bld_size; };
struct drm_crtc { struct vs_crtc vs; };
struct drm_display_mode { uint32_t hdisplay, vdisplay; };
struct drm_crtc_state {
    struct vs_crtc_state vs;
    bool mode_changed;
    struct drm_display_mode adjusted_mode;
};
#define to_vs_crtc(c) (&(c)->vs)
#define to_vs_crtc_state(c) (&(c)->vs)
static unsigned updates;
static void dc_hw_update_display_bld_size(struct dc_hw *hw, u8 id, bool enable,
                                         struct dc_hw_size *size)
{
    assert(hw && !id && enable && size);
    assert(size->width == 1280 && size->height == 2856);
    ++updates;
}
#ifdef NDEBUG
#error assertions required
#endif
typedef uint32_t u32;
enum { DSI2H_STATE_SUSPEND, ACTIVE };
struct dw_mipi_dsi2h {
    void *regs, *dev;
    int state, pending_datarate, dynamic_hs_clk_en, datarate, rstn;
};
static unsigned polls, off, exits;
static int error;
static u32 status;
static int poll_stub(u32 *out)
{
    ++polls;
    if (error != -5)
        *out = status;
    return error;
}
#define regmap_read_poll_timeout(map, reg, val, ...) ((void)(map), poll_stub(&(val)))
#define lockdep_assert_held(...) ((void)0)
#define dev_dbg(d, ...) ((void)(d))
#define dev_err(d, ...) ((void)(d))
#define DPU_ATRACE_BEGIN(...) ((void)0)
#define DPU_ATRACE_END(...) ((void)0)
#define phy_set_speed(...) assert(0)
#define phy_power_off(...) (++off)
#define phy_exit(...) (++exits)
"""
CHECK = r"""
int main(void)
{
    struct vs_dc dc = {0};
    struct drm_crtc crtc = { .vs.bld_size_prop = true };
    struct drm_crtc_state state = { .mode_changed = true, .adjusted_mode = {1280, 2856} };
    struct vs_display_info info = { .min_scale = 1 << 14, .max_scale = 1 << 16 };
    struct dc_hw_size size = {0};
    assert(check_blend_size(NULL, &crtc, &state) == 0);
    assert(state.vs.bld_size == ((1280u << 16) | 2856u));
    update_display_bld_size(&dc, 0, &state.vs, &size, &info);
    assert(!updates && !size.width && !size.height);
    info.bld_size = true;
    update_display_bld_size(&dc, 0, &state.vs, &size, &info);
    assert(updates == 1);
    state.vs.bld_size = 1280u << 16;
    update_display_bld_size(&dc, 0, &state.vs, &size, &info);
    assert(updates == 1);

    const int errors[] = {0, -110, -5};
    const int observed[] = {0, 1, 0};
    for (unsigned i = 0; i < 3; i++) {
        struct dw_mipi_dsi2h h = { .state = ACTIVE, .rstn = 1 };
        error = errors[i];
        status = i != 0;
        polls = off = exits = 0;
        int ret = dw_mipi_dsi2h_disable(&h);
        assert(ret == observed[i]);
        assert(polls == 1 && off == 1 && exits == 1);
        assert(h.state == DSI2H_STATE_SUSPEND && !h.rstn);
    }
    return 0;
}
"""


def replay(path, directory):
    data = path.read_bytes()
    if hashlib.sha256(data).hexdigest() != "e8a4dd9156562f3340cef397495a9c5904b710a7dbf4432f8443cf8f5e075a63":
        raise SystemExit("Unexpected public DSI2H source revision")
    src = data.decode()
    code = STUBS
    for signature in ("static u32 dw_dsi2h_wait_core_idle(", "int dw_mipi_dsi2h_disable("):
        start = src.index(signature)
        code += src[start:src.index("\n}", start)+2] + "\n"
    post = (directory / "vs_dc_post.c").read_bytes()
    if hashlib.sha256(post).hexdigest() != "943b194ddc67ef0fb98d63e2548be02634a376af1b14b8567f19e0f515f77d76":
        raise SystemExit("Unexpected public DC post source revision")
    src = post.decode()
    for signature in ("static int check_blend_size(", "static void update_display_bld_size("):
        start = src.index(signature)
        code += src[start:src.index("\n}", start)+2] + "\n"
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / "host"
        subprocess.run([*shlex.split(os.environ.get("CC", "cc")), "-std=c11",
                        "-Wall", "-Wextra", "-Werror", "-x", "c", "-", "-o", exe],
                       input=code + CHECK, text=True, check=True)
        subprocess.run([exe], check=True, timeout=10)
    print("Mode default, size capability off/on and zero height checked")
    print("Public host disable replay: idle, busy timeout and failed first read checked")


if __name__ == "__main__":
    if not __debug__ or len(sys.argv) != 3:
        raise SystemExit("usage: python3 test-dc9x00-layerless.py PATH/TO/dw-mipi-dsi2h.c PATH/TO/9x00")
    bandwidth()
    drain()
    replay(Path(sys.argv[1]), Path(sys.argv[2]))
