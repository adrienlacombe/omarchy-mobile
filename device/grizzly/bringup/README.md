<!-- SPDX-License-Identifier: MIT -->
# Grizzly D1 bring-up fixtures

The [milestone plan](../BRINGUP-M1.md) describes the storage and attended
boot gates. The current experiment uses D1 B0 and a link-only UFS diagnostic.
The prebuilt v29 package has SHA-256
`c30bee4abf52c796eb833841ad215b365a3525789b125589f812862e5e555ed2`.

- The [v29 kernel source commit](https://github.com/adrienlacombe/linux-omarchy-mobile/commit/401ec7a0581a508ec414b5cdb5328b2d93f5a2ac)
  records the source used for the v29 fixture.
- `v29-rescue-init` is the first-stage wrapper used for the live DT and
  90-second warm restart markers. It hands off to the shared initramfs.
  The v29 archive uses RAM rescue with the write allowlist omitted.
- The four `.dtso` files are the watchdog, ramoops, USB and UFS diagnostic
  overlays. `grizzly-fixture.dts` and `d1-packaging.conf` record the
  B0 image layout. The packaging configuration is stored here as a
  historical input. The active descriptor for first-storage rescue is a
  separate review item.
- `check-handoff.py` validates the five-image handoff layout.
  `check-slot-b.py` validates saved Fastboot variables, image sizes and
  hashes, and an optional full `vendor_boot_b` readback. The standalone
  `stage-slot-b.sh` stages the five Grizzly images while A remains active.
- Building another package requires a local AVB signing key. The signing
  key and per-device calibration and capture data stay private.

## Kernel provenance

The v14–v29 sources are published on the
[grizzly-ufs-bringup-v29 branch](https://github.com/adrienlacombe/linux-omarchy-mobile/tree/grizzly-ufs-bringup-v29).
The v21 row records the original build commit. The v22–v29 commits were reconstructed from the saved
incremental build inputs and have the exact recorded source trees.
The v17–v20 bundles reused the v16 kernel byte for byte.

| Trial | Kernel release | Source commit |
| --- | --- | --- |
| v16 | `7.3.0-rc6-omamobile-push1` | `060ea533afee5e0d2d294781d71c9c71ca4c209d` |
| v17 | `7.3.0-rc6-omamobile-push1` | `060ea533afee5e0d2d294781d71c9c71ca4c209d` |
| v18 | `7.3.0-rc6-omamobile-push1` | `060ea533afee5e0d2d294781d71c9c71ca4c209d` |
| v19 | `7.3.0-rc6-omamobile-push1` | `060ea533afee5e0d2d294781d71c9c71ca4c209d` |
| v20 | `7.3.0-rc6-omamobile-push1` | `060ea533afee5e0d2d294781d71c9c71ca4c209d` |
| v21 | `7.3.0-rc6-omamobile-grizzly-uic` | `636ab3520b59c3a46c9c665ec8dca69b166a54f6` |
| v22 | `7.3.0-rc6-omamobile-grizzly-uic-v22` | `3116d3d595d6db7c005bebcf3208eadbf96c2b01` |
| v23 | `7.3.0-rc6-omamobile-grizzly-uic-v23` | `8cf8b2c0e59610d9a094671cacd2d77332ab948c` |
| v24 | `7.3.0-rc6-omamobile-grizzly-uic-v24` | `18f8e88446b1887abd9d9b90ee1376ad6b3a9212` |
| v25 | `7.3.0-rc6-omamobile-grizzly-uic-v25` | `a1a624dc7369afc9a1e797ec04ce08ff86d85fbd` |
| v26 | `7.3.0-rc6-omamobile-grizzly-uic-v26` | `8d06ebd99ceeb6262e9bf25e36aee1ec80ae4b31` |
| v27 | `7.3.0-rc6-omamobile-grizzly-uic-v27` | `d7f14a149fa53698909573c69f40524fe0ee1156` |
| v28 | `7.3.0-rc6-omamobile-grizzly-uic-v28` | `66718fcd0432e029d2f57070adcfebfa02ccb3e0` |
| v29 | `7.3.0-rc6-omamobile-grizzly-uic-v29` | `401ec7a0581a508ec414b5cdb5328b2d93f5a2ac` |

The [v39 diagnostic branch](https://github.com/adrienlacombe/linux-omarchy-mobile/tree/grizzly-ufs-bringup-v39)
contains the v30–v39 source history. Commit
`8ba5fdb292d5229c01d6b4948b21306721e5360f` records the
initial-vote patch used to build v39 on top of the v38 source.
The [v39 trial](../TRIALS-M1-HARDWARE.md#v39-slot-b-result) records the
original build provenance and hardware results.
The same branch carries the
[read-only bRefClkFreq guard](https://github.com/adrienlacombe/linux-omarchy-mobile/commit/af719fb07680986d5e2ad0a3f798f0c55f7306fe)
for future full-device initialization.

The [v40 diagnostic branch](https://github.com/adrienlacombe/linux-omarchy-mobile/tree/grizzly-ufs-bringup-v40)
adds the provider-only idle prep experiment at
`341a5e41a7836e346ba6bdabfed818ac1dd938de`. See the
[v40 runbook](../TRIALS-M1-HARDWARE.md#mainline-v40-idle-prep-diagnostic)
for its vote ownership and PSM1 gates.

The [v41 diagnostic branch](https://github.com/adrienlacombe/linux-omarchy-mobile/tree/grizzly-ufs-bringup-v41)
adds genpd idle-release logging at `e040f855e9ca3eb513734e5bad5c176497446ec6`.
See the [v41 runbook](../TRIALS-M1-HARDWARE.md#mainline-v41-genpd-idle-release-trace)
for the stock D1 comparison and expected gate records.

The [v42 diagnostic branch](https://github.com/adrienlacombe/linux-omarchy-mobile/tree/grizzly-ufs-bringup-v42)
adds the prep-only latch opt-out at `0d5e4078f0a7d2f6be666948820ea04b96e7cd96`.
See the [v42 runbook](../TRIALS-M1-HARDWARE.md#mainline-v42-guarded-prep-idle-release)
for the guarded OFF and resume sequence.

The [v43 diagnostic branch](https://github.com/adrienlacombe/linux-omarchy-mobile/tree/grizzly-ufs-bringup-v43)
adds the guarded UIC link test at `ffdbb1117dfaacbeca2b9646edff4ef513833121`.
See the [v43 runbook](../TRIALS-M1-HARDWARE.md#mainline-v43-guarded-ufs-link-diagnostic)
for the host handoff and link-only boundaries.

The earlier first-light sources are published on the
[grizzly-first-light-archive branch](https://github.com/adrienlacombe/linux-omarchy-mobile/tree/grizzly-first-light-archive).
The table distinguishes
the kernel binary source from the board DT source for the
DT-only repacks. These archived commits reproduce the recorded
trees. All rows used kernel release `7.3.0-rc6-omamobile-push1`.

| Trial family | Kernel source commit | Board DT source commit |
| --- | --- | --- |
| Initial USB-logging candidate, stopped in ABL | `a06d506d04cfc38d250f583e896ab07a90982070` | `a06d506d04cfc38d250f583e896ab07a90982070` |
| Corrected USB candidate plus timed poweroff, USB, DWC3, rail and deferred-warm variants | `a06d506d04cfc38d250f583e896ab07a90982070` | `659e3f611c1c78cc80a51f22ed8ec80b3258c43d` |
| v13 | `7b0f8846ee93629eb60355ca1249e159ae565be2` | `659e3f611c1c78cc80a51f22ed8ec80b3258c43d` |
| v14 | `02332bce8eebeb4f098acf786061068cd83f428f` | `659e3f611c1c78cc80a51f22ed8ec80b3258c43d` |
| v15 | `d59854d29c5cb03305ff8a08e49fd29f3582cfe2` | `659e3f611c1c78cc80a51f22ed8ec80b3258c43d` |

Hardware provenance for the older offline v1–v10 experiments remains unverified.

## Offline gates

`./run-offline-gates.sh` runs the frame/TE structural gates with no device:
probe-table audit and writer rendering, payload codec round-trips, transcript
decision, trial-record shape, initramfs delta and the frame/exec replays
(`--all` adds every other replay suite, `--quick` skips the sanitizer suite).
They prove wiring, counts and decode invariants only — not an electrical edge,
a latched shadow update or visible scanout — so the attended trial and its
fresh verified nine-partition backup remain the real gate.

### Offline v104 comparison

From bringup, create a fresh private output directory and build with
a unique trial tag. Keep the test signing material outside the tree.

```sh
mkdir -m 700 "$out" &&
tag=$(openssl rand -hex 16) &&
cat stock-composer-frame.sh stock-composer-exec-trace.sh > "$out/stock-composer-trace.sh" &&
zig cc -target aarch64-linux-musl -static -Os -s -Wall -Wextra -Werror \
  "-DRETAIN_TRIAL=\"$tag\"" -DFRAME_CAPTURE -DVND_MANAGER_GATE \
  stock-composer-retain.c stock-composer-frame.c stock-composer-exec-trace.c \
  -o "$out/trace-collector"
```

After private packaging, run `sh run-offline-gates.sh` and
`python3 check-v101-build.py --v104 V103_DIR V104_DIR`. The latter
requires changes to **both** the collector and the packed trace script
within 46 entries. Only init_boot may differ among the five images.
Verify the actual signed contents and layout separately. The default
v101 comparison still rejects a changed script.

The site check pins the normalized D1 declarations including names,
order, offsets and fetch registers. Use `python3 check-frame-sites.py --list`
to inspect them. Before repinning, verify each changed symbol against
the matching private module or kernel. Probe offsets are relative to
the symbol start. Probes run before the indicated instruction. For
`panel-gs-pkcgda.ko`, account for the four-byte section offset of
`pkcgda_enable`. ph_wait and ph_cmd mark calls, not argument setup.
In `gs-panel.ko`, ph_write_ms samples the delay before dispatch and
ph_write_ret samples the low return word at the next instruction.
See the [runbook](../BRINGUP-M1.md#v104-runbook) for interpretation.

### Offline v101 comparison

Run `python3 check-v101-build.py V100_DIR V101_DIR` with the two private
bundle roots. Each must contain `images/SHA256SUMS`, the five images
and `inventory.cpio`. The check hashes the images and requires the only
changed image to be `init_boot.img`. The two inventories must have 46
entries including the trailer, with only the collector contents changed.
Use a trusted v100 reference. This comparison alone cannot authenticate
the images or establish that a supplied inventory is inside a signed
image. Verify AVB, packed contents and boot layout separately.

The existing v101 collector keeps the last comparison as the wait
boundary. A later output enable and clear cannot replace the first
post-wait snapshot. The host checks direct TE site names against the
producer vocabulary. For `--be-only`, missing, invalid and limited TE
summaries retain their status with a null `te_result` when the remaining
evidence passes validation. A failed reference acquisition has no wait
sample, so clipped detail alone preserves that error. Warning flags
and cross-CPU ties still take precedence. Clipped sampled waits remain
ambiguous. These diagnostics cannot establish a latched frame.

## Deferred panel wait

The [v104 reset trace](../TRIALS-M1.md#attended-v104-reset-wait-and-normal-initialization)
places the wait before normal initialization in D1 `panel-gs-pkcgda.ko`
and `gs-panel.ko`. The offline [panel helper](dc9x00-panel.h) changes
that order. No D1 hardware provider is bound. Run
`python3 test-dc9x00-paths.py` for the panel and flip simulations.

1. Serialize the modeset in sleepable context with runtime power held.
   Select the path from confirmed live panel state. An enabled panel
   delegates to the existing handoff alone. Unknown state stops here.
2. On reset, call `dc9_panel_enable` for preparation and reset, TE
   enable, sleep exit, at least 120 ms of settling and remaining init.
   Adapt the two writes to report raw D1 byte counts. A zero status
   from a normalized DSI wrapper cannot verify the transfer length.
3. After CRTC activation call `dc9_panel_first_te` outside the event
   lock. Pin a TE-backed vblank source, sample a fresh count and wait
   once for advancement. The provider must check the count when
   entering its bounded wait to cover an edge before queueing.
   Release the reference even on timeout or interruption.
4. Record `DC9_TE_MISSED` as a diagnostic only. A failed transfer,
   acquisition error or spurious wake without advance fails the path.
   The caller must unwind power and panel state before reinitializing
   the context. Neither wait outcome delivers a flip or proves latch
   identity or visible scanout. Frame-start stays masked.

### D1 DRM integration plan

Source audit against the local Omamobile kernel `228a3870510e`, under
`drivers/gpu/drm/`. This snapshot lacks a PKCGDA driver and a Grizzly
DC9x00 pipeline. The [separate IRQ scaffold](../TRIALS-M1-HARDWARE.md#offline-dc9x00-frame-start-irq-scaffold)
reserves frame-start disabled. Leave it that way. The following is a
binding proposal for a future driver, with no change to hardware access.

**Ownership and call order.** Use one panel context per powered
lifetime and a one-shot reset-ready indication for the associated
output. Bind the panel as a DSI peripheral. Keep the TE source and
wait in the display pipeline, where the active CRTC is known.

| Point | Required behavior |
| --- | --- |
| Adoption | Establish inherited state from a trusted handoff contract. Keep existing synchronization. Reject unknown state. Never infer reset from an absent callback. |
| Panel prepare | With host transfer readiness and power held, call the reset branch of `dc9_panel_enable` through wake and remaining pre-video init. Request `prepare_prev_first` if the host must reach LP-11 first. No wait here. |
| Panel enable | Require successful preparation. Complete any video-dependent display-on step here. Publish reset-ready only after success, scoped to this output and enable generation. |
| Display commit | After bridge enable and any required first plane submission, consume reset-ready once in sleepable context. Call `dc9_panel_first_te` only with a live independent TE source. Keep all required PM references through put. |
| Disable or unwind | Invalidate readiness, cancel and wake a pending waiter, drain its reference before power-off, and clear the context only after complete teardown. A failed prepare must unwind its own partial changes. |

The helper name `dc9_panel_enable` covers the reset sequence. Calling
it again in the panel enable callback would duplicate preparation.
Keep `finish` limited to pre-video work. If D1 needs a later step,
gate the wait on that step as well. A failed enable must block wait
and trigger recovery even if the helper still says `DC9_AWAKE`.

**Why these boundaries matter.**

- `drm_atomic_helper.c:1765` enables the CRTC before bridge pre-enable
  and bridge enable. An early CRTC wait could prevent panel wake.
  The RPM tail at line 2019 commits active planes after modeset enables.
  For that ordering use a driver-owned tail after plane submission,
  before releasing commit serialization. The ordinary tail at line
  1989 submits planes first. Never block a producer needed by the wait.
  Audit the tail's separate cleanup wait to avoid double waiting.
  A TE observation cannot retire buffers or replace flip completion.
- `bridge/panel.c:113–149` skips callbacks on self-refresh exit.
  `drm_panel.c:141–161,243–263` also skips prepared or enabled panels,
  holds the follower mutex during callbacks and returns no error to the
  bridge. Share explicit readiness with the pipeline. Exclude handoff,
  self-refresh exit and plane-only updates. Preserve the existing
  [v102 handoff behavior](../TRIALS-M1.md#attended-v102-panel-handoff-and-resume-with-a-rising-te-wake).
- `drm_mipi_dsi.c:1259,1377` normalizes successful transfers to zero.
  The standard tear-on helper adds a parameter. Confirm the D1 packet
  form and the host's raw byte-count contract independently before
  using a raw DCS transfer. Never fabricate a one-byte return.

**TE provider gate.** The DRM count can include reconstructed intervals
(`drm_vblank.c:334–355,1584`). Prefer a per-output sequence advanced
only by a qualified rising TE dispatch. Pin delivery, exclude stale
pending work, snapshot after wake and acquisition, then use a bounded
condition wait on sequence change or cancellation. Publish the sequence
before waking. Recheck generation on wake and return a cancellation
error on teardown. Keep the IRQ path independent of every lock held by
the waiter. If stale dispatch cannot be excluded or the source depends
on masked frame-start, leave the provider unbound. No polling or new
register reads. Avoid nesting `drm_crtc_wait_one_vblank` inside the
provider. It acquires another reference, takes another baseline and
uses a one-second timeout here (`drm_vblank.c:1310–1333`).

### Offline deferred TE integration model

[dc9x00-te-model.h](dc9x00-te-model.h) wraps one powered lifetime of
output 0. The [threaded harness](test-dc9x00-te-model.c) calls the panel
helper with a simulated host and a condition variable. Run
`python3 test-dc9x00-paths.py` or the default offline gates.

- One modeset owner publishes callback results and consumes a successful
  cold enable once, after CRTC activation and plane submission. Missing
  cold callbacks, late enable failure and unavailable TE block the wait.
  Confirmed handoff (including skipped callbacks), self-refresh exit and
  plane-only updates never add a wait.
- Stamp a qualified rising observation under the source lock after the
  baseline. Preserve that stamp through dispatch. Reject old generations,
  pending or wrong-output observations and duplicates. Refuse generation
  wrap. The first accepted dispatch increments the sequence before wake.
- Cancellation closes the window under the same lock and wakes sleepers.
  The owner rechecks cancellation at completion, including after unpin.
  Power-down waits for both owner and pin to drain. The harness forces
  cancellation after preparation, publication, claim, pin, baseline,
  queueing, wake and release. It also exercises delivery before queueing,
  delivery during sleep, competing cancellation and diagnostic timeout.

The harness uses a one-second host test deadline and simulated power.
It has no register, frame-start or flip-completion operations. The
provider must independently prove freshness at observation, exclude
stale pending hardware and retain context lifetime through IRQ drain.
A generation tag alone cannot classify an old edge first observed after
re-enable. Keep the provider unbound until those conditions are met.

### TE freshness before binding D1

**Decision.** Leave the provider unbound and frame-start masked. The
model's `fresh` argument is a provider obligation. A dispatch timestamp,
a new wait generation or a vblank count change alone cannot justify it.
Keep the [existing clear order](../TRIALS-M1.md#offline-v101-te-arming-and-pending-clears-around-start).
No extra reads, polling, IRQ changes or timeout extensions are needed
for this analysis.

**Route and lifetime.** Identify the [output-0 rising source](../TRIALS-M1.md#offline-v99-panel-wake-outside-the-frame-start-irq)
by controller and input. Rising and falling use input 9 on different
controllers. Linux IRQ numbers vary. In D1 `vs_drm.ko`, several paths
can consume common BE status. A leaf number alone cannot classify a
sample. A mixed word does not establish edge order.

In the local kernel branch at `4f70b09d5198`,
`drivers/irqchip/irq-google-malibu-sgia.c` snapshots enabled pending
inputs under its lock, then releases it before child dispatch. A parent
can hold a snapshot while the child is idle. Level sources clear at the
peripheral. The chip state callback supports masked state only. The
`kernel/irq/manage.c` synchronization path at `228a3870510e` waits for
handlers and optionally queries active state. A child drain cannot
exclude a saved parent snapshot or an uncleared peripheral bit. Use
synchronization for teardown outside locks needed by the handler.
Retain context through all producer and deferred-work drains. Never
stamp an old queued record with the generation at delivery.

**Saved evidence.** Re-decoded the compact wait field from each direct
console after matching all eight frame and 32 TE rows to its Android
DropBox copy. Times below are microseconds relative to the baseline.
All six detail lists clipped. Counts describe the recorded wait only.

| Capture | Final comparison | First TE-bearing sample | Bank reads | Count additions / wakes |
| --- | ---: | ---: | ---: | ---: |
| v99 | 6,017 | 5,961 | 1 | 1 / 1 |
| v100 retry | 102,667 | none | 0 | 0 / 0 |
| v101 retry | 101,889 | none | 0 | 0 / 0 |
| v102 | 7,756 | 7,694 | 1 | 1 / 1 |
| v103 | 101,392 | none | 0 | 0 / 0 |
| v104 | 100,560 | none | 0 | 0 / 0 |

Neither wake supplies an in-window low sample before the high sample.
Zero reads leave status unknown. The [v102 wake](../TRIALS-M1.md#attended-v102-panel-handoff-and-resume-with-a-rising-te-wake)
was a handoff. The [v104 wait](../TRIALS-M1.md#attended-v104-reset-wait-and-normal-initialization)
preceded wake initialization. None tests the deferred cold path.

**What would qualify.** Define the boundary after wake, activation,
source acquisition and submission, under the same serialization as
source observation. Prefer an independent rising capture timestamp
in a known clock domain. Require its earliest possible time to exceed
the latest possible baseline, accounting for conversion uncertainty,
counter wrap and reset. Reject missing epochs, overflow and ambiguous
routes. No such capture is established for D1 here.

The [bounded histories](test-dc9x00-te-freshness.py) separate a physical
edge from the peripheral setting its latch. Under stable power and routing,
a single genuine rising producer, ordered coherent observations and no
replay, either of these could establish a **new latch assertion**:

- An existing observation of rising status low after the baseline and a
  later high observation from the same source.
- A proven effective clear after the baseline followed by a high sample.
  A posted write request alone fails this test. The observed early clear
  allows a rise between clear and baseline.

Both allow an older physical edge still propagating to the latch. A
documented upper bound on that propagation plus an exclusion interval
covering the bound before the low or clear witness could close that gap.
Handler latency, nominal refresh period and dropping the first IRQ
supply no such bound. A stale parent delivery cannot qualify by itself.
Stamp only at a qualifying observation and recheck cancellation at
completion. Missing proof must keep the source unavailable.

**Timing sources checked.** In saved D1 `gs-panel.ko`, the panel
waits use DRM vblank and the TE rate reporting paths refer to mode
refresh. In `vs_drm.ko`, the hardware-named vblank getter returns
a per-output count. None of these observations identifies a physical
edge timestamp. The local Malibu SGIA implementation has no per-edge
timestamp in its dispatch path. This leaves other hardware capabilities
open.

### DC9400 TE timing evidence

**Keep the provider unbound.** The local documentation describes
relative timing. I found no output-0 pin timestamp or maximum delay
from a physical rise to a visible pending bit. This finding covers
the sources below. It leaves undocumented hardware capabilities open.

**Source check.** Used the [D1 customer ID](../TRIALS-M1-HARDWARE.md#attended-stock-d1-dc-customer-id-result)
and [DC9400 revision match](../TRIALS-M1.md#offline-dc9400-transfer-contract).
The saved BE header and two C files below match their Git blob IDs in
the saved GrapheneOS tree listing at `cbc6305f`. The older BE header
at `438693de` is byte-identical. These are related driver descriptions,
not independent timing specifications.

- The [output-0 register descriptions][te-intervals] describe three
  32-bit intervals from a falling TE edge to a rise, start of frame
  (SOF) or another fall. A selector can change the panel source in
  dual DSI mode. The polarity control selects an edge for delay.
  Neither specifies a worst-case delay. The [TE state field][te-level]
  reports a level. The descriptions do not establish a common sample
  epoch, tick conversion, update order or association with a pending IRQ.
- The [BE handler][te-decode] decodes rising and falling status and
  overflow. The [display path][te-count] increments software counts
  during handling. The [scanout configuration][te-scan] uses pulse
  width and refresh timing to set up counters. No pin-to-pending
  maximum follows from these settings. The saved C files supply no
  explicit TSTE capture tied to the IRQ.
- At local kernel revision `4f70b09d5198`, the Malibu SGIA binding
  specifies routing. The generic VeriSilicon DC binding covers TH1520
  DC8200. Neither supplies a D1 timing contract. The Linux hardware
  timestamp engine (HTE) binding describes a separate provider. The
  saved v95 merged device tree contains no `#timestamp-cells`,
  `timestamps` or `timestamp-names` properties. The local `drivers/hte`
  tree includes a Tegra provider and no Malibu provider. This checks
  the saved configuration only.

**Why relative timing fails.** The [offline test](test-dc9x00-te-freshness.py)
grants exact clock conversion and a coherent tuple from one cycle.
Shifting the entire waveform moves the rise across the baseline
without changing any interval or the level at service. Even with
those assumptions the tuple alone cannot decide freshness.

**Evidence that would change the decision.** A hardware-dated SOF
tied to the same falling edge could anchor the tuple. Add the
fall-to-rise duration to that SOF time and subtract the fall-to-SOF
duration. Require a proven common origin, unambiguous counter wrap,
stable route and clock, no lost samples, and a bound on uncertainty
including pin synchronization. Accept only if the earliest possible
physical rise is strictly after the latest possible baseline. IRQ
entry and fence delivery cannot substitute for a hardware SOF time.
Alternatively obtain a specified maximum pin-to-pending delay across
the relevant power and clock transitions for the exclusion interval
above. Keep frame-start masked. No new register access is implied.

[te-intervals]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_reg_be.h#L38369-L38447
[te-level]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_reg_be.h#L4450-L4464
[te-decode]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_hw.c#L2061-L2079
[te-count]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_post.c#L2364-L2390
[te-scan]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_hw.c#L4039-L4055

### Can start of frame date a TE rise?

**Only with a proven event match and a time bound.** None of the saved
D1 paths establishes both. Keep the provider unbound and frame-start
masked. Retain the reset-only wait model and the separate panel handoff.

**Which start?** The [BE status description][sof-status] separates
output-0 frame-start (bit 0) from TE-SOF (bit 27). Neither bit contains
time. The [SOF selector][sof-select] describes alternative generation
points. The [interval descriptions][te-intervals] do not identify
either interrupt as the exact endpoint of the fall-to-SOF measurement.
The v95 merged device tree names 22 BE interrupts including output-0
frame-start and both TE edges, with no separately named TE-SOF leaf.
This does not exclude internal generation or shared routing.

**Candidate clocks.**

- In D1 `vs_drm.ko`, the optional `disp_sof` trace follows the
  [software trigger path][sof-request] before the write. It timestamps
  the request. The [frame-start trace][sof-handler] runs in software
  after status handling begins. The [combined handler][sof-combined]
  can reconstruct order when multiple events are pending. Even a
  correct fence join supplies no hardware capture time.
- The [stock timing study](../TRIALS-M1-HARDWARE.md#stock-d1-vblank-timing-and-tracing-policy)
  traced `hwvsync_timestamp` in D1 `android.hardware.composer.drm-hwc3-service`
  to the DRM vblank reply. The [driver][sof-vblank] can derive vblank
  from TE itself or from frame-start depending on mode. The former
  is circular and the latter lacks a counter-cycle identifier.
- The [scanout getter][sof-position] samples current coordinates.
  Linux `drm_vblank.c` at `228a3870510e` can estimate the start of
  active scanout from position and mode timing. No saved D1 contract
  equates that estimate with the TSTE endpoint in command mode.

**Replay.** Matched all eight frame and 32 TE rows between each direct
console and DropBox copy. For each complete join, subtracted the
software trigger probe T from IRQ entry, then compared the pending
sample and matching CRTC signal on the same monotonic time scale.

| Run | T to IRQ entry (µs) | Entry to sample (µs) | Sample to fence (µs) |
| --- | ---: | ---: | ---: |
| v100 retry | 4,320 | 8 | 68 |
| v101 retry | 4,669 | 13 | 85 |
| v103 | 4,472 | 14 | 91 |
| v104 | 4,475 | 12 | 89 |

All four retained full pending words contained frame-start and
both TE edges with TE-SOF clear. This describes one sample per join.
It cannot exclude an earlier event. v99 and v102 had no matching
frame IRQ join. The observed gaps include controller work and
scheduling. They supply no guaranteed delivery bound.

**Offline acceptance test.** In [synthetic histories](test-dc9x00-te-freshness.py),
let S be the timestamp of the exact SOF endpoint, R the fall-to-rise
interval and F the fall-to-SOF interval. Require the same output,
same falling edge, same capture cycle and a coherent tuple with valid
clock conversion and no loss, reset or ambiguous wrap. With all terms
in one time domain, a sufficient test is

```text
earliest(S) + minimum(R) - maximum(F) - maximum(pin-to-rise-capture lag)
    > latest(wait baseline)
```

Include quantization, synchronization and clock conversion errors in
the bounds. Equality fails. The test shows that even a perfectly
dated SOF from the next cycle can turn a stale rise into an apparent
fresh one. An IRQ arrival gives at best an upper bound on the time
of its cause. A request could give a lower bound only with proven
causality and cycle identity. Neither is established here.

**Decision for bring-up.** Do not spend another trial repeating these
markers. Seek a documented capture clock, endpoint definition and
cycle association with bounded error, or keep TE delivery diagnostic
only. A calibrated external observation would need a common time
reference with the wait baseline and a verified panel route. It would
validate the measured trial only.

[sof-status]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_reg_be.h#L153-L226
[sof-select]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_reg_be.h#L38150-L38159
[sof-request]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_hw.c#L2984-L2998
[sof-handler]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_post.c#L2301-L2323
[sof-combined]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_post.c#L2440-L2487
[sof-vblank]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_post.c#L2522-L2534
[sof-position]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_hw.c#L2399-L2404

### First scanout with diagnostic TE

**Decision.** A software TE observation can remain advisory. Keep
the mainline first transfer blocked. The evidence supports continuing
panel initialization after a missed diagnostic wait. It does not show
that a command transfer is safe at an arbitrary point in panel scan,
or that a TE observation authorizes buffer release. Preserve the
panel's TE programming, hardware synchronization and inherited
handoff. Keep frame-start masked.

**What stock actually did.** Rechecked all 128 matching direct and
DropBox rows in [v104](../TRIALS-M1.md#attended-v104-reset-wait-and-normal-initialization).
In D1 `panel-gs-pkcgda.ko` and `gs-panel.ko` the early wait timed out
before normal initialization. Using its command bracket end as zero,
the following `vs_drm.ko` sites show a second arm during flush.

| Offset (µs) | Observed software action |
| ---: | --- |
| +679 | Enable TE interrupt sources again |
| +684 | Second direct output START |
| +687 | Request rising-status clear |
| +750 | Transfer the pending event to the driver |
| +771 | Conditional software trigger |
| +5,347 | Signal the matching CRTC fence in the frame-start path |

The first direct START was already present before the wait baseline.
The second preceded event transfer. Treat both as potential side
effects until their hardware scope is established. The [vblank
enable path][scan-arm] can start output and clear pending status.
Calling that path just to obtain a diagnostic reference can therefore
change the experiment. Removing it can also remove required setup.
Do not infer that the panel ran without TE, that the first START
fetched pixels, or that a known image reached the display.

**Separate three responsibilities.**

1. **Transfer timing.** The [command configuration][scan-mode]
   selects trigger versus automatic operation separately from sync
   options. The [TE handler][te-count] tracks panel scan phase and
   checks for overlap with transfer. The [commit path][scan-submit]
   takes ownership before its software trigger. None specifies a
   guaranteed safe transfer window for an arbitrary trigger. Require
   a D1 mode-specific hardware interlock or a proven timing budget
   covering the entire transfer, including worst-case start delay.
   Leave the TE observer passive. Never qualify an unknown source to
   make the wait succeed.
2. **Presentation.** In [the flip model](dc9x00-flip.h) the success
   path requires owned frame-start status and a matching proven latch
   identity. With that path masked and no independent completion
   provider, reject the live commit before the first side effect.
   Neither a TE wake nor a timeout can supply that proof. Stock
   [frame done][scan-done] tracks separate transfer bookkeeping.
   A bare done bit cannot identify the programmed buffer either.
3. **Retirement and recovery.** Keep the old and new mappings pinned
   and hold power until the old fetch is known retired or all fetch
   has stopped on abort. At local Linux `228a3870510e`,
   `drm_atomic_helper.c:1888–1975,2019–2038,2697–2719` shows why:
   the RPM tail proceeds to plane cleanup after its vblank wait,
   the flip-done wait logs a timeout and returns, and fake vblank
   can send a remaining event. A driver must own the real event
   and guard cleanup independently. Never signal success on timeout.

**Offline boundary test.** [The combined test](test-dc9x00-flip.c)
models a submission already pending when the source is missing, a
qualified wait expires, or an edge arrives. All three leave the flip
pending. Only simulated stop and drain allow one error completion.
A separate copy-of-state check reproduced a lifecycle gap in all
three cases: after cancellation, panel-only power-down can succeed
while the flip still owns its event. The panel helper checks its own
owner and pin only. The test explicitly orders recovery before
power-down. It does not implement a shared lifetime guard.

The [shared owner](#shared-scanout-ownership) below closes this gap
in the offline model. Use it for combined lifetime tests.

[scan-arm]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_hw.c#L1649-L1689
[scan-mode]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_hw.c#L4352-L4386
[scan-submit]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_post.c#L1811-L1831
[scan-done]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_post.c#L2325-L2349


### First light with a blender pattern

**Keep the output off.** A constant color can be programmed without
supplying a framebuffer to the D1 blender helper. It remains unknown
whether D1 generates a complete stream with all readers disabled and
whether they stay disabled through first START and recovery. No live
test is proposed. Keep the driver unbound and frame-start masked.

**Which generator.** Use display 0 at the blender as the offline
candidate. [Output 0 advertises pattern support][pat-info]. The
[selector][pat-select] uses the panel index there, whereas the output
FIFO uses the output index. Prefer the earlier insertion point so the
intended post-processing and compression path remains in scope. This
does not establish DSC compatibility. A per-plane solid fill still
uses a layer. The [FE source selector][pat-clear] describes which
pixels are selected without promising that no requests can issue.

**Host replay.** From this directory run
`python3 test-dc9x00-pattern.py /path/to/9x00` with the public
[hardware source][pat-set] and [backend header][pat-fields] in that
directory at the linked revision. The test checks both file digests
before compiling selected functions with a host compiler. For a
sanitized run use `CC="cc -fsanitize=address,undefined"`. The recorder
replaces the register writer. No kernel module, proprietary input or
device is needed. The test uses synthetic display state, a symbolic
pure-color mode and only the two mask branches of the enclosing commit.

* Setting the pattern recorded six writes, one each for enable, mode
  and four color channels. Clearing it recorded only the enable clear.
  The enable write comes first. Do not assume partial setup is safe
  without an independently established inactive output or atomic latch.
* For identical pattern writes and no plane setup, the two [dirty
  checks][pat-dirty] added zero, three or six writes depending on
  whether neither, one or both masks changed. Each [mask setter][pat-mask]
  programs an address and stride. This demonstrates independent
  programming, not a transfer. Clean flags can also leave inherited
  configuration untouched. Clearing the pattern leaves those settings
  alone and may expose the prior source if output continues.

**Why stock enable is unsuitable.** The [delayed branch][pat-enable]
runs after [frame interrupt enable][pat-irq], which includes frame-start.
For command mode the video-only trigger there is skipped. The [commit
path][pat-commit] also programs plane, display and writeback state
before triggering. The [plane loop][pat-plane] includes RCD masks and
extended surfaces. The [revision-zero trigger][pat-start] can reach
a [direct output START][pat-direct] and a separate software trigger.
Do not infer reader isolation from a proposed empty link-node resource
mask. The [saved D1 analysis](../TRIALS-M1.md#offline-d1-trigger-and-shadow-transfer)
and the call sites in `vs_drm.ko` support treating display configuration,
plane programming and triggering separately. No saved trial establishes
a reader-free pattern. Stock [disable][pat-off] requests a pattern clear
before stopping the trigger. That order alone gives no safe stop proof.

**Conditions for reconsideration.** Require evidence for each item
before proposing a dedicated hardware test.

1. Establish a cold, quiescent pipeline with no inherited or queued
   accesses. Preserve any active handoff. Account for both front ends,
   auxiliary buffers, compressed metadata, mask readers, other outputs
   and writeback. Require documented inactivity through the entire
   trigger sequence, including retries. An empty plane list or a
   fault-free observation is insufficient.
2. Establish that a layerless blender can supply timing and pixels
   for the exact mode through DSC and DSI0. Qualify power, clocks,
   panel readiness, transfer timing and an independent completion
   source while keeping frame-start masked. Do not copy stock enable.
3. Prove a safe abort and output stop before clearing the pattern or
   releasing power, including a failed start and the timed return.
   Never fall back to an unverified buffer. A visible change would
   establish first light only. It would leave framebuffer DMA,
   presentation fences and [retirement](#dc9400-fetch-retirement-and-shutdown)
   unqualified.

[pat-info]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/info/vs_dc_info_9400_0x20000005.c#L815-L848
[pat-select]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_hw.c#L612-L630
[pat-clear]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_reg_fe0.h#L5514-L5523
[pat-set]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_hw.c#L2305-L2376
[pat-fields]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_reg_be.h#L49693-L49756
[pat-dirty]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_hw.c#L5325-L5376
[pat-mask]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_hw.c#L4641-L4673
[pat-enable]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_post.c#L767-L800
[pat-irq]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_hw.c#L1570-L1594
[pat-commit]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_post.c#L1794-L1831
[pat-plane]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_hw.c#L5232-L5271
[pat-start]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_hw.c#L2957-L3007
[pat-direct]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_hw.c#L2588-L2627
[pat-off]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_post.c#L849-L859

### Layerless blender to DSI0

**Keep the output off and frame-start masked.** The candidate is a
cold, isolated output 0 feeding constant color through the blender,
post-processing, DSC, DSI0 and the ready panel. Preserve any active
handoff. Neither production of pixels with zero layers nor a safe
unwind has been established. These are separate requirements.

**Reader isolation.** The [blend check][ll-check] can pass its plane
loops with no assigned planes. The [atomic path][ll-atomic] processes
plane changes, and [plane disable][ll-disable] handles individual
sources. The [hardware update][pat-dirty] skips clean state. The nearby
plane-feature disable deals with security state, consistent with saved
D1 `vs_drm.ko`. An empty commit cannot certify that both front ends,
cursor, RCD, masks and auxiliary or metadata readers are inactive.
Exclude inherited and queued work, writeback and competing outputs
independently. A zero bandwidth vote would supply no such guarantee.

**Geometry.** With a size property and a mode change the
[mode default][ll-check] can populate the blend dimensions. The
[forwarding helper][ll-size] separately requires the BLD size capability.
The [public output-0 description][pat-info] omits that bit despite
supporting scaling and patterns. In replay, the default populated
1280 × 2856 but forwarded nothing with the bit unset. Enabling the bit
in the mock forwarded the size once. Zero height was rejected.
[Panel timing and image dimensions][ll-image] have separate setters.
[Writeback scaling][ll-wb] also sets image dimensions when enabled,
outside this candidate. The replay does not validate the mode against
hardware limits or establish that explicit image dimensions are needed.
Obtain the zero-layer timing and pixel-source contract before START.

**Transport.** For the [saved full-resolution example][ll-mode] at
120 Hz, active RGB888 alone needs 10.528 Gbit/s against 5.560 Gbit/s
gross on four lanes. Two 640-byte chunks per line at 8 bits per pixel
need 3.509 Gbit/s. This leaves arithmetic headroom only. Verify slice
timing, packet overhead, clocks, panel configuration and matching
[DPU compression][ll-dsc] and [host input format][ll-format].
The generic `dw-mipi-dsi2.c` at Linux revision `228a3870510e` selects
RGB in its IPI setup. Sending a panel PPS alone cannot bridge that gap.

**Shutdown counterexample.** The [display disable path][pat-off]
clears the pattern before trigger stop. A pending timeout can clear
software state without establishing a drain. The DSC status helper
provides no success criterion for idle. Even granting perfect host
FIFO visibility, an empty sample can precede a delayed last pixel
packet or a final panel command. The [host wait][ll-wait] returns
the status value and discards the poll error. With a simulated first
read error leaving the initial zero intact, the result looked idle.
With a busy timeout the [disable path][ll-off] reported busy and
still requested PHY power-off and exit. Saved D1 `mipi-dsi2h.ko`
also proceeds past the busy diagnostic to PHY shutdown and returns
success from runtime suspend. This is static control flow. No failure
on the phone is inferred.

A safe design must prevent trigger replay and new work, drain the
backend and DSC while powered, finish any required panel commands
with the link available, then close both input paths. Require fresh,
error-free host idle after the final arrivals, confirmation of physical
lane stop and a safe panel state before releasing power. Keep isolation
through pattern clear. On stale evidence, error or timeout retain
resources. A hold alone cannot cover the 120-second restart, so an
independent safe rollback is required before a trial.

**Reproduce offline.** Run
`python3 test-dc9x00-layerless.py /path/to/dw-mipi-dsi2h.c /path/to/9x00`
with the linked public host and `vs_dc_post.c` revisions. The test
checks source hashes and compiles selected helpers with simulated
state, poll results and power calls. It also examines all 5,040 event
orders for one last pixel packet and command, filtering impossible
histories. Closing just one input still admits premature power-off.
Closing both before a perfect idle sample proves completion within
this model only. Physical stop remains a separate condition.

[ll-check]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_post.c#L1252-L1320
[ll-atomic]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/vs_drm_atomic.c#L409-L450
[ll-disable]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_pre.c#L1022-L1065
[ll-size]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_post.c#L922-L946
[ll-image]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_hw.c#L4398-L4417
[ll-wb]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/writeback/vs_dc_writeback.c#L112-L131
[ll-mode]: ../TRIALS-M1-HARDWARE.md#stock-cgyda-compression-and-mainline-dsi2-reuse
[ll-dsc]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/display_compress/vs_dc_dsc.c#L691-L742
[ll-format]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/bridge/synopsys/dsi2host/dw-mipi-dsi2h.c#L2111-L2125
[ll-wait]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/bridge/synopsys/dsi2host/dw-mipi-dsi2h.c#L411-L430
[ll-off]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/bridge/synopsys/dsi2host/dw-mipi-dsi2h.c#L1997-L2108

### Cold reset and physical link stop

**Keep the output off.** The public [FE0][cold-fe0], [FE1][cold-fe1]
and [backend][cold-be] descriptions give a useful starting state.
All 16 shadow layer enables and the brightness, blur and RCD bits on
panels 0 and 1 default to disabled. The two post-processing writeback
enable bits default to zero. This covers selected controls only.
Reset values say nothing about which reset reaches live banks, whether
pending shadow work survives, or whether previously issued reads have
drained. Do not reset a live handoff to try to manufacture this state.

The [software reset helpers][cold-reset] can log a timeout and continue.
The [full reset caller][cold-sw] reinitializes tracking state. Neither
return establishes cold defaults. The v99, v101 retry and v102–v105
direct consoles each showed an FE0, FE1 and BE reset request sequence,
then the PHY power-off message, panel off report and another such reset
sequence. The later FE0 request followed the PHY message by 27.108 to
30.505 ms. In v105 the first BE request preceded the first suspend sweep,
and the later FE0 request fell between sweeps four and five. These are
logged requests, not reset acknowledgements. A late reset cannot justify
the earlier power-off decision. The logs do not identify the callers.

**Independent link evidence.** The [public PHY status fields][cold-fields]
distinguish clock and data lanes, stop state and ultra-low-power state.
The [host entry routine][cold-entry] checks the request interface and
can advance with any nonnegative data-lane result. In an isolated replay
with successful PHY calls and ready request interface, all 32 combinations
of clock and data ULPS indications reached PLL disable. A busy result at
any of three interface checks blocked that transition. The
[suspend path][cold-suspend] can exit ULPS again before power-off.
An earlier ULPS state cannot certify the final lane state.

Static checks of the saved D1 modules support a narrower question.
In `mipi-dsi2h.ko`, the entry path does not use the lane sample to veto
the subsequent PHY operation. On disable the final core read return
and the value used by the busy branch can be observed separately.
In `mipi-cdphy.ko`, the G301 power-off message precedes two field
updates. The callback can return success regardless of their individual
results. In `vs_drm.ko`, postclose, an explicit reset ioctl and
runtime suspend can each lead to the full reset helper. The
[v106 check](../TRIALS-M1.md#offline-v106-reset-and-dsi-shutdown)
distinguishes these software paths. Even successful field updates
cannot certify physical lane stop, reader isolation or safe rollback.
Do not promote any observation to a power-release condition.

Run `python3 test-dc9x00-cold.py /path/to/dw-mipi-dsi2h.c /path/to/9x00`
with the linked public files. It checks all four digests before using
the respective inputs. The host test records mocked calls only.
`python3 test-stock-stop.py` exercises the separate direct-console
decoder and real frame parser with synthetic events.

[cold-fe0]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_reg_fe0.h
[cold-fe1]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_reg_fe1.h
[cold-be]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_reg_be.h
[cold-reset]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_hw.c#L3042-L3193
[cold-sw]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc.c#L634-L670
[cold-fields]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/bridge/synopsys/dsi2host/dw-mipi-dsi2h.c#L215-L225
[cold-entry]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/bridge/synopsys/dsi2host/dw-mipi-dsi2h.c#L531-L664
[cold-suspend]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/bridge/synopsys/dsi2host/dw-mipi-dsi2h.c#L2079-L2108

### Physical stop evidence after v106

**No independent final acknowledgement was found on the inspected
D1 shutdown path.** Keep power and mappings pinned, frame-start masked
and the mainline driver unbound. The [v106 result](../TRIALS-M1.md#attended-v106-reset-and-dsi-shutdown)
covers host idle and the return codes of two PHY configuration updates.
It cannot distinguish a link that stopped from one still transitioning
after the same successful software calls.

* In the saved `mipi-cdphy.ko`, the G301 power-off callback issues its
  two updates without waiting for lane feedback. Register modification
  can involve internal reads. Those do not constitute a subsequent
  lane-state check. A separate frequency-change path does poll a
  stop-state indication. Its timeout reports the failure and rejoins
  programming. The final tested bit does not identify all physical
  lanes. Neither this poll, a forced-stop request during configuration,
  nor a PLL lock or ready indication qualifies later power-off.
* In `mipi-dsi2h.ko`, suspend can call disable directly from high speed.
  Pending low-power entry can run inside suspend. The ULPS path exits
  low power before disable, including a continuation on exit error.
  Both entry and exit already read host PHY status after a request.
  The driver does not gate final release on a fresh all-lane result.
  The exit sample precedes a PHY override change and a settling delay.
  See the matching public [entry][cold-entry], [exit request][lp-exit], [override and delay][lp-transition],
  [lane fields][cold-fields] and [suspend][cold-suspend] code.
* Even if a transition reports every lane stopped, the subsequent
  override, traffic or state change can invalidate that observation.
  The framework can return success in either history. A usable hardware
  contract must specify the port, active lanes, polarity, sampling
  validity, transition to a permissible power-down state and exclusion
  of later activity through release. Reader quiescence and safe panel
  power sequencing remain separate requirements.

**What an attended observation can resolve.** The
[v107 collector](../TRIALS-M1.md#offline-v107-lane-observations)
can distinguish direct disable from disable after a ULPS exit attempt.
It observes only existing DSI0 PHY status reads through the regmap
tracepoint. The name and offset filter is installed before enabling
the event. The matching scalar read return brackets distinguish a
missing tracepoint from a recorded zero. No probe dereferences a
pointer or reads another register. Registration and actual trace
format still require the device.

Use `python3 decode-stock-lanes.py` with the full LP and DX rows on
standard input after checking direct trial identity and frame integrity.
LP is capped at 32 rows, separately from DX. A sample is accepted only
within the matching entry or exit read on one task, with a successful
read and no competing row. A null sample leaves lane state unknown.
The low five bits encode stop indications, the next byte's low five
bits encode active-low ULPS indications. In each field bit zero is the
clock and bits one through four are data lanes in order. Preserve the
raw polarity. A hop row records the single tested frequency-change
bit independently. Do not assign it to DSI0 by timing alone.

Require one unambiguous DX power call with matching poll and return
times, task and return value. Equal microsecond stamps retain ring
order only for one CPU and task. Reject cross-CPU ties and partial
sequences. An exit attempt can fail before the read. Neither the
software state nor a missing hop row supplies a physical result.
The decoder always leaves physical shutdown unproven.

[lp-exit]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/bridge/synopsys/dsi2host/dw-mipi-dsi2h.c#L577-L614
[lp-transition]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/bridge/synopsys/dsi2host/dw-mipi-dsi2h.c#L666-L716

### One immutable reserved image

**A reservation can defer reuse of one buffer during a powered session.
It cannot yet support a safe D1 first frame.** A permanently immutable
image removes the need to recycle that image after its first use.
A driver-owned pinned allocation would provide the same limited
benefit during that lifetime. Neither approach establishes transfer
timing, identifies the latched image or provides a shutdown path.

**What is available.** The [D1 handoff record](../TRIALS-M1-HARDWARE.md#offline-d1-display-handoff-and-first-frame)
found no exported live splash mapping. The ABL image in the factory
FBPK uses private setup and tears down the display path. Do not adopt
its address. In the saved v105 bundle, both base trees in
`vendor_kernel_boot.img` describe 32 DPU IOMMU specifiers and nested
translation. Neither assigns a memory region to DC9x00. The five
`iommu-addresses` properties per base tree reference DPA, a different
device. None of the 55 flattened trees in `dtbo.img` supplied a
`memory-region`, `iommu-addresses` or simple framebuffer. These are
packaged inputs. Firmware edits and the final live map remain unknown.

**What would have to hold**

1. Start with proven absence of inherited fetches or retain every old
   mapping, backing store and power dependency too. An enabled panel
   tells us nothing about the old DMA lifetime. A new latch cannot
   retire an already accepted read. Never alias the old and new
   mappings to get past the ownership checks.
2. Finish all CPU writes and DMA synchronization before submission.
   Exclude other writers and allocator reuse. At 5120 bytes per row
   and 2856 rows the packed data alone takes 14,622,720 bytes. Check
   the actual format, stride, alignment, fetch rounding, split readers
   and all auxiliary accesses before choosing any extent. Reject
   unknown prefetch bounds. No physical range is selected here.
3. Keep the same device-visible mapping through every translation
   stage for every relevant stream. The [Linux DT helper][fixed-of]
   distinguishes a reserved address from a direct mapping. The
   [IOMMU core][fixed-gap] even describes a possible attachment gap.
   Neither is a D1 continuity guarantee. Do not assume identity DMA
   or rely on faults to stop a queued fetch.
4. Preserve mapping, power, clocks and response progress on timeout,
   disable and recovery. A process pin ends too early. Even a system
   reservation cannot keep translation active by itself. Compare
   [mainline SMMUv3 shutdown][fixed-off], which disables the unit.
   Require a proven stop and drain before teardown or a documented
   continuous takeover covering shutdown, firmware and the next boot.
   The 120-second return precludes simply staying powered indefinitely.

**Offline check.** Run `python3 test-dc9x00-reserved.py`. With physical
pages held throughout, the bounded model admits a fault or a read of
unrelated memory after translation changes. Loss of power can interrupt
an accepted request even with translation held. The positive case
assumes a bounded read, fixed mapping and uninterrupted service. It
proves no presentation or hardware behavior.

**Decision.** Keep frame-start masked, preserve the
[existing admission gates](#first-scanout-with-diagnostic-te) and leave
the driver unbound. For first light, first qualify the blender pattern
path offline. It needs evidence that all memory readers stay inactive,
including inherited and auxiliary work, plus a safe output stop and
the usual mode, timing and power checks. A pattern would test output
only. A RAM-backed frame still needs the checks above.

[fixed-of]: https://github.com/torvalds/linux/blob/v6.18/drivers/iommu/of_iommu.c#L179-L206
[fixed-gap]: https://github.com/torvalds/linux/blob/v6.18/drivers/iommu/iommu.c#L3045-L3055
[fixed-off]: https://github.com/torvalds/linux/blob/v6.18/drivers/iommu/arm/arm-smmu-v3/arm-smmu-v3.c#L4860-L4865

### Shared scanout ownership

[dc9x00-scanout-model.h](dc9x00-scanout-model.h) models one output and
one submission per powered lifetime. It has no hardware provider, IRQ
enable or register operations. Frame-start remains masked. The pins
represent exclusive reservations of already mapped buffers. Actual
DMA mapping, power, completion and stop guarantees remain unverified.

**Vblank power ownership.** The [offline model](dc9x00-vblank-model.h)
uses the scanout lease, power generation and a fresh nonwrapping owner
ticket per enable. Reserve before publication. Use a distinct callback
per ticket. One request may be current while its predecessor drains.
If both slots are occupied, refuse another enable before issuing work.
Keep backend reset, enable and recovery separate from this lifetime.

A successful normalized worker get creates exactly one obligation.
Under the same lock, transfer it to retained ownership only while
that request is still current and admission remains open. Disable
before transfer leaves the worker responsible for any late success.
Disable after transfer leaves the retained owner responsible. Stop
also permits draining either obligation. Re-enable cannot switch the
owner of a prior get. A balanced negative get owes nothing. Only
explicit consumption evidence settles a put, regardless of PM status.
An ambiguous put blocks reuse and cannot be retried.

Keep the queue caller, callback and reference alive independently.
A false queue result alone cannot certify non-publication. An unknown
publication pins the record and closes admission while preserving
in-flight PM accounting. Before dispatch, cancellation needs proof
the callback can no longer run. After dispatch, wait for explicit
callback exit. Block drain and supplier fencing until all records
settle. PM transitions never complete a flip or release a mapping.

Run `python3 test-dc9x00-paths.py` for the [race tests](test-dc9x00-vblank.c)
and `python3 test-vblank-cancellation.py` for the separate
[stock replay](../TRIALS-M1.md#offline-cancellation-replay-after-v120).
Pass the private work directory to the second command to independently
check the three saved boots through [v121](../TRIALS-M1.md#offline-cancellation-replay-after-v121).

**Immediate enable.** Reserve with `dc9_vb_active_begin` under the lock,
run get-if-active outside it and return the exact ticket and result to
`dc9_vb_active_done`. A live positive get transfers directly to retained
ownership. A late positive get belongs to the inline caller and must be
balanced as `DC9_VB_INLINE`. Both require explicit caller exit. A live
zero transfers the same reservation to the queue publisher. It must
report publication even if cancellation intervenes. A negative result
or a canceled miss ends the request at the locked return. After
`DC9_ACTIVE_END`, the caller has no remaining right to access the record.
Treat `DC9_ACTIVE_REJECT` as unmatched evidence.

The [active replay](test-dc9x00-active.c) models ownership only. Its
negative get ends the request conservatively. It does not emulate
stock error handling or hardware disable. The [overlap tests](test-dc9x00-cancel-overlap.c)
exercise a queued replacement as a separate counterfactual.

**Temporary disable reference.** Choose plain disable or reserve a
get-if-active with `dc9_vb_temp_begin` on a live retained ticket.
The reservation closes that enable under the lock before the external
get. A canceled worker has no retained ticket to spend. A positive
result creates one additional obligation even if stop or replacement
won the race. A zero or negative result permits only the retained put.
The retained put waits for the temporary get and any required temporary
put to settle. If the temporary drop is uncertain, pin both obligations
and block teardown. Never infer a drop from the stock helper result.

The optional simulated disable callback must enter while the request
is current. Re-enable can overlap the old get and puts. Reserving a
replacement permanently closes old callback entry, even if the new
queue operation fails. Once entered, the callback must leave before
either put or re-enable. Skipping the callback permits balancing
references but proves nothing about hardware disable or isolation.

The [temporary tests](test-dc9x00-temporary.c) exercise all 252
interleavings of two outstanding disables with positive gets, plus
withdrawal, inactive and failed gets, uncertain publication and
ambiguous release. The [callback tests](test-dc9x00-vblank.c) check
replacement, stop and late return. Both run in the display suite.

**Reference-drop evidence.** Run
`python3 test-dc9x00-pm-drop.py LOCAL_LINUX_REPOSITORY` with a local
Git checkout or bare repository containing `228a3870510e`. The test
checks both source hashes before compiling selected functions with
host substitutes. It is an optional source replay outside the default
gates. It does not exercise kernel locking or physical power state.
See the [drop evidence and adapter requirements](../TRIALS-M1.md#offline-runtime-pm-drop-evidence-after-v120)
before mapping a kernel return to a model completion.

**Put completion contract.** Keep the originating owner, exact PM device
and binding pinned. These are local calls under the owner lock. Numeric
tickets are scoped to that owner and must never be routed between
instances. Reserve the exact operation before calling out and retain its
context until return. The [outcome tests](test-dc9x00-disposition.c)
exercise backend, canceled worker, temporary and retained releases.

Both `dc9_put_done` and `dc9_vb_put_done` return 1 for an accepted
report and 0 for an unmatched or duplicate report. This includes a real
PM status of `-ESTALE` on a matching ticket. Pass a `dc9_put_result`
with two independent fields. Never cast a raw return to a disposition.

| Drop evidence | PM status | Ownership and admission |
| --- | --- | --- |
| Consumed | Nonnegative | Settle this reference once. Normal gates still apply. |
| Consumed | Negative | Settle once, stop and pin the domain. Already owed puts can finish. |
| Restored underflow | Any | Quarantine the unresolved obligation, stop and pin. |
| Unknown, invalid or zero-initialized | Any | Same quarantine. No retry. |

A consumed temporary drop with a PM error still allows balancing the
retained get. An unresolved temporary drop blocks it. Callback exit
alone cannot discharge either. The first fault and first negative
PM status each retain their own ticket, operation and result even
after a slot is reaped. Panel owner exit reports the first fault's
negative status or `-EIO` if none accompanied it. Late failures still
block drain and supplier fencing. No completion proves physical idle.

**Persistent DSI0 owner.** [The ownership model](dc9x00-owner-model.h)
assumes one pinned platform record per physical path before clock
registration and device publication. Keep the same record, callback
targets, work references and counters alive across detach. Never copy,
reinitialize or replace it with fresh driver data. The backpointer catches
copies but cannot enforce uniqueness across independently allocated
records. A trusted caller must supply a fresh safe baseline at each bind.
Use one lock for all transitions and drop it around sleeping operations.

Each binding has one configuration and up to two compatible leases in
shared mode. Only one scanout can run. Reserve delayed work before queueing.
Resume requires a live lease again at dispatch. Cleanup is restricted to
the platform owner and cannot start a new acquisition. Refuse untracked
work before dispatch. If producers escape accounting, force withdrawal.
Report actual publication with `dc9_enqueue_done` even if the worker has
already completed. Its slot and lease stay pinned until both sides finish.
A definite failure before dispatch settles the reservation. Ambiguous
publication or a contradictory result blocks turnover. Cancel only after
publication and confirmed cancellation before dispatch.

Withdraw before detach. Resolve backend puts, the scanout operation and
owned jobs before fencing. With `dc9_produce`, reserve a distinct ticket
before each external issuer can act, including deferred link release and
each request sharing a domain worker. Register downstream obligations
before calling `dc9_produced` on their parent. Four slots bound this
simulation. A refused reservation forbids new activity. If activity has
already escaped accounting, force withdrawal immediately.

Call `dc9_fence_begin` for link and core detach, supplier PM, then domain
work. Each matching `dc9_fence_done` requires independent confirmation
that no future producer from that source can act. An accepted error
report leaves the binding blocked. A new issuer at the current stage
invalidates a pending success, even if it finishes first. Wait for the
original return before retrying. Only a clean acknowledgment advances
the stage. After all three, call `dc9_seal`. No lock spans a blocking wait.

Wait for other clients before releasing scanout. Drop its lease after
release. Model leave and release are bookkeeping only. Any real PM
effects must already be accounted for before the relevant fence.
Even a failed probe with no scanout requires a separate, fresh shutdown
proof after seal and final departure. Forced loss or an uncertain put
blocks reuse indefinitely. The model has no physical recovery authority.

**Failed probes.** [The probe model](dc9x00-probe-model.h) serializes
one failed attempt per physical owner. Reserve before the first parent
or supplier access. Mark failure separately from the outer tail after
idle, puts and deferred scheduling. Reserve at most one retry before
publication. Serialize publication with list insertion. Under the same
list serialization, call `dc9_retry_claim` before dequeue and device
reference acquisition. A refused claim forbids dequeue. Cancellation
requires verified removal of an unclaimed queued retry. List emptiness
alone says nothing about a worker already holding the device.

**Worker handoff.** Pass the binding, original retry and worker tickets
to `dc9_retry_start` before bus activity. This locked operation requires
the previous attempt tail, resolved resources and no competing PM jobs.
It consumes only that retry and returns a fresh attempt. Keep the claim
even on denial or ticket exhaustion. Do not wait under the list lock.

Call `dc9_worker_done` only after the final device put. For a skipped
dispatch this confirms no future delivery and retires only that retry.
After dispatch it requires the synchronous attempt tail. Repeated
deferral may publish a successor before the old worker returns. It can
be canceled while queued but cannot be claimed until that return.
An uncertain final acknowledgment permanently blocks turnover.

Independently reserve downstream producers before asynchronous handoff.
Withdrawal permits confirmed cancellation and late results, never a new
attempt. Defer nested reprobe until the prior attempt drains. Force
withdrawal if a caller bypasses the gate.

**Asynchronous probe.** [The async model](dc9x00-async-model.h)
allows two outstanding submissions. Reserve the scheduler and callback
tickets together before taking a device reference. Pass zero for an
independent submission or name the active originating attempt. A failed
reservation prohibits dispatch. Keep the scheduler ticket until return,
including inline execution. Report no delivery only after confirmed
refusal and reference rollback. Unknown or contradictory results block
reuse permanently.

Record callback entry even on withdrawal. Skip activation on dead or
claimed devices. Otherwise consume one start decision before parent PM
or matching. An active worker, overlapping attempt or unresolved prior
callback attempt denies start. Never borrow the enclosing pass or spin
inline. Skipping protects ownership but provides no eventual progress.

Under the owner lock reserve each parent and supplier activation with
`dc9_probe_get` immediately before releasing the lock for that call.
Withdrawal bars later reservations. A previously admitted call may
finish. Model one outstanding get per target per attempt. Even a failed
`pm_runtime_get_sync` owes a usage drop. Transfer child activity before
acknowledging the balance with `dc9_probe_put`. Resolve retry publication
and the attempt tail before reporting callback completion from outside
the helper after the final device put and return. Keep both submission
tickets independent of generic cleanup producers.

**Registration and bus callbacks.** [The admission model](dc9x00-admission-model.h)
tracks driver registration before publication and interface registration
before iteration. Each add and remove has an independent gate. A missing
remove does not discharge an add. Publish child producers before callback
return. Removal is cleanup only, may invalidate a racing link fence and
cannot enter after link closure. Withdraw before removal to stop new
activation. Match functions that can touch PM must reserve an attempt
before matching. A gate alone gives no power authority.

**Inline retry.** A delivery rejected because another attempt or worker
is active can reserve one synchronous rescan before its final put.
Publish that ticket under queue serialization. A pre-existing deferred
retry wins and cannot be overwritten. Claim the rescan only after issuer,
callback, worker, registration and child work have drained. Recheck the
pinned device under device serialization and scan the current driver
list synchronously. A dead, claimed or withdrawn decision is consumed,
and its worker still owes the final put. No recursive async scheduling
is permitted during this rescan. The kernel `device_attach` path takes
the device lock itself. Actual integration must place admission inside
that locked path to avoid double locking or a stale state check.

**Bound teardown.** [The teardown model](dc9x00-teardown-model.h)
admits two independent callers after withdrawal and before link closure.
Reserve under device serialization for a pinned, bound incarnation.
The driver key must include a non-reused binding generation. A raw
driver pointer is insufficient across the unlocked consumer interval.

Reserve the get before `pm_runtime_get_sync` and record its return
even on error. Recheck the incarnation after consumer unbind may have
dropped the device lock. A changed caller may only balance its old
get. An unchanged caller balances before authorizing remove callback
entry. Hold device serialization through the recheck and removal.

A balance acknowledgment describes usage disposition, not the idle
errno from `pm_runtime_put_sync`. It atomically reserves downstream
supplier ownership before releasing the put debt. Never retry a put
whose usage decrement is already confirmed. Unknown disposition pins
the record permanently. A completed helper does not settle child
work, scanout buffers or physical shutdown. Failure to reserve a
teardown forbids its power request and requires external recovery.
Forced loss cannot grant new teardown authority.

**Binding generations.** [The generation model](dc9x00-generation-model.h)
composes typed identity with the earlier accounting primitives.
Allocate against the admitted attempt before pointer publication or
PM, using the persistent non-wrapping owner serial. Use
`dc9_generation_get` for identity-checked PM. Commit successful binding
before bound notifications, then acknowledge its own success tail.
A committed generation cannot be reported as a failed probe.

Invalidate before driver clear and retain the record through old
teardown, issuer and PM-child settlement. Invalidation may precede the
outer success tail. Its committed disposition survives without
restoring the current binding. Retire only after related ownership
drains. Any remaining generation blocks binding cleanup fences.
Bound membership itself permits scanout once the probe tail drains.

Use `dc9_generation_teardown`, `dc9_generation_check` and
`dc9_generation_remove` to derive teardown identity from records.
The lower-level teardown and probe helpers remain caller-trusting
primitives. Calling those directly bypasses typed identity validation,
so real adapters must use the typed path and audit every publication.
Generations do not pin device or driver objects. Keep references
independently. New binding is refused during withdrawal or while old
identity cleanup remains, rather than assuming a same-pointer rebind
is an admitted transition.

**Retained resources.** After binding commit and outer PM settlement,
`dc9_generation_transfer` validates every resource before tagging any
of them with its generation. Only resolved live link users and MEMBER
or SETTLED domain memberships qualify. Each record must originate from
that generation's attempt. In-flight gets, dropped links and pending
release records refuse transfer without partial mutation.

The resource records remain in their original slots with unchanged
IDs, keys, provider specifiers and cleanup events. Only their ownership
changes. A live bound generation's settled memberships stop counting
as pending probe work. Invalidation restores blocking. Raw membership
and child records continue to block retirement and cleanup fences.

An already committed invalidated generation may transfer its remaining
settled records to finish the old success tail. This never restores
current identity. Cleanup may start between transfer and that tail.
The tail checks ownership tags while separate records retain the
remaining cleanup obligations. Bound-time domain gets still need
their own admission design; membership transfer alone grants no get.

**Debug reprobe.** [The debug model](dc9x00-debug-model.h)
represents the enabled one-shot driver-remove test. Reserve the outer
record before supplier and parent PM. Those gets belong to the outer
attempt, not to either pointer incarnation. Balance them once, after
the full probe wrapper returns through its idle and put path.

Each inner probe receives a distinct generation. The first is never
committed as bound. Invalidate it on clear, then acknowledge its cleanup
and independent children before dropping that inner record. Only then
can the second incarnation start under the same outer PM tickets.
Only that second incarnation may commit. A third round is refused.

Ordinary generation allocation and PM helpers are refused during the
debug outer lifetime. Use the typed debug path. Failed inner cleanup
still requires the outer failure tail and PM balance. Unknown outer
completion remains pinned. Inner child work must be represented by
independent producer tickets; the enclosing async callback may
legitimately span both rounds. The generic helpers do not infer which
child belongs to an inner generation.

A real adapter cannot wait for arbitrary cleanup while holding the
device lock. Denied restart needs explicit recovery or rescheduling.
Synthetic immediate child completion in a replay is not that recovery
mechanism. The model conservatively drains old resources before
restarting and does not permit overlapping inner membership.

**Supplier preactivation.** [The per-link ledger](dc9x00-supplier-model.h)
represents each outer supplier get separately. Reserve before flag
publication and get_sync. A negative return still owes its decrement.
The key is a pinned, non-reused link incarnation. Replacement endpoints
receive a fresh key and acquisition ticket. Duplicate outstanding
preactivation of one incarnation is refused.

A captured put traversal has its own reader ticket. It may claim the
caller put after unlink, but release ownership waits until get return,
reader exit and external removal-synchronization proof. The worker
claims a remaining debt exactly once. If the caller already balanced
it, the worker performs no second preactivation put. Its explicit idle
request and final references still require a separate release ACK.

Known usage balance reserves downstream ownership before clearing
the debt. Idle errors are not evidence of an unbalanced usage count.
Unknown get, publication, put or worker disposition pins permanently.
The ledger retires an acquisition, not the physical link. Later link
release and unrelated rpm_active references retain their own lifetime
and idle accounting in the existing link model.

Quiet surviving caller-owned debt may span debug inner rounds under
the same outer attempt. Removal, reader traversal, in-flight put and
uncertainty block restart. Outer completion and closure still require
ledger retirement and child settlement. Use this representation for
the concrete supplier acquisitions instead of double-counting them as
additional aggregate gets. Low-level helpers cannot infer that mapping.

**Suspended continuation.** [The continuation model](dc9x00-continuation-model.h)
captures the owner binding, outer attempt, invalid first inner,
original callback, parent reference and exact supplier acquisitions.
Reserve before publication. Scheduling return, authority transfer,
old-helper return and worker claim are independent acknowledgments.
An inline worker may claim early but cannot resume or unwind until
the transfer and old return are confirmed. An actual later wake is
an adapter obligation.

Initial resume accepts only surviving captured supplier holds.
Removed, retired or replaced acquisitions refuse resume. Record
settlement receipts against balanced records before retirement.
A missing slot cannot create either a receipt or power authority.
Use actor-checked continuation PM wrappers for caller puts. Release
workers retain their separate ledger authority. The earlier raw
helpers remain caller-trusting primitives and bypass actor checking.

Cancellation before transfer leaves the original caller responsible
after confirmed queue removal or early-worker return. Cancellation
after transfer requires a claimed worker or explicit canceling unwind
actor. Cancellation after resume may move only toward unwind of the
current inner. Final completion checks all PM, children, receipts and
the modeled caller-specific probe-count disposition before releasing
debug and callback records. Unknown outcomes stay pinned.

Close the registry before unregister drain. Closure is persistent for
this physical owner and refuses new admission while allowing old
unwind. The drain predicate covers remaining original async issuers
as well as continuations. It does not certify physical shutdown.
Real unregister must enroll and drain all affected owners, retain
device/driver/module pins and suppress the old kernel epilogues
through a real suspend-result adapter. Uncounted disposition testing
does not by itself implement a manual-attach continuation adapter.

**Wake and requeue.** [The wake model](dc9x00-wake-model.h) pins a
delivery record to one continuation. Readiness has a monotonic epoch.
Publishers, queued deliveries and running inspections have separate
tokens. `wake_transfer`, `wake_return` and `wake_cancel` compose
their transition with durable notification. Child completion and any
other prerequisite change must notify under the same owner serialization.

Queue outcomes distinguish new delivery, proven coalescing and proven
no-delivery. A raw workqueue boolean cannot provide that evidence.
An early delivery or a new event during execution preserves pending
readiness. Wake closure requests cooperative cancellation and permits
only unwind. Disabled delivery needs a positively admitted recovery
executor after queue quiescence. Unknown outcomes pin permanently.
Only closed, fully inspected and drained delivery can release
`wake_hold`, after which typed continuation completion may run.

**Driver registry.** [The registry model](dc9x00-registry-model.h)
uses persistent non-wrapping registration epochs. Atomically admit
an issuer and enroll its owner before any publication. Use
`registry_cont_reserve` instead of the raw continuation reservation
to enforce registry admission. Close refuses new issuers and reservations.
Snapshot one pinned owner under the registry lock, then drop that lock
before closing owner admission and wake delivery. The sole snapshot
borrow ends at `owner_closed`. The composition helper
`registry_close_owner_delivery` performs these separate transitions
and notifies active delivery. Drain waits for all owner and issuer
acknowledgments, including original async scheduling return.

This bounded model permits four owners and eight issuers, with one
driver epoch per physical owner until registry retirement. It cannot
yet transfer a quiescent failed owner to a competing driver while the
old registry remains open. Fresh driver epochs do not reopen old
physical-owner admission. Pins, lock implementation, full coverage
of kernel entry points and actual dispatch remain adapter obligations.
Raw reservation and debt helpers remain trusted primitives outside
the typed composition. Registry drain is not physical shutdown proof.

**Failed registration rollback.** [The rollback controller](dc9x00-rollback-model.h)
takes over the registration caller's lifetime at a verified fatal
error boundary and closes the registry. A caller-owned admission
ticket can be explicitly handed into this record before drain.
Spawned publishers retain independent tickets. This avoids waiting
for the registration function's own return while keeping its cleanup
and final return obligations pinned.

Save the fatal Linux errno at begin. Choose inline only when the caller
will do all work. Delayed mode reserves a distinct worker ticket before
caller handoff. The worker signals after registry drain and acknowledges
its final access separately. The original task acknowledges join only
after confirming the worker has stopped. A wake or timeout cannot stand
in for that confirmation. Unknown dispatch or join calls
`dc9_rollback_unknown` and pins the attempt.

Enter native cleanup only after any required join and after every
owner and spawned issuer has
drained. Entry authorizes one sequential cleanup invocation, including
attribute removal before a group-error delist. Significant operations
have ordered completion receipts. Module-link failure detaches then
delists. Driver-group failure delists then detaches. Their reference
releases also differ. Early failures use the acquired-resource plan
supplied by the adapter. Logged bus-group/bind-attribute errors that
return success must not trigger fatal rollback.

**Registration ownership.** Start a zero-initialized, pinned
[registration](dc9x00-registration-model.h) with `dc9_reg_begin`.
Serialize transitions with the namespace lock. Release it for native
operations. Keep the invocation handle private even in nested callbacks.
Only the owner may pair `dc9_reg_check` with `dc9_reg_checked` around
a presence-only scan. Report zero for confirmed absence, -EBUSY for
a match, or the actual negative error. Revalidate bus and original
spelling at dispatch. Record possible exposure before kset join and
report internal withdrawal or list insertion. Only outer success can
open public lookup.

Use `dc9_reg_cancel` during registration. Settle outstanding work before
reporting failure or success. If rollback cannot take ownership, retry
the same site, error and delay choice. Mark unknown outcomes with
`dc9_reg_unknown` and keep storage pinned. Successful registrations
require separate normal unregister. The lower-level helpers below
support standalone tests and cannot publish over a typed attempt.

**Manual callbacks and unregister.** The [normal removal model](dc9x00-unregister-model.h)
uses the same namespace exclusion as registration. Hold independent
lifetime pins and call `dc9_manual_begin` before bus lookup or matching
(0 for bind, 1 for unbind). Zero refuses the operation. Eight outstanding
tickets share a nonwrapping allocator with name lookups. Report the exact
ticket and kind to `dc9_manual_end` after final use, including error paths.
Enroll any child work separately before publication. Closing blocks new
manual entries. Internal detach belongs to the unregister owner.

After closure and drain, call `dc9_unregister_begin` once from outside
readers and callbacks. Keep the record alive independently of driver
private data. Run native operations and waits outside the lock. Report
confirmed steps in order, including both bus puts. Gate the kobject put
with PREPUT. Record actual name withdrawal and private release separately
even if they occur during the put. Use `dc9_unregister_unknown` on
unconfirmed outcomes. Never replay a decrement. Only successful
`dc9_unregister_finish` releases the registration for reuse.

**Independent cleanup ownership.** The [cleanup record](dc9x00-cleanup-model.h)
belongs to the persistent registry. Typed registration reserves caller
ownership before duplicate checking and producer ownership before add.
Only a confirmed failure without initialization cancels the latter.
Standalone rollback fixtures supply an equivalent acquired-resource
inventory. Serialize transitions with namespace exclusion, never across
native work. Keep the cookie independent of driver-private storage.

After pre-put permission, report actual automatic withdrawal if still
published, private free and finally saved-name disposal and parent put.
Use LEAVE, RELEASE and TAIL for normal unregister. On rollback use
`dc9_cleanup_leave`, `dc9_cleanup_free` and `dc9_cleanup_tail` with
the saved epoch and reservation. Skip leave for never-joined objects
and already confirmed transient withdrawal. Never report a tail from
private free alone. A matching caller return releases only its own pin.
Both pins must clear before finish. An absent acknowledgement keeps
the reservation busy. This models neither a worker join nor physical
shutdown.

**Driver-name ownership.** Use one persistent [name table](dc9x00-lookup-model.h)
shared by competing registrations under the same exclusion as registry
closure. Reserve the stable bus and effective name before duplicate
detection. Refusal blocks registration. Treat absent keys as immediate
guarded misses with no outstanding raw search. Never substitute a
miss for a busy name. The model copies up to 63 bytes and maps slash
to exclamation mark. It has four slots, each with eight searches and
eight retained users. Exhaustion refuses new work.

In standalone lookup tests call `dc9_name_publish` before possible kset exposure. A never-exposed
attempt stays reserved. Report `dc9_name_withdraw` after confirmed
withdrawal, including internal leave on add failure. A reservation
survives withdrawal until the original caller finishes rollback.

Reserve each lookup before search. Record a hit against the same
incarnation and reserve each child before sharing the pointer. Keep
the issuer through its last direct use and handoffs, then end it.
Release each child separately after last use. Closure or withdrawal
prevents new searches and transfers. An earlier search may still report
a hit and unwind. Unknown disposition must retain ownership. The
adapter must supply truthful publication and withdrawal receipts,
cover all callers and prevent untracked access. No kernel hooks run.

For failed registration, reserve `dc9_list_publish` before exposing a
driver-list node. Protect an explicit starting pointer externally and
reserve a reader ticket before dereferencing it. Stop new explicit
starts at admission closure. Head walks can still select a visible node
until withdrawal. Reserve under selection exclusion even for nodes
skipped by callback dispatch. Hold the ticket through the last cursor
use or confirmed abandonment. The eight slots model bounded capacity.
Refusal forbids borrowing. Reader tickets do not delay worker drain,
since detaching the node can be necessary for a reader to finish.

Arm `dc9_rollback_delist` before dispatch. Record DELIST after return
and `dc9_rollback_terminal` after the final node access, in either order.
Both prevent new borrows. Outstanding external tickets may outlive
node use. Separately check lookup exclusion and user drain without requiring
automatic withdrawal before the put. This applies even to
early kobject failure without list publication. Obtain one-shot
`dc9_rollback_preput` permission before the private reference drop.
On refusal pause at that boundary, preserving the existing plan and
caller. Report KOBJ after the put returns, independently of cleanup. Unknown outcomes
pin the attempt. The model trusts these receipts and the external
exclusion to hold through release.

The registry stays closed and pinned through native cleanup and the
registration caller's return. Raw registry retirement is refused
while `rollback_hold` remains. At inner return, a result differing from
the saved errno marks the attempt uncertain. Only a matching result
permits the outer caller to finish. Finish writes the original errno
to separate caller storage once, after successful retirement. A refused
transition leaves the output untouched. Unknown native/reference
disposition prevents retry and keeps ownership pinned.

The model does not itself wait or suspend a kernel error frame.
Production adapters need a permissible execution context and real
pins for delayed drain. Reserve rollback capacity before effects or
retain explicit recovery ownership if admission fails. Attach-error
plans describe the traversal-error branch, not ordinary match/probe
failure. The action receipts cover significant source operations,
not a complete model of every native callback or reference.

Two link calls can share a physical incarnation key. Give each call a
unique reservation and report no object only with core confirmation.
A failed registration can still owe a release worker. For a unique
object whose worker finishes first, record early release and retain the
call until its matching result. Track downstream idle independently.
A survivor acknowledgment requires every tracked use dropped and all
other users independently gated through turnover. The external gate
must cover future release or reactivation. Reserve again before reuse.

Track up to three virtual attachments by provider and specifier. Keep
internal rollback distinct from a normal detach. The latter requires
both unlink and tail acknowledgment, including unregister where needed.
Record one explicit get at most per member. Only successful gets owe a
put. Confirm usage separately from suspend. Report an unresolved
disposition as unknown, never as absence. Successful virtual attach,
balanced put, normal detach tail and link release return downstream
producer tickets. Settle each with `dc9_produced` after the corresponding
work drains. Reserve other follow-on activity before retiring its parent.
A failed transfer after an effect blocks the owner permanently.

**Entry.** Serialize the shared transitions under one lock. Keep panel
work, waits and hardware drain outside the lock. Use the shared entry
points for flip and teardown. Do not separately submit or finish the
embedded flip. Before any possible START, including vblank acquisition,
require independent capabilities for transfer timing, completion, fetch
retirement, backend idle and safe power release. Actual D1 evidence
fails this preflight. The tests
supply synthetic proofs. An idle cold start may omit the prior buffer.
Handoff must reserve the inherited mapping and skip reset and TE wait.

**Backend admission.** The [v115 result](../TRIALS-M1.md#attended-v115-dsi0-resume-entry-paths)
shows why an ON vote cannot stand in for acquiring a reference.
Require external authority covering activation before probe, other
consumers and rebind. Require a separate power hold through verified
shutdown. Both are assumed capabilities in this model. Neither is
established on hardware. Unknown ownership fails preflight.

1. Reserve one nonrepeating ticket under the shared lock before a
   backend get for reset, enable or recovery. Serialize these calls.
   Handoff permits enable only. Close admission on cancellation,
   error or submission. No reset of a live flip is modeled.
2. Run the sleeping get outside the lock. Report the normalized
   `pm_runtime_resume_and_get` result. Negative errors already
   balance usage. Recheck generation, ticket, operation and stop
   state under the lock before starting work. Only enable can submit.
3. The caller must put every successful get exactly once, including
   a late success after cancellation or a get with no ON vote.
   Reserve the put after last use, perform it outside the lock and
   report drop evidence separately from the PM status. An uncertain
   result pins the generation indefinitely. Never retry a possibly
   consumed put.
4. Neither the temporary put nor an OFF reply releases the persistent
   scanout hold. Block drain during get, work and put. Require exclusion
   of competing supplier users and drained deferred PM work at release.

**Submission.** Acquire both mappings and a scanout power hold before
panel setup. Publish the panel callback results and check active state
and quiescence. A rejected submission leaves the event with its caller.
A trigger error after event transfer enters recovery because fetch may
have started. The caller must end panel work even after cancellation.
A missing diagnostic observer can be recorded only on a submitted,
ready cold path before any wait. It never substitutes for the
independent preflight or converts a failed acquisition to success.

| Transition | Event and resource ownership |
| --- | --- |
| TE absent, missed or observed | End diagnostic ownership only. Keep the pending flip, both mappings and power. |
| Independent matching latch and old fetch retired | Complete once, release the prior pin and retain the displayed mapping and power. |
| Timeout, trigger failure or disable | Cancel and wake the waiter. Reject late success and keep outstanding resources. |
| Diagnostic owner and reference drained | Issue one stop ticket. Perform stop and drain outside the lock. |
| Failed or unknown stop | Keep remaining pins, power and pending event. Retry with a new ticket. Without proof, stay blocked. |
| Verified stop and quiescence | Recheck generation and ticket, deliver any pending error once, then release remaining pins and power. |

A generation covers cancellation before submission as well as late
callbacks after reuse. A flip cookie identifies the submitted event.
A drain ticket identifies one recovery attempt. Collect evidence after
ticket issue and never relabel an earlier sample. No identifier permits
wrap or establishes hardware identity by itself.

**Live retirement.** Require the matching latch plus a retirement record
for the same flip cookie and exact prior mapping. The old mapping must
be unreachable for future requests and all its reads complete. On an
idle cold start the provider must positively establish the empty case.
Neither the new pin nor power is released by this operation.

**Shutdown evidence.** Each stage must carry the active drain ticket
and a strictly increasing, nonzero observation order. Require all
conditions to remain true until the locked release decision.

1. Freeze all sources of new requests, including queued work.
2. Establish that all reads and writes have drained. A path without
   writers needs proof that writes are excluded.
3. Establish backend idle after bus drain.
4. Establish link idle and panel power safety, drain deferred work and
   verify masking, IRQ synchronization, source shutdown, clear pending
   status and no overflow.

A failed report for the active attempt consumes its ticket. A stale
worker cannot cancel a newer attempt. Order is an input assumption.
Software counters, timestamps and ticket numbers alone cannot supply
the hardware guarantees in the [retirement audit](#dc9400-fetch-retirement-and-shutdown).

**Verification.** Run `python3 test-dc9x00-paths.py`. The [shared
tests](test-dc9x00-scanout.c) check preflight rejection, callback failure,
handoff, cancellation, observer outcomes, failed trigger, stale recovery
and reuse. They enumerate 32,768 five-action schedules across retirement,
timeout, disable, failed and successful drain, and invalid evidence.
They also exercise all 8,192 subsets of the thirteen shutdown checks,
noncanonical values, mismatched mappings and cookies, mixed tickets,
missing reports and invalid order. Only a complete ordered report
allows shutdown. These schedules test serialized transitions. The separate
threaded TE suite exercises the wait and cancellation interleavings.

Use `python3 test-dc9x00-paths.py --v115 rows.local` with private
diagnostic rows from a separately verified v115 capture. Only the
decoded operation order and presence of ON votes enter the replay.
The four puts are model obligations. Stock put timing and the
identity of the domain holder remain unknown.

### DC9400 fetch retirement and shutdown

**Keep D1 unbound and frame-start masked.** Neither release condition
in the [shared owner](#shared-scanout-ownership) has a qualified hardware
source. This offline review compared the saved D1 `vs_drm.ko` with
the linked public driver revision. It adds no register accesses.

**What stock disable establishes.** The online path can request
[trigger stop][drain-trigger]. The [disable sequence][drain-disable]
waits on software frame and transfer accounting. After timeout it can
check for missed interrupts and clear the accounting anyway. Even a
normal [frame-done callback][drain-done] updates display state without
identifying the last read of a particular mapping. Neither a returned
disable call nor empty software queues acknowledge that fetch has stopped.

**Front end (FE).** The D1 layer helper and the [public sweep][drain-layer]
accept zero DMA state plus zero coordinates as disabled. Otherwise they
look for idle, request done and DMA done. The sweep skips RCD planes
and missing hardware information can yield success. A zero sample needs
valid powered hardware, and separate layer samples can become stale
while another trigger or queued request can restart reads.

A stronger candidate is the pair of 32-bit request and final read
response (RLAST) totals for each ordinary layer, 0–5 on [FE0][drain-fe0]
and 8–13 on [FE1][drain-fe1]. The headers disclaim a reset value despite
the generated zero constants. Some comments point to layer 0 even for
other layers. Confirm the pairing, units and precise counting point
with a hardware contract before using them.

1. Establish an independently empty baseline for each pair. Keep both
   starting values in the same uninterrupted counting epoch. Reject
   reset, lost power, saturation, invalid samples and uncertain ordering.
2. Require an acknowledged issue freeze covering buffered requests,
   both halves of a split path, automatic restarts and reprogramming.
   Only then compare totals. Each accepted burst must increment one
   request and each accepted final beat exactly one corresponding last.
3. Under those assumptions, if counters wrap modulo 2^32 and outstanding
   bursts are strictly below 2^32, `(delta_requests - delta_lasts) mod 2^32`
   equals the remaining count. Zero proves drain only at that boundary.
   Account for prefetch, compression metadata, auxiliary readers, RCD,
   faults and retries or exclude them by construction. Exclude writeback
   or prove its writes complete separately.

**Backend (BE) and power.** The [recorded customer ID](../TRIALS-M1-HARDWARE.md#attended-stock-d1-dc-customer-id-result)
selects layout 0x20000005. The D1 binary uses the 0x32a offsets for its
[BE idle test][drain-be]. Under the [matched layout](../TRIALS-M1-HARDWARE.md#offline-d1-wrapper-q-channel-debug-selector)
the sampled location is bypass control with only bit 0 readable. A low
bit 14 cannot establish idle. The [suspend path][drain-suspend] can
warn and proceed to resets and isolation. [Reset helpers][drain-reset]
can also warn without propagating failure. There is no demonstrated
guarantee that reset retires outstanding bus transactions. Do not copy
this sequence as a shutdown acknowledgement.

**Binding requirements.** For a live flip, require independent matching
latch evidence and proof the old mapping is unreachable and drained.
Aggregate totals cannot identify which buffer still has a read in flight.
For recovery, drain diagnostic ownership, block submissions and obtain a
fresh stop ticket. Keep power, mappings and necessary completion/error
handlers available through issue freeze and bus drain. Require independent
BE, link and panel quiescence. Mask and synchronize remaining interrupt
paths and deferred work, check pending and overflow state, then revalidate
the ticket before release. On any unknown, retain resources and retry
with a new ticket.
The [shared model](#shared-scanout-ownership) enforces these separate
requirements with synthetic inputs. D1 still lacks qualified providers.

Run `python3 test-dc9x00-retirement.py`. The bounded histories exercise
late issue, independent counter offsets, wrap, unseen readers, buffer
ambiguity and delayed output drain. They test the assumptions without
establishing silicon behavior.

[drain-trigger]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_hw.c#L2588-L2627
[drain-disable]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_post.c#L809-L921
[drain-done]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_post.c#L2325-L2349
[drain-layer]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_hw.c#L3195-L3273
[drain-fe0]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_reg_fe0.h#L1054-L1215
[drain-fe1]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_reg_fe1.h#L1027-L1188
[drain-be]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_hw.c#L6345-L6383
[drain-suspend]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc.c#L105-L179
[drain-reset]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_hw.c#L3042-L3129

### Independent layer completion after v105

**A layer interrupt is useful for diagnosis only.** The
[v105 sweeps](../TRIALS-M1.md#attended-v105-suspend-layer-decisions)
establish what the suspend code accepted. They do not report the
front-end frame-done events. The absence of such rows says nothing
about whether those events fired.

* The public [commit path][fe-commit] calls the [front-end interrupt
  enable helper][fe-enable] before programming shadow state. The
  [two status readers][fe-read] map local bits to layers 0–5 and
  8–13 and acknowledge the sampled status. Their [summary][fe-summary]
  identifies layers. It carries no buffer, submission generation or
  count of accepted final responses. The source does not establish
  that the bit follows the last read response for every plane, split
  half and metadata stream referencing the retiring buffer.
* The [FE handler][fe-local] and [combined path][fe-combined] both
  consume this status. The [combined dispatcher][fe-dispatch] can
  also run from a [timeout check][fe-poll]. The saved D1 `vs_drm.ko`
  has calls from the separate and combined paths to the same status
  helpers. This is static evidence. It does not show which caller
  consumed a given event on v105. A callback timestamp alone cannot
  date the underlying completion.
* Both [FE0][fe-of0] and [FE1][fe-of1] define separate overflow
  fields. The two status readers do not sample those fields. The
  combined trace supplies a constant zero for layer overflow. Treat
  that as unknown. Do not infer one event per bit or combine partial
  masks from different submissions. The [writeback handler][fe-wb]
  accounts for its output queue without certifying source retirement.
  The output fence and the backend frame-done callback likewise lack
  this guarantee.

**Offline test.** Run `python3 test-dc9x00-retirement.py`. The
two-layer example gives the observer both consumer paths, no lost
events and a held issue freeze. In either delivery order and all four
consumer combinations, a late previous-generation bit, an early bit
or an uncovered reader each permits the same observation with and
without an outstanding read. Under the stronger assumption that every
reader's fresh event follows its last response, the bounded example
admits only safe reuse. A separate replay case shows why the freeze
must still hold. These are possible histories under missing guarantees,
not observed hardware faults.

**Decision.** Do not bind or relax the [shutdown checks](#dc9400-fetch-retirement-and-shutdown).
Require a documented terminal event covering all readers with a fresh
identity or a proven stale-event barrier, plus held exclusion of future
reads. Alternatively qualify the independent per-reader drain counters
under the same freeze. In either case keep backend idle and power
release separate. A passive trace of both existing status consumers
could show which layers report completion and when software notices
them. It cannot establish the missing bus ordering. Do not spend a
device trial solely to count these bits. Keep frame-start masked.

[fe-commit]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_post.c#L1761-L1780
[fe-enable]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_hw.c#L2235-L2241
[fe-read]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_hw.c#L1873-L1997
[fe-summary]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_hw.h#L822-L850
[fe-local]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_pre.c#L2350-L2397
[fe-combined]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_hw.c#L2168-L2175
[fe-dispatch]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc.c#L503-L589
[fe-poll]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_post.c#L871-L891
[fe-of0]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_reg_fe0.h#L546-L588
[fe-of1]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_reg_fe1.h#L519-L561
[fe-wb]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_post.c#L2545-L2569

### DC9400 fetch-stop acknowledgement

**No qualified source for `issue_frozen` yet.** Keep D1 unbound and
frame-start masked. This review used cached sources only. A stop
acknowledgement must close the opportunity to issue a new transaction.
The [subsequent drain](#dc9400-fetch-retirement-and-shutdown) must
separately account for transactions already accepted.

**Candidate checks on D1**

* **Output control.** The saved D1 `vs_drm.ko` disable path calls the
  online trigger helper. The [public start and disable paths][stop-path]
  distinguish output START, optional software SOF and blend writeback.
  The [output fields][stop-start] describe triggers without defining
  cancellation of a pending trigger or a held stop acknowledgement.
  Even confirmation that a write reached the controller would leave
  queued work unresolved.
* **Front-end status.** [FE0][stop-fe0] and [FE1][stop-fe1] distinguish
  left and right request completion, DMA completion and a pending flag
  comparing received and sent bursts. A valid pending indication would
  veto drain. Clear only describes the counted bursts. It cannot
  exclude an unsent request, a different reader or another trigger.
  The [stock layer check][drain-layer] uses a different debug view.
  Repeating an idle sweep cannot establish a lasting inhibit.
* **Reset.** The [FE0 reset request][stop-reset] is write-only. The
  [reset helpers][drain-reset] poll software flags populated through
  [interrupt handling][stop-irq]. Clearing a software flag cannot
  exclude a previous completion still in transit. Even a fresh reset
  completion needs a guarantee about held inhibition, queued work and
  outstanding responses. Reset may invalidate the counter baseline.
  The [PDMA fast-stop indication][stop-pdma] explicitly concerns PDMA
  reset. Its description does not cover both front ends. Likewise,
  [invalid link-node state][stop-link] permits reuse of prior frame
  state if started. This is a header-level hazard, with no claim that
  D1 used this path.
* **Wrapper.** The [Q-channel masks and debug selector](../TRIALS-M1-HARDWARE.md#offline-d1-wrapper-q-channel-debug-selector)
  do not identify an all-reader inhibit acknowledgement. The
  [clock isolation audit](../TRIALS-M1-HARDWARE.md#offline-d1-be-clock-domain-isolation-and-pending-status)
  found no isolation acknowledgement in `vs_drm.ko`. Cutting clocks
  could also prevent the completions needed to prove drain.

**What would qualify.** Obtain a revision-specific controller or
interconnect contract identifying the last issue boundary for every
active master. Require a held inhibit covering queued and stalled
requests, replay, split paths, autonomous starts and other producers.
Previously presented requests must either be counted as outstanding
or be guaranteed unable to escape later, including after re-enable.
The return path must remain live. A gate that merely parks requests
until the next power cycle cannot authorize mapping reuse.

Require evidence causally tied to this stop, such as a matching
hardware transaction ID or a documented return-to-idle handshake
that excludes prior acknowledgements before a new request. An
untagged late acknowledgement after timeout blocks retry acceptance
until the old operation is conclusively resolved. A fresh worker
ticket cannot establish this. Hold the inhibit through drain, backend
idle and safe power release. Invalidate evidence on fault, lost
ownership, reset or re-arm. Until qualified, retain pins and power.

**Offline check.** `python3 test-dc9x00-retirement.py` enumerates
orderings of one queued request, bus acceptance, response, effective
freeze, observed acknowledgement, two samples and release. Even ideal
unchanged balanced samples admit unsafe histories with a stale reply,
queue-only gate, re-arm or unobserved reader. In this bounded model,
a fresh held gate at acceptance plus complete accounting excludes those
histories. This is a conditional test of the contract.

[stop-path]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_hw.c#L2957-L3025
[stop-start]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_reg_be.h#L38111-L38134
[stop-fe0]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_reg_fe0.h#L2306-L2342
[stop-fe1]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_reg_fe1.h#L2279-L2315
[stop-reset]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_reg_fe0.h#L626-L638
[stop-irq]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc.c#L545-L561
[stop-pdma]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_reg_be.h#L59820-L59825
[stop-link]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_reg_be.h#L60953-L60966

### Can the display interconnect stop new reads?

**Keep D1 unbound, frame-start masked and `issue_frozen` unproven.**
The saved interfaces do not establish an acknowledged request gate
that keeps responses flowing. This leaves an undocumented fabric
capability open. No hardware controls were exercised.

**Coverage.** Both saved D1 device trees and the merged fixture agree
on one DC9400 interconnect path (`sswrp-dpu`) through the GMC provider
with an IRM reference. They also agree on 32 nested display SMMU
stream slots. Twelve ordinary layer names coexist with separate panel
reads, panel writes, blender, outputs and padding. These names establish
neither current activity nor physical coverage of every port. In
particular, a check of the twelve layer counters alone leaves the
panel reads unresolved. See the [supplier mapping](../TRIALS-M1-HARDWARE.md#offline-mainline-mapping-of-the-stock-display-power-paths).

**Candidate controls**

* The saved `vs_drm.ko` sets and clears read and write bandwidth votes
  through the same constraint update path. In the archived vendor
  ramdisk, `google_icc.ko` passes the update to the bandwidth API.
  `google_irm.ko` has vote completion handling. Neither supplies a
  demonstrated display transaction barrier. The [Linux ICC core][fabric-icc]
  changes participation in bandwidth aggregation on `icc_disable()`.
  A zero vote or a completed vote cannot certify that requests stopped.
  Keep required fabric bandwidth and power available for return traffic.
* The archived `arm_smmu_v3_kvm.ko` has a per-stream DMA blocking
  path that can clear a stream entry and synchronize configuration.
  The [Linux SMMUv3 blocked domain][fabric-smmu] installs abort entries.
  These are distinct implementations. Neither establishes that the
  display stopped issuing, that accepted responses reached the reader,
  or that queued work cannot retry with a later mapping. Do not use
  faults, unmap, detach or a domain change to test retirement.
* The [wrapper masks](../TRIALS-M1-HARDWARE.md#offline-d1-wrapper-q-channel-debug-selector),
  [clock isolation](../TRIALS-M1-HARDWARE.md#offline-d1-be-clock-domain-isolation-and-pending-status)
  and [fabric monitors](../TRIALS-M1-HARDWARE.md#offline-d1-gdmc-dpu-crash-snapshot-coverage)
  lack a verified per-direction stop handshake. An idle monitor cannot
  account for requests parked upstream. The [SMMU runtime PM trace](../TRIALS-M1-HARDWARE.md#attended-stock-d1-wrapper-vote-and-display-runtime-pm-trace)
  covers probe and supplier activity only.

**Required evidence.** Locate a revision-specific DPU wrapper or FABDISP
port specification. Map each active reader, translation path and writer
to the gate. Require a fresh [held inhibit](#dc9400-fetch-stop-acknowledgement)
with a defined disposition for requests already presented, buffered or
awaiting translation. A held request must complete under the old mapping
or be conclusively cancelled before reuse. Prove that accepted reads can
make progress through response buffers to the endpoint, including any
required translation or error handling. Drain writes separately. Require
proof of no replay on reopen, then the independent backend and power
checks. Retain mappings and power on uncertainty. No bus-level result
alone authorizes a live flip.

**Offline counterexample.** In [the bounded test](test-dc9x00-retirement.py),
one accepted read needs a response and a second request may be parked.
Even a perfect new-admission gate permits downstream empty while a reply
is buffered. Endpoint idle still allows replay on reopen. Closing the
return path prevents the outstanding read from draining before release.
The positive case assumes cancellation of parked work and observes
endpoint consumption. These are synthetic histories.

[fabric-icc]: https://github.com/omamobile/linux-omamobile/blob/228a3870510e1213a6d0335da8438a49ca09bef1/drivers/interconnect/core.c#L768-L799
[fabric-smmu]: https://github.com/omamobile/linux-omamobile/blob/228a3870510e1213a6d0335da8438a49ca09bef1/drivers/iommu/arm/arm-smmu-v3/arm-smmu-v3.c#L3904-L3926

### Public DPU gatekeeper and FABDISP evidence

**No qualified inhibit found.** The [DC9x00 overview](https://www.verisilicon.com/en/IPPortfolio/VivanteDC9x00)
describes the IP family. For D1, the [matching wrapper header][wrap-inputs]
goes further. It identifies four FE memory read paths, a BE read path
and a PDMA memory read path alongside configuration traffic and writes.
Treat these as a minimum coverage checklist. The comment spans 18
positions but names only 17. Do not equate this list with the SMMU
stream names or assume the unnamed position is unused.

* The [wrapper handshake mask][wrap-handshake] includes the AXI
  gatekeeper. Its bits exclude inputs from consideration. The
  [FE0 local mask][wrap-fe] names configuration traffic and FE activity.
  Neither mask reports acceptance of a stop on the memory ports.
* [Blocking bypass][wrap-limit] concerns a maximum outstanding count.
  Even granting a fixed positive limit, returning one response can
  admit a replacement. No zero-credit hold, cancellation guarantee or
  response-progress guarantee follows. The [software activity input][wrap-active]
  is writable configuration. Do not infer bus idle from its value.
* The [Malibu DPU power sequence][wrap-pm] requests power changes
  and checks power state machines. Those checks occur after the
  request. They cannot establish a safe precondition for requesting
  power loss.
* For the DPU path through GMC, the [ICC helper][wrap-helper] and
  [provider][wrap-provider] submit performance constraints. The
  [IRM commit][wrap-commit] triggers DVFS and the [synchronous wait][wrap-wait]
  concerns acknowledgement from CPM. None identifies the last
  accepted display burst. No public FABDISP port contract for
  request blocking, final response delivery and safe reopening was
  located in this search. That leaves undocumented behavior open.

Keep the [interconnect requirements](#can-the-display-interconnect-stop-new-reads)
in force. Neither changing masks nor observing stock suspend success
qualifies a live release. Keep mainline unbound and frame-start masked.

[wrap-inputs]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/info/sswrp_dpu_gpcsr_pg_9400_0x20000005.h#L541-L580
[wrap-handshake]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/info/sswrp_dpu_gpcsr_pg_9400_0x20000005.h#L672-L703
[wrap-fe]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/info/sswrp_dpu_gpcsr_pg_9400_0x20000005.h#L840-L925
[wrap-limit]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/info/sswrp_dpu_gpcsr_pg_9400_0x20000005.h#L471-L495
[wrap-active]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/info/sswrp_dpu_gpcsr_pg_9400_0x20000005.h#L706-L727
[wrap-pm]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/soc/rdo/drivers/soc/google/lpm-pm-domains/sequences/mbu_dpu_sequence.c#L99-L154
[wrap-helper]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/soc/rdo/interconnect/google_icc_helper.c#L281-L332
[wrap-provider]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/soc/rdo/interconnect/google_icc_provider.c#L93-L124
[wrap-commit]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/soc/rdo/interconnect/google_irm_core.c#L224-L245
[wrap-wait]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/soc/rdo/interconnect/google_irm_core.c#L297-L365

### Platform isolation after v107

**No independent shutdown confirmation.** The
[v107 exit sample](../TRIALS-M1.md#attended-v107-lane-observations)
predates power-off by 350.752 ms. A later platform event could
replace it only with a documented guarantee covering the physical
outputs, the correct power cycle and all relevant lanes. A vote
cannot be used retrospectively to justify an earlier release.

* The saved [D1 CPM audit](../TRIALS-M1-HARDWARE.md#exact-d1-dsi0-completion-and-status-paths)
  distinguishes an AP vote from the hardware sequencer. The ON path
  can acknowledge a cached state or lose a transition error. That
  specific error behavior has **not** been established for OFF.
* The [DSI0 OFF callbacks](../TRIALS-M1-HARDWARE.md#exact-d1-dsi0-psm3-transition-callbacks)
  select different targets depending on DSI1. Even successful completion
  of the internal PSM3 poll establishes a sequencer state. No retained
  specification ties it to physical pad clamps, a settled PHY or a bus
  drain. The [dashboard](../TRIALS-M1-HARDWARE.md#offline-dpu-psm3-power-dashboard-audit)
  cannot supply that missing contract.
* The clock crossing control in [vs_drm.ko](../TRIALS-M1-HARDWARE.md#offline-d1-be-clock-domain-isolation-and-pending-status)
  has no observed acknowledgement. A wrapper release can affect other
  clients. The [probe worker](../TRIALS-M1-HARDWARE.md#attended-stock-d1-dsi0-genpd-worker-trace)
  also produced an OFF reply before host access. Taking the first or
  last OFF from an unrelated trace would misattribute the power cycle.

The remaining observable question is when the AP votes relative to
the final host poll, PHY return and postclose reset on the **same**
boot. The existing power_controller.ko request and result events can
bound this ordering. They cannot certify effective rail state. Even a
documented clamp would need separate evidence for reader retirement
and panel safety. Keep the driver unbound, frame-start masked and
resources pinned on uncertainty. Do not add status accesses.

### Passive platform vote comparison

After validating the direct console tag and complete joined frame, feed
only the PV, LP and DX payload lines in original order to
`python3 decode-stock-votes.py`. Use the same prefix stripping as for
the [lane decoder](#physical-stop-evidence-after-v106). Never combine
boots or use the compact relay for these observations.

The existing MBFS send and result tracepoints in the non-overwriting
frame ring cover the wrapper (8), BE (200), FE0/1 (201/202), DSI0/1
(203/204) and DP0 (205), all hexadecimal. The decoder requires a PV
count and at most 64 numbered rows. A zero count means no matching
events in the reported scope. An unavailable capture, incomplete pair, same-domain overlap,
direction mismatch, ambiguous timestamp or missing LP/DX comparison
supplies no verdict. Results include failures. A matching domain and
direction associate observations within the capture, without a firmware
transaction identifier or proof of ownership.

For each pair the two signed microsecond differences are send and reply
minus the named boundary. Negative values precede it. Check **every**
DSI0 OFF pair, later ON activity and sibling traffic. The reset boundary
is the first subsequent reset begin if present. A sender TID match is
only a hint. Events after tracing stops are unknown. No outcome grants
permission to unmap, release power or enable output.

Through 64 events v109 preserves the v108 format and all seven domains.
On event 65 the collector compacts buffered DSI0 rows in place, then
retains every subsequent DSI0 event in order. The `PV dsi0=` header
reports retained rows, total events and seven event counts in hexadecimal
domain order 8, 200, 201, 202, 203, 204, 205. Counts are decimal and
include sends and replies separately. Check `scope` before using pairs.
In `dsi0_only` mode sibling counts give no timing, direction or outcome.
The decoder requires counts to reconcile and every retained row to
belong to 203. More than 64 DSI0 events gives only `PV unavailable`
with counts. Never infer OFF from an empty list or a failed reply.
The frame join and trial identity checks remain separate prerequisites.

### Postclose reset power comparison

Use only a complete, tagged direct capture with a joined frame. Check
the available Android copy before supplying the RP, PV, LP and DX
payload lines, in order without log prefixes, to
`python3 decode-stock-reset-power.py`. Never reconstruct missing rows
from the compact relay. The existing [vote checks](#passive-platform-vote-comparison)
still apply.

In D1 `vs_drm.ko`, the device initialized by the BE component probe
is the one passed to synchronous runtime resume by the BE power helper.
The DC probe links power suppliers with runtime PM enabled. For the
Linux ordering model see `drivers/base/power/runtime.c`, in particular
`rpm_resume` and `__rpm_callback`. A child can bring up its parent
and the parent can acquire its suppliers before entering its driver
callback. Already active devices, disabled runtime PM and parents
ignoring children can change the path. This model does not identify
the firmware owner.

The RP stream mirrors existing parent resume entry and return on the
reset task between BE acquisition and FE acquisition return. It retains
at most 32 rows, separately from panel history. Six probes in the
saved module record the two gets and the inner synchronous call on
both sides. Return values come from CPU registers. No device addresses,
extra register reads or changes to IRQ masks are needed.

Require all reset groups, a successful PHY shutdown sequence, a
subsequent successful DSI0 OFF and exactly one successful same-task
DSI0 ON pair wholly within the next postclose interval. Reject negative
gets, failed callback returns, mixed or nested groups, lost rows, ties
and votes crossing a boundary. A positive runtime PM result can mean
the device was already active. Check `windows` as well as the stage.

* `sync` with a parent interval places both vote endpoints inside
  synchronous BE resume before the parent callback. This supports
  supplier activation. Without a parent interval it only locates the
  vote inside synchronous resume.
* `parent` and `after_parent` separate activity during the callback
  from later activity before synchronous resume returns.
* `fe` places the vote in FE acquisition. The other intervals distinguish
  BE helper entry and exit from the gaps before, between and after gets.

Even a complete match cannot prove that DSI0 is electrically required
for reset or that any resource is safe to release.

### DSI0 ON call paths

v111 adds a stack trigger to the existing power-controller send
event for DSI0 only (resource 515). Both ON and OFF sends need
matching stacks. Use the OFF stacks as pairing controls. The trigger
does not request power or access a register. No new kprobe is needed.
The frame collector accepts both forms of the stack header and counts
it once against tracefs entries. Continuation lines count against
the input line budget. Pair each stack to the immediately preceding
send on that CPU and require the same task. Other CPUs can interleave.

The direct console OP row identifies the ON send by final PV index,
microseconds, CPU and task, including after PV compaction. Up to 16
ON rows fit. Each stack permits 128 frames and 32 recognized codes.
Missing, empty, mismatched or excessive stacks prevent attribution.
Only allowlisted symbols survive as codes in inner-to-outer order.
Depth includes unrecognized frames. A dash means no recognized frame.
An optional module label does not authenticate a symbol. Do not infer
a direct call edge from adjacent codes or absence from a missing code.
Inlining, symbol suffixes and truncated unwinds can hide callers.

After the independent tag, frame join, profile and Android copy checks,
extract only OP, PV, RP, LP, DX and PH payload lines from the direct
console in emission order. Strip the log prefixes. Run
`python3 decode-stock-on-paths.py < rows.local`. Keep private inputs
and output out of Git. Require three ON paths and the six successful
alternating DSI0 pairs, with one complete postclose reset on either
side of PHY shutdown. Apply the [reset checks](#postclose-reset-power-comparison).
The middle ON must fall after the first postclose and its following
OFF, before the PHY shutdown poll. The older reset decoder alone
cannot check the first and middle stacks.

Supply the PH stream for the independent middle-window check. Require
an intact pre-enable sequence, a zero vote selector, the same task,
and both DSI0 endpoints strictly after pm_get and before pm_begin,
with pm_iso, pm_end and pm_got in order. CPU migration is permitted.
The post-enable tail can overflow independently. If PH is absent the
decoder returns a null enable_window. Never claim that bracket without
it. A different sequence, timing conflict or missing evidence means the
v110 pattern is unconfirmed. Keep the original trace for review.

Compare recognized reset and backend frames on the outer two sends
against the enable frames on the middle send. Check for supplier
acquisition and nested runtime resume independently in each stack.
A power vote and a software stack cannot identify a firmware owner or
establish physical isolation, fetch retirement or safe reset. OP and PH
are direct-only. Never fill gaps from another boot or the compact relay.

### v112 runtime resume paths

Use the [DSI0 ON call paths](#dsi0-on-call-paths) checks with the
same direct rows, including PH. For v112 only, replace the decoder
invocation with `python3 decode-stock-on-paths.py --v112 < rows.local`.
Reject mixed formats. Keep raw traces, images and keys private.

The existing DSI0 trigger is unchanged. Before enabling the private
trace instance, disable symbol addresses and request symbol offsets.
If either setting fails, stop arming. On the reviewed D1 kernel the
collector checks the full symbol span and saved return location for
three adjacent core `rpm_resume` frames before filtering other names.
The first must be the callback continuation. Each of the next two
must be the continuation of either parent or supplier recursion.
The comparison uses return PCs, not the preceding call instructions.
No new probes or register reads are needed.

Read `hops_inner_to_outer` in unwind order. For example, synthetic
`hops=CSP` means callback, supplier, parent. In request order the
outer resume took its parent path, then the next resume took its
supplier path before the innermost callback. The C, S and P codes
here are independent of the existing `path` alphabet. A dash decodes
to null. Never infer a missing class from three R codes. Missing
offsets, unknown spans or sites, module suffixes, extra resume frames
or intervening raw frames cannot establish that sequence.

Compare all three results separately. A classification describes
control flow, not which devices participated. Neither a match nor an
unknown authorizes power changes. Keep the existing frame, OP, PH,
vote and recovery checks. The compact recovery relay omits OP and PH.

### v113 DSI0 supplier identity

Follow the [v112 checks](#v112-runtime-resume-paths), including the
independent tag, profile, frame join and Android copy checks. From
one direct console, strip prefixes and take OP, PV, RP, LP, DX, PH,
RM and ST lines in emission order. Run
`python3 decode-stock-supplier.py < rows.local`. Keep all raw evidence
private. The compact recovery relay omits the new records. Never
combine boots or manufacture missing rows.

RM uses the existing private trace instance. Filter runtime resume,
status and return events by exact device name on all CPUs. Store up
to 64 numbered rows of at most eight events each with sender TID.
Each token has eight hex digits of boot microseconds, a role, a
transition and a decimal value. B and D denote backend and controller,
0–3 the controller's virtual domain devices, H the host, Y the PHY
and M the display SMMU. E carries resume flags, R and A mark resuming
and active with value zero, X carries the resume return. Nested idle
and suspend returns cannot close a resume.

Require all three CSP stacks. Inside each synchronous get, join by task
across CPU migration. Require backend entry, parent recursion with zero
flags and a resuming controller. Index zero must enter and reach
resuming before the ON send, then reach active and return success
after the reply and before the parent callback. Account for other
named resumes separately. Require successful parent and backend
completion in order. Missing rows, ties, conflicting tasks, unsupported
ordering or overflow prevent joint confirmation. Inspect the v112
evidence separately if the supplier decoder rejects the capture.

ST compares sysfs before graphics release and after frame collection.
Each decimal mask uses bit 0 for the backend's parent and bits 1–4
for domain indices 0–3. Each supplier needs matching bus aliases,
reciprocal links, both endpoints and the device link's runtime_pm
flag. Only this link metadata is read. The stable mask requires matching
filesystem and directory identities at both observations. Missing
access leaves affected bits clear. Require stable bits 0 and 1 and
all three named joins for `named_chain_confirmed`. Absent ST leaves
execution evidence usable alone. Reject duplicate or malformed ST.

This test attributes a named link at two observations. It cannot
exclude an intervening rebind or prove pointer equality, physical
isolation, firmware ownership or a safe power release. Keep both
admission gates and frame-start masked.

### v130 conflicting PM events and skipped worker returns

Use WF to test whether a parent suspend overlaps the vblank worker
with additional idle or suspend returns. The first foreign event still
rejects the worker get. Only a complete WS comparison followed by
`WX unavailable reason=foreign` can produce WF. A single conflict
continues to use the [v129 diagnostic](#v129-supplier-observations-during-suspend-overlap).
There are no new tracepoints, hardware reads or recovery relay fields.

The direct console adds at most one row, `WF events=... end`, up to
134 characters before the log prefix and newline. Read each group of
five characters in trace order.

| Position | Meaning |
| --- | --- |
| 1 | F matches the first conflicting numeric task ID. O differs from both that ID and the worker. L marks a skipped local idle or suspend return. |
| 2 | B backend, D display parent, 0–3 power domains, H DSI host, Y PHY, M display SMMU |
| 3 | E resume entry, R resuming, A active, P suspending, D suspended, X resume return, I idle return, S suspend return |
| 4 | Return class 0, 1, + for greater than one, or - for negative. A dot marks a non-return. |
| 5 | Number of preceding worker samples, encoded as 0–9, a–z for 10–35 or underscore for 36 |

For example, synthetic `FDD.2FDI02LDI02` describes a foreign parent
suspended status, an idle return from that same numeric ID and a
skipped worker idle return. Both returns are zero. All three follow
two worker samples. Two O records need not share an ID. These fields
cannot establish ownership, pairing, supplier activation or release.

Above 16 foreign records or eight skipped returns the entire detail
is withheld. Other reasons for `WF unavailable` include uncertain
identity, invalid syntax, damaged context or ambiguous raw ordering.
A failed enclosing check can suppress the row entirely. Never infer
inactivity from missing detail or reconstruct it from another boot.

Run `python3 check-v130-build.py OLD NEW REBUILT --negative` with
the v129 and v130 bundle directories and the rebuilt collector.
Keep the slot, layout, AVB, 20 GB minimum, fresh verified shared-store
and standalone backups, NV guard and 120-second return checks.

After an approved trial use
`python3 decode-stock-parent-window.py --foreign --copies DIRECT DROPBOX TAG_FILE`.
Require the matching trial, intact frame join and adjacent WS, WX and
WF in both copies. For structural replay alone, feed VO, WR, WC, SD,
WS, WX and WF in order to `python3 decode-stock-worker.py --foreign`.
This mode cannot verify retention or paired copies.

### v129 supplier observations during suspend overlap

The worker's runtime PM walk can overlap a parent suspend on another
task. A foreign record still vetoes WR. Keep that status out of the
worker's samples even when its task ID matches the sweep. After a
valid WS comparison only, emit one WX row to the direct console.
There are no new trace sites and no changes to the recovery relay.

- `entry` is the one-based index of the role-0 entry in the worker's
  filtered samples. `roles` is a two-digit hex mask, low bit first in
  the order `0123HYM`. Count roles actually observed. Never borrow
  membership from an independent get.
- `tokens` contains only the observed DSI0 group. `E4R0A0X0` is the
  resume sequence and `E4X1` is the already-active shortcut. Neither
  supplies an attributed get, a physical transition or a put receipt.
  The decoder keeps the supplier path and pairing unavailable.
- A rejection contains no tokens. `foreign` means multiple foreign
  records, `task` means uncertain task identity and `damage` covers
  secondary errors and skipped idle or suspend returns. `order` rejects
  misplaced conflicts or ambiguous timing. `shape` rejects incomplete
  or inconsistent groups. The foreign count saturates at 255.
  A failed WS gate suppresses WX altogether.

A token row requires one foreign parent SUSPENDED between the parent's
entry and RESUMING, a complete worker envelope, unique supplier groups,
and three matching stack frames at the role-0 entry. Strict ordering
uses the existing nanosecond rendering. Shared integrity failures can
suppress the whole comparison. A missing row does not imply inactivity.

Run `python3 check-v129-build.py OLD NEW REBUILT --negative` on v128,
v129 and the separately rebuilt collector. Check AVB, layout and the
slot separately. Keep the 20 GB floor, fresh verified shared-store and
standalone backups, NV guard, unchanged UIC tracing and 120-second return.

After an approved trial, check the trial identity and both log copies with
`python3 decode-stock-parent-window.py --overlap --copies DIRECT DROPBOX TAG_FILE`.
This requires a retained frame join, matching console tail, intact Binder
profile, consistent PC and VO counts and adjacent WS and WX records.
For structural replay only, `python3 decode-stock-worker.py --overlap`
takes ordered VO, WR, WC, SD, WS and WX rows on stdin. This skips
retention and paired-copy checks. Do not mix boots or fill missing rows.
Use the [v128 parent window](#v128-display-parent-status-window)
instead for a parent-active rejection.

### v128 display parent status window

The worker can get the backend when its display parent is already
active. A successful backend get then lacks the supplier walk needed
for attribution. The remaining question is when the parent starts
suspending relative to disable and the next suspend sweep.

Keep the [v127 UIC helper](#v127-uic-wait-window), trace setup, NV
guard, payload and 120-second return intact. Replace only the
collector, including a fresh tag. Check the v127 and v128 bundle
directories and a separately rebuilt collector with
`python3 check-v128-build.py OLD NEW REBUILT --negative`. This checks
both image manifests, the D1 boot image, packed ramdisks, all 46
inventory entries and the collector digest. Still check AVB, layout,
the actual slot and both fresh backups before any trial.

The collector observes existing filtered rpm_status events for the
display parent across the frame trace, including outside get brackets.
Only WR reason `parent-active` with a completed SD report can emit
WM. Each entry is eight lowercase hex digits of trace microseconds
followed by R (resuming), A (active), P (suspending) or D (suspended).
Zero entries, malformed status, a tied or reversed parent time, or
more than 20 entries suppress the whole sequence. No task IDs are
added. WM stays outside the recovery relay. Other worker outcomes
still use their original checks, including the
[v125 comparison](#v125-parent-suspend-comparison).

After an approved trial, verify the boot and capture integrity
before running
`python3 decode-stock-parent-window.py --copies DIRECT DROPBOX TAG_FILE`.
Require the matching tail, Binder profile, caller counts, complete
VO and SD records and a rejected six-event worker shortcut. Only an
uninterrupted worker, pending-set and successful disable sequence
followed by a separate successful sweep qualifies. Compare the signed
offsets from the worker, final disable return and sweep start. Negative
offsets precede the marker. Ties across these streams are inconclusive.
A missing transition cannot prove continuous activity. Timing cannot
identify a supplier, transfer a reference or confirm a drop.

For structural replay only, pipe ordered VO, WR, SD and WM lines to
the decoder without arguments. This skips copy and caller checks.
`python3 test-stock-parent-window.py PRIVATE_WORK_DIR` adds synthetic
status rows in memory to both saved v125 attempts and v127.
`python3 test-stock-wm-trace.py` exercises the collector from trace
input. Neither test establishes device ordering.

### v127 UIC wait window

This D1 stock fixture keeps the v126 Composer diagnostics. The early
inventory helper runs before the factory UFS module loads. It can log
a UIC failure before any USB payload transfer. The host can recover that
evidence only if the console survives the restart.

Generate the helper with `python3 build-stock-uic-window.py OLD_HELPER`.
Use the pinned seven-probe script from the previous private CPIO as
input. Replace only that script and the two copies of the fresh trial
tag in the collector. Keep all private artifacts outside Git. Validate
the two bundle directories with `python3 check-v127-build.py OLD NEW`
and `python3 test-v127-build.py OLD NEW`. These checks supplement AVB,
layout, CPIO readback and the normal slot and backup checks.

For replay, set `BUSYBOX` to an executable BusyBox and run
`python3 test-stock-uic-window.py HELPER [SAVED_LOG ...]`. The saved
rows exercise parsing under a simulated profile. They cannot establish
that new probes fired. The helper is specific to the pinned D1 image.
It reuses the register and command-RAM sites from
`stock-ufs-uic-trace.sh`. Both lane writes (0x1580 and 0x1560) and
the two capability reads (0x1587 and 0x1586) use the ordinary waiter.
The 0x1571 power-mode wrapper has its own result path.

After a separately approved attended trial, run
`python3 decode-stock-uic-window.py DIRECT COPY TAG_FILE` locally.
Require both copies from the same boot, the expected tag, 14 probes
with zero misses and a complete stream of at most 128 events. A partial
or inconsistent stream is inconclusive. Keep the original NV guard
and 120-second return even when capture fails.

* `signal` and `signalled` bracket the interrupt-side completion call.
  `resumed` samples the wait return. `expired` marks its timeout branch.
  `clear` and `cleared` bracket active-command cleanup.
* `absent` records a completion bit with no active command at the
  branch check. Keep it independent of nearby sends. For a zero-command
  IRQ discard the argument, which may be nonzero. An active command
  identifies the software state sampled by the handler. A prior
  command may still have triggered that interrupt.
* Equal timestamps have unknown order. Neither a handler observation
  nor a timeout timestamps hardware assertion. Do not infer the cause
  of the delay, command ownership, or first scanout from these rows.

### v126 runtime PM rejection

Run the [worker checks](#v125-parent-suspend-comparison) independently.
For successful RM captures continue using the existing resume decoder.
For v126 through v128, expect a single RD immediately after `RM unavailable`.
Verify adjacency and uniqueness in both complete console copies before
stripping log prefixes and passing the two lines in order to
`python3 decode-stock-rm.py`. A missing pair, a duplicate, a mismatch
between copies or RD alongside successful RM data is inconclusive.
RD is direct console detail and has no recovery relay allocation.

The first error wins. The get number counts observed opens, including
malformed ones. R means reset and E means enable. A nested open reports
the active outer bracket. An orphan reports the number and kind of the
last observed open, or zero and a dash if none. Counts are global
rows and samples already accepted at rejection, with up to 64 rows
of eight samples. A task change can leave a partly filled row.

- `task` rejects a different numeric task before parsing or ignoring
  idle and suspend returns. The task field compares exact numeric
  IDs only. Idle requires the canonical idle prefix. Unknown includes
  noncanonical IDs and missing comparisons.
- `format` rejects an unaccepted same-task record. The separate
  diagnostic parser recognizes suspending and suspended statuses
  without adding them to the accepted resume sequence. Event codes
  use the worker conflict vocabulary. Two question marks mean the
  event could not be classified or the failure was a boundary.
- `limit` marks exhaustion of the row array. `nested`, `start-task`,
  `orphan`, `end-task` and `end-kind` mark boundary faults. With no
  earlier failure, `open` means an unfinished bracket and `empty`
  means RPM activity but no selected samples. No RPM activity at all
  yields neither RM nor RD.

No reason repairs a get or proves supplier ownership. Run
`python3 test-stock-rm.py` and `python3 test-stock-rm-trace.py` offline.

### v125 parent suspend comparison

Apply the [v124 checks](#v124-first-worker-conflict) first. For a
non-idle conflict reporting the display parent as suspended, check
for one WS line immediately after the complete SD block. Strip log
prefixes and pipe all VO, WR, WC, SD and WS lines from that capture
in order to `python3 decode-stock-worker.py --sweep`. Keep PO separate.
If WS is absent, use the earlier decoders only. Missing detail cannot
establish a different task.

The comparison requires the first conflicting event, a successful
worker get with one pending check, no shared veto and a valid suspend
history. The selected sweep must pass its layer checks, start before
the worker and end strictly inside the get before the conflict. No
later sweep can begin before that conflict. A later incomplete sweep
invalidates the comparison. Reject ties across the compared markers,
partial records and inconsistent counts or layer masks.

WS gives the one-based sweep index and total, the gap in microseconds
from its final marker to the conflict and whether the two numeric task
IDs match. The collector does not print the conflicting ID. A match
cannot rule out task ID reuse or interrupted context. It does not
identify a PM request, establish cancellation as the cause or authorize
a reference drop. The worker path stays unavailable in both cases.
WS is direct-console detail only.

Run `python3 test-stock-parent-suspend.py` for the ambiguous histories.
Pass the private work directory as its only argument to recheck both
v124 copies. Use `python3 test-stock-ws-trace.py` for comparison
controls and `python3 test-stock-worker.py` for decoder checks.

### v124 first worker conflict

Start with the [worker capture checks](#v122-worker-resume). Use the
normal decoder for success and [diagnostic mode](#v123-worker-rejection-diagnostics)
for a refusal. Only an `rpm-task` refusal can have a WC line immediately
after WR. Require matching copies where available. From that one capture,
strip log prefixes and pipe every VO, WR and WC line in original order to
`python3 decode-stock-worker.py --conflict`. Exclude the optional PO line.
This direct-console detail adds no recovery relay records.

WC describes the first conflicting runtime PM record inside the worker
get. The timestamp is in boot microseconds. The CPU and task class
describe the interrupted context. Only an exact idle prefix yields
`idle`. A positive foreign task is `other`. Neither identifies the
initiator. An invalid zero prefix or out-of-range CPU suppresses the
detail without allowing a later event to replace it. The prior count
is the number of selected worker samples already recorded. The foreign
event never enters the worker sequence or the four reset and enable
windows.

Roles B and D denote backend and parent, 0–3 the indexed domains,
H the DSI host, Y the PHY and M the display SMMU. E is a resume entry.
R, A, P and D describe resuming, active, suspending and suspended
status. X, I and S denote resume, idle and suspend returns. Unrecognized
records use a question mark for both fields. No raw device string,
symbol or return address is copied.

The timing decoder requires one successful worker get with a pending
check, strict interior time and no tie with any VO event. A clipped,
missing or inconsistent WC leaves the refusal intact. Never infer
causation, supplier activation, pairing or a reference drop from it.

Run `python3 test-stock-worker-conflict.py` for the ambiguous histories.
Pass the private work directory as its only argument to recheck the two
v123 copies. Run `python3 test-stock-wc-trace.py` for the collector and
`python3 test-stock-worker.py` for strict decoder tests.

### v123 worker rejection diagnostics

Run `python3 test-stock-active-parent.py` for the two-cycle regression.
Add the private work directory as its only argument to compare the
tagged v122 console with the Android copy. The test checks the first
enable separately from the worker. Run both [worker tests](#v122-worker-resume)
to check their interaction, including a later shared stack failure.

Apply the v122 capture checks first. A successful WR still requires
the entire VO block and the normal decoder. For a rejected WR, check
there is exactly one worker summary. Strip its log prefix and pipe
only that line to `python3 decode-stock-worker.py --diagnostic`.
An absent row, a bare legacy refusal or a clipped line gives no reason.
The direct console diagnostic is outside the recovery relay.

The first worker parsing error survives later faults. Otherwise the
collector reports the first failed structural check in validation order.
The final counts give selected runtime PM samples (n, capped at 36)
and matched entry frames (stack, up to three). The shared bit reports
the independent veto at emission, even when a worker error came first.
A complete worker sequence can therefore be rejected by later activity.

The backend-active and parent-active reasons identify only exact
two- and six-sample shapes with no supplier stack or shared veto.
Neither proves supplier activation. Empty means no selected sample
inside the bracket. Never infer a worker path from a reset or enable,
or use a refusal to release a reference.

### v122 worker resume

Start with the [v120 caller checks](#v120-vblank-ownership), the
[v121 return checks](#pm-outcomes-after-an-idle-rejection) when
applicable and the independent four-get supplier decoder. Require
the expected tag, complete frame and profiles, matching direct copies
where available and stable supplier structure. Keep the four reset
and enable windows intact. Never splice in a fifth group.

For one worker, strip log prefixes and select every VO and WR line in
order from that capture. Pipe them to `python3 decode-stock-worker.py`.
The direct-only WR line follows VO and the optional PO line. No worker
means no measurement. A refusal, tied VO timestamps, missing pending
check or conflicting copies leaves worker attribution unavailable.

The worker call and return in D1 `vs_drm.ko` bracket up to 36 selected
resume events, enough for all seven suppliers and both outer devices.
Overflow withholds the entire summary.
Missing stack headers can invalidate the shared entry checks. The
collector checks sibling groups before reducing them
to the backend, parent and supplier at index zero. It requires the
existing entry, supplier and parent stack sequence at that supplier.
A transition through resuming and active with return zero differs from
an already-active return of one. Both require a successful worker get
and complete outer returns. The decoder lists disable markers inside
the bracket independently. An interrupted task can share a task ID.
No marker identifies a work generation, vote, reference drop or
physical power state.

Run `python3 test-stock-worker-trace.py` for the C replay and
`python3 test-stock-worker.py` for strict decoder tests.

### PM outcomes after an idle rejection

The v121 collector reuses the existing raw and normalized
return probes in `vs_drm.ko`. It adds no recovery relay records.
On a PU task rejection with a valid PZ summary, one direct-console PO
line follows VO. Other paths omit PO. An older capture without PO
cannot establish how many raw errors occurred.

Apply the [v120 checks](#v120-vblank-ownership) first. Compare copies
from the same verified boot, strip log prefixes and select only the
PU, PZ and PO lines in capture order. Pass exactly those three lines
to `python3 decode-stock-pm-outcome.py` on standard input. Preserve
the original PU rejection. Reject missing, repeated or inconsistent
summaries. The shared stream is limited to 96 observations.

Each vector counts all contexts at its own site, in order of total,
zero, positive, Linux -EAGAIN, -EINVAL and other negative returns.
Even equal totals cannot pair raw and normalized observations, assign
an idle event to a caller or prove a decrement. A normalized zero
alone cannot clear an ownership fault.

### v120 vblank ownership

Run `python3 test-vblank-cancellation.py` for the offline branch replay.
Optionally pass the private work directory to compare the verified
v119 and v120 captures separately. See the [replay limits](../TRIALS-M1.md#offline-cancellation-replay-after-v120).

Follow the [v119 checks](#v119-backend-release-callers) on a fresh
capture. The new direct-console VO rows follow PC immediately.
They are outside the recovery relay. Compare both log copies in
order where available. Keep VO separate from the panel, acquisition,
release and caller decoders. Never join separate boots.

Strip only log prefixes. Feed the PC summary followed by the entire
VO block to `python3 decode-stock-vblank.py --with-callers`. Require
the same idle and positive-task counts for the three shared put sites.
A mismatch invalidates the comparison. If PC is unavailable, the VO
block alone can be decoded without that option for independent
observations only. Preserve both failure reasons. Missing profile
coverage, trace loss and malformed arguments invalidate the capture.

The last VO row must confirm the count and all 15 profile bits,
including for zero activity. The 65th event, invalid time, unknown
idle context or invalid decision value withholds the entire history
and reports the first obstacle. A clipped PH log cannot evict VO
records. Compare only the portion of PH that survived.

* **Enable.** Check the prior enabled flag and get-if-active result.
  A nonpositive result takes the queue path. Distinguish the queue
  site from the low bit returned by the queue operation. A false
  result does not establish that no worker exists.
* **Worker.** The worker can start before the queue call returns.
  Check its synchronous get result and the pending bit observed
  under the lock. A clear bit takes the worker release path. Report
  that branch and its helper result separately. A failed get leaves
  ownership unresolved even when the pending bit is set.
* **Disable.** A pending enable takes the cancellation path. Otherwise
  check whether the enabled bit was already clear and inspect the
  temporary get result. A positive get normally leads to both disable
  put sites. A nonpositive one skips the first. Only the final put
  has an unambiguous return site here. Report signed helper results
  separately from raw runtime PM outcomes.

The pinned D1 `vs_drm.ko` probes sample registers only. Ring order,
a task ID, a pending bit and the idle prefix cannot identify a work
generation. Leave ties and interleaving unresolved. Never infer a
reference drop, retry a put or reopen rejected PU timing from VO.

### v119 backend release callers

Follow the [v118 checks](#v118-zero-task-release-diagnostics) on the
fresh v119 boot. The direct console must contain exactly one PC row
immediately after the last PU or PZ row. Compare both log copies in
order where available. PC is outside the recovery relay. Never use a
missing summary as evidence of zero activity. Keep PC out of the
acquisition, release and zero-task decoders. Preserve all PU and PZ
rows and their original checks.

Strip only the log prefix and feed the PC row to
`python3 decode-stock-callers.py`. Check the full 18-site profile,
both vectors and the combined 96-hit cap. Profile bits indicate valid
coverage even at zero hits. Counts come from the captured ring.
A missing or duplicate profile, a miss, an undercount or malformed
probe data invalidates the frame. An unavailable PC row reports the
first obstacle and one-based caller ordinal. Reject partial results.

* The pinned D1 `vs_drm.ko` probes read only the selector register
  at direct call branches. The decoder names the sites. Compare
  `pc_b` and `pc_c` separately. The second disable branch can run
  without the first. Include the enable worker, writeback and other
  branches in the comparison.
* Idle means the exact D1 idle prefix. Task means a positive task ID.
  Both describe the interrupted context. Neither establishes who
  scheduled the work, interrupt identity or a completed helper call.
  Do not match hits to PU/PZ by count, CPU or timing, infer a dropped
  reference, or reopen a rejected release comparison.

### v118 zero-task release diagnostics

Apply the [v116 checks](#v116-backend-power-releases) to the current
tag, direct console, independent profile, frame join and Android copy.
Check all release records from one boot in their original order.
The new PZ record is direct-only. Neither it nor a PU record belongs
in the independent acquisition decoder. Never combine boots.

* Ordinary PU calls and failures other than a first task-ID rejection
  must have no PZ record. Use the existing checks. Never discard an
  unexpected PZ to obtain a successful release comparison.
* When PU reports `reason=tid`, require exactly that marker followed
  by one PZ record. Feed all PU and PZ lines, stripping only log
  prefixes, to `python3 decode-stock-zero.py`. Missing, extra,
  conflicting, reordered or clipped records invalidate the diagnostic.
  Legacy v117 markers alone cannot supply counts.
* On success the PU marker gives the first zero-task ordinal, site,
  CPU, time and flags. PZ total includes all nine sites across all
  tasks. Its three counts describe only exact D1 idle-prefix hits
  at put, raw and norm, respectively. They need not be equal.
  The decoder checks totals, the shared 96-event cap, site bounds,
  profile coverage and feasibility after the first rejection.
* On failure PZ reports the first obstacle and its original ordinal.
  Check order is capacity, rounded time, put flags, idle format and
  caller boundary. These checks continue after PU stops collecting
  rows. A zero-task caller boundary or unknown task-zero format is
  never a helper observation. Both PZ forms require a final `end`.
  Malformed probe fields, profile errors and trace loss still reject
  the frame before any summary can be emitted.

A decoded PZ result **never** authorizes a release comparison.
Do not subtract idle counts, pair observations, assign a caller,
infer interrupt context, or establish that a reference was dropped.
Keep the original PU rejection even when the summary is valid.

### Backend release diagnostics after v116

The original `PU unavailable` carries no cause. New collectors append
one diagnostic to that marker in place of all release rows. Both decoders
still fail the release comparison. Check the independent acquisition
stream separately. Never merge partial release data across boots.

* `empty` means no release sites in the captured ring. Row zero and the
  dash site denote absence. A nonzero profile mask means at least one
  site had hits in the broader profile. It does not establish ring loss.
* Otherwise the first rejected PU row (one-based) records its site, CPU
  and rounded microseconds. The checks run in order: `limit` at row 97,
  `tid` for no task identity, `time` for a rounded value reaching 120 s,
  then `flags` for an unexpected put argument. Only `rp_put` supplies
  hexadecimal flags. Other sites and empty captures use zero.
* The nine ring counts and profile bits (low bit first) follow
  `put,raw,norm,rs,re,ds,de,os,oe` with the common `rp_` prefix.
  Counts include rejected and subsequent records, saturating at 99.
  The profile mask records nonzero hits after the normal profile checks.
  A malformed event, missing profile site, missed probe, undercount or
  raw time outside the trace window still invalidates the whole frame.

These direct diagnostics do not enter the recovery relay. The
[original trial](../TRIALS-M1.md#attended-v116-backend-power-releases)
cannot be reclassified from the marker alone.

### v116 backend power releases

Follow the [v115 checks](#v115-dsi0-resume-entry-paths) with the new
tag and matching signed bundle. PU rows belong to the same direct
capture. Keep them out of the v115 decoder when running that check
alone. Never combine boots. PU rows are outside the recovery relay.

1. Check direct console identity, independent profile, integrity and
   frame result first. Strip only log prefixes. Feed all PU rows in
   order to `python3 decode-stock-puts.py`. Each release has flags,
   a signed raw result and a helper result. The D1 helper in
   `vs_drm.ko` maps -EAGAIN to zero. Preserve both values. A negative
   normalized result is a failed call even if the rows decode.
2. Require the caller pair on the same task around the helper to
   attribute reset, disable or power-off. CPU migration is allowed.
   Leave unbracketed puts unattributed. Refuse clipped or nested calls,
   mismatched returns, zero task IDs and unknown flags. More than 96
   events makes the entire PU stream unavailable.
3. For a joint comparison feed the v115 input plus PU in original
   order to `python3 decode-stock-release-window.py`. Each get return
   and each OFF send and reply is compared with the whole reported
   put interval. Times rounded to the same microsecond stay unresolved.
   A changed acquisition sequence leaves this comparison inconclusive.
   Report standalone PU observations separately if valid.

These markers describe software requests. Other backend users can
interleave. Do not assign a put to a specific acquired reference by
time, infer supplier release from backend idle, or release resources
on this evidence.

### v115 DSI0 resume entry paths

Follow the [v114 checks](#v114-dsi0-get-windows) including the tagged
direct console, independent profile, frame and Android copy checks.
Include RS with the existing diagnostic rows in capture order. Run
`python3 decode-stock-resumes.py < rows.local` on this private input.
A relay alone cannot provide these rows.

On the stopped private frame instance, account for both stacks.
The existing DSI0 mailbox trigger still covers ON and OFF. A second
trigger on rpm_resume selects only `genpd:0:f600000.dc9x00`, regardless
of call flags. Setup must succeed for both. Cleanup removes both from
the owned instance. The collector pairs a header with the immediately
preceding trigger on that CPU and requires the same task. Later task
migration is allowed. Outside-get stacks consume trace capacity but
cannot fill a get slot.

RS carries the get ordinal, task, one-based flattened RM entry index
and ESP classification. E is the outlined D1 resume entry site,
S the supplier recursion and P the parent recursion. Check adjacent
raw frames in unwind order before filtering. The ON callback's CSP
sequence remains independent. Never export stack text or addresses.
Each extra stack costs one counted header in both renderings and up
to 128 continuation lines in the normal rendering. Keep the 8,192
entry and 131,072 line limits. The four short RS rows are direct
diagnostics and do not enlarge the recovery relay.

Require four paths in reset, enable, enable, reset order. Each must
join a successful index-zero resume before the controller callback.
Require ON joins for gets 1, 2 and 4 and a complete vote-free third
get. A changed sequence, unavailable RS, missing header, unknown
continuation in the triple, event loss, conflicting timing or failed
second rendering leaves this test inconclusive. Never infer ESP from
the get flag or the ON stack. Report `supplier_entry_paths` separately
from `named_chain_confirmed`. Stable structure with unreadable flags
can support execution evidence while strict confirmation stays false.
No result proves lasting ownership, electrical state or safe release.

### v114 DSI0 get windows

Follow the [v113 checks](#v113-dsi0-supplier-identity) for one tagged
direct console including the independent frame, profile and Android
copy checks. Keep OP, PV, RP, LP, DX, PH, RM, ST, SL, SF, GT and NT
payload lines in order after removing log prefixes. Use
`python3 decode-stock-gets.py < rows.local` for v114. Keep the inputs
and output private. The recovery relay omits this detail. Never
combine boots or substitute a synthetic clock or stock A observation.

**Topology.** ST still requires the runtime flag to be enabled. SL
reports structure before and after the capture and the subset stable
at both samples. Bit 0 checks the backend parent. Bits 1–4 check
domain indices 0–3. The readable and enabled pairs cover only domain
bits, before then after. SF gives one character per domain at each
sample. S means incomplete structure, L an invalid or inaccessible
attribute, D a denied open, O another open error and R a failed or
malformed read. Only 0 and 1 are known flag values. A stable link
with an unreadable flag cannot pass strict confirmation.

**Acquisitions.** GT records up to eight gets independently of the
panel history. Each row gives reset (R) or enable (E), task, first
one-based RM sample and count, four microsecond times and two return
values. The times cover get entry, parent callback entry and exit,
and get return. Both returns must succeed. Require RER or REER,
contiguous coverage of every RM sample and agreement with RP and
the visible PH prefix. Require three complete ON joins with CSP
stacks, each clear of adjacent OFF transactions. In REER the second
enable must have complete resume nesting and no vote between its
boundaries. It must fall inside the second ON interval, before lane
exit when present and before the shutdown poll. Report that get
separately. A missing send alone cannot identify a power holder.

**Clock.** The collector closes the normal iterator and checks the
stopped private instance, context and event metadata before selecting
raw formatting for a second read of the same trace. It checks up to
8,192 records and 256 names against their ordinals, event IDs, tasks,
CPUs and rounded times. Count each stack header once. Require strictly
increasing nanoseconds even for other events. Restore and verify normal
format before accepting the second read. No raw payload is logged.

Each GT ns field has four three-digit hex residuals. NT gives up to
32 residuals per row for all flattened RM samples followed by the
12 DSI0 PV endpoints in retained order. Recover each timestamp as
`1000 * us - 500 + residual` with residual in 0–999. Preserve the
ordinary frame report if raw evidence fails. A dash in GT and an NT
failure reason indicate missing precision. Reject incomplete windows,
loss, unknown formats, clock conflicts and real ties. Never infer
nanoseconds from row order. The v112 decoder can still check its own
rows separately without granting v114 confirmation.
