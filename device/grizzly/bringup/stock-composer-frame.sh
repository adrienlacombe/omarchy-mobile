# SPDX-License-Identifier: MIT
# shellcheck shell=sh
# shellcheck disable=SC2016,SC2154
# Prepend to stock-composer-exec-trace.sh only for the v79 collector.
stock_frame_cleanup() (
    ring=$composer_tracefs/instances/grizzly_frame
    [ "${frame_owned:-}" = yes ] || return 0
    printf '0\n' > "$ring/tracing_on" || :
    printf '0\n' > "$ring/events/enable" || :
    "$bb" rmdir "$ring" || :
    for site in mode submit returned; do
        printf '%s\n' "-:grizzly_frame/$site" >> "$composer_tracefs/uprobe_events" || :
    done
    for site in grc_pending grc_mode; do
        printf '%s\n' "-:grizzly_frame/$site" >> "$composer_tracefs/kprobe_events" || :
    done
)

stock_frame_arm() {
    # Binder arm already verified the D1 HAL hash and defined the client probes.
    "$bb" awk '
        $3 == "dc_hw_get_be_interrupt" && $4 == "[vs_drm]" { pending++ }
        NF == 3 && $3 == "drm_atomic_set_mode_prop_for_crtc" { mode++ }
        END { exit !(pending == 1 && mode == 1) }
    ' /proc/kallsyms || return 1
    # Linux can assign a different IRQ number in the restricted boot. The BE
    # has many leaves; output-0 frame-start is inner SGIA input 4 at f46e020.
    composer_display_irq=$("$bb" awk '
        $1 ~ /^[0-9]+:$/ && $NF == "f600000.dc9x00:dpu_be@80000" {
            for (i=2; i+3<NF; i++) {
                if ($i == "GIA" && $(i+1) == "4" && $(i+2) == "Level" &&
                    $(i+3) == "-dpu_multicast_aggr_1@f46e020") {
                    sub(/:$/, "", $1); irq=$1; count++; break
                }
            }
        }
        END { if (count != 1) exit 1; print irq }
    ' /proc/interrupts) || {
        stock_inventory_log 'No unique stock output-0 IRQ for frame trace'
        return 1
    }
    [ ! -e "$composer_tracefs/events/grizzly_frame" ] &&
        "$bb" mkdir "$composer_tracefs/instances/grizzly_frame" || return 1
    frame_owned=yes
    stock_frame_enable
}

stock_frame_enable() (
    ring=$composer_tracefs/instances/grizzly_frame
    hal=/grizzly-composer-root/vendor/bin/hw/android.hardware.composer.drm-hwc3-service
    printf '0\n' > "$ring/tracing_on" &&
        printf 'mono\n' > "$ring/trace_clock" &&
        printf '1\n' > "$ring/options/record-tgid" &&
        printf '0\n' > "$ring/options/overwrite" &&
        printf '4096\n' > "$ring/buffer_size_kb" || return 1
    # Copy the existing ISR result and only the presence of a kernel mode blob.
    printf '%s\n' 'p:grizzly_frame/grc_pending vs_drm:dc_hw_get_be_interrupt+0x98 value=%x0:x32' >> "$composer_tracefs/kprobe_events" &&
        printf '%s\n' 'p:grizzly_frame/grc_mode drm_atomic_set_mode_prop_for_crtc blob=%x1:x64' >> "$composer_tracefs/kprobe_events" &&
        printf 'blob != 0\n' > "$ring/events/grizzly_frame/grc_mode/filter" &&
        printf 'p:grizzly_frame/mode %s:0xa4af8 id=%%x2:u32\n' "$hal" >> "$composer_tracefs/uprobe_events" &&
        printf 'p:grizzly_frame/submit %s:0xa529c flags=%%x2:x32\n' "$hal" >> "$composer_tracefs/uprobe_events" &&
        printf 'p:grizzly_frame/returned %s:0xa52a0 rc=%%x0:s32\n' "$hal" >> "$composer_tracefs/uprobe_events" || return 1
    for site in irq_handler_entry irq_handler_exit; do
        printf 'irq == %s\n' "$composer_display_irq" > "$ring/events/irq/$site/filter" &&
            printf '1\n' > "$ring/events/irq/$site/enable" || return 1
    done
    for site in dma_fence_init dma_fence_signaled; do
        printf '%s\n' 'driver == "vs-drm"' > "$ring/events/dma_fence/$site/filter" &&
            printf '1\n' > "$ring/events/dma_fence/$site/enable" || return 1
    done
    for site in hal_init client_create client_error_a client_error_b client_ok; do
        printf '1\n' > "$ring/events/grizzly_binder/$site/enable" || return 1
    done
    printf '1\n' > "$ring/events/grizzly_frame/enable" &&
        printf '1\n' > "$ring/tracing_on"
)
