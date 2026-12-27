#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""Replay pinned public display helpers on a host. Never access a device."""
import hashlib
import os
from pathlib import Path
import re
import shlex
import subprocess
import sys
import tempfile


def pinned(path, digest):
    data = path.read_bytes()
    if hashlib.sha256(data).hexdigest() != digest:
        raise SystemExit(f"Unexpected public source revision: {path.name}")
    return data.decode()


def replay(root):
    # GrapheneOS/kernel_pixel cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122
    src = pinned(root / "vs_dc_hw.c",
                 "534f1f6691c14969100e1e15f0c4c551975150388adf41bb8038d376523f08a5")
    regs = pinned(root / "vs_dc_reg_be.h",
                  "c19cbbc285cfc928583af2a8b71fac0910c377094bd820a131499a958c743aa0")
    helpers = []
    for name in ("_get_display_tp_offset", "dc_hw_set_display_pattern",
                 "dc_hw_clear_display_pattern", "display_set_blur_mask",
                 "display_set_brightness_mask"):
        start = src.index(" " + name + "(")
        helpers.append(src[src.rindex("\n", 0, start)+1:src.index("\n}", start)+2])
    code = "\n".join(helpers)
    names = set(re.findall(r"DCREG_\w+_Address", code))
    for mask in ("BLUR", "BRIGHT"):
        for member in ("ADDRESS", "HIGH_ADDRESS", "STRIDE"):
            names.add(f"DCREG_SH_PANEL0_{mask}_MASK_DATA_{member}_Address")
    # Use the actual two dirty checks from display_commit. This omits
    # every other commit path and makes no assumption that they are safe.
    begin = src.index("if (display->blur_mask.dirty)", src.index("static void display_commit("))
    end = src.index("if (display->wb.dirty)", begin)
    code += """
static void mask_updates(struct dc_hw *hw)
{
    u8 hw_id = 0;
    struct display *display = &hw->display[0];
""" + src[begin:end] + "\n}\n"
    defines = []
    for name in sorted(names):
        value, = re.findall(r"^#define\s+" + name + r"\s+(0x[0-9A-Fa-f]+)$", regs, re.M)
        defines.append(f"#define {name} {value}")
    # Only the pure-color branch is exercised. Abort if another branch
    # tries to encode a field. No MMIO or kernel implementations linked.
    program = "\n".join(defines) + "\n" + MODEL + code + CHECK
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / "pattern"
        subprocess.run([*shlex.split(os.environ.get("CC", "cc")), "-std=c11",
                        "-Wall", "-Wextra", "-Werror", "-x", "c", "-", "-o", exe],
                       input=program, text=True, check=True)
        subprocess.run([exe], check=True, timeout=10)


MODEL = r"""
#include <stdint.h>
#include <stdlib.h>
#include <stdbool.h>
#include <assert.h>
#ifdef NDEBUG
#error assertions required
#endif
typedef uint8_t u8;
typedef uint32_t u32;
enum drm_vs_disp_tp_pos { BLEND, POST, VS_DISP_TP_OFIFO };
enum { VS_PURE_COLOR, VS_BORDER_PATRN, VS_CURSOR_PATRN, VS_COLOR_BAR_H,
       VS_RMAP_H, VS_BLACK_WHITE_H, VS_COLOR_BAR_V, VS_RMAP_V,
       VS_BLACK_WHITE_V, VS_BLACK_WHITE_SQR };
#define VS_SET_FIELD(...) (abort(), 0u)
struct dc_hw_pattern {
    enum drm_vs_disp_tp_pos pos;
    u32 enable, mode, ramp_step;
    uint64_t color;
    struct { u32 x, y, w, h; } rect;
};
struct info { struct { u32 id; } displays[1]; };
struct dc_hw_fb { uint64_t address; u32 stride; bool dirty; };
struct display { u32 output_id; struct dc_hw_fb blur_mask, brightness_mask; };
#define trace_config_hw_display_fb_mask(...) ((void)0)
#define VS_SET_PANEL01_FIELD(base, id, member) (assert((id) == 0), base##0_##member)
struct dc_hw {
    struct info *info;
    struct display display[1];
    unsigned count;
    u32 locations[13], values[13];
};
static void dc_write(struct dc_hw *hw, u32 where, u32 value)
{
    assert(hw->count < 13);
    hw->locations[hw->count] = where;
    hw->values[hw->count++] = value;
}
"""
CHECK = r"""
int main(void)
{
    struct info info = {0};
    struct dc_hw hw = { .info = &info };
    struct dc_hw_pattern p = { .enable = 1, .pos = BLEND, .mode = VS_PURE_COLOR,
                               .color = UINT64_C(0xffff123456789abc) };
    const u32 expected[] = {
        DCREG_SH_PANEL0_BLEND_TP_ENABLE_Address, DCREG_SH_PANEL0_BLEND_TP_MODE_Address,
        DCREG_SH_PANEL0_BLEND_TP_COLOR_ALPHA_Address, DCREG_SH_PANEL0_BLEND_TP_COLOR_RED_Address,
        DCREG_SH_PANEL0_BLEND_TP_COLOR_GREEN_Address, DCREG_SH_PANEL0_BLEND_TP_COLOR_BLUE_Address,
        DCREG_SH_PANEL0_BLEND_TP_ENABLE_Address
    };
    const u32 values[] = {1, VS_PURE_COLOR, 0xffff, 0x1234, 0x5678, 0x9abc, 0};
    dc_hw_set_display_pattern(&hw, 0, &p);
    assert(hw.count == 6);
    dc_hw_clear_display_pattern(&hw, 0, &p);
    assert(hw.count == 7);
    for (unsigned i = 0; i < 7; ++i) {
        assert(hw.locations[i] == expected[i]);
        assert(hw.values[i] == values[i]);
    }
    const u32 masks[] = {
        DCREG_SH_PANEL0_BLUR_MASK_DATA_ADDRESS_Address,
        DCREG_SH_PANEL0_BLUR_MASK_DATA_HIGH_ADDRESS_Address,
        DCREG_SH_PANEL0_BLUR_MASK_DATA_STRIDE_Address,
        DCREG_SH_PANEL0_BRIGHT_MASK_DATA_ADDRESS_Address,
        DCREG_SH_PANEL0_BRIGHT_MASK_DATA_HIGH_ADDRESS_Address,
        DCREG_SH_PANEL0_BRIGHT_MASK_DATA_STRIDE_Address
    };
    for (unsigned flags = 0; flags < 4; ++flags) {
        struct dc_hw test = { .info = &info };
        struct display *display = &test.display[0];
        display->blur_mask.dirty = flags & 1;
        display->brightness_mask.dirty = flags & 2;
        dc_hw_set_display_pattern(&test, 0, &p);
        assert(test.count == 6);
        for (unsigned i = 0; i < 6; ++i) {
            assert(test.locations[i] == expected[i]);
            assert(test.values[i] == values[i]);
        }
        mask_updates(&test);
        unsigned n = 6;
        for (unsigned i = 0; i < 6; ++i)
            if (flags & (1u << (i / 3)))
                assert(test.locations[n++] == masks[i]);
        assert(test.count == n);
        assert(!display->blur_mask.dirty && !display->brightness_mask.dirty);
        dc_hw_clear_display_pattern(&test, 0, &p);
        assert(test.count == n + 1 && test.locations[n] == expected[6] && !test.values[n]);
    }
    return 0;
}
"""


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit("usage: test-dc9x00-pattern.py PUBLIC_9X00_DIRECTORY")
    replay(Path(sys.argv[1]))
    print("Display 0 blender: six pattern writes, one clear and four mask combinations verified")
