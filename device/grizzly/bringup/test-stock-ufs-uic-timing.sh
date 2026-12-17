#!/bin/sh
# SPDX-License-Identifier: MIT
# Exercise the exporter with synthetic tracefs files only.
set -eu
bb=${BUSYBOX:-busybox}
# shellcheck source=stock-ufs-uic-trace.sh
. "$(dirname "$0")/stock-ufs-uic-trace.sh"
dir=$(mktemp -d)
trap 'rm -rf "$dir"' EXIT
ufs_trace_mount=$dir
ufs_trace_instance=$dir
ufs_trace_bb=$bb
ufs_irq_timing=yes
ufs_uic_probes=$(awk '$1 == "stock_ufs_uic_add" {print $2}' "$(dirname "$0")/stock-ufs-uic-trace.sh")
for name in $ufs_uic_probes; do
    echo "$name 1 0"
done > "$dir/kprobe_profile"
stock_inventory_log() { echo "$*"; }
lane='cmd=2 arg1=0x15600000'
event() {
    echo "  private-task-1 [003] d.... $1: uic_$2: (private-site) $3"
}
begin_lane() {
    event 2.650614 dispatch "$lane arg2=0x0 arg3=0x2"
    event 2.650623 sent "$lane arg2=0x0 arg3=0x2"
}
finish_lane() {
    if [ "$2" = -110 ]; then event "$1" expired "$lane"; fi
    for point in wait_lock clear cleared read_result; do
        event "$1" "$point" "$lane ret=$2"
    done
}
handler() {
    event "$1" enter 'irq=99'
    event "$1" before_is 'budget=32'
    event "$2" first_is 'status=0x400'
    command=$lane
    if [ "$3" = absent ]; then command='cmd=0 arg1=0x0'; fi
    event "$2" irq "status=0x400 enable=0x470 $command"
    event "$2" before_ack 'status=0x400 pending=0x400'
    for point in after_ack lock locked "$3"; do
        event "$2" "$point" 'pending=0x400'
    done
    if [ "$3" = present ]; then
        event "$2" reply "$lane arg2=0x0 arg3=0x0"
        event "$2" exit 'handled=1'
    else
        event "$2" exit 'handled=0'
    fi
}
replay() {
    count=$(wc -l < "$dir/rows")
    printf '# entries-in-buffer/entries-written: %d/%d\n' "$count" "$count" > "$dir/trace"
    cat "$dir/rows" >> "$dir/trace"
    stock_ufs_uic_trace_dump > "$dir/result"
}
reject() {
    if replay; then echo 'accepted incomplete capture' >&2; exit 1; fi
}
{
    begin_lane
    handler 2.650630 2.650640 present
    finish_lane 2.650660 0
} > "$dir/rows"
replay
grep -q 'cpu=003 uic_present' "$dir/result"
grep -q 'complete=1' "$dir/result"
if grep -q private "$dir/result"; then exit 1; fi
{
    begin_lane
    finish_lane 3.164027 -110
    handler 3.579460 3.579474 absent
} > "$dir/rows"
replay
grep -q '3.579460 cpu=003 uic_enter' "$dir/result"
grep -q 'uic_absent pending=0x400' "$dir/result"
{
    begin_lane
    event 2.650630 enter 'irq=99'
    event 2.650631 before_is 'budget=32'
    finish_lane 3.164027 -110
    handler 2.650630 3.579474 absent | tail -n +3
} > "$dir/rows"
replay
grep -q '2.650630 cpu=003 uic_enter' "$dir/result"
grep -q '3.579474 cpu=003 uic_first_is' "$dir/result"
echo 'CPU:3 [LOST EVENTS]' >> "$dir/rows"
reject
begin_lane > "$dir/rows"
reject
finish_lane 3.164027 -110 >> "$dir/rows"
echo 'unparsed' >> "$dir/rows"
reject
{
    begin_lane
    i=0
    while [ "$i" -lt 14 ]; do
        handler 2.650630 2.650640 present
        i=$((i+1))
    done
    finish_lane 2.650660 0
} > "$dir/rows"
reject
grep -q 'complete=0' "$dir/result"
{ begin_lane; handler 2.650630 2.650640 present; finish_lane 2.650660 0; } > "$dir/rows"
sed '1s/ 0$/ 1/' "$dir/kprobe_profile" > "$dir/missed"
mv "$dir/missed" "$dir/kprobe_profile"
reject
echo 'UIC timing replay and loss checks passed'
