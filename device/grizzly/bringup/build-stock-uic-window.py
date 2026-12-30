#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Extend only the pinned seven-probe D1 Composer helper, before UFS loads."""

import hashlib
import sys
from pathlib import Path

BASE = "c416d117dfb0bb39fec6ffa01d70889e4bd35018e3ce5de42ec8d189c3779e3e"
EXTRA = r"""
    # Wait-side register and command-RAM samples, reused from irq-timing-v5.
    # PA_PWRMODE has a different wait. Never apply these offsets to it.
    wait_cmd='cmd=+0(%x19):u32 arg1=+4(%x19):x32'
    stock_ufs_uic_add uic_resumed "ufshcd_wait_for_uic_cmd+0x38 $wait_cmd left=%x0:u64" "$wait_filter" &&
    stock_ufs_uic_add uic_expired "ufshcd_wait_for_uic_cmd+0x80 $wait_cmd" "$wait_filter" &&
    stock_ufs_uic_add uic_clear "ufshcd_wait_for_uic_cmd+0x50 $wait_cmd ret=%x21:s32" "$wait_filter" &&
    stock_ufs_uic_add uic_cleared "ufshcd_wait_for_uic_cmd+0x54 $wait_cmd ret=%x21:s32" "$wait_filter" &&
    stock_ufs_uic_add uic_signal "ufshcd_intr+0x194 $command" "$wait_filter" &&
    stock_ufs_uic_add uic_signalled "ufshcd_intr+0x19c $command pending=%x22:x32" "($wait_filter) && (pending & 0x400)" &&
    stock_ufs_uic_add uic_absent 'ufshcd_intr+0x1c8 pending=%x22:x32' 'pending & 0x400' ||
        return 1
"""


def build(data):
    if hashlib.sha256(data).hexdigest() != BASE:
        raise ValueError("unexpected UIC helper")
    s = data.decode()
    marker = "    # At +0x184"
    s = s.replace(marker, EXTRA + marker)
    s = s.replace(
        "lane_filter='cmd == 2 && arg1 == 0x15600000'",
        "lane_filter='cmd == 2 && (arg1 == 0x15600000 || arg1 == 0x15800000)'",
    )
    s = s.replace("power_irq)", "power_irq|resumed|expired|clear|cleared|signal|signalled|absent)")
    s = s.replace(
        "found++; missed += $3",
        "if (seen[$1]++ || NF != 3 || $2 !~ /^[0-9]+$/ || $3 !~ /^[0-9]+$/) exit 1\n            found++; missed += $3",
    )
    s = s.replace("profile probes=7 missed=0", "profile probes=14 missed=0")
    s = s.replace(
        "fields[2] == fields[3] &&", 'fields[2] == fields[3] && $3 == ("matches=" fields[2]) &&'
    )
    return s.encode()


if __name__ == "__main__":
    sys.stdout.buffer.write(build(Path(sys.argv[1]).read_bytes()))
