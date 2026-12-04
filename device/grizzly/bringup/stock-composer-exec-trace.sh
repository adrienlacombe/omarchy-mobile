# SPDX-License-Identifier: MIT
# shellcheck shell=sh
# Sourced by stock-inventory-init only for the guarded stock D1 Composer run.
# Record init exec attempts and ELF interpreter opens, not display MMIO or IRQs.
# shellcheck disable=SC2016,SC2154

stock_composer_trace_cleanup() {
    if [ -d "$composer_instance" ]; then
        printf '0\n' > "$composer_instance/tracing_on" || :
        "$bb" rmdir "$composer_instance" || :
    fi
    for probe in enter exit main_enter main_exit creds_file creds_mount creds_result selinux_result parent_context sid_context sidtab_context setns_enter ns_switch_seen ns_switch setns_result parent_transition kernel_transition transition_result nnp_result avc_args avc_result check_result file_creds_result interpreter_enter interpreter_exit; do
        printf '%s\n' "-:grizzly_exec/$probe" >> "$composer_tracefs/kprobe_events" || :
    done
    "$bb" umount "$composer_tracefs"
}

stock_composer_trace_arm() {
    composer_tracefs=/grizzly-composer/tracefs
    composer_instance=$composer_tracefs/instances/grizzly_composer
    [ "$("$bb" uname -r)" = 6.12.81-android16-6-gf5369e7496cb-ab16467452-4k ] ||
        return 1
    "$bb" awk '$3 == "do_execveat_common" { exec++ }
               $3 == "alloc_bprm" { main++ }
               $3 == "open_exec" { interpreter++ }
               $3 == "security_bprm_creds_for_exec" { creds++ }
               $3 == "selinux_bprm_creds_for_exec" { selinux++ }
               $3 == "security_context_str_to_sid" { parent_context++ }
               $3 == "security_context_to_sid_core" { sid_context++ }
               $3 == "sidtab_context_to_sid" { sidtab_context++ }
               $3 == "__arm64_sys_setns" { setns++ }
               $3 == "switch_task_namespaces" { ns_switch++ }
               $3 == "security_transition_sid_user" { parent_transition++ }
               $3 == "security_transition_sid" { transition++ }
               $3 == "check_nnp_nosuid" { nnp++ }
               $3 == "avc_has_perm" { avc++ }
               $3 == "security_bprm_check" { check++ }
               $3 == "security_bprm_creds_from_file" { file_creds++ }
               END { exit (exec != 1 || main != 1 || interpreter != 1 ||
                            creds != 1 || selinux != 1 || parent_context != 1 || sid_context != 1 || sidtab_context != 1 || setns != 1 || ns_switch != 1 ||
                            parent_transition != 1 || transition != 1 ||
                            nnp != 1 || avc != 1 || check != 1 || file_creds != 1) }' /proc/kallsyms || return 1
    "$bb" mkdir -m 0700 "$composer_tracefs" &&
        "$bb" mount -t tracefs -o nosuid,nodev,noexec tracefs "$composer_tracefs" || return 1
    if [ -e "$composer_instance" ] || [ -e "$composer_tracefs/events/grizzly_exec" ]; then
        "$bb" umount "$composer_tracefs"
        return 1
    fi
    if ! { "$bb" mkdir "$composer_instance" &&
           printf '0\n' > "$composer_instance/tracing_on" &&
           printf 'mono\n' > "$composer_instance/trace_clock" &&
           printf '0\n' > "$composer_instance/options/overwrite" &&
           printf '8192\n' > "$composer_instance/buffer_size_kb" &&
           printf '%s\n' 'p:grizzly_exec/enter do_execveat_common filename=+0(+0(%x1)):string' >> "$composer_tracefs/kprobe_events" &&
           printf '%s\n' 'r32:grizzly_exec/exit do_execveat_common result=$retval:s32' >> "$composer_tracefs/kprobe_events" &&
           printf '%s\n' 'p:grizzly_exec/main_enter alloc_bprm filename=+0(+0(%x1)):string' >> "$composer_tracefs/kprobe_events" &&
           printf '%s\n' 'r32:grizzly_exec/main_exit alloc_bprm result=$retval:s64' >> "$composer_tracefs/kprobe_events" &&
           # Offsets come from the exact D1 factory Image BTF: binprm.file=64,
           # file.{f_inode,f_path}=40,64, inode.{i_sb,i_ino,i_size}=40,64,80,
           # super_block.{s_dev,s_magic}=16,96, task.nsproxy=2384,
           # nsproxy.mnt_ns=24, ns_common.inum=16. The vfsmount is embedded
           # at mount.mnt=32; mount.{mnt_ns,mnt_id}=272,332, so offsets
           # from file.f_path.mnt are 240 and 300. Keep the optional mount
           # fetch separate from the verified inode fetch. This D1 kernel
           # rejects $current in dynamic fetches.
           printf '%s\n' 'p:grizzly_exec/creds_file security_bprm_creds_for_exec dev=+16(+40(+40(+64(%x0)))):x32 ino=+64(+40(+64(%x0))):u64 magic=+96(+40(+40(+64(%x0)))):x64 size=+80(+40(+64(%x0))):u64' >> "$composer_tracefs/kprobe_events" &&
           printf '%s\n' 'p:grizzly_exec/creds_mount security_bprm_creds_for_exec id=+300(+64(+64(%x0))):u32 ns=+16(+240(+64(+64(%x0)))):u32' >> "$composer_tracefs/kprobe_events" &&
           printf '%s\n' 'r32:grizzly_exec/creds_result security_bprm_creds_for_exec result=$retval:s32' >> "$composer_tracefs/kprobe_events" &&
           printf '%s\n' 'r32:grizzly_exec/selinux_result selinux_bprm_creds_for_exec result=$retval:s32' >> "$composer_tracefs/kprobe_events" &&
           printf '%s\n' 'p:grizzly_exec/parent_context security_context_str_to_sid context=+0(%x0):string' >> "$composer_tracefs/kprobe_events" &&
           printf '%s\n' 'r32:grizzly_exec/sid_context security_context_to_sid_core context=+0($arg1):string sid=+0($arg3):u32 result=$retval:s32' >> "$composer_tracefs/kprobe_events" &&
           printf '%s\n' 'r32:grizzly_exec/sidtab_context sidtab_context_to_sid user=+0($arg2):u32 role=+4($arg2):u32 type=+8($arg2):u32 len=+12($arg2):u32 sid=+0($arg3):u32 result=$retval:s32' >> "$composer_tracefs/kprobe_events" &&
           printf '%s\n' 'p:grizzly_exec/setns_enter __arm64_sys_setns fd=+0($arg1):u32 nstype=+8($arg1):u32' >> "$composer_tracefs/kprobe_events" &&
           printf '%s\n' 'p:grizzly_exec/ns_switch_seen switch_task_namespaces' >> "$composer_tracefs/kprobe_events" &&
           printf '%s\n' 'p:grizzly_exec/ns_switch switch_task_namespaces before=+16(+24(+2384(%x0))):u32 after=+16(+24(%x1)):u32' >> "$composer_tracefs/kprobe_events" &&
           printf '%s\n' 'r32:grizzly_exec/setns_result __arm64_sys_setns result=$retval:s32' >> "$composer_tracefs/kprobe_events" &&
           printf '%s\n' 'p:grizzly_exec/parent_transition security_transition_sid_user ssid=%x0:x32 tsid=%x1:x32 tclass=%x2:x16' >> "$composer_tracefs/kprobe_events" &&
           printf '%s\n' 'p:grizzly_exec/kernel_transition security_transition_sid ssid=%x0:x32 tsid=%x1:x32 tclass=%x2:x16' >> "$composer_tracefs/kprobe_events" &&
           printf '%s\n' 'r32:grizzly_exec/transition_result security_transition_sid result=$retval:s32' >> "$composer_tracefs/kprobe_events" &&
           printf '%s\n' 'r32:grizzly_exec/nnp_result check_nnp_nosuid result=$retval:s32' >> "$composer_tracefs/kprobe_events" &&
           printf '%s\n' 'p:grizzly_exec/avc_args avc_has_perm ssid=%x0:x32 tsid=%x1:x32 tclass=%x2:x16 requested=%x3:x32' >> "$composer_tracefs/kprobe_events" &&
           printf '%s\n' 'r32:grizzly_exec/avc_result avc_has_perm result=$retval:s32' >> "$composer_tracefs/kprobe_events" &&
           printf '%s\n' 'r32:grizzly_exec/check_result security_bprm_check result=$retval:s32' >> "$composer_tracefs/kprobe_events" &&
           printf '%s\n' 'r32:grizzly_exec/file_creds_result security_bprm_creds_from_file result=$retval:s32' >> "$composer_tracefs/kprobe_events" &&
           printf '%s\n' 'p:grizzly_exec/interpreter_enter open_exec filename=+0(%x0):string' >> "$composer_tracefs/kprobe_events" &&
           printf '%s\n' 'r32:grizzly_exec/interpreter_exit open_exec result=$retval:s64' >> "$composer_tracefs/kprobe_events" &&
           printf '1\n' > "$composer_instance/events/grizzly_exec/enter/enable" &&
           printf '1\n' > "$composer_instance/events/grizzly_exec/exit/enable" &&
           printf '1\n' > "$composer_instance/events/grizzly_exec/main_enter/enable" &&
           printf '1\n' > "$composer_instance/events/grizzly_exec/main_exit/enable" &&
           printf '1\n' > "$composer_instance/events/grizzly_exec/creds_file/enable" &&
           printf '1\n' > "$composer_instance/events/grizzly_exec/creds_mount/enable" &&
           printf '1\n' > "$composer_instance/events/grizzly_exec/creds_result/enable" &&
           printf '1\n' > "$composer_instance/events/grizzly_exec/selinux_result/enable" &&
           printf '%s\n' 'common_pid == 1' > "$composer_instance/events/grizzly_exec/parent_context/filter" &&
           printf '1\n' > "$composer_instance/events/grizzly_exec/parent_context/enable" &&
           printf '%s\n' 'sid == 29 && result == 0' > "$composer_instance/events/grizzly_exec/sid_context/filter" &&
           printf '1\n' > "$composer_instance/events/grizzly_exec/sid_context/enable" &&
           printf '%s\n' 'result == 0 && (sid == 29 || sid == 618)' > "$composer_instance/events/grizzly_exec/sidtab_context/filter" &&
           printf '1\n' > "$composer_instance/events/grizzly_exec/sidtab_context/enable" &&
           printf '1\n' > "$composer_instance/events/grizzly_exec/setns_enter/enable" &&
           printf '1\n' > "$composer_instance/events/grizzly_exec/ns_switch_seen/enable" &&
           printf '1\n' > "$composer_instance/events/grizzly_exec/ns_switch/enable" &&
           printf '1\n' > "$composer_instance/events/grizzly_exec/setns_result/enable" &&
           printf '1\n' > "$composer_instance/events/grizzly_exec/parent_transition/enable" &&
           printf '1\n' > "$composer_instance/events/grizzly_exec/kernel_transition/enable" &&
           printf '1\n' > "$composer_instance/events/grizzly_exec/transition_result/enable" &&
           printf '1\n' > "$composer_instance/events/grizzly_exec/nnp_result/enable" &&
           printf '1\n' > "$composer_instance/events/grizzly_exec/avc_args/enable" &&
           printf '1\n' > "$composer_instance/events/grizzly_exec/avc_result/enable" &&
           printf '1\n' > "$composer_instance/events/grizzly_exec/check_result/enable" &&
           printf '1\n' > "$composer_instance/events/grizzly_exec/file_creds_result/enable" &&
           printf '1\n' > "$composer_instance/events/grizzly_exec/interpreter_enter/enable" &&
           printf '1\n' > "$composer_instance/events/grizzly_exec/interpreter_exit/enable" &&
           printf '1\n' > "$composer_instance/tracing_on"; }; then
        stock_composer_trace_cleanup
        return 1
    fi
    stock_inventory_log 'Composer init exec, child inode size and file mount, namespace switch entry, PID1 context inputs, SID29/SID618 sidtab IDs, setns arguments/returns, SELinux transition arguments, AVC arguments and interpreter-open trace armed before stock init'
}

stock_composer_trace_start() {
    composer_trace_arm_deadline=41
    composer_trace_export_deadline=42
    if [ -f /grizzly-inventory/ram-composer-late-usb ] &&
       [ ! -L /grizzly-inventory/ram-composer-late-usb ]; then
        composer_trace_arm_deadline=113
        composer_trace_export_deadline=114
    fi
    stock_composer_check_time "$composer_trace_arm_deadline" &&
        /grizzly-composer/trace-collector start || return 1
    stock_inventory_log "Composer init exec trace collector armed for ${composer_trace_export_deadline}-second export"
}
