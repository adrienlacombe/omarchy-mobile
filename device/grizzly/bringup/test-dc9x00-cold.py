#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Check public reset descriptions and replay host ULPS control flow offline."""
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
        raise SystemExit(f"Wrong revision: {path.name}")
    return data.decode()


def defaults(root):
    for bank, digest in enumerate((
        "19f321e57c4f3a2ac65546acd8eb1d5228473398bd6994c2f49696f97defbf6e",
        "cb62115c6212410001a8b441dd30ff71da56d8508f18bb53c94243d5d6af734c",
        "c19cbbc285cfc928583af2a8b71fac0910c377094bd820a131499a958c743aa0",
    )):
        name = ("fe0", "fe1", "be")[bank]
        text = pinned(root / f"vs_dc_reg_{name}.h", digest)
        fields = dict(re.findall(r"^#define\s+DCREG_SH_(\w+)\s+(\S+)", text, re.M))

        def check(reg, field, off):
            bits = fields[reg + "_" + field]
            high, low = map(int, bits.split(":"))
            assert high == low
            bit = (int(fields[reg + "_ResetValue"], 0) >> low) & 1
            if off:
                assert bit == int(fields[reg + "_" + field + "_" + off], 0) == 0
            else:
                assert bit == 0  # No named disable value for the WB control.

        if bank < 2:
            for i in range(8 * bank, 8 * bank + 8):
                check(f"LAYER{i}_CONFIG", "ENABLE", "DISABLE")
        else:
            for i in range(2):
                for feature in ("RCD", "BRIGHTNESS", "BLUR"):
                    check(f"PANEL{i}_CONFIG", feature, "DISABLED")
                check(f"POST_PRO_WB{i}_CONTROL", "ENABLE", None)
    print("Reset fields clear: 16 layer enables, 6 panel features, 2 WB controls")


STUB = r"""
#include <assert.h>
#include <stdint.h>
#include <errno.h>
#ifdef NDEBUG
#error assertions required
#endif
typedef uint8_t u8;
typedef uint32_t u32;
struct dw_mipi_dsi2h { int state; unsigned *stat_data; };
enum { DSI2H_STATE_ULPS = 1, ST_ULPS_ENTER_ERR = 0,
       DW_MIPI_CDPHY_OP_OVR_ULPS_ENTER, DW_MIPI_CDPHY_OP_PLL_DISABLE };
static unsigned status, calls, fail, disabled;
#define unlikely(x) (x)
#define dw_dsi2h_wait_pri_not_busy(h) ((void)(h), ++calls == fail)
#define dw_dsi2h_write_field(f,v) ((void)(v))
#define dw_dsi2h_write_reg(...) ((void)0)
#define dw_dsi2h_read_reg(...) status
#define phy_set_mode_ext(p,m,v) (disabled += (v) == DW_MIPI_CDPHY_OP_PLL_DISABLE, 0)
#define dev_err(...) ((void)0)
#define DPU_ATRACE_BEGIN(...) ((void)0)
#define DPU_ATRACE_END(...) ((void)0)
#define lockdep_assert_held(...) ((void)0)
"""
MAIN = r"""
int main(void)
{
    for (unsigned lanes = 0; lanes < 32; lanes++) {
        status = lanes << 16;
        for (fail = 0; fail <= 3; fail++) {
            struct dw_mipi_dsi2h h = {0};
            calls = disabled = 0;
            int rc = dw_mipi_dsi2h_enter_ulps(&h);
            assert(calls == (fail ? fail : 3));
            assert(rc == (fail == 3 ? -EAGAIN : fail ? -EBUSY : 0));
            assert(disabled == !fail && h.state == (fail ? 0 : DSI2H_STATE_ULPS));
        }
    }
}
"""


def replay(path):
    text = pinned(path, "e8a4dd9156562f3340cef397495a9c5904b710a7dbf4432f8443cf8f5e075a63")
    src = STUB
    for func in ("dw_dsi2h_pri_ulps_entry_request", "dw_mipi_dsi2h_enter_ulps"):
        start = text.index("int " + func + "(")
        src += text[start:text.index("\n}", start)+2] + "\n"
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / "ulps"
        subprocess.run([*shlex.split(os.environ.get("CC", "cc")), "-std=c11",
                        "-Wall", "-Wextra", "-Werror", "-x", "c", "-", "-o", exe],
                       input=src + MAIN, text=True, check=True)
        subprocess.run([exe], check=True, timeout=10)
    print("ULPS: 32 clock/data combinations and all three PRI busy exits checked")


if __name__ == "__main__":
    if not __debug__ or len(sys.argv) != 3:
        raise SystemExit("usage: python3 test-dc9x00-cold.py PATH/TO/dw-mipi-dsi2h.c PATH/TO/9x00")
    defaults(Path(sys.argv[2]))
    replay(Path(sys.argv[1]))
