#!/bin/sh
# SPDX-License-Identifier: MIT
# Run every offline gate for the D1 Composer frame/TE work in one place.
# No device, no signed artifact, no network. Exit 1 if any gate fails.
#
#   ./run-offline-gates.sh            the frame/TE gates
#   ./run-offline-gates.sh --all      also every other bring-up replay suite
#   ./run-offline-gates.sh --quick    skip the sanitizer-heavy codec suite
#
# The gates are structural: they cannot prove an electrical edge, a latched
# shadow update or visible scanout, and they do not replace the attended gate.
cd -- "$(dirname -- "$0")" || exit 1
quick=; [ "$1" = --quick ] && quick=1
failed=0
log=$(mktemp) || exit 1
trap 'rm -f "$log"' EXIT

gate() {
    name=$1; shift
    printf '== %s\n' "$name"
    if "$@" >"$log" 2>&1; then
        if [ -s "$log" ]; then tail -1 "$log" | sed 's/^/   /'; else echo "   clean"; fi
    else
        printf '   FAIL\n'; sed 's/^/   /' "$log" | tail -20
        failed=1
    fi
}

if command -v shellcheck >/dev/null 2>&1; then
    gate 'shell syntax'        shellcheck -s sh stock-composer-frame.sh
fi
gate "mainline display paths" python3 test-dc9x00-paths.py
gate "TE freshness histories" python3 test-dc9x00-te-freshness.py
gate "fetch retirement histories" python3 test-dc9x00-retirement.py
gate 'initramfs delta check'   python3 check-initramfs-delta.py --self-test
gate 'v101 build validation' python3 test-v101-build.py
gate 'probe mutations'        python3 check-frame-sites.py --self-test
gate 'probe tables'            python3 check-frame-sites.py
gate 'probe registration'      python3 test-stock-composer-sites.py
gate 'transcript decision'     python3 check-te-decision.py --self-test
gate 'trial record shape'      python3 check-trials-record.py
gate 'decision end-to-end'     python3 test-stock-composer-decision.py
[ -n "$quick" ] || gate 'payload codec' python3 test-stock-composer-te-codec.py
gate 'exec trace replay'       python3 test-stock-composer-exec-trace.py
gate 'stock suspend replay' python3 test-stock-suspend.py
gate 'reset and DSI replay' python3 test-stock-stop.py
gate 'DSI lane replay' python3 test-stock-lanes.py
gate 'reset power replay' python3 test-stock-reset-power.py
gate 'DSI0 ON collector' python3 test-stock-on-trace.py
gate 'DSI0 ON paths' python3 test-stock-on-paths.py
gate 'supplier topology' python3 test-stock-topology.py
gate 'supplier identity' python3 test-stock-supplier.py
gate 'supplier collector' python3 test-stock-supplier-trace.py
gate 'raw clock rendering' python3 test-stock-clock.py
gate 'supplier entry stacks' python3 test-stock-entry-trace.py
gate 'supplier execution' python3 test-stock-resumes.py
gate 'backend put collector' python3 test-stock-put-trace.py
gate 'backend put decoder' python3 test-stock-puts.py
gate 'release timing comparison' python3 test-stock-release-window.py
gate 'vblank cancellation replay' python3 test-vblank-cancellation.py
gate 'active parent replay' python3 test-stock-active-parent.py
gate 'worker interference replay' python3 test-stock-worker-conflict.py
gate 'worker conflict detail' python3 test-stock-wc-trace.py
gate 'parent suspend overlap' python3 test-stock-parent-suspend.py
gate 'suspend overlap ownership' python3 test-stock-suspend-overlap.py
gate 'overlap supplier evidence' python3 test-stock-overlap-evidence.py
gate 'overlap supplier decoder' python3 test-stock-wx.py
gate 'overlap supplier collector' python3 test-stock-wx-trace.py
gate 'overlap raw clock' python3 test-stock-wx-clock.py
gate 'overlap paired copies' python3 test-stock-wx-copies.py
gate 'multiple foreign PM records' python3 test-stock-wx-foreign.py
gate 'conflicting PM detail' python3 test-stock-wf-trace.py
gate 'conflicting PM decoder' python3 test-stock-wf.py
gate 'parent status timeline' python3 test-stock-parent-window.py
gate 'parent status collector' python3 test-stock-wm-trace.py
gate 'worker sweep comparison' python3 test-stock-ws-trace.py
gate "runtime PM rejection decoder" python3 test-stock-rm.py
gate "runtime PM rejection replay" python3 test-stock-rm-trace.py
gate 'worker resume decoder' python3 test-stock-worker.py
gate 'worker resume replay' python3 test-stock-worker-trace.py
gate 'vblank ownership collector' python3 test-stock-vblank-trace.py
gate 'vblank ownership decoder' python3 test-stock-vblank.py
gate 'release caller collector' python3 test-stock-caller-trace.py
gate 'release caller decoder' python3 test-stock-callers.py
gate 'zero-task observations' python3 test-stock-zero-trace.py
gate 'zero-task decoder' python3 test-stock-zero.py
gate 'PM outcome replay' python3 test-stock-pm-outcome-trace.py
gate 'PM outcome decoder' python3 test-stock-pm-outcome.py
gate 'zero-task release ambiguity' python3 test-stock-zero-release.py
gate 'get attribution' python3 test-stock-gets.py
gate 'get collector' python3 test-stock-gets-trace.py
gate 'platform vote replay' python3 test-stock-votes.py
gate 'frame replay'            python3 test-stock-composer-frame.py
gate 'v103 saved replay'       python3 test-v103-saved.py
gate 'retention and relay'     python3 test-stock-composer-retain.py
gate 'relay budget'            python3 test-stock-composer-budget.py

if [ "$1" = --all ]; then
    for extra in test-dc9x00-latch.py test-dc9x00-overflow.py test-dc9x00-v95.py \
                 test-dc9x00-v98.py test-stock-nv-reader.py test-stock-nv-transport.py test-stock-return.py \
                 test-stock-ufs-shutdown.py test-stock-ufs-startup.py; do
        gate "$extra" python3 "$extra"
    done
    gate 'ufs uic timing' sh test-stock-ufs-uic-timing.sh
    gate 'ufs nop'        sh test-stock-ufs-nop.sh
    gate 'gates are live'  sh test-gates-are-live.sh
fi

if [ "$failed" = 0 ]; then
    echo "all executed offline gates passed"
else
    echo "offline gates FAILED"
fi
exit "$failed"
