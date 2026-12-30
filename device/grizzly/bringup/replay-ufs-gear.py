# SPDX-License-Identifier: GPL-2.0-only
"""Run the pinned Linux UFS discovery and recovery paths with simulated I/O."""

import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

QUEUE_BASE = "f9fa2918348b315b033921e1eb0662b7918986ff"
PIN = "82e3cf0b7f744d2aeafa7cad3ad7a3c1c825d213"


def source(name):
    return subprocess.check_output(
        ["git", "-C", sys.argv[1], "show", PIN + ":" + name],
        env=dict(os.environ, GIT_NO_LAZY_FETCH="1", GIT_ALLOW_PROTOCOL="file"),
        text=True,
    )


def function(text, name):
    pattern = (r"^(?:static (?:inline )?)?(?:int|void|bool|u32)\s+" + name +
               r"\([^;{}]*\)\n\{.*?^\}")
    body, = re.findall(pattern, text, re.M | re.S)
    return body


queue = len(sys.argv) == 4 and sys.argv[2] == "--queue"
review = queue or (len(sys.argv) == 4 and sys.argv[2] == "--review")
fixed = review or (len(sys.argv) == 4 and sys.argv[2] == "--fixed")
if fixed:
    if not re.fullmatch(r"[a-f0-9]{40}", sys.argv[3]):
        sys.exit("pass a full kernel commit ID")
    PIN = sys.argv[3]
elif len(sys.argv) != 2:
    sys.exit("usage: python3 replay-ufs-gear.py LINUX_GIT_DIR [--fixed SHA1 | --review SHA1 | --queue SHA1]")
if queue:
    subprocess.run(["git", "-C", sys.argv[1], "merge-base", "--is-ancestor", QUEUE_BASE, PIN],
                   env=dict(os.environ, GIT_NO_LAZY_FETCH="1", GIT_ALLOW_PROTOCOL="file"),
                   check=True)
core = source("drivers/ufs/core/ufshcd.c")
header = source("include/ufs/ufshcd.h")
platform = source("drivers/ufs/host/ufshcd-pltfrm.c")
unipro = source("include/ufs/unipro.h")
headers = header + unipro + source("include/ufs/ufshci.h") + core
parts = ["#define FIXED 1"] if fixed else []
for key in ("MAX_HOST_RESET_RETRIES UFS_UIC_COMMAND_RETRIES UFS_MAX_LANES "
            "MASK_UIC_COMMAND_RESULT PA_MAXRXHSGEAR PA_MAXRXPWMGEAR "
            "PA_CONNECTEDRXDATALANES PA_CONNECTEDTXDATALANES").split():
    line, = re.findall(r"^#define " + key + r"\s+\w+", headers, re.M)
    parts.append(line)
for key in "FAST_MODE SLOW_MODE FASTAUTO_MODE SLOWAUTO_MODE PA_HS_MODE_B".split():
    value, = re.findall(r"^\s*" + key + r"\s*=\s*(\d+),", unipro, re.M)
    parts.append(f"#define {key} {value}")
if review:
    parts.append("#define REVIEW 1")
if queue:
    parts.append("#define QUEUE_PORT 1")
parts.append('#include "replay-ufs-gear.h"')
parts.append(function(core, "ufshcd_wait_for_uic_cmd"))
parts.append(function(platform, "ufshcd_negotiate_pwr_params"))
for name in ("init_pwr_info", "dme_change_power_mode", "change_power_mode",
             "dme_get_attr", "hba_exit"):
    parts.append(function(core, "ufshcd_" + name))
for name in (("dme_get",) if fixed else ("dme_get", "dme_peer_get")):
    parts.append(function(header, "ufshcd_" + name))
if fixed:
    for variant in ("qcom", "mediatek"):
        host = source("drivers/ufs/host/ufs-" + variant + ".c")
        prefix = "ufs_qcom_" if variant == "qcom" else "ufs_mtk_"
        if not re.search(r"\.abort_esi\s*=\s*" + prefix + "abort_esi,", host):
            sys.exit("missing abort_esi registration")
        if variant == "mediatek":
            if review:
                for name in ("mcq_enable_irq", "mcq_disable_irq", "abort_esi"):
                    parts.append(function(host, prefix + name))
            parts.append(function(host, "ufs_mtk_config_mcq_irq"))
            if queue:
                for name in ("config_mcq", "config_esi", "mcq_get_irq", "mcq_set_irq_affinity"):
                    parts.append(function(host, prefix + name))
                quirks = function(host, "ufs_mtk_apply_dev_quirks")
                parts.append("static void affinity(struct ufs_hba *hba) {\n" +
                             quirks[quirks.index("unsigned int cpu;"):
                                    quirks.index("if (mid == UFS_VENDOR_SAMSUNG)")] + "}")
        else:
            if queue:
                for table in ("ufs_hba_qcom_vops", "ufs_hba_qcom_sa8255p_vops"):
                    ops, = re.findall(r"^static const struct ufs_hba_variant_ops " +
                                      table + r" = \{.*?^\};", host, re.M | re.S)
                    for op in ("config_esi", "abort_esi"):
                        if not re.search(r"\." + op + r"\s*=\s*" + prefix + op + ",", ops):
                            sys.exit("missing " + table + " " + op)
            parts.append(function(host, "ufs_qcom_config_esi"))
            if review:
                for name in ("fw_managed_exit", "fw_managed_device_reset"):
                    parts.append(function(host, prefix + name))
        if not review or variant == "qcom":
            parts.append(function(host, prefix + "abort_esi"))
    if review:
        parts.append(function(source("drivers/ufs/core/ufs-mcq.c"),
                              "ufshcd_mcq_disable_cq_irqs"))
        parts.append(function(source("drivers/ufs/core/ufshcd-priv.h"),
                              "ufshcd_is_user_access_allowed"))
        parts.append(function(source("drivers/ufs/core/ufs-hwmon.c"), "ufs_hwmon_probe"))
        parts.append(function(core, "ufshcd_add_scsi_host"))
    for name in ("get_max_gear", "remove_scsi_host"):
        parts.append(function(core, "ufshcd_" + name))
for name in ("get_max_pwr_mode config_pwr_mode device_params_init post_device_init "
             "device_init probe_hba process_probe_result async_scan "
             "host_reset_and_restore reset_and_restore").split():
    parts.append(function(core, "ufshcd_" + name))
start = core.index("err = ufshcd_add_scsi_host(hba);" if fixed else
                   "/* Hold auto suspend until async scan completes */")
if queue:
    start = core.index("ufshcd_hold(hba);", core.index("int ufshcd_init("))
end = core.index("EXPORT_SYMBOL_GPL(ufshcd_init)", start)
decl = "bool mcq_configured = false;" if review else ""
parts.append("static int cold(struct ufs_hba *hba) { int err = 0, irq = -1; " +
             decl + "\n" + core[start:end])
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
