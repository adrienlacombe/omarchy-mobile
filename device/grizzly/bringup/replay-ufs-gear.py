# SPDX-License-Identifier: GPL-2.0-only
"""Run the pinned Linux UFS discovery and recovery paths with simulated I/O."""

import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

PIN = "82e3cf0b7f744d2aeafa7cad3ad7a3c1c825d213"


def source(name):
    return subprocess.check_output(
        ["git", "-C", sys.argv[1], "show", PIN + ":" + name],
        env=dict(os.environ, GIT_NO_LAZY_FETCH="1", GIT_ALLOW_PROTOCOL="file"),
        text=True,
    )


def function(text, name):
    pattern = (r"^(?:static (?:inline )?)?(?:int|void)\s+" + name +
               r"\([^;{}]*\)\n\{.*?^\}")
    body, = re.findall(pattern, text, re.M | re.S)
    return body


if len(sys.argv) != 2:
    sys.exit("usage: python3 replay-ufs-gear.py LINUX_GIT_DIR")
core = source("drivers/ufs/core/ufshcd.c")
header = source("include/ufs/ufshcd.h")
platform = source("drivers/ufs/host/ufshcd-pltfrm.c")
unipro = source("include/ufs/unipro.h")
headers = header + unipro + source("include/ufs/ufshci.h") + core
parts = []
for key in ("MAX_HOST_RESET_RETRIES UFS_UIC_COMMAND_RETRIES UFS_MAX_LANES "
            "MASK_UIC_COMMAND_RESULT PA_MAXRXHSGEAR PA_MAXRXPWMGEAR "
            "PA_CONNECTEDRXDATALANES PA_CONNECTEDTXDATALANES").split():
    line, = re.findall(r"^#define " + key + r"\s+\w+", headers, re.M)
    parts.append(line)
for key in "FAST_MODE SLOW_MODE FASTAUTO_MODE SLOWAUTO_MODE PA_HS_MODE_B".split():
    value, = re.findall(r"^\s*" + key + r"\s*=\s*(\d+),", unipro, re.M)
    parts.append(f"#define {key} {value}")
parts.append('#include "replay-ufs-gear.h"')
parts.append(function(core, "ufshcd_wait_for_uic_cmd"))
parts.append(function(platform, "ufshcd_negotiate_pwr_params"))
for name in ("init_pwr_info", "dme_change_power_mode", "change_power_mode",
             "dme_get_attr", "hba_exit"):
    parts.append(function(core, "ufshcd_" + name))
for name in ("dme_get", "dme_peer_get"):
    parts.append(function(header, "ufshcd_" + name))
for name in ("get_max_pwr_mode config_pwr_mode device_params_init post_device_init "
             "device_init probe_hba process_probe_result async_scan "
             "host_reset_and_restore reset_and_restore").split():
    parts.append(function(core, "ufshcd_" + name))
start = core.index("/* Hold auto suspend until async scan completes */")
end = core.index("EXPORT_SYMBOL_GPL(ufshcd_init)", start)
parts.append("static int cold(struct ufs_hba *hba) { int err = 0;\n" + core[start:end])
parts.append('#include "replay-ufs-gear-tests.h"')

with tempfile.TemporaryDirectory() as tmp:
    exe = Path(tmp) / "gear"
    subprocess.run([os.environ.get("CC", "cc"), "-std=gnu11", "-Wall", "-Wextra",
                    "-Werror", "-Wno-unused-parameter", "-Wno-unused-variable",
                    "-Wno-unused-label", "-fsanitize=address,undefined",
                    "-fno-sanitize-recover=all", "-I", str(Path(__file__).resolve().parent),
                    "-x", "c", "-", "-o", exe], input="\n".join(parts), text=True, check=True)
    print("Pinned UFS replay", PIN, flush=True)
    subprocess.run([exe], check=True)
