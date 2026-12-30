<!-- SPDX-License-Identifier: MIT -->
# Grizzly M1 trial log · Stock Composer and UFS

[Current plan and safety gates](BRINGUP-M1.md) · [Hardware and recovery trials](TRIALS-M1-HARDWARE.md)

These records use the stock RAM fixture version numbers. A build entry
describes offline checks. Only attended entries report phone results.

- [Composer fixture](#offline-d1-ram-composer-fixture), [vendor manager](#attended-d1-composer-v71-trial) and [publication](#attended-d1-composer-v78-property-handoff-trial)
- [Frame retention](#offline-d1-composer-v79-frame-retention) and [Fastboot return check](#attended-fastboot-return-check-after-v80)
- [Both lane writes](#offline-d1-v81-dual-lane-delivery), [NOP OUT](#offline-v83-d1-nop-out-timing) and [shutdown](#attended-v84-cpu-0-idle-and-irq-result)
- [v92 result](#attended-v92-runtime-pm-result), [v93 build](#offline-v93-first-resume-and-idle-exit) and [rescue tracing](#offline-rescue-tracing-after-v92)
- [Collector ordering recheck](#offline-composer-retention-recheck-after-v93) and [v94 Composer retention](#offline-v94-composer-frame-retention)
- [v94 frame-start and fence](#attended-v94-composer-frame-start-and-fence) and [mainline comparison](#offline-v94-frame-start-and-mainline-scanout)
- [Single-frame offline tests](#offline-single-frame-interrupt-and-fence-handling) and [D1 trigger analysis](#offline-d1-trigger-and-shadow-transfer)
- [v95 trigger trace](#offline-v95-trigger-and-shadow-trace), [attended result](#attended-v95-trigger-and-fence-result) and [latch evidence](#offline-v95-latch-evidence)
- [DC9400 transfer contract](#offline-dc9400-transfer-contract), [vblank START and overflow](#offline-d1-vblank-start-and-overflow), [v96 build](#offline-v96-vblank-start-and-overflow), [v96 result](#attended-v96-ufs-lane-timeout), [retry](#attended-v96-retry) and [lane comparison](#offline-v94-through-v96-lane-comparison)
- [v97 rejection](#attended-v97-frame-rejection), [v98 fence](#attended-v98-idle-closes-and-crtc-fence) and [panel wait](#offline-v98-start-ordering-and-panel-wait)
- [v99 TE tracing](#offline-v99-panel-wait-and-te-tracing), [attended wake](#attended-v99-panel-wait-and-te-observations) and [IRQ boundary](#offline-v99-panel-wake-outside-the-frame-start-irq)
- [v100 BE and signal](#offline-v100-be-interrupt-and-independent-crtc-signal), [timeout](#attended-v100-ufs-startup-timeout-before-be-capture) and [retry](#attended-v100-retry-with-independent-be-and-fence-observations)
- [v101 BE entry](#offline-v101-be-entry-and-progress-across-the-panel-wait), [startup timeout](#attended-v101-ufs-startup-timeout-before-panel-capture) and [retry](#attended-v101-retry-with-no-be-entry-through-re-enable)
- [v102 preparation](#offline-v102-panel-preparation-and-runtime-resume), [attended handoff](#attended-v102-panel-handoff-and-resume-with-a-rising-te-wake) and [fence delivery](#offline-v102-handoff-and-crtc-fence-delivery)
- [v103 sends](#offline-v103-fence-sends), [attended result](#attended-v103-frame-start-send-and-later-software-delivery) and [panel ordering](#offline-v103-software-delivery-and-panel-wait-ordering)
- [v104 initialization](#offline-v104-panel-initialization), [saved replay and stopping rule](#offline-v104-saved-replay-and-stopping-rule) and the [v104 runbook](BRINGUP-M1.md#v104-runbook)

###### Slot B feasibility for tracing the stock Composer ISR

The saved revised `--dc-be-trace` boot proves that the D1
probe can arm with the NV guard active. The guard passed at
4.118647 s, the trace armed at 4.142954 s, and the 90-second
timer requested the warm return. The probe at
`vs_drm:dc_hw_get_be_interrupt+0x98` copies the result already
in `w0` after the stock read of `0x0f680008`. It adds no
MMIO. This boot used the inventory PID 1 and the scoped DTBO
with both DSI hosts and PHYs disabled. It never starts Android
or Composer, and the saved trace has zero pending samples.
Extending its capture window would still leave Composer absent.

The D1 Composer HAL normally runs from
`/vendor/bin/hw/android.hardware.composer.drm-hwc3-service`.
The exact factory vendor ramdisk's
`first_stage_ramdisk/system/etc/fstab.malibu` selects the
logical Android partitions by active slot. It also mounts
the unsuffixed physical `metadata` at `/metadata` in first
stage and `userdata` at `/data` later. Both are configured
for writable mounts and marked `formattable`. Slot B selects
the logical Android images but does not isolate those shared
partitions. The current NV guard makes the five UFS parents
read-only and checks for mounts and holders. Handing off to
unmodified factory init with these guards cannot provide its
normal writable Android storage environment.

No existing guarded slot B fixture can combine the ISR probe
with a normal stock Composer modeset. A separate RAM-backed
Android environment would have to supply the writable Android
paths and prove that it starts the exact D1 Composer, completes
a modeset, and leaves the physical guard and independent timed
return in force. Its trace would need to retain the existing
ISR sample and correlate it with the stock IRQ and fence.
Such a sample would describe stock's powered path and would
not qualify mainline wrapper-and-BE-only access. No fixture was
built or booted for this check. Mainline frame-start remains
masked, and the mainline BE pending, DSI0 host and PHY TX reads
remain disabled.

###### Offline RAM-backed D1 Composer feasibility

The retained D1 Composer ELF (build ID
`15624aeacf413834366f43c4a1b02941`) requests
`/system/bin/linker64` and has 34 direct shared-library
dependencies. Its imports include Binder service registration
and thread-pool startup, Android property lookups,
`GraphicBufferMapper` buffer import, and `drmModeAtomicCommit`.
The factory vendor inventories list `drm_hwc3.rc`,
`drm_hwc3.xml`, the Pixel gralloc allocator service and the
mapper manifest. The factory file contexts label the Composer
and allocator executables for their respective HAL domains.
The saved stock modeset was a mode-bearing `PresentDisplay`
through the existing SurfaceFlinger/Composer connection.
Launching the Composer binary alone does not reproduce that
transaction or supply the matching allocator, mapper and client.

The current guarded boot cannot simply mount D1 logical
volumes from physical `super`. The guard checks mounts and
block holders across the UFS topology, and a device-mapper
stack backed by `super` would add a holder. A RAM fixture
would need matching read-only D1 userspace inputs, including
the linker and active APEX libraries, Binder service manager,
the graphics HALs and the stock SurfaceFlinger client. It
would need writable Android paths in RAM and a restricted
init service set. In particular, the UFS block guard does
not cover RPMB, so storageproxyd and unrelated stock services
must not start.

The factory member inventory gives 8,178,987,008 bytes for
`system`, `vendor`, `system_ext` and `product` images alone,
before either DLKM image or writable runtime space. This is
the archive member total, not a measured RAM footprint. The
earlier USB RAM-root trial took about five minutes to receive
and verify 3,081,094,118 bytes. Preloading the full D1 image
set over that path is therefore not qualified for the
existing 90-second stock return window. The independent
return helper survived an Omarchy root switch, but its
survival across Android init and policy setup is unverified.

A reduced display userspace payload is the remaining RAM
candidate. Before packaging it, resolve the exact D1
transitive linker, APEX, init and VINTF dependencies for the
allocator, mapper, Composer and SurfaceFlinger, then measure
the payload and RAM budget. Keep the physical UFS guard and
independent return active across handoff. The pass condition
is a real mode-bearing atomic commit from the stock client,
followed by the matching CRTC out-fence signal within the
BE IRQ invocation that contains the existing
`dc_hw_get_be_interrupt+0x98` sample. Retain a bounded,
loss-checked trace. The probe only copies the returned value
from `w0`. No additional DRM client, MMIO operation or
mainline IRQ unmask is needed. No guarded Composer-capable
fixture was established by this offline check.

###### Exact D1 display userspace and 90-second budget

The saved CP4A.261105.040.D1 stock bugreport retains the
generated linker configuration and live VINTF fragments.
Its init and Binder logs resolve the following display
startup chain.

| Component | Exact D1 evidence |
| --- | --- |
| Binder and runtime | `servicemanager` starts at 2.789 s and `apexd` at 6.042 s. PID 1's mount list shows the `com.android.runtime` EROFS APEX. |
| Composer | `drm_hwc3.rc` starts `vendor.hwcomposer-3` at 6.571 s from `/vendor/bin/hw/android.hardware.composer.drm-hwc3-service`. `drm_hwc3.xml` declares AIDL v5 `android.hardware.graphics.composer3.IComposer/default`. It registers at 6.635 s. |
| Gralloc allocator | `pixel.gralloc.allocator-service.rc` starts `pixel.graphics.allocator-aidl` at 6.587 s from `/vendor/bin/hw/pixel.gralloc.allocator-service`. `manifest_allocator_aidl.xml` declares AIDL v2 `android.hardware.graphics.allocator.IAllocator/default`. It registers at 6.615 s. |
| Gralloc mapper | `manifest_mapper_framework.xml` declares native `mapper@5.0/pixel`. Composer imports buffers through `GraphicBufferMapper`. The actual mapper ELF and its dependencies are missing from the retained inputs. |
| SurfaceFlinger | `surfaceflinger.rc` starts `/system/bin/surfaceflinger` at 6.648 s. SurfaceFlinger finds Composer at 6.890 s, Composer finds the allocator at 6.890 s, and SurfaceFlinger finds the allocator at 7.430 s. Its dump identifies Vulkan Graphite RenderEngine and its saved stack names `/vendor/lib64/hw/vulkan.powervr.so`. |
| Other service edges | Composer looks up Pixel display AIDL v24 `com.google.hardware.pixel.display.IDisplay/default`. SurfaceFlinger looks up the Android Power HAL. The saved boot confirms those lookups. Their necessity for the first modeset remains unverified. |

The Composer executable is 2,835,848 bytes. Its direct
`DT_NEEDED` set, grouped here by function, is:

- Graphics and buffers: `libdrm.so`, `libui.so`, `libsync.so`,
  `libdmabufheap.so`, `libgralloctypes.so`,
  `android.hardware.graphics.composer@2.1-resources.so`,
  `android.hardware.graphics.composer@2.2-resources.so`,
  `android.hardware.graphics.composer3-V5-ndk.so`,
  `android.hardware.graphics.mapper@4.0.so` and
  `android.hardware.graphics.common-V7-ndk.so`.
- Binder and platform: `libbinder.so`, `libbinder_ndk.so`,
  `libhidlbase.so`, `libcutils.so`, `libvndksupport.so`,
  `libprocessgroup.so`, `libbase.so`, `libutils.so` and
  `liblog.so`.
- Display and system interfaces: `com.google.hardware.pixel.display-V24-ndk.so`,
  `android.hardware.drm.common-V1-ndk.so`,
  `android.frameworks.stats-V2-ndk.so`, `pixel-power-ext-V1-ndk.so`,
  `android.hardware.power-V2-ndk.so`, `android.hardware.thermal-V3-ndk.so`,
  `pixel_stateresidency_provider_aidl_interface-ndk.so`,
  `libhwc_flags.so`, `libhwc_xrr_flags.so`, `libperfetto_c.so`
  and `libprotobuf-cpp-full-6.33.5-absl20260526.so`.
- Runtime: `libc++.so`, `libc.so`, `libm.so` and `libdl.so`.

The process stacks give additional path-qualified evidence.
All three use `/apex/com.android.runtime/lib64/bionic/libc.so`.
SurfaceFlinger also has frames in the system copies of
`libbinder.so`, `libc++.so`, `libgui.so`, `libperfetto_c.so`
and `libutils.so`. The allocator has frames in the system
copies of `libbinder.so` and `libutils.so`. Composer's
stack includes `/vendor/lib64/libdisplaycolor.so`, which
does not appear in its direct `DT_NEEDED` set. Its stacks
show distinct system and vendor copies of `libbinder.so`
and `libutils.so`. Resolve the package against D1's
`/linkerconfig/ld.config.txt` for the system, vendor,
SP-HAL and runtime APEX namespaces.
The legacy mapper library in Composer's
`DT_NEEDED` set and the declared native Pixel mapper are
both dependency leads. The retained artifacts do not include
the allocator or SurfaceFlinger ELFs, their full process maps,
or the factory logical-image contents needed to resolve the
transitive and dynamically loaded files.

In the stock snapshot SurfaceFlinger, Composer and the
allocator used 130,568, 18,058 and 1,714 KiB PSS respectively.
Their 150,340 KiB sum describes the running processes only.
It cannot size the archive, RAM filesystem, boot services or
graphics buffers. The smallest complete package is still
unmeasured.

For an initial transport budget, the earlier RAM trial
received and verified 3,081,094,118 bytes between USB-ready
at 9.449 s and image verification at 298.151 s. That works
out to about 10.67 MB/s across transfer and verification.
At that rate and the same USB-ready time, the 90-second
deadline leaves about 860 MB of wire bytes if it is spent
entirely on transfer and verification. A planning cutoff
at 60 s leaves 30 s for handoff, modeset and trace export
and reduces the budget to about 540 MB (515 MiB). These are
estimates from the prior payload, not measured limits for D1
Android. The full four-image archive member total is about
9.5 times the transfer-only budget on that path.

The next sizing step needs the verified exact D1 logical
images locally. Resolve path-qualified ELF dependencies
and the selected APEX, init, VINTF, mapper and Vulkan inputs
from those images. Measure the resulting compressed transfer
and expanded RAM footprint separately. Keep the physical NV
guard, independent timed return and mainline frame-start
mask in force. No bundle or phone operation was performed.

###### Measured D1 RAM display payloads

Downloaded the exact CP4A.261105.040.D1 factory members
`system`, `vendor`, `system_ext`, `product`, `system_dlkm`
and `vendor_dlkm`. All six passed their ZIP CRC and the
corresponding AVB SHA-256 hashtree. The three retained vbmeta
signatures and both chained keys verified. The extracted
Composer matches the earlier binary's SHA-256. SurfaceFlinger,
the Pixel allocator and the PowerVR Vulkan driver match the
build IDs in the saved stock capture. The factory native
mapper is `/vendor/lib64/hw/mapper.pixel.so`.

Resolved the ARM64 ELF dependencies against the stock D1
linker namespaces. The selected roots include the Pixel
mapper, PowerVR Vulkan, and the display color, panel and
ambience libraries named by Composer. The measurement includes
Android init and Binder userspace, stock service definitions,
SELinux and VINTF inputs, the signed Runtime APEX, the
PowerVR firmware, and factory CGYDA display resources. The
boot animation set also needs the signed i18n APEX. Both
graphs resolved every static ELF dependency for the selected
roots. Dynamic behavior and startup remain untested.

| Measured userspace set | Entries | File bytes before compression | tar + zstd -3 bytes |
| --- | ---: | ---: | ---: |
| Display stack without boot animation | 325 | 186,284,924 | 70,223,207 |
| Display stack with stock boot animation and assets | 509 | 307,924,643 | 119,733,141 |

The first set is the smallest measured candidate. It has
no demonstrated trigger for a real stock modeset. The second
includes the stock boot animation client and assets. That
gives SurfaceFlinger a source of frames, but does not prove
a mode-bearing commit. The exact driver modules active in
the stock capture, `rust_binder.ko` and `pvrsrvkm.ko`, add
4,175,466 file bytes or 1,029,698 bytes as a separately
compressed archive. The GPU module's eight declared module
dependencies are present in the retained factory vendor
kernel ramdisk. The driver archive is distinct from the
userspace sizes above.

At the earlier 10.67 MB/s effective receive-and-verify
rate, the two sets including the module archive would take
about 6.7 s and 11.3 s respectively. With USB ready at the
earlier 9.45 s benchmark, verification would finish at about
16.1 s or 20.8 s, leaving roughly 74 s or 69 s before the
90-second return. Both fit the estimated transfer budget.
These measurements did not run Android init, measure live
RAM use or time an atomic modeset.

The stock init scripts mount persistent storage and can
write display mode state to `misc`. A fixture needs a
restricted service startup, private RAM-backed writable
paths, and the existing NV guard and independent return
across handoff. The pass remains a stock mode-bearing
commit with the matching fence in the BE IRQ containing the
existing pending sample. Keep mainline frame-start masked.
No boot bundle, new MMIO, reboot or flash was performed.

###### Offline D1 RAM Composer fixture

Built a private five-image slot B bundle and a separate
123,929,245-byte RAM payload. The payload includes stock
boot animation and its assets, the Runtime and i18n APEX
images, and the exact ANGLE and PowerVR EGL implementations
selected by the D1 properties. The fixture uses the audited
rescue board tree with the same DP-off overlay that previously
registered the stock DSI0 connector.

The known ABL initrd window is 64 MiB. The signed inventory
ramdisk pins the payload's length and digest, and the stock
ACM gadget receives it once into RAM after the NV guard.
The receiver verifies the hash before accepting the payload.
The sender requires the matching fixture handshake. The
fixture then disconnects the gadget, rechecks the guard,
mounts the two RAM-backed APEX images read-only, and
prepares a private `/dev` without physical block nodes.
The independent return timer requests a warm restart at
90 seconds. A failed precondition parks PID 1 for the timer.

The restricted Android init starts logd, servicemanager,
the stock Pixel allocator, Composer, SurfaceFlinger and
stock boot animation. It stages data and metadata paths in
RAM and skips the factory mount, modem and storageproxy
startup scripts. The stock display driver supplies MMIO
through its normal operations. The trace adds no MMIO
or extra DRM client.

The trace arms before loading exact D1 `vs_drm.ko`.
It copies the return value already in `w0` at
`dc_hw_get_be_interrupt+0x98` and samples the stock
atomic ioctl, mode property and fence events. At 80 s the
collector exports a bounded, loss-checked summary to ramoops
under the enforcing stock policy. A complete witness requires
a successful non-test mode-bearing Composer ioctl and a
matching CRTC fence signal in the same BE IRQ invocation
as the pending sample with bit 0 set. Mainline frame-start
stays masked.

| Artifact | SHA-256 |
| --- | --- |
| `init_boot.img` | `63673068a672047fcfae6e3d388305b7570527bf37f848d7ae4418aa94ab39b2` |
| `dtbo.img` | `5de69d7cb7ba8ff2844182c5f3bb1797c7c21a0aca209b524c650560ab8b1cd1` |
| RAM payload | `2a1ee3e0ed9d76192ad84d59457c53c55513eaa50beaa1c4619bd739c569d090` |

The five image hashes, AVB descriptors, scoped B0 merge,
ABL bounds and archived slot-fit checks passed. The exact
BusyBox receiver passed a full local socket transfer and
rejected equal-length corruption. Trace replay covered
success, failed ioctls, unrelated fences, wrong IRQ CPU
and trace loss. A local QEMU boot of the exact D1 kernel
and unchanged enforcing policy verified the collector's
transition from the kernel domain to init, tracefs access
and trace freeze. The Bionic linker smoke test on the
generic ARM64 container exited with SIGILL, leaving
Android service startup, ACM transfer rate and the modeset
unverified on Grizzly. No phone operation was performed.

###### Attended D1 RAM Composer trial and dispatch correction

On 2026-11-29 the guarded rescue copied all nine NV
partitions privately after leaving stock A. The Mac
independently verified 3,392,151,552 bytes, all hashes,
read-only and unmounted state, and private permissions.
Android stayed off between the rescue and the single
Composer boot. The five slot B images passed staging
and the full 64 MiB vendor boot readback matched.

Ramoops and the newest `SYSTEM_LAST_KMSG` entry both
record the Composer return timer armed at 1.924910 s
and PID 1 refusing the USB2 fixture at 1.927227 s.
The packer had included both `usb2-test` and
`nv-guard-only`. The inventory dispatch rejects that
combination before loading UFS or starting the guard.
The Composer boot received no payload, armed no display
trace and recorded no pending sample or modeset.
The complete ramoops has no `init: starting service` or `storageproxyd`
record; the fixture refused before stock init.

Fastboot returned 103 seconds after the slot B boot
request. The retained kernel log confirms the timer
armed but does not include its restart request. Stock
D1 completed boot on A with enforcing verity and the
original VBMeta digest.

The corrected Composer archive uses the USB2 marker
to select the NV guard and receiver. Replaying the
actual packaged marker dispatch reproduced the original
refusal and confirmed the corrected archive requests
both the NV guard and the restricted receiver. The
rebuilt `init_boot.img` SHA-256 is
`50c06aaa22b4eff3e0a6172a6a0f8e30a389e5b67212728e892979fa4b5b660f`.
AVB, handoff, archived slot limits and all five hashes
passed. The other four images and the RAM payload
match the trial inputs byte for byte. The attended
trial below tested this correction after a fresh rescue
backup. Mainline frame-start remains masked.

###### Attended corrected RAM Composer trial and APEX loop fix

On 2026-11-29, a new guarded rescue copied all nine NV
partitions privately to the Mac. The independent verification
checked all 3,392,151,552 bytes, their SHA-256 digests,
private permissions, and read-only, unmounted device state.
Android stayed off between this backup and one corrected
Composer boot on B. All five staged images passed checks,
including a full 64 MiB `vendor_boot_b` readback.

Ramoops and `SYSTEM_LAST_KMSG` agree that the NV guard
passed for five parent disks and nine targets before the
USB receiver and again after the payload. The high-speed
ACM transfer verified all 123,929,245 payload bytes at
20.619827 s. The fixture verified and extracted the RAM
archive at 26.463339 s, and EROFS mounted the Runtime APEX
on loop0 at 26.494111 s. PID 1 then refused the RAM root at
26.546014 s, before the display trace armed. There is no
ISR pending sample, Composer modeset or matching CRTC
fence from this trial. The independent timer requested the
warm return at 90.004792 s; Fastboot returned with A
selected. Stock D1 booted on A with enforcing verity and
the original VBMeta digest.
The complete ramoops has no `init: starting service` or `storageproxyd`
record; PID 1 refused the RAM root before stock init.

The D1 kernel command line sets `loop.max_part=7`.
The fixture had created loop device nodes with minor equal
to the loop index. With this kernel setting, loop0 is `7:0`
and loop1 is `7:8`, so the second node addressed the wrong
device. The retained log confirms the first APEX mounted
and the RAM-root step failed; it did not report a granular
loop1 error. The revised helper reads each minor from
`/sys/class/block/loopN/dev`, verifies the matching
`/sys/dev/block` link and major 7, then checks the read-only
loop backing file and logs each APEX step separately.

A local VM boot with the exact D1 kernel, `loop.max_part=7`
and both D1 APEX images verified loop0 minor 0 and loop1
minor 8, then mounted and bound both images read-only with
the revised helper. The rebuilt five-image bundle passed
hashes and AVB checks. Its `init_boot.img` SHA-256 is
`d2082ef420c9dc7e4e873bfb4329af3977465770fd495253d0fb7b5d1b46739b`;
the other four images and the RAM payload match the trial
inputs byte for byte. The attended trial below tested this
rebuild after a new verified backup. Mainline frame-start
remains masked.

###### Attended APEX-corrected RAM Composer trial

On 2026-11-29, the guarded rescue saved a new private
nine-partition NV backup after stock A boot. The Mac
independently checked all 3,392,151,552 bytes, the
phone-side and local digests, read-only and unmounted
state, and private permissions. Android stayed off
between that backup and one slot B boot of the rebuilt
Composer image. The five images passed staging and a
full 64 MiB `vendor_boot_b` readback.

Ramoops and `SYSTEM_LAST_KMSG` agree on the following
sequence. The NV guard passed before and after the
123,929,245-byte high-speed USB payload transfer. The
RAM archive passed its digest at 27.215695 s. Runtime
APEX mounted read-only on loop0 minor 0 at 27.268361 s,
and i18n APEX mounted read-only on loop1 minor 8 at
27.342096 s. The pending-read trace armed before
`vs_drm.ko` at 27.983455 s. The stock display driver
probed, registered the DRM device, and bound the CGYDA
panel by 28.583445 s.

The GPU module then reported `Failed to get GPU clk`
and `PVRSRV_ERROR_UNABLE_TO_GET_CLOCK` at 28.861894 s.
PID 1 refused the Composer handoff at 29.112234 s. The
current handoff gate does not identify which individual
device or trace check failed, so the GPU clock error is
strong evidence of a blocker but does not by itself
prove the exact guard that rejected handoff. There was
no restricted Android handoff or modeset. No ISR pending
sample or matching CRTC fence was retained. The
independent timer requested a warm restart at
90.002575 s. After Fastboot returned, the Mac selected
stock A and verified the exact D1 build, completed boot,
enforcing verity, and the original VBMeta digest.
The complete ramoops has no `init: starting service` or `storageproxyd`
record; the GPU clock failure preceded stock init.

The provider and the revised handoff gates are described
below.
The fresh backup predates the subsequent stock A boot,
so another powered trial needs a new verified backup.
Mainline frame-start remains masked.

###### Offline D1 Composer GPU clock-provider correction

The exact D1 `gpu0@700000` node names `gpu_pf_state`
as its clock. Its `clocks` phandle points to
`gpu_pf_state@34809000` in both the stock B0 tree and
the tested slot B display tree. The factory
`vendor_kernel_boot.img` contains `gpu_pf_state.ko`
(SHA-256
`4783d5b3985cec246be39fb5a104b8d2c87452cf7508a1ec42d942a06a064791`).
Its declared dependencies are already in the guarded
module sequence. Stock A has that module loaded and its
platform device bound to `google-gpu-pf-state`. The
hardware-tested Composer inventory omitted it; the
`pvrsrvkm` failure followed that omission. This explains
the missing GPU clock without changing the D1 tree.

The next Composer inventory explicitly loads the exact
factory provider before `pvrsrvkm.ko`. The runtime checks
the provider module, device-tree node and bound driver
through sysfs before loading the GPU driver. Its final
handoff now logs separate failures for private device
setup, trace start, NV recheck and deadline. Device
setup names its failed mount, node or connector stage.
A missing required device names its path. These checks
add no MMIO read or UFS write. The exact D1 module digest,
packaged script, five image hashes, AVB descriptors and
slot fit passed offline. The four images other than
`init_boot.img` match the tested bundle byte for byte.
The new `init_boot.img` SHA-256 is
`383cbdcd60780c2cd0b2569883e3bea20ce5cabfcdc64f6085f8d7edaa2f827d`.
At this offline checkpoint, the image had not booted on
the Pixel. The attended test below took a fresh verified
NV backup and returned through Fastboot to stock A.

###### Attended GPU-clock-corrected RAM Composer trial

On 2026-11-29, after another stock A boot, the guarded
rescue saved a fresh private nine-partition NV backup. The
Mac independently verified all 3,392,151,552 bytes,
phone-side and local digests, read-only and unmounted
state, and private permissions. Android stayed off between
that backup and the single GPU-clock-corrected slot B boot.
All five staged images passed the slot preflight and the
full 64 MiB `vendor_boot_b` readback. Stock A was selected
for both returns through Fastboot.

Ramoops and `SYSTEM_LAST_KMSG` agree that the NV guard
passed before and after the 123,929,245-byte high-speed
USB payload transfer. Runtime and i18n APEX mounted
read-only on loop devices, and the pending-read trace armed
before `vs_drm.ko` at 25.354500 s. The stock display
driver registered DRM and bound the CGYDA panel. The
exact D1 `gpu_pf_state.ko` loaded at 25.718550 s; the
provider was bound before `pvrsrvkm.ko` at 25.942604 s.
The previous GPU clock error did not recur.

The next blocker is the GPU secure channel. `pvrsrvkm`
reached its firmware carveout, then logged
`tipc_create_channel() failed (-2)` at 25.966714 s and
`Failed to initialize secure channel: 1`. Its probe cleanup
warned in `deinit_genpd`; `PVRSRV_ERROR_OUT_OF_MEMORY` is
the final device-creation error after the secure-channel
failure, so it does not establish a memory shortage.
`/dev/pvrsrvkm` never appeared. The restricted runtime
refused at `step=private-dev` at 26.063888 s, before a
Composer modeset, ISR pending read, or CRTC fence. The
independent timer requested the warm return at about
90 s. The Mac then selected and booted stock A and verified
the exact D1 build, completed boot, enforcing state, and
the original VBMeta digest.
The complete ramoops has no `init: starting service` or `storageproxyd`
record; the private-device guard stopped before stock init.

The `-2` is a transport failure before an app connection,
as established by the offline trace below. The latest
backup predates this stock A boot, so another powered trial
needs a fresh verified backup. Mainline frame-start remains
masked; DSI0 host and PHY TX reads remain disabled.

###### Offline D1 Trusty IPC transport correction

In the matching Trusty IPC source, `tipc_create_channel(NULL,
...)` returns `-ENOENT` when `default_vdev` is absent.
`default_vdev` is assigned only when the Trusty IPC virtio
device receives `GO_ONLINE`; the same path creates
`/sys/class/trusty_ipc/trusty-ipc-dev0`. Thus the observed
`-2` precedes any attempt to contact the `gpu_secure`
app. The later device-link warning and final PVR
out-of-memory error follow probe cleanup; neither proves
the app is missing or RAM is exhausted.

The exact D1 `vendor_kernel_boot.img` contains
`trusty-virtio.ko` (SHA-256
`4461072b76a2312f5a569cc95652e840291cedd58d10c1cc73684953ca45835e5b099`).
Stock `modules.load` orders `trusty-core.ko`,
`trusty-ipc.ko`, then `trusty-virtio.ko`. The failed
Composer fixture loaded the first two but omitted the
third. Stock A shows `trusty_virtio` loaded, a bound
`virtio0` under the Trusty device, and the online IPC
class device.

The next Composer inventory adds the factory
`trusty-virtio.ko` after the base IPC module and waits a
bounded five seconds for that online class device before
loading `pvrsrvkm.ko`. It logs a distinct `trusty-ipc`
failure if the transport does not come online. This
change adds no host or PHY TX read, UFS write, or display
commit. The packaged runtime matches the checked source;
the manifest loads `trusty-virtio.ko` before the display
modules, and the exact D1 module hash above was checked
against `vendor_kernel_boot.img`. The five image hashes,
AVB descriptors, slot fit and loader closure passed
offline. The four images other than `init_boot.img` match
the hardware-tested GPU-clock bundle byte for byte. The
new `init_boot.img` SHA-256 is
`794a250a1abd2b8939389e1b53903fb1d03304559ec2e01b279f262ddd603e3b`.
It has not booted on the Pixel. Another attended trial
needs a fresh verified NV backup after stock A boot and
the usual timed return to stock A.

###### Attended Trusty-corrected RAM Composer trial

On 2026-11-29, after the preceding stock A boot, the
guarded rescue took another fresh private nine-partition
NV backup. The Mac independently checked all
3,392,151,552 bytes, local and phone digests, read-only
and unmounted state, and private permissions. Android
stayed off until the single Trusty-corrected slot B boot.
All five images passed staging and a full 64 MiB
`vendor_boot_b` readback. Stock A was selected for both
returns through Fastboot.

Ramoops and `SYSTEM_LAST_KMSG` agree that the NV guard
passed before and after the 123,929,245-byte USB payload.
Runtime and i18n APEX mounted read-only, and the pending
read trace armed before `vs_drm.ko` at 28.362350 s. The
CGYDA panel bound. `trusty-virtio.ko` loaded at
28.368154 s, and Trusty IPC was online before
`pvrsrvkm.ko` at 29.032023 s. The GPU clock provider was
also bound. `pvrsrvkm` connected to the `gpu_secure`
Trusty app at 29.067802 s and sent the signed GPU
firmware image successfully at 29.081375 s. The earlier
clock and Trusty transport errors did not recur.

GPU initialization next failed in `PVRSRVTQLoadShaders`
with `PVRSRV_ERROR_NOT_FOUND` at 29.083593 s. The error
named the missing `rgx.sh.70.3p.2448.1042` fallback;
the driver first requests `rgx.sh.70.3.2448.1042`.
Neither shader was in this fixture. The subsequent
`RGXInitDevPart2` and DRM probe failures followed that
missing resource; the later cleanup warning and memory
leak diagnostics are not evidence of the original fault.
`/dev/pvrsrvkm` did not appear, and the restricted runtime
refused at `step=private-dev` at 29.284162 s. No Composer
modeset, ISR pending read, or matching CRTC fence was
retained. The 90-second timer requested a warm return.
The Mac then booted stock A and verified the exact D1
build, completed boot, enforcing state, and original
VBMeta digest.
The complete ramoops has no `init: starting service` or `storageproxyd`
record; the shader failure stopped before stock init.

The latest backup predates the subsequent stock A boot,
so another powered trial needs a new verified backup.

A read-only check on restored stock A found the bound
`pvrsrvkm` device under DRM, with `/dev/dri/renderD128`
present and no `/dev/pvrsrvkm` character node. The
fixture's private device setup incorrectly required the
absent node. Its next version requires the registered
render node instead; this remains untested on slot B.

###### Offline D1 shader correction

The exact D1 factory `vendor.img` contains
`/firmware/rgx.sh.70.3.2448.1042` (380,212 bytes,
SHA-256 `16e81c74a05092a2d3e126eac99ddf0f2eed1f91cffd7dc5be00d23888e2ecd9`).
It contains no `70.3p` variant. The matching D1
`pvrsrvkm.ko` tries the unmodified `70.3` name first and
only attempts `70.3p` after a load failure. The last log
therefore identifies a missing factory file in the RAM
fixture, not a distinct GPU revision. The packer now pins
the exact shader hash and places it once in `lib/firmware`
beside the signed firmware, where the preceding trial
successfully loaded that firmware. It also removes the
signed firmware's duplicate cpio entry.

An offline repack retained the previous `boot`,
`vendor_boot`, `vendor_kernel_boot`, and `dtbo` images
byte for byte. The signed `init_boot.img` is 8,388,608
bytes, SHA-256 `2b7e1863fd7ad16f2bf4771c04273b332cc20cb1d3a055961868262dcdd82cb4`.
Both firmware files appear once in its inventory and
match their pinned hashes. The slot B capacity and AVB
checks passed. The same image includes the corrected DRM
render-node check. It has not booted on the phone; a new
trial needs a fresh verified nine-partition NV backup and
the usual attended timed return to stock A.

On 2026-11-29, the first approved backup attempt failed.
The five previously verified rescue images staged on B and
the full `vendor_boot_b` readback matched. The rescue
booted once, but its guarded USB reader never appeared
on the Mac, including after one cable reconnect. The
screen remained black. The owner returned it to Fastboot
with the buttons; Fastboot reported `vol down pressed` as
the entry reason. No backup was taken and the shader
fixture was not booted. Stock A was reselected and
completed boot with the exact D1 build, original VBMeta
digest and enforcing SELinux. Direct pstore was absent;
the latest `SYSTEM_LAST_KMSG` entry still contained the
preceding Trusty-corrected Composer boot, so it does not
explain this rescue failure. A new rescue boot needs
separate approval before the shader trial can proceed.

###### Attended shader-corrected RAM Composer trial

The owner approved one rescue retry and one shader-corrected
Composer boot on 2026-11-29. The same rescue booted on B
and its guarded reader copied all nine NV partitions
privately to the Mac. The independent check verified
3,392,151,552 bytes, both checksum passes, read-only and
unmounted state, and private permissions. Android stayed
off between this backup and the Composer boot. The five
Composer images passed staging, slot preflight and a full
64 MiB `vendor_boot_b` readback.

The USB receiver verified all 123,929,245 payload bytes.
Ramoops and the newest `SYSTEM_LAST_KMSG` entry agree that
the guard passed before and after transfer, both APEX
images mounted read-only, and the trace armed before
`vs_drm.ko`. At 26.470755 s the exact
`rgx.sh.70.3.2448.1042` shader loaded; at 26.473885 s
the PowerVR DRM driver initialized. The prior shader,
Trusty IPC and GPU clock failures did not recur.

The restricted runtime then found no registered
`/dev/dma_heap/system` at 26.666237 s and stopped at
`step=private-dev`. It did not start Composer or capture
a modeset, ISR pending read, or matching CRTC fence.
A scheduler deadline warning followed the runtime refusal;
the trace does not attribute that warning to the missing
heap. The independent timer requested the warm return at
90.004874 s. Fastboot returned, stock A was reselected,
and Android completed the exact D1 build with the original
VBMeta digest and enforcing SELinux.
The complete ramoops has no `init: starting service` or `storageproxyd`
record; the missing DMA heap stopped before stock init.

###### Offline D1 DMA heap correction

A read-only stock A check found `samsung_dma_heap.ko`
loaded and both `/dev/dma_heap/system` and
`/dev/dma_heap/system-uncached` registered. The fixture
did not request that module. Its loader now includes the
exact D1 `samsung_dma_heap.ko` with the dependency order
from the factory `modules.dep`: `samsung-secure-iova`,
`page_pool`, `deferred-free-helper`, `vh_mm`, and `gcma`
precede it. The existing private device setup requires
the two stock heaps and leaves `system-secure` optional;
stock A did not expose that name.

An offline repack contains the ordered closure and still
has one copy each of the signed GPU firmware and shader.
The four boot images other than `init_boot` are unchanged.
All five hashes, AVB, handoff and archived slot-fit checks
passed. The signed `init_boot.img` SHA-256 is
`4952f229ed79db786494c7e7dafc27ae867154122ed487310fd1a781dae92de5`.
This image has not booted on the phone. The verified NV
backup predates the subsequent stock A boot, so another
attended powered trial requires a new verified backup.

###### Attended DMA-heap-corrected RAM Composer trial

On 2026-11-29, the guarded rescue took a fresh private
nine-partition NV backup after stock A. The Mac independently
verified 3,392,151,552 bytes, the phone and local hashes,
read-only and unmounted state, and private permissions.
Android stayed off between backup and the one DMA-heap-corrected
slot B boot. All five images passed staging and the full
64 MiB `vendor_boot_b` readback. The USB receiver verified
all 123,929,245 payload bytes.

Ramoops and the newest `SYSTEM_LAST_KMSG` entry agree that
`samsung_dma_heap.ko` loaded at 28.093314 s and registered
`system` and `system-uncached` at 28.107865–28.107900 s.
The signed GPU firmware, exact shader and PowerVR DRM
driver initialized again. The private `/dev` check passed
without block nodes at 28.704097 s. `system-secure` was
absent and remained optional, matching stock A.

At 29.275413 s the trace guard refused because it could
not find **one** bound stock BE IRQ; the runtime stopped
at `step=trace-start`. Composer did not start and no
modeset, ISR pending read or matching CRTC fence was
captured. A scheduler deadline warning followed the
refusal, as in the preceding GPU trial. The independent
timer requested a warm return at 90.004956 s. Fastboot
returned, stock A was selected, and Android completed
the exact D1 build with its original VBMeta digest and
enforcing SELinux.
The complete ramoops has no `init: starting service` or `storageproxyd`
record; the BE IRQ guard stopped before stock init.

###### Offline output-0 frame-start IRQ guard correction

The guard counted every `/proc/interrupts` row ending in
`f600000.dc9x00:dpu_be@80000` and required a count of
one. A read-only stock A check found 22 such BE leaves.
This likely explains the restricted boot refusal, though
that boot's `/proc/interrupts` was not retained. The
previously confirmed output-0 frame-start route is
`dpu_multicast_aggr_1@f46e020` GIA input 4. It was Linux
IRQ 429 on this stock A boot and IRQ 439 on the earlier
modeset boot; the number must be resolved at runtime.

The guard now requires one row with the BE device, GIA
input 4, `Level` and that exact aggregator parent. An
offline replay of the new parser against stock A selected
429 and rejected a duplicate or missing route. The trace
continues to read the value already returned by stock
`dc_hw_get_be_interrupt`; it adds no MMIO. Mainline
frame-start remains masked.

The new private image packages this guard and retains the
DMA heap closure and both exact GPU firmware files. The
other four boot images are byte-identical to the previous
fixture. All five hashes, AVB, handoff and archived slot-fit
checks passed. The signed `init_boot.img` SHA-256 is
`2d288ca5dfa4005534f3336da0f60058b6d5720bd3647624d22b65eb32132ca2`.
It has not booted on the phone. Its next attended trial
requires a fresh verified backup after the latest stock A
boot.

###### Attended output-0 frame-start IRQ guard trial

On 2026-11-29, the approved rescue copied all nine NV partitions
privately to the Mac. Independent checks verified 3,392,151,552
bytes, all nine hashes, read-only and unmounted state, and private
permissions. Android stayed off between this backup and the single
IRQ guard fixture boot. All five slot B images passed staging and
the full 64 MiB `vendor_boot_b` readback matched.

The fixture's verified USB receiver did not appear, so the RAM
Composer payload was not sent. Retained ramoops and the matching
`SYSTEM_LAST_KMSG` entry show why it could not reach that stage:
the exact stock D1 `ufs.ko` loaded at 2.454957 s, completed PHY
calibration at 2.661908 s, then timed out on UIC command `0x2`
while setting lane attribute `0x1560` to `2` at 3.200718 s.
Link startup and the asynchronous scan returned `-110`. All nine
expected NV labels were absent, and PID 1 stopped at `inventory
incomplete` at 22.715389 s, before the NV guard, USB receiver and
Composer trace. The retained log therefore does **not** exercise
the corrected frame-start IRQ selector or resolve its behavior.
An earlier stock PHY-reset fixture also stopped at UFS link
startup before display tracing; this trial does not establish
that the IRQ guard change caused the UFS timeout.
The complete ramoops has no `init: starting service` or `storageproxyd`
record; the incomplete UFS inventory stopped before stock init.

The independent timer requested the warm return at 90.005123 s.
Fastboot returned, stock A was selected, and Android completed the
exact D1 build with the original factory VBMeta digest and enforcing
SELinux. The pre-boot backup remains a private recovery snapshot.
Another powered trial requires a fresh verified NV backup after this
stock A boot and separate attended approval.

###### Attended IRQ guard retry and SELinux handoff stop

The owner approved one retry on 2026-11-29. A second fresh rescue
copied and independently verified all nine NV partitions before the
fixture boot. Android stayed off between backup and trial. The same
five signed Composer images passed staging and the full 64 MiB
`vendor_boot_b` readback. The Mac transferred and the receiver
verified all 123,929,245 bytes of the pinned RAM payload.

Ramoops and the matching `SYSTEM_LAST_KMSG` entry show all five UFS
parents and nine NV targets read-only at 6.792489 s. The post-transfer
guard passed again at 23.804095 s. The exact shader, PowerVR DRM,
Trusty IPC and both system DMA heaps initialized. The private `/dev`
contained no block nodes. At 30.642583 s the Composer collector armed
for an 80-second boottime export. This proves that the corrected BE
IRQ selector passed its live guard, but the selected Linux IRQ number
was not logged and the collector did not reach its export deadline.

At 32.261044 s the fixture handed PID 1 to stock Android init in the
restricted RAM root. The stock `selinux_setup` loaded D1 policy and
enabled enforcing mode, then its `execv("/system/bin/init")` failed
with `EACCES`: an AVC denied `execute` on `linker64`, whose copied RAM
inode still had `u:object_r:rootfs:s0`. Stock D1 labels
`/system/bin/bootstrap/linker64` as `system_linker_exec`; the
factory file contexts label `/system/bin/init` as `init_exec`.
`InitFatalReboot` selected the bootloader at 32.415073 s, before a
Composer modeset, existing ISR pending read or matching CRTC fence.
The independent 90-second timer was still armed but did not fire.
The complete ramoops has no `init: starting service` or `storageproxyd`
record: the linker execution denial preceded the restricted init actions.

Fastboot returned 75 seconds after the boot request. Stock A was
selected and Android completed the exact D1 build with its original
factory VBMeta digest and enforcing SELinux. The copied payload's
`/system` files live on unlabeled rootfs, so the next RAM fixture must
provide stock labels to the init ELF and its interpreter before
stock init enables enforcement. No UFS partition should be mounted
for that fix. The backup is private; another trial requires a new
fresh backup after this stock A boot and separate approval.

###### Offline stock init bootstrap-linker correction

The D1 kernel has EROFS xattrs but no tmpfs xattrs. The RAM copy of
`/system/bin/bootstrap/linker64` therefore cannot carry the stock
`system_linker_exec` label into enforcing mode. The exact D1 Runtime
APEX already has a labeled, read-only `bin/linker64` inode. The next
fixture verifies the SHA-256 of that inode and the expected RAM target,
binds the APEX inode over the target before the stock init handoff,
then checks inode identity and the mounted file's hash. It refuses
the handoff if any check fails. This uses the RAM payload and its
existing read-only APEX loop; no UFS partition is mounted.

An offline QEMU run with the D1 kernel, policy, Runtime APEX and init
executed `selinux_setup` as PID 1. Policy became enforcing, and the
re-executed process entered `u:r:init:s0` without the prior linker
`EACCES`. The first harness used rootfs device nodes and stopped on an
unlabeled `/dev/null`. A second run used the fixture's private tmpfs
`/dev` and six character nodes; stock init logged `init second stage
started!` and loaded the platform, system_ext, product, vendor and ODM
file contexts without an AVC. QEMU then restarted to the bootloader
without an explanatory fatal line. This does not prove that context
restoration completed, or that stock services, Composer or scanout
will work on the phone. The next hardware trace must record any
further AVC and the first Composer failure precisely.

The first linker-only five-image bundle passed SHA-256, AVB RSA-4096
and historical slot-size checks. Its `init_boot.img` SHA-256 is
`7450b8b6457bfbe836a77567008f1eea58c928a9e68b8a0f733befe3296d1bc3`;
the other four images match the prior IRQ-guard trial byte for byte.
This was an offline result and was superseded before hardware by the
namespace and root-label findings below. Before any attended slot B boot, take
a new verified nine-partition NV backup after the completed stock A
boot, check live Fastboot slot and bootloader measurements, stage and
read back the five images, and arm the 90-second return. Stop at any
guard, hash, AVC or timeout failure; select stock A in Fastboot and
verify Android boot completion before interpreting retained logs.

###### Offline D1 namespace and root-label prerequisites

The next QEMU run added the fixture's private tmpfs `/dev`, including
`/dev/socket`. With the labeled linker in place, stock D1 init created
both property sockets but `SetupMountNamespaces` was denied an
`associate` operation on the rootfs `/mnt` mountpoint. Stock first-stage
init mounts tmpfs there before SELinux enforcement. The fixture now
mounts its private `/mnt` tmpfs **before** placing the two read-only
APEX loop mounts under `/mnt/grizzly-composer/apex` and checks the
new mount's device and group. This preserves their bind sources.

With that layout, the exact D1 init logged `SetupMountNamespaces done`
under enforcing policy. The next QEMU stop is broader: `vendor_init`
was denied `read` on rootfs-labeled `libbase.so`, and init could not
relabel the rootfs `/system` directory to `system_file`. Stock A has
`/etc -> /system/etc`; the payload already includes the exact
`cgroups.json` and task profiles but lacked the root link. The
fixture now installs that guarded link before handoff. A further
RAM-backed labeled filesystem for the stock system and vendor files
is still required before a Composer trial. No phone boot exercised
these changes. Keep the earlier five-image bundle off the phone.

###### Offline D1 labeled RAM partition prototype

The restricted Composer stream was repacked into four deterministic EROFS
images for `/system`, `/system_ext`, `/product` and `/vendor`. The repacker
pins the exact private input archive, stock file contexts, mkfs binary,
per-image hashes and final archive hash. It writes only a private output;
no factory files or images are checked into the repository. The compressed
four-image archive is 127,568,419 bytes, below the receiver's 150,000,000-byte
limit. A second build reproduced its SHA-256 byte for byte. The four mounted
images contain the measured 508 regular files and five symlinks under those
partitions; the remaining root-level linker configuration and ODM link need
to be recreated by the RAM setup.

The repacker also has `--offline-tools`: Docker may neither pull an image
nor use a network, and the run fails unless `/usr/bin/mkfs.erofs` and
`/usr/bin/fsck.erofs` are already installed. It checks the pinned mkfs
SHA-256 before creating an image. The current local build image lacks
those tools, and the offline mode refused it as expected. The existing
install-on-demand mode remains available pending the maintainer's choice.

The exact D1 kernel in QEMU mounted all four zstd-compressed EROFS images
read-only from loop devices and loaded D1's enforcing policy. Stock init
reached second stage, completed `SetupMountNamespaces` and `SetupCgroups`,
processed `early-init`, and started logd and servicemanager. `/system` must
be mounted without `nosuid` for init's SELinux domain transition. The
fixture runtime is being changed to check each loop device and mount before
handoff. This is an emulated init milestone, not a Composer or scanout result.

The next QEMU blocker was the `/apex` and `/linkerconfig` labels. A plain
tmpfs at those paths stays `tmpfs` under enforcing policy, and the
restricted init's APEX metadata write fails. Attempts to set
`security.selinux` on tmpfs before policy load returned `EOPNOTSUPP`, a
pre-policy tmpfs `context=` mount failed with `EINVAL`, and a late relabel
from the inherited kernel domain received `relabelto` AVCs.

The exact D1 init later mounted new tmpfs filesystems over `/apex` and
`/linkerconfig`, hiding the pre-handoff views. PID 1 mountinfo and four
early-init waits showed that the Runtime APEX under `/bootstrap-apex` and
its `/mnt` backing source survived, while `/apex/.../linker64` and the
`/system/bin/linker64` symlink did not resolve. This matches the separate
bootstrap/default APEX mount namespaces described by
[AOSP init](https://android.googlesource.com/platform/system/core/+/android16-release/init/mount_namespace.cpp),
but the D1 result is from the exact stock binary in QEMU.

A private QEMU prototype kept labeled EROFS parent views under `/mnt` and
bound them over `/apex` and `/linkerconfig` in restricted `early-init`,
after the tmpfs overlays. It then bound the Runtime and i18n child images
onto precreated APEX directories. Both linker paths resolved immediately;
stock `logd` executed and ran, while `servicemanager` reached the missing
Binder device on QEMU virt. There was no APEX or linkerconfig AVC or failed
init command. The public fixture now expresses this no-write order and
carries the labeled parent views in the existing system image. A stricter
QEMU run used the final canonical archive's system image and the
byte-identical public restricted init script,
with no extra pre-init APEX parent mounts. Stock init reached late-init;
`logd` ran and `servicemanager` entered Binder before stopping on QEMU virt's
missing `/dev/binder`. No APEX or linkerconfig AVC, failed bind or fatal
appeared. The signed bundle must still pass offline checks before another
attended slot B trial. The phone has not exercised this correction.

The final private four-image archive is 127,569,766 bytes, SHA-256
`f96e714dfaca1bb6c77998fbcaea5a056f9b1158a114ceb38c6e9dfc9e575dbe`.
Two independent runs of the public repacker reproduced it byte for byte.
The new five-image slot B bundle passed local checksum checks, AVB footer
verification for all five images, the RSA-4096 public-key match for
`init_boot`, and the packer's captured slot-size and bootloader checks.
The replacement `init_boot.img` SHA-256 is
`0f6cc24cf08212e75a9123f372db991c806ab35972c60dbb34b11ee35ace4810`;
the other four images match the previous IRQ-guard bundle. The archive
was transferred during the attended trial below.

###### Attended labeled Composer handoff

On 2026-11-29, a fresh guarded rescue copied all nine NV partitions
(3,392,151,552 bytes) to a private Mac directory. The reader checked
each phone-side hash and inventory; a separate Mac pass checked all nine
file sizes and hashes and private permissions. Android stayed off between
that backup and the Composer boot. All five slot B image writes, live
Fastboot checks and the full `vendor_boot_b` readback passed. The Mac
sent 127,569,766 bytes, and the receiver verified the pinned payload hash.

Ramoops and `SYSTEM_LAST_KMSG` show four labeled RAM EROFS partitions,
both Runtime APEX mounts, the bound stock linker, display trace arming,
PowerVR and Trusty initialization, and the final guard of five UFS parents
and nine read-only targets. There were no block nodes in the private
`/dev`. At 30.180067 s PID 1 began the restricted stock Android handoff.
It exited with status 1 at 30.194888 s, causing an `Attempted to kill
init` panic. The log contains no stock init message after handoff, including
the expected `Opening SELinux policy`; it does not identify the userspace
failure. The 90-second timed return did not fire. Fastboot appeared about
80 seconds after the boot request, A was selected, and the exact stock D1
Android build completed boot. The display collector did not export an ISR
pending read, CRTC fence or modeset.
The complete ramoops has no `init: starting service` or `storageproxyd`
record; PID 1 exited before stock init could run an action.

The next diagnostic sends the stock dynamic linker's standard error to
`/dev/kmsg` before PID 1 execs stock init. The observed exit is consistent
with a pre-main linker failure, but this is only a hypothesis until the
linker or init emits the specific error. Do not infer that EROFS labels or
APEX namespace setup passed merely because their pre-handoff checks did.
A new slot B trial needs another fresh NV backup after this stock A boot,
live image readback and separate attended approval.

The diagnostic runtime was compiled as a static ARM64 musl executable.
An offline cpio rebuild changed only `grizzly-composer/runtime` among the
32 archive members. The signed `init_boot` ramdisk unpacked byte for byte;
the other four images match the last trial, and the five-image checksum,
AVB and saved Fastboot slot checks passed. Its `init_boot.img` SHA-256 is
`1aa31d7bccdf17d86c9c27c99cd9299cac98c87a07c9745c9ee0c096e080fae4`.
The diagnostic only adds stderr capture before the existing stock init exec;
it does not enable new MMIO or UFS writes.

On 2026-11-29, a fresh rescue copied all nine NV partitions
(3,392,151,552 bytes) to a private Mac directory. Phone-side and separate
Mac-side size and hash checks passed. Android stayed off between that backup
and the single diagnostic boot. All five slot B images passed the staging
checks and the full `vendor_boot_b` readback. The receiver checked the
127,569,766-byte RAM payload hash. The retained `console-ramoops-0` and
`SYSTEM_LAST_KMSG` agree: the NV guard completed with five parents and nine
read-only targets at 27.255083 s. PID 1 announced the restricted stock init
handoff at 27.256322 s. The stock linker then reported at 27.269450 s:

```
linker: CANNOT LINK EXECUTABLE "/system/bin/init": library "libc.so" not found: needed by main executable
```

PID 1 exited with status 1 and the kernel panicked at 27.269579 s. The
90-second timed return did not fire. Fastboot returned, stock A was selected,
and the exact D1 Android build completed boot. This confirms the previous
pre-main linker hypothesis. The failure is in the restricted root's
runtime-library lookup, before stock init can open SELinux policy. It does
not show that Composer or frame-start capture failed. The display collector
did not export an ISR pending read, CRTC fence or modeset on this boot.
The complete ramoops has no `init: starting service` or `storageproxyd`
record; the linker failed before stock init's first action.
The next image must correct the stock linker namespace or its runtime APEX
library path and pass an offline check before another attended boot. That
boot needs a new fresh NV backup after the stock A boot and separate approval.

The missing view is now localized. The restricted root mounts the exact D1
Runtime and I18n APEX images read-only under `/mnt/grizzly-composer/apex`,
but left `/apex` empty until stock init's `early-init` action. The stock
linker runs before that action. Its default system namespace searches
`/system/lib64`; that directory's `libc.so` link points to
`/apex/com.android.runtime/lib64/bionic/libc.so`, which could not resolve
at the v10 handoff. The earlier QEMU preserved-parent fixture bound the
labeled APEX parent and children before the exec and reached stock init's
SELinux setup and second stage. This is the narrow fix for the observed
`libc.so` lookup failure; further Android startup remains untested on D1.

The v11 offline candidate binds the labeled APEX parent, Runtime and I18n
children, and labeled linkerconfig directory into the restricted root before
exec. Each bind requires an empty, non-symlink target, matching source and
destination device/inode, one EROFS mount and a read-only mount state. It
also checks the Runtime `libc.so` path and the copied stock linkerconfig
hash. Restricted `early-init` continues to restore these same views after
stock init overmounts `/apex` and `/linkerconfig`.

The updated shell parsed and passed ShellCheck. A byte-level cpio comparison
found only `grizzly-inventory/stock-composer-runtime.sh` changed among the
32 members. The new compressed ramdisk unpacked byte for byte; four boot
images match v10, and the replacement `init_boot` passed AVB verification.
Five-image SHA-256 and historical full slot-size checks passed offline. The
v11 `init_boot.img` SHA-256 is
`c26d4fd594a81f481fd25542b69e63de0ddd616800b23970b8df60bbfbea97e5`.

On 2026-11-29, the attended v11 trial began with a new guarded rescue and
private backup of all nine NV partitions (3,392,151,552 bytes). Phone-side
verification and an independent Mac size, hash and permission check passed.
Android stayed off between backup and diagnostic. All five slot B images
passed live staging checks and the full `vendor_boot_b` readback. The
receiver checked all 127,569,766 RAM payload bytes. Ramoops and
`SYSTEM_LAST_KMSG` show five read-only UFS parents and nine targets at
31.305768 s. The four EROFS partitions and two APEX images mounted, and
the new labeled APEX and linkerconfig binds completed at 27.079904 s.

At 31.308015 s PID 1 handed off to stock init. The linker loaded the
Runtime APEX `libc.so`; init opened and loaded SELinux policy, then
reported `init second stage started!` at 31.482984 s. This verifies the
v10 `libc.so` blocker is fixed on D1. Second-stage namespace setup then
failed:

```
init: Failed to remount / as 104000: Invalid argument
init: SetupMountNamespaces failed: Invalid argument
```

Stock init called `InitFatalReboot`; no Composer modeset, ISR pending read
or CRTC fence was exported. Fastboot returned about 88 seconds after the
boot request, stock A was selected, and the exact D1 Android build
completed boot. The root remount failure was traced offline below. Another
hardware trial needs a fresh backup after this stock A boot and separate
approval.
The complete ramoops has no `init: starting service` or `storageproxyd`
record; namespace setup failed before `late-init`.

The remount flag `0x104000` is `MS_SHARED | MS_REC`. Android 16 init applies
it to `/` at the start of `SetupMountNamespaces`. The Malibu kernel's
`do_change_type` returns `EINVAL` when that path is not the root of a mount.
The fixture chroots into an ordinary rootfs subdirectory, while the QEMU
prototype executed stock init at a real root mount. This explains why QEMU
passed the namespace step and v11 on D1 did not.

The v12 offline candidate bind-mounts the empty RAM root onto itself
immediately after creating it, before extracting the payload or mounting
any children. It refuses a pre-existing mount at that path and checks for
one writable `rootfs` mount afterward. The parent rootfs check also refuses
an already shared or slave propagation state, so the fixture's later child
mounts do not propagate outside its RAM root before stock init takes over.
The change adds no UFS write or display MMIO access.
In an isolated Linux container, `mount --make-rshared` on an ordinary
directory failed before the self-bind and succeeded afterward. This checks
the mountpoint mechanism, not D1's full stock init path.

The updated shell parsed and passed ShellCheck. Only the Composer shell
member changed among the 32 cpio members; the compressed ramdisk decoded
to the expected archive. The signed `init_boot` passed AVB verification
and a byte-for-byte unpack roundtrip; the other four images match v11.
Five-image SHA-256 and saved full slot-size checks passed. The v12
`init_boot.img` SHA-256 is
`e1822dfd2bb04fa28d0f8897e9ab4ec9ce5b5b0f386d9cbaef93e121caa716f6`.
This candidate then required live preflight, a fresh NV backup after the
stock A boot, attended approval and return to stock A.

The attended v12 trial on 2026-11-29 completed those gates. The rescue
copied and verified all nine NV partitions (3,392,151,552 bytes), and a
separate Mac pass checked each size, SHA-256 digest and private file mode.
The five v12 images passed live slot-size and AVB-envelope checks; the full
`vendor_boot_b` readback matched. The RAM payload transferred and verified
127,569,766 bytes. Fastboot returned on the 90-second timer, stock A was
reselected, and exact D1 Android completed boot.

The retained v12 console tail shows stock init repeatedly forking the
`vendor_init` subcontext, whose `execv` fails with `No such file or
directory`. The earlier v11 `Failed to remount / as 104000` and
`SetupMountNamespaces failed` messages are absent from this v12 tail, and
the subcontext attempt is evidence that init advanced further. The 2 MiB
ramoops console wrapped during the rapid retry loop, however, so it no
longer contains the earlier v12 mountpoint marker or the first failure.
`SYSTEM_LAST_KMSG` retains only a truncated end of this boot. The trace
collector reported `capture failed enforcing-context, trace or loss check`
at 80 seconds. No modeset, ISR pending read or matching CRTC fence was
verified. The subcontext executable path needs an offline fix before another
trial; a new trial needs separate approval and a fresh NV backup.
The retained ramoops tail has no service-start or `storageproxyd` record,
but the console wrapped, so this boot alone does not prove the full
service-start history.

###### Offline v13 init-exec diagnostic

The v12 tail does not identify the executable name passed to `execv` or
the first failing return. Stock Android init resolves its own executable
through `/proc/self/exe` when it starts the `vendor_init` subcontext.
The init ELF also names `/system/bin/bootstrap/linker64` as its loader.
An isolated mount-namespace and `chroot` reproduction did not reproduce
the D1 failure, so changing either path without a live trace would be
speculative.

The exact D1 kernel lacks the syscall trace-event group. In an offline
QEMU boot of that kernel, a dynamic `do_execveat_common` entry probe
recorded `filename="/missing-init"`, and its signed return probe
recorded `result=-2`. The opt-in v13 Composer fixture arms these two
probes before stock init starts, retains the first failed init path and
return, and rejects a trace with missing or overwritten records. It
exports at 42 seconds. Its independent and fallback warm-return timers
are 50 seconds to reduce the chance that rapid init retries overwrite
the first failure in the 2 MiB ramoops console. The normal Composer
fixture retains its 90-second timer. This diagnostic does not add
display MMIO reads, unmask frame-start, or read DSI0 host or PHY TX.

Before its hardware trial, the probe was verified in the D1 kernel
under QEMU and its parser passed replay and trace-loss checks. The
five-image bundle
passed SHA-256, signed `init_boot` AVB, full saved slot-size and ramdisk
roundtrip checks. Its `boot`, `vendor_boot`, `vendor_kernel_boot` and
`dtbo` images are byte-identical to the tested v12 bundle; only
`init_boot` changed. The v13 `init_boot.img` SHA-256 is
`ec2400b844b238e776899de3471a34d641538f6cd48d24d478ebe87e42b15f14`.
A hardware trial requires a fresh nine-partition NV backup, separate
approval, live preflight, image readback and a return to stock A.

###### Attended v13 init-exec trial and collector path correction

On 2026-11-29 the owner approved one v13 boot. A fresh guarded rescue
copied all nine NV partitions (3,392,151,552 bytes); a separate Mac pass
verified each size and SHA-256 hash, the read-only and unmounted inventory,
and private file permissions. All five v13 images passed staging and the
full `vendor_boot_b` readback matched. The 127,569,766-byte Composer
payload transferred and verified. The 50-second timer returned to
Fastboot, stock A was selected, and exact D1 Android completed boot with
enforcing SELinux and verity and its original VBMeta digest.

The 50-second return retained the first failures in ramoops. The exec
trace armed at 28.187 s; the NV guard passed at 31.307 s; stock init
started its restricted handoff at 31.308 s and loaded SELinux policy.
The kernel recorded `enforcing=1` at 31.448 s. Stock init completed
`SetupMountNamespaces` at 31.527 s, then the first `vendor_init`
subcontext's `execv` failed with `No such file or directory` at
31.530 s. The collector entered the init context but reported
`SELinux enforcing check failed` at 42.006 s, so it did not export the
probe's path and return. No Composer modeset, ISR pending read or CRTC
fence was verified.
The complete ramoops records only `init: starting service 'logd'...` at
31.612693 s and `init: starting service 'servicemanager'...` at
31.624284 s. Both are in the fixture's six-service `init.rc`; it has
no other service-start or `storageproxyd` record.

The collector still had the pre-`chroot` root, while the fixture mounted
`selinuxfs` at `/grizzly-composer-root/sys/fs/selinux` before the stock
handoff. Its check used `/sys/fs/selinux/enforce` in that old root. The
v14 collector reads the already-mounted private path, rejects a
symlink or non-`selinuxfs` file, and still requires `enforce=1` before
exporting the trace. It does not change the power, storage, display or
timed-return sequence. The bounded trace replay and loss checks pass in
the Linux build environment, and the replacement static ARM64 collector
builds with `-Wall -Wextra -Werror`. Its SHA-256 is
`94162eb13d3b2ce52b5b03f96771fc8ffda7ed10ec9d56c7fdffcc8a52d98862`.
The v14 package passes AVB verification, ramdisk roundtrip and saved
slot-size checks. Its Composer payload and four other boot images are
byte-identical to v13; only `init_boot` changed. The v14 `init_boot.img`
SHA-256 is
`a8bf857693d4db54f2bc1f10fa501933536a8903d6e991e78c5db8aad1858fdd`.
The v13 probe path and return remain unknown until the collector exports
an intact trace.

###### Attended v14 transport-limited trial

On 2026-11-29 the owner approved one v14 boot after a fresh guarded rescue.
All nine NV partitions (3,392,151,552 bytes) were copied to private Mac
storage and passed independent size, SHA-256, permission, read-only and
unmounted checks. The five v14 images passed the live slot preflight and
full `vendor_boot_b` readback. The rescue and v14 each booted once on B,
with stock A kept as the return slot between them.

The v14 kernel log records the USB gadget bound to `a210000.dwc3` at
10.467944 s. The Mac's verified ACM endpoint did not appear within the
sender's discovery window, so the Composer payload was not sent. The
50-second timer requested the warm return; Fastboot came back, A was
selected and exact D1 stock Android completed boot with enforcing SELinux
and its original VBMeta digest. The trial did not reach the RAM root,
stock init, or the corrected trace collector. It therefore says nothing
new about the `vendor_init` exec path or the collector correction.
The complete ramoops has no stock init service-start or `storageproxyd`
record; the Composer payload never reached the phone.

The host sender now accepts `--observe PRIVATE.jsonl` to record read-only
USB fixture enumeration changes while waiting for the verified ACM port.
This host-only change does not alter the v14 boot images or phone USB
configuration. A repeat needs a fresh NV backup and separate approval.
The next capture should record whether macOS sees the fixture descriptor,
an ACM service, and a callout; a cable reconnect while the gadget is bound
may distinguish a missed host attach from a device-side enumeration fault.

###### Attended v14 USB observation retry

The owner approved one retry of the same v14 images on 2026-11-29. A new
guarded rescue saved all nine NV partitions (3,392,151,552 bytes) privately
on the Mac; the independent size, SHA-256, permission, read-only and
unmounted checks passed. The five v14 images passed the live preflight and
full `vendor_boot_b` readback. The rescue and v14 each booted once on B.
The host sender and passive USB observer were running before v14 started,
and the owner reconnected USB-C during the trial.

The retained kernel console shows the USB role change, PHY power-on and
gadget bind at 9.479951 s. The host's 35-second observation recorded no
descriptor-verified fixture or verified ACM callout, and the sender could
not open an endpoint. It sent no Composer payload. The 50-second timer requested
the warm return at 50.006127 s; Fastboot came back, A was selected, and
exact D1 stock Android completed boot with enforcing SELinux and the
original VBMeta digest. This retry still does not exercise the v14
collector or identify the failed `vendor_init` exec path.
The complete ramoops has no stock init service-start or `storageproxyd`
record; no Composer payload was transferred.

The saved macOS unified USB messages for this boot record the stock Pixel
being removed when v14 started, with no subsequent fixture attach message
in the 60-second window. The log does not guarantee that every USB event
is emitted, so it cannot establish whether a partial descriptor reached
the host. The two v14 kernel consoles show the same role, PHY and gadget
bind sequence, about one second apart.

The first observer recorded only devices with both expected USB strings,
so its empty result cannot distinguish no host enumeration from a partial
descriptor or ACM driver failure. The host-only observer now also records
bounded candidate devices by numeric VID/PID or either expected string,
the number of USB devices and modem callouts, and match flags without
recording arbitrary USB strings or serial numbers. The verified-port
selection and phone images are unchanged. A further trial requires a
fresh NV backup and separate approval. If the next host observation is
still empty, inspect the phone's UDC state after binding before changing
the Composer handoff.

###### Offline Composer UDC status follow-up

The v14 worker checked the `a210000.dwc3` UDC path and its readable
`state` and `current_speed` attributes before binding, but sampled their
values only after the blocking exchange. The 50-second independent return
can preempt that final sample. In the Linux UDC core, the two read-only
attributes return the gadget's cached state and speed; their show functions
do not access controller registers. This is source evidence for the access
path, not a live D1 result.

The next Composer receiver records a bounded UDC status line immediately
after binding and again approximately 1, 3, 7, 15 and 27 seconds later.
Only the kernel's documented state and speed names enter the retained
console; an unavailable or unfamiliar value is reported as unavailable.
The observer closes its copy of the ACM tty, is stopped when the receiver
exits, and adds no USB role, gadget, block, MMIO or timer writes. The host's
bounded candidate observer and strict verified-port check remain unchanged.

The v15 five-image bundle was packaged and checked offline from the verified
v14 bundle. Only `grizzly-inventory/usb2-test.sh` changed in the appended
init_boot CPIO; the other four images are byte-identical to v14. The new
`init_boot.img` is 8 MiB, has SHA-256
`2a6e10a4697e29d4226ad91743205e61b72e997fb71fe4eb8945905721438468`,
and passes AVB SHA256_RSA4096 verification. Re-extraction confirmed header
version 4, Android 17 / 2026-11 patch level, and the exact new ramdisk.
All five bundle hashes pass the manifest check. The saved Fastboot snapshot
confirms healthy stock A and image sizes, but the slot-B bootloader version
was unmeasured there; the live preflight must resolve that hold before any
staging. This bundle has not been booted, and no live UDC status has been
observed from it.

For one attended follow-up, take a fresh, independently verified nine-partition
NV backup after the latest stock A boot, stage and read back the five checked
slot B images, start the host observer before boot, and capture the UDC lines
and host candidate snapshots. A persistent `not-attached`/`UNKNOWN` pair
would direct the next investigation to the cable, Type-C data path and PHY;
`default` or `addressed` would show partial enumeration; `configured`
without an ACM callout would direct it to descriptors or the macOS driver.
These states alone do not prove a root cause. Stop if the NV guard, return
timer or stock A recovery check fails. Send no payload without a verified
ACM endpoint; return to stock A and retain ramoops before another change.

###### Attended v15 UDC-status trial

On 2026-11-30 a fresh rescue copied and independently verified all nine NV
partitions (3,392,151,552 bytes) after the latest stock A boot. The five
v15 images passed live preflight and full `vendor_boot_b` readback. The
host observed the fixture USB device and a descriptor-verified ACM callout.
The retained console shows gadget bind at 8.135272 seconds, UDC sample 0
`state=not-attached speed=UNKNOWN` immediately afterward, then an exchange
failure at 8.730477 seconds with `state=configured speed=high-speed`.
The receiver stopped before the one-second follow-up sample. The host
reported `Device not configured` as the gadget was torn down.

This trial used `check-stock-usb2.py`, the dummy-data client, by mistake.
It sends `GRIZZLY-USB2-PROBE`, while the Composer receiver requires
`GRIZZLY-COMPOSER-1` before accepting the RAM payload. The protocol mismatch
explains the immediate receiver failure; it does not identify a USB
enumeration fault. The UDC reached `configured`, and the host saw a verified
ACM callout. The 50-second timer returned to Fastboot, stock A was selected,
and exact D1 Android booted with enforcing SELinux and the original VBMeta
digest. No Composer payload transferred and no stock init service started.

For the next attended Composer trial, start
`send-stock-composer.py --observe NEW_PRIVATE_JSONL_PATH` with the verified
`composer-final.erofs.tar.zst` before booting B. Its request and the packed
`grizzly-composer/payload.sha256` both match the 127,569,766-byte RAM payload.
Do not use `check-stock-usb2.py` for Composer mode. Take another fresh NV
backup after the stock A boot, get separate trial approval, and keep the
same 50-second return and stock A checks.

The owner approved one corrected v15 retry the same day. A new rescue again
copied all nine partitions, and an independent Mac pass matched every hash,
size and private mode. Live image preflight and the full `vendor_boot_b`
readback passed. This time `send-stock-composer.py` transferred and the phone
verified the complete 127,569,766-byte payload. The host saw a verified ACM
callout; the UDC was `configured` at high speed at the 1-, 3- and 7-second
samples after bind. The receiver finished at 22.208989 seconds, before
the later samples were due.

The RAM root, four labeled EROFS partitions, Runtime APEX mounts, linker
view, GPU clock and Trusty IPC preloads completed. The exec trace armed
before stock init. Stock init entered enforcing SELinux, completed
`SetupMountNamespaces` and attempted its first `vendor_init` subcontext.
At 42.100083 seconds the intact trace reported the first failed exec:
`/grizzly-composer-root/system/bin/init`, `ret=-2` (`ENOENT`). This path
names the RAM root from outside the chroot; inside the chroot it does not
exist. The first failed subcontext was at 31.140304 seconds. The retained
console shows `logd` and `servicemanager` were the only stock services
started; `servicemanager` then failed its own exec with permission denied.
The 50-second timer returned to Fastboot; stock A was selected and exact D1
Android booted with enforcing SELinux and the original VBMeta digest.

The next offline change should make the traced subcontext path resolve to
the same read-only `/system/bin/init` inside the RAM chroot, without opening
UFS writes or additional display registers. Verify the path and labels in
the packed image before another separately approved, fresh-backup trial.

###### Offline v16 Composer subcontext-path fixture

Stock init obtains the absolute executable path from `/proc/self/exe` after
the RAM chroot and uses it for `vendor_init`. The v15 trace proves that path
still has the outer `/grizzly-composer-root` prefix. v16 creates an alias
named `/grizzly-composer-root` inside the RAM root pointing to `/` there.
A separate, bounded runtime invocation enters the same chroot and refuses
handoff unless that alias and `/system/bin/init` resolve to the same regular
inode. The helper is called after the four read-only EROFS partitions and
NV guard are checked and before stock init starts. It does not change UFS
mounts, display MMIO, the USB receiver or the 50-second return.

The C runtime compiled as a static ARM64 executable with warnings treated
as errors. An isolated Linux container reproduced the chroot lookup and
passed the same-inode check. The v16 five-image bundle was repacked from
the verified v15 bundle: only the Composer runtime shell and binary changed
in the appended CPIO; the other four images are byte-identical to v15.
The new `init_boot.img` SHA-256 is
`5d8fc879f15c1387e109a27b3c653c8a45e7e3878d66d4102b7ef4033020a4e6`.
The archive roundtrip, signed init_boot ramdisk roundtrip, AVB RSA-4096
verification and saved D1 slot-size checks passed. This is an offline
candidate, not a hardware result. Any v16 boot needs fresh independent NV
backup verification after the latest stock A boot, live preflight, full
`vendor_boot_b` readback, owner approval and the stock A return.

An attended v16 attempt on 2026-11-30 stopped at the backup gate. Stock A,
VBMeta and the D1 Fastboot preflight passed, and the unchanged guarded
rescue images passed full `vendor_boot_b` readback. After its one B boot,
the rescue never exposed the USB reader, including after a cable reconnect
and a second bounded host discovery window. The owner returned the phone
manually to Fastboot; A was selected and exact stock D1 booted with
enforcing SELinux and the same VBMeta digest. No new NV backup was taken,
and the v16 image was neither staged nor booted. The stock pstore path had
no `console-ramoops-0`, and `SYSTEM_LAST_KMSG` exposed no entry for this
failed rescue, so the reason it missed USB remains unknown. Another attempt
requires a fresh approval and another guarded rescue; the v15 backup is
older than this stock A boot.

The owner approved one v16 retry on 2026-11-30. This rescue copied all nine
NV partitions (3,392,151,552 bytes); phone-side checks and an independent Mac
pass matched every size and SHA-256 and confirmed private modes. The five v16
images passed live preflight, including full `vendor_boot_b` readback. The
correct Composer sender transferred and verified all 127,569,766 payload
bytes through a configured high-speed USB gadget. The NV guard passed, and
the RAM root, four read-only EROFS partitions, Runtime APEX, bootstrap linker,
GPU clock provider and Trusty IPC reached their pre-handoff checks. The v16
alias preflight found the same init inode at both names at 29.135940 seconds.

Stock init entered enforcing SELinux, completed `SetupMountNamespaces` at
32.854477 seconds, and forked `vendor_init` at 32.857332 seconds. Its first
subcontext `execv` still failed with `ENOENT` at 32.859401 seconds. The intact
42-second trace had 6,838 records and identified the first failed exec as
`/grizzly-composer-root/system/bin/init`, `ret=-2`. Only `logd` and
`servicemanager` reached service start; the latter failed its own exec with
permission denied. Thus the earlier chroot inode check does **not** establish
that the subcontext can execute after namespace setup. The 50-second return
reached Fastboot, stock A was selected, and exact D1 Android booted with
enforcing SELinux and unchanged VBMeta digest.

In AOSP Android 16 init, the subcontext child switches to the *default* mount
namespace before deriving its executable path and calling `execv`; namespace
setup clones that namespace, then switches init back to *bootstrap*.
Sources: [subcontext.cpp](https://android.googlesource.com/platform/system/core/+/android16-release/init/subcontext.cpp),
[mount_namespace.cpp](https://android.googlesource.com/platform/system/core/+/android16-release/init/mount_namespace.cpp).
This is a specific explanation for why the v16 pre-handoff check is
insufficient, not proof that the D1 alias disappears there. `ENOENT` can also
come from the ELF interpreter. The exact D1 `system.img` ELF has SHA-256
`454d8301d12cba4252860facfdd1d44d230bbc2daad2f6107c5a1c27c440beb4`
and names `/system/bin/bootstrap/linker64` in `PT_INTERP`. Before changing
the mount layout, inspect the
same alias, `/system/bin/init`, and its bootstrap linker from the default
namespace after `SetupMountNamespaces`. Keep the 50-second timer, NV guard,
read-only UFS and stock A return; another powered trial requires fresh owner
approval and a new verified backup after this stock A boot.

###### Offline v17 default-namespace path fixture

The next collector keeps the v16 exec trace and adds a bounded diagnostic
after its 42-second export. From outside the chroot, it finds PID 1's held
default mount namespace fd only when it differs unambiguously from PID 1's
current bootstrap namespace. A short-lived child enters the same RAM chroot,
reports the init alias and bootstrap linker before the namespace switch,
joins the default namespace, then reports `/system/bin/init`, the alias,
`/system/bin/bootstrap/linker64`, and the Runtime APEX linker again. Each
report includes the `stat` result and errno; the child has a two-second
deadline. If namespace discovery or `setns` fails, the collector logs that
limit and still exports the original exec trace. The diagnostic reads only
RAM and read-only EROFS paths, does not execute a second stock init, and does
not change the independent 50-second return.

The static ARM64 collector compiled with `-Wall -Wextra -Werror`; its
offline exec-trace replay and loss checks passed. The v17 five-image bundle
was repacked from v16. Only `grizzly-composer/trace-collector` changed in
the appended CPIO; the other four boot images and the 127,569,766-byte
Composer payload are unchanged. Archive and signed-ramdisk roundtrips,
AVB RSA-4096 verification, and five image hashes passed. The new
`init_boot.img` SHA-256 is
`a55ae1f108191e80f82961330c51a2803813f87c96773329de2dce933ef071b9`.
This is an offline candidate, not a D1 namespace result. The next attended
boot still needs a fresh, independently verified nine-partition backup after
the latest stock A boot, live slot preflight, full `vendor_boot_b` readback,
owner approval, and the timed return to stock A.

###### Attended v17 default-namespace fixture attempt

The owner approved one v17 attempt on 2026-11-30. The unchanged rescue
copied all nine NV partitions, 3,392,151,552 bytes, after the latest stock
A boot. Phone-side checks and an independent Mac pass matched every size
and SHA-256, confirmed `ro=1` and unmounted state, and verified private file
modes. The five v17 images passed live preflight and the full 64 MiB
`vendor_boot_b` readback. Android stayed off between the verified backup
and fixture boot.

The v17 USB endpoint never appeared, so the Composer sender transferred no
RAM payload. Retained `console-ramoops-0` and `SYSTEM_LAST_KMSG` identify an
earlier, storage-side stop: exact stock D1 `ufs.ko` loaded at 2.388109
seconds and completed PHY calibration at 2.625934 seconds, but UIC command
`0x2` timed out while setting lane attribute `0x1560` to `2` at 3.136727
seconds. Link startup and the asynchronous scan returned `-110`; all nine
NV labels were missing, and PID 1 logged `inventory incomplete` at
22.666572 seconds. This is the same early UIC command and attribute that
stopped an earlier frame-start fixture before its diagnostic ran. The v17
namespace collector therefore **did not run**, and this attempt says
nothing about default-namespace path or interpreter visibility.

The independent timer requested a warm return at 50.006106 seconds.
Fastboot returned, stock A was selected, and exact D1 Android booted with
enforcing SELinux and unchanged VBMeta digest. The fresh backup remains
private on the Mac. A retry of the same checked v17 bundle needs separate
owner approval and a new independently verified backup after this stock A
boot. Do not change the alias or mount layout based on this UFS failure.

The owner approved one retry of the unchanged v17 bundle the same day, with
a new backup rescue first. Stock A and both D1 bootloader slots passed
preflight. The five rescue images passed staging and full `vendor_boot_b`
readback while A stayed selected. After the single rescue boot, the guarded
NV USB reader never appeared within its discovery window, including after
one USB-C reconnect. The screen was black. The owner used Power and Volume
Down to reach Fastboot, A was selected, and exact stock D1 booted with
enforcing SELinux and unchanged VBMeta digest. No new backup was created;
the v17 image was neither staged nor booted in this retry. Stock A exposed
no `console-ramoops-0`, and `SYSTEM_LAST_KMSG` retained the same 145 prior
entries without a new rescue record, so the reason the reader missed USB is
unknown. A further attempt needs another approval and a fresh verified
backup after this stock A boot; the backup from the first v17 attempt is
older than it. Start the host bridge with `--observe` on the next rescue
attempt to distinguish partial macOS enumeration from no matching USB
candidate; the host record alone cannot identify an early phone failure.

The owner approved one more unchanged v17 attempt on 2026-11-30. The
host-observed rescue exposed its verified ACM reader; macOS recorded the
matching device at 36.560 seconds and a callout at 36.889 seconds after
observation began. The guarded reader copied all nine NV partitions,
3,392,151,552 bytes, to a new private backup. A separate Mac pass checked
every size and SHA-256, the phone's read-only and unmounted inventory,
and private file modes. No stock Android boot intervened. The five v17
images then passed staging and full `vendor_boot_b` readback.

In the single v17 boot, stock UFS reached its disk and nine-label inventory,
and the NV guard verified five read-only parents and nine read-only targets.
The USB2 gadget bound at 10.247762 seconds and reported high-speed
`configured` at 11.252023 through its final 37.269889-second sample.
The macOS Composer observer saw its USB device count fall from eight to
seven, but no matching Grizzly candidate or ACM callout during its
35-second discovery window.
The sender transferred no payload, so stock init and the default-namespace
collector did not run. The independent timer requested the warm return at
50.005728 seconds. Fastboot returned, stock A was selected, and exact D1
Android completed boot with enforcing SELinux and unchanged VBMeta digest.
The prior rescue's matching callout appeared after 36.889 seconds of host
observation, so a 35-second sender window can miss a delayed attachment;
this does not prove the v17 device would have appeared after its cutoff.
The cause of the host/UDC mismatch remains open. Another powered trial
needs a new verified backup after this stock A boot and separate approval.

###### Offline v18 delayed-USB Composer fixture

The host-observed rescue's ACM callout appeared 36.889 seconds after its
observer started, beyond v17's 35-second Composer discovery window. This
motivates a timing-only diagnostic; the two boots do not prove that v17's
endpoint would eventually have appeared. The v18 sender accepts a bounded
`--wait` option (default 35 seconds, maximum 60). For this fixture use
`--wait 50` with a new private `--observe` file. It still requires a
matching, verified Grizzly ACM callout before opening the port and does
not send a payload when none appears.

An empty, root-owned `ram-composer-late-usb` marker selects a 120-second
independent warm return. It extends only the Composer USB exchange timeout
to 90 seconds, the receive/RAM/handoff checks to 100/108/112 seconds, and
the exec trace arm/export to 113/114 seconds. The NV guard, read-only and
unmounted UFS checks, one-shot receiver, existing namespace collector,
and stock A recovery remain required. The default timing without the
marker remains the v17 timing. The source packer accepts
`--ram-composer-late-usb` only with `--ram-composer-exec-trace`.

The local v18 bundle was repacked offline from the verified v17 five-image
bundle. Its appended CPIO changes only `init`, the USB2, Composer runtime,
and exec trace scripts, plus the two rebuilt static ARM64 helpers; it adds
only the empty late-USB marker. All other archive members and the other
four boot images are byte-identical to v17. Both helpers compiled with
`-Wall -Wextra -Werror`, the exec trace replay and loss checks passed,
shell and Python syntax checks passed, CPIO and LZ4 roundtrips matched,
and the 8 MiB `init_boot` passed RSA-4096 AVB verification. All five image
hashes matched the private manifest. The new `init_boot.img` SHA-256 is
`4defb3b4510f37656b37a17967703b1c2ac098957a7cf692dcaf8ff596398dce`.
The saved pre-rescue Fastboot variables lack the explicit slot B bootloader
version, so the offline `check-slot-b.py` preflight remains on hold for that
one live read; image sizes and AVB envelopes passed. No v18 image has booted.

An attended v18 trial requires new owner approval, a fresh independently
verified nine-partition NV backup after the latest stock A boot, live D1
slot and capacity preflight, full `vendor_boot_b` readback, and a timed
return to stock A. Record both the phone UDC state and the longer Mac USB
observation to distinguish delayed attachment from a host routing failure.

###### Attended v18 delayed-USB Composer fixture

On 2026-11-30 the owner approved one v18 trial. Stock A passed live exact-D1
fingerprint, boot completion, enforcing SELinux, original VBMeta and battery
checks. The unchanged rescue's five B images and full 64 MiB
`vendor_boot_b` readback passed. Its descriptor-verified ACM reader copied
all nine NV partitions to a new private Mac backup. The phone checked each
partition against a separate full read; an independent Mac pass checked
all 3,392,151,552 bytes against the nine SHA-256 entries, sizes, the
read-only and unmounted inventory, and private file modes. No stock Android
boot intervened between this backup and v18. The v18 five-image stage,
capacities, stock A recovery state and full 64 MiB readback then passed.

The longer host observer found a verified ACM callout at 38.671 seconds
after observation began, beyond v17's 35-second cutoff. The sender
transferred and verified the complete 127,569,766-byte Composer payload.
This confirms a delayed host attachment for **this** v18 boot; it does not
establish that the prior v17 device would have attached. The retained
console has wrapped away the early phone-side USB status samples, so this
run cannot independently compare its UDC state with the host observation.

The first complete timestamp in retained `console-ramoops-0` is
70.473413 seconds. It contains
**zero** `init: starting service` lines and **zero** `storageproxyd` lines;
the saved `SYSTEM_LAST_KMSG` dump contains neither line type. The console
wrapped before the earlier service-start window, so these captures cannot
identify which services started or prove that `storageproxyd` never started
earlier in this boot. The fixture's six-service allowlist is a packaging
check, not a substitute for that missing runtime evidence.

The bounded collector exported an intact exec trace at 114.327679 seconds
with 36,720 records and 64 init execs. It reported the first failed init
exec as `/apex/com.android.runtime/bin/crash_dump64` with `ret=-2`, then
`default-ns fd unavailable or ambiguous`. It made **no** default-namespace
path measurements. The retained console also shows repeated `vendor_init`
subcontext `execv` failures with `ENOENT`; the alias and ELF interpreter
question therefore remains open. The independent timer requested the warm
return at 120.005389 seconds. Fastboot returned, A was selected, and exact
D1 Android completed boot with enforcing SELinux and unchanged VBMeta.
The nine-partition backup and raw captures remain private on the Mac.

Before another powered trial, distinguish why the collector could not
identify PID 1's default mount namespace fd, then build a narrowly scoped
passive path check. Another trial requires separate owner approval and a
fresh verified NV backup after this stock A boot.

###### Offline v19 default-namespace FD diagnostic

The v18 collector found no unique default mount namespace FD, so it did not
enter a namespace or check the `vendor_init` alias. In Android 16 init,
[`SetupMountNamespaces`](https://android.googlesource.com/platform/system/core/+/android16-release/init/mount_namespace.cpp)
retains FDs for both bootstrap and default namespaces and returns PID 1 to
bootstrap; the [subcontext child](https://android.googlesource.com/platform/system/core/+/android16-release/init/subcontext.cpp)
switches to default before resolving and executing its binary. That makes
PID 1's FD table the right place to inspect, but does not establish why the
v18 search failed.

The v19 collector keeps the same bounded search and fail-closed behavior. It
now reports whether PID 1's current namespace or private proc view is
unreadable, whether those views differ, whether PID 1's FD directory is
available, the counts of namespace, other, and unreadable FDs, whether more
than one distinct alternate namespace appeared, and whether opening the
sole alternate FD failed. It does not enter any namespace when discovery is
ambiguous. The existing trace and 120-second independent return remain.
There are no new hardware reads, UFS writes, or display operations.

The static ARM64 collector compiled with `-Wall -Wextra -Werror`; the exec
trace replay and loss checks passed. The v19 archive changes only
`grizzly-composer/trace-collector` from the verified v18 bundle. The other
four boot images match v18 byte for byte; the new 8 MiB `init_boot.img`
passed CPIO and LZ4 roundtrips and RSA-4096 AVB verification. The five image
hashes matched the private manifest. The local `init_boot.img` SHA-256 is
`b3de1dfd54e63bacdea7d90048e5125711834457bf3af7e11a2e9ce23bbbb46a`.
This is an offline candidate; it has not booted on D1. A trial needs fresh
owner approval, a new independently verified nine-partition NV backup after
the latest stock A boot, live slot and capacity checks, full
`vendor_boot_b` readback, the verified 127,569,766-byte Composer sender
armed with `--wait 50`, and the timed return to stock A.

###### Attended v19 namespace-FD diagnostic

On 2026-11-30 the owner approved one v19 trial. Exact stock D1 A, its
successful boot, enforcing SELinux, original VBMeta, battery, running D1
bootloader, and independently recorded B version passed preflight. The
guarded rescue's five B images
and full 64 MiB `vendor_boot_b` readback matched. Its USB reader copied all
nine NV partitions into a new private Mac backup; phone-side independent
reads and a separate Mac pass checked all 3,392,151,552 bytes, nine hashes,
sizes, read-only and unmounted inventory, backup age, and private modes.
Stock Android did not boot between the backup and v19. The five v19 images,
live capacity and slot checks, and full vendor boot readback passed.

The macOS sender saw a verified ACM callout and transferred and verified
the entire 127,569,766-byte Composer payload. At 114.286570 seconds, the
collector exported an intact exec trace with 36,692 records and 64 init
execs. Its first failed init exec was
`/grizzly-composer-root/system/bin/init`, `ret=-2`. Its PID 1 FD scan then
reported **18 inspected, two mount namespace FDs, 16 other FDs, zero read
errors, and zero FDs for an alternate namespace**. Both readable mount
namespace FDs matched PID 1's current namespace. The collector correctly
made no default-namespace path check. The retained console still shows the
repeated `vendor_init` `execv` failure with `ENOENT`; its early records had
wrapped, so this trial does not establish any earlier service completion.

The independent timer requested the warm return at 120.006160 seconds.
Fastboot was visible on the phone; after one USB-C reconnect the Mac
confirmed it, selected A, and started Android. Exact stock D1 A completed
boot with enforcing SELinux and unchanged VBMeta. The raw logs and backup
remain private on the Mac.

The missing alternate does **not** identify the cause of `ENOENT`. AOSP's
[`NeedsTwoMountNamespaces`](https://android.googlesource.com/platform/system/core/+/android16-release/init/mount_namespace.cpp)
uses one namespace in recovery or Microdroid; its
[`IsRecoveryMode`](https://android.googlesource.com/platform/system/core/+/android16-release/init/util.cpp)
checks `/system/bin/recovery`. The v19 RAM `system.erofs` has `/bin/init`
but no `/bin/recovery`, and stock A reports `ro.hardware=grizzly`; neither
proves which branch the restricted v19 init took. The next passive check
should record those conditions and inspect the alias and bootstrap linker
in a short-lived child when all PID 1 mount namespace FDs match its current
namespace. It must make no mount changes or hardware reads and retain the
NV guard and independent timed return. Another powered trial needs fresh
approval and a new verified NV backup after this stock A boot.

###### Offline v20 PID 1 root path fixture

The v19 FD result permits one narrow fallback: when the complete PID 1 FD
scan finds exactly two mount namespace FDs, both equal to PID 1's current
namespace, zero alternates, and zero read errors, the collector starts a
short-lived child with a two-second alarm. That child joins PID 1's current
mount namespace and chroots to `/proc/1/root`. It only `stat`s
`/system/bin/init`, the `/grizzly-composer-root/system/bin/init` alias,
the bootstrap and runtime linkers, and `/system/bin/recovery`. An inability
to join or chroot is logged with `errno`; no path result is inferred. If
an alternate FD exists, the prior guarded default-namespace check runs.
All other ambiguous scans still stop without path checks. This does not
execute stock init or change any mount, UFS, or hardware state.

The v20 static ARM64 collector compiled with `-Wall -Wextra -Werror` and
passed the exec trace replay and loss checks. Its repacked archive changes
only `grizzly-composer/trace-collector` from the verified v19 bundle; the
other four images match v19 byte for byte. CPIO and LZ4 roundtrips, the
8 MiB `init_boot` SHA256_RSA4096 AVB verification, all five image hashes,
and an offline size and slot preflight against the saved v19 Fastboot
variables passed. The local `init_boot.img` SHA-256 is
`110a92fdd2a01824f8b7f24ed2994c0faa7476e16ee818e6d0739704512120f1`.
The attended trial and its result are recorded below.

###### Attended v20 PID 1 root path diagnostic

On 2026-11-30 the owner approved one v20 trial. Exact D1 stock A booted
before the trial. The rescue then saved all nine NV partitions privately and
passed phone-side and independent Mac verification: 3,392,151,552 bytes,
matching SHA-256 digests, and read-only, unmounted source partitions. Stock
Android did not boot between that backup and v20. All five checked images
were staged on B while A remained selected; the full 64 MiB `vendor_boot_b`
readback matched. The verified USB ACM sender transferred all 127,569,766
bytes of the Composer payload.

The retained v20 console reports an intact trace with 36,130 records and
64 init exec attempts. The complete PID 1 FD scan inspected 18 entries:
two mount namespace FDs, both matching PID 1's current namespace, 16 other
FDs, zero errors, and no alternate namespace. The guarded child joined that
namespace and chrooted to PID 1's root. Its read-only checks found
`/system/bin/init` and `/grizzly-composer-root/system/bin/init` at the same
device/inode (`1808:78`); the bootstrap and runtime linker paths also
resolved to the same device/inode (`1792:119424`).
`/system/bin/recovery` returned `ENOENT`. The captured init subcontext
still repeatedly logged `Could not execv subcontext init: No such file or
directory`. Thus missing init or linker paths in PID 1's observed root do
not explain the failure. The stat checks do not establish the child
subcontext's root at exec time or prove that an ELF interpreter can be
opened there. The trace's first retained failed exec was
`/apex/com.android.runtime/bin/crash_dump64`, so it does not by itself
identify the first subcontext failure.

The fixture requested its warm return at 120 seconds. Fastboot confirmed A
selected; stock D1 A then booted with `sys.boot_completed=1`, enforcing
stock boot path, and the original VBMeta digest
`291428847dd4ceb93428928f14712738b2994281f10c212501ca42ab2fbcbd8b`.
The raw console, USB observation, and backup remain private on the Mac.
Another powered trial needs separate approval and a fresh verified NV
backup after this stock A boot.

For the next diagnostic, AOSP's
[`Subcontext::Fork`](https://android.googlesource.com/platform/system/core/+/android16-release/init/subcontext.cpp)
switches to its default mount namespace before calling `GetExecutablePath()`
and `execv()`. The latter obtains the path from `/proc/self/exe` in
[`libbase`](https://android.googlesource.com/platform/system/libbase/+/refs/heads/android16-qpr1-release/file.cpp).
The exact string and executable/interpreter open results in the failing
child remain unmeasured. The exact D1 init ELF interpreter was already
identified in the v16 analysis above as
`/system/bin/bootstrap/linker64`; repeating that extraction is unnecessary.
A guarded probe must measure the child at `execv` without executing a second
init or changing mount or device state.

###### Offline v21 stock init interpreter-open fixture

Read-only ADB on stock D1 A reconfirmed `grizzly`,
`CP4A.261105.040.D1`, slot A and `sys.boot_completed=1` after v20.
The stock ADB shell could not read PID 1's root, executable or mount
namespace, so it cannot establish the child's root at the failed `execv`.
The pinned 123,929,245-byte `composer-egl.tar.zst` has SHA-256
`2a1ee3e0ed9d76192ad84d59457c53c55513eaa50beaa1c4619bd739c569d090`.
Its exact `system/bin/init` has SHA-256
`454d8301d12cba4252860facfdd1d44d230bbc2daad2f6107c5a1c27c440beb4`
and names `/system/bin/bootstrap/linker64` in `PT_INTERP`. The pinned
bootstrap linker has SHA-256
`18b5e2a6b6eb0cdb63cf95e446529469efc726266054b1e0fb77961906e79930`;
the runtime deliberately binds the exact D1 Runtime APEX linker over it
before stock init takes over. These offline checks confirm the executable's
interpreter name but cannot prove the failed child's interpreter open.

The D1 stock kernel Image identifies itself as
`6.12.81-android16-6-gf5369e7496cb-ab16467452-4k` and contains the
`open_exec`, `load_elf_binary` and `do_execveat_common` symbol names. Android
common 6.12's
[`binfmt_elf.c`](https://android.googlesource.com/kernel/common/+/refs/tags/android16-6.12-2025-06_r38/fs/binfmt_elf.c)
opens the `PT_INTERP` path through
[`open_exec`](https://android.googlesource.com/kernel/common/+/refs/tags/android16-6.12-2025-06_r17/fs/exec.c).
This suggests a narrower way to distinguish a missing interpreter from a
main executable open failure; symbol strings alone do not guarantee that
the stock kernel will allow the probe.

The v21 fixture adds `open_exec` entry and return probes to the already
guarded init exec trace. It correlates the first failed stock init exec with
the interpreter path and classifies the return as an errno or opened file,
without logging a kernel pointer or process arguments. It checks both
symbols uniquely in `/proc/kallsyms` and refuses stock init handoff if
probe registration fails. The existing NV guard, bounded trace export,
120-second timed return, read-only UFS policy and stock A recovery remain
in place. Trace replay covered interpreter `ENOENT`, a successful file
return, absence of an interpreter open, a target exec after the first 64
other exec attempts, and capture loss. Shellcheck and ARM64 static
compilation passed. The private repack changed only the trace shell and
collector in the inventory CPIO; `boot`, `vendor_boot`,
`vendor_kernel_boot` and `dtbo` remain byte identical to v20. The new
8 MiB `init_boot` passed SHA256_RSA4096 AVB verification and has SHA-256
`c3431476d4080c41e5be6199cf8774d4d5058a815250aa7118df1eac5d1afdfd`.
At packaging time no v21 hardware boot had run. The first trial is recorded
below; another powered trial needs separate approval and a fresh
nine-partition backup after the latest stock A boot.

###### Attended v21 stock init interpreter-open trial

On 2026-11-30 the owner approved one v21 boot. Exact D1 stock A was
healthy before it. The rescue saved all nine NV partitions privately,
with matching phone-side and independent Mac SHA-256 checks,
3,392,151,552 total bytes, mode-0600 files, and read-only, unmounted
source partitions. Stock Android did not boot between the backup and v21.
All five v21 images passed the B stage check; the full 64 MiB
`vendor_boot_b` readback matched the supplied image. Slot A remained
selected until the single v21 boot request.

The Mac saw no verified Composer ACM endpoint, so it sent no RAM payload.
The matching retained `SYSTEM_LAST_KMSG` shows why: stock `ufs.ko` reached
its lane setup but the `0x1560` DME SET timed out at 3.200756 seconds;
`link startup failed -110` and `ufshcd_async_scan failed: -110`
followed. At 22.701050 seconds the guarded inventory reported all nine
NV labels missing and stopped. The Composer receiver and new `open_exec`
probes were never armed, and there is no interpreter-open result from
this boot. No stock init service start or `storageproxyd` appears in the
matching bounded boot record. This is the intermittent stock UFS lane
setup failure already seen in an earlier Composer trial, not evidence
about the v21 trace design.

The independent warm return fired at 120.004996 seconds. Fastboot
confirmed stock A selected. Exact D1 Android then booted on A with
`sys.boot_completed=1`, enforcing SELinux and verity, and its original
VBMeta digest
`291428847dd4ceb93428928f14712738b2994281f10c212501ca42ab2fbcbd8b`.
The raw USB observation and kernel records remain private on the Mac.
Another v21 attempt requires a new owner approval and a fresh verified
backup after this stock A boot.

The owner approved one unchanged v21 retry on 2026-11-30. Exact D1 stock A
passed the preflight. A new private rescue backup again passed phone-side
and independent Mac verification for all nine read-only, unmounted NV
partitions (3,392,151,552 bytes). Android did not boot between that backup
and the retry. The same five v21 images passed the live B stage check and
full 64 MiB `vendor_boot_b` readback while A remained selected.

The Composer endpoint again did not enumerate on the Mac, and no payload
was transferred. The matching retained boot record shows `ufs.ko` loaded
at 2.436940 seconds, calibration completed at 2.665935 seconds, and the
same DME SET of lane attribute `0x1560` to `2` timed out at 3.200752
seconds. Link startup and the asynchronous scan returned `-110`; all nine
NV labels were missing and the inventory stopped at 22.705491 seconds.
The new interpreter-open probes were never armed. No stock init service
or `storageproxyd` started in this bounded record. The independent warm
return fired at 120.006791 seconds, Fastboot confirmed A selected, and
exact D1 stock Android booted with `sys.boot_completed=1`, enforcing
SELinux and verity, and the original VBMeta digest. The private raw logs
and fresh backup are retained on the Mac. Two consecutive v21 boots have
now stopped at the same stock UFS lane setup step before reaching the
diagnostic; neither measures the interpreter-open cause. Do not treat
another unchanged retry as a trace result.

The saved failing boots from the earlier D1 fixture, the frame-start
fixture and both v21 attempts all reached the same `0x1560` timeout
about 0.53 seconds after calibration. Their `ufs.ko` load times overlap
successful boots, so module-load timing alone does not explain the
failure. The v21 retry's host dump reports `last intr status=0x400`
near the calibration interval, but that retrospective status cannot
identify whether the lane command was dispatched, completed in hardware,
masked, or acknowledged before its waiter timed out. The expanded UIC
trace above is the next bounded diagnostic: compare dispatch, send,
`IS`/`IE`, reply and signed wait result for `0x1560` on both successful
and failed UFS startups. An absent event is meaningful only if its
trace buffer and missed-probe checks pass.

The lane-filter fixture was repacked offline from the verified stock D1
UIC bundle. Its appended inventory archive differs in exactly one member,
`grizzly-inventory/stock-ufs-uic-trace.sh`; the other four boot images are
byte-identical to the previously attended UIC fixture. The new 8 MiB
`init_boot.img` has SHA-256
`a465a4725fd78c695070cf15b870cf5e1f5e4b1076b9ad74e3bf21048a9c7288`.
Archive re-extraction, exact ramdisk readback, AVB SHA256_RSA4096 verification,
all five image hashes, shell syntax, the seven-probe filter mock and a
trace-export mock requiring a lane dispatch passed. The archive adds 320
compressed bytes. The slot checker passed against an
earlier saved Fastboot snapshot with healthy A and both D1 bootloader
versions measured. Current hardware state still requires the ordinary live
preflight. This fixture has not been booted.
It needs a new owner approval and a fresh, independently verified NV backup
after the latest stock A boot before any B staging.

###### Attended stock D1 lane UIC trace

On 2026-11-30 the owner approved one attended lane-trace trial. Exact D1
stock A passed the preflight. The guarded rescue copied all nine NV
partitions (3,392,151,552 bytes) to a private Mac directory; phone-side
digests and an independent Mac pass matched, with read-only, unmounted
sources and mode-0700/0600 destination permissions. Stock Android did not
boot between the backup and trace trial. Both sets of five B images passed
the live stage check and full 64 MiB `vendor_boot_b` readback. A remained
the recovery slot until each single B boot request.

The seven probes armed at kernel uptime 1.072548 seconds, before factory
`ufs.ko` loaded at 1.425528 seconds. This trial reached a successful UFS
startup. The selected trace-clock rows were:

| Trace time | Existing stock operation | Result |
| ---: | --- | --- |
| 2.012213–2.012898 s | First `DME_SET 0x1560=2` | Dispatch and send, `IS=0x400` with `IE=0x470`, reply ARG2/ARG3 zero, wait return 0. |
| 2.012934–2.013890 s | `PA_PWRMODE=0x44` | Asynchronous pending `0x10`, return 0. |
| 2.536110–2.589355 s | `DME_GET 0x1587` | `IS=0x400` with `IE=0x71ef5`, reply ARG3 `0x5`, wait return 0. |
| 2.595256–2.595400 s | Second `DME_SET 0x1560=2` | `IS=0x400` with `IE=0x171ef5`, reply ARG2/ARG3 zero, wait return 0. |
| 2.595849–2.597875 s | `PA_PWRMODE=0x11` | Asynchronous pending `0x10`, return 0. |

The trace retained 25/25 events with no omission, malformed row or loss;
both lane dispatches were counted and all seven probes reported zero
misses. The 29 selected UIC trace rows match byte for byte in retained
ramoops and the matching `SYSTEM_LAST_KMSG` entry. The NV guard completed
for all nine targets and logged `capture_ok=yes`. The 90-second timer
requested the warm return at kernel uptime 90.942309 seconds. Fastboot
returned, stock A was selected, and exact D1 Android completed boot with
enforcing SELinux and verity and the original VBMeta digest. The raw
captures and backup remain private on the Mac; redundant full-partition
readbacks were discarded after matching hashes were recorded.

This establishes a successful `0x1560` baseline. It does not explain the
intermittent v21 timeout because that failure did not occur on this boot.
A failure capture with the same bounded tracer would distinguish a missing
send, a missing or masked completion, and a waiter that misses a delivered
reply. Another B boot requires a fresh owner approval and NV backup after
this stock A boot.

###### Attended stock D1 lane UIC trace retry

On 2026-11-30 the owner approved one retry of the unchanged, verified
lane-UIC fixture. Exact D1 stock A passed preflight. The guarded rescue
again copied and independently verified all nine NV partitions
(3,392,151,552 bytes) to a private Mac directory from read-only,
unmounted sources. Stock Android did not boot between that backup and the
single slot B UIC boot. Both five-image B stages and their full 64 MiB
`vendor_boot_b` readbacks passed. A was selected for each return.

The seven probes armed at kernel uptime 0.984755 seconds, before the
factory `ufs.ko` load at 1.335316 seconds. This run also reached a
successful UFS startup. The trace clock recorded the first
`DME_SET 0x1560=2` dispatch through successful wait at
1.531872–1.531909 seconds: `IS=0x400`, `IE=0x470`, reply ARG2/ARG3 zero,
return 0. The second completed at 1.553355–1.553384 seconds with
`IS=0x400`, `IE=0x171ef5`, reply ARG2/ARG3 zero and return 0. The
intervening `PA_PWRMODE=0x44` and `DME_GET 0x1587` completed, as did
the following `PA_PWRMODE=0x11`. The trace retained 25/25 events,
counted both lane dispatches, reported zero omitted, malformed or lost
rows, and all seven probes reported zero misses. The 29 selected UIC
rows and the entire 61-line filtered report match byte for byte between
ramoops and the matching `SYSTEM_LAST_KMSG` entry.

The NV read-only guard completed for all nine targets with
`capture_ok=yes`. The 90-second timer requested a warm return at kernel
uptime 90.854761 seconds. Fastboot returned with stock A selected;
exact D1 Android completed boot with SELinux and verity enforcing and
the original VBMeta digest. Raw traces and the backup remain private.
This is a second successful `0x1560` baseline. Neither attended lane-UIC
trace boot reproduced the earlier intermittent v21 timeout, so neither
identifies where the failing command loses completion. A further trial
requires fresh owner approval and a fresh verified NV backup after the
latest stock A boot.

###### Offline Composer plus lane-UIC fixture

Both attended lane-UIC boots succeeded, whereas the two v21 Composer
boots timed out setting `0x1560=2`. The smaller inventory boot and the
Composer boot load UFS at different points in initialization; the
successful captures therefore do not resolve the Composer failure.
The next diagnostic pairs the same passive, bounded seven-probe UIC
trace with the verified v21 Composer receiver. It arms before factory
`ufs.ko`, closes after the guarded disk scan, and then follows the
existing NV guard and Composer path only if UFS succeeds. A failing
boot should still export the dispatch, send, interrupt, reply and wait
rows through ramoops and `SYSTEM_LAST_KMSG`; a missing event is useful
only when the trace summary reports no loss and all probes report no
misses. This changes neither the UFS driver nor its vote sequence.

The init selector now permits `ufs-power-trace` and `ufs-uic-trace`
alongside USB2 only for the RAM Composer fixture, retaining the USB2
NV guard. `pack-stock-inventory.py --ram-composer-uic-trace` exposes
that pairing for reproducible packaging and rejects the option without
`--ram-composer`. A private repack of the verified v21 image changed
only `init` and four UIC marker/helper members in its inventory CPIO.
The Composer, USB, NV guard and 120-second return markers remain present;
`boot`, `vendor_boot`, `vendor_kernel_boot` and `dtbo` are byte identical
to v21. The new 8 MiB `init_boot.img` has SHA-256
`9fb9bd6465079ffa4820ed9f4edbfc64f17099776067b45e676cb5758aea0e7c`.
Archive extraction and compression roundtrips, ramdisk readback,
SHA256_RSA4096 AVB verification, all five image hashes, shell syntax,
ShellCheck excluding existing cross-file variable and unused-loop
warnings, and the slot checker against a saved healthy-A Fastboot
snapshot passed. This image has **not** booted. The private payload,
signing key, traces and NV backups are not in the repository.

The next attended trial requires a new owner approval and a fresh,
independently verified nine-partition NV backup after the latest stock
A boot. Recheck live A, stage only the five B images, verify full
`vendor_boot_b` readback, boot B once and catch the timed Fastboot
return with Volume Down. Stop if the probe does not arm before UFS,
the NV guard fails, capture loss or a missed probe makes the result
ambiguous, or the timed return fails. Select and boot stock A before
retrieving the bounded record. A failed UFS scan means no Composer
receiver, stock init, or `storageproxyd` result from that boot.

###### Attended Composer plus lane-UIC trial

On 2026-11-30 the owner approved one v22 combined trial. Exact D1 stock A
passed preflight. The guarded rescue backed up all nine NV partitions
(3,392,151,552 bytes) privately; phone-side and independent Mac SHA-256,
size, read-only, unmounted and permission checks passed. Stock Android did
not boot between the backup and v22. Both five-image B stages and their
full 64 MiB `vendor_boot_b` readbacks passed; A was selected for the
recovery path. The v22 B boot received and verified all 127,569,766 bytes
of its pinned Composer payload over USB. Reaching that receiver is
indirect evidence that UFS and the NV guard completed, but the early
kernel record was not retained to check their logged results directly.

The 120-second independent timer requested the warm return and Fastboot
returned. After selecting A, exact D1 stock Android completed boot with
enforcing SELinux and verity and the original VBMeta digest. The current
`console-ramoops-0` retained 2,097,140 bytes, starting only at kernel
uptime 70.099758 seconds. The matching `SYSTEM_LAST_KMSG` entry is
explicitly truncated. Neither contains the early UIC rows, probe
profile or NV-guard log. Thus this boot did **not** capture the intended
lane-command evidence; payload transfer alone cannot classify dispatch,
interrupt delivery or waiter completion. The raw records and fresh NV
backup remain private. Redundant vendor boot readbacks were discarded
after matching hashes were recorded.

A later review of the retained 70–120-second window found a separate
Composer result. At 114.425 seconds, the already-armed exec collector
reported an intact trace (`records=56158`, `init_execs=64`). Its first
captured failed stock-init exec was
`/grizzly-composer-root/system/bin/init`, `ret=-2`; the correlated
`open_exec` for that same thread attempted its ELF interpreter path
`/system/bin/bootstrap/linker64` and returned `-2` (`ENOENT`). The
retained console also repeats the subcontext `execv` failure. The
collector then inspected PID 1's FDs: both mount-namespace FDs matched
PID 1's current namespace, and its short-lived child found the init
alias and bootstrap linker in PID 1's root. Those path checks happened
**after** the failed exec and in the collector's child. They do not
measure the failing thread's root or mount view at the interpreter open.
The recorded `ENOENT` therefore narrows the Composer failure to the
interpreter lookup but does not yet identify why that lookup failed.
This finding does not change the v22 UIC result: the early UIC rows were
still lost. The next Composer diagnostic should capture the failing
thread's root and namespace at `open_exec` without executing another
stock init or reading unpowered hardware.

AOSP Android 16's
[`Subcontext::Fork`](https://android.googlesource.com/platform/system/core/+/android16-release/init/subcontext.cpp)
switches the child to the default mount namespace before `execv`, and
[`SetupMountNamespaces`](https://android.googlesource.com/platform/system/core/+/android16-release/init/mount_namespace.cpp)
uses one namespace in recovery or Microdroid. The two matching PID 1
FDs are consistent with that one-namespace branch, but the collector
did not capture the branch decision when D1 init made it. Nor does
this AOSP source prove the exact D1 binary's behavior. A read-only
stock-A ADB check confirmed the expected D1 kernel release and A slot,
but the shell was denied access to `/sys/kernel/btf/vmlinux`. Do not
derive a kernel `task_struct` offset from another build to probe the
child's root; a future same-thread probe needs a verified D1 layout or
a kernel API that avoids such offsets.

The next fixture should keep the same pre-UFS Composer setup but end
after exporting the bounded UIC trace, before the later Android init
log traffic overwrites the retained console. Its return deadline must
still cover the 20-second failed-disk scan. Another powered trial
requires a separate owner approval and a fresh verified NV backup after
this stock A boot.

###### Offline Composer UIC capture-only fixture

The v23 fixture implements that shorter capture. It retains v22's stock
module order, seven passive UIC probes, UFS trace export, and read-only
NV guard. A regular `ram-composer-uic-capture-only` marker, accepted only
with the Composer, UIC and NV guard markers and without `ram-composer-late-usb`,
stops PID 1 after the UIC trace and NV guard. It does not start the Composer
USB receiver or accept a payload. Both the independent Composer timer and
the fallback timer use the existing 50-second exec-trace deadline, which
covers the bounded 20-second disk scan even on a UFS failure. The seven
probe result rows are emitted before the quiet wait for that timer.

The private five-image bundle was repacked from the hash-verified v22 image.
Only `init` and the two capture-mode markers changed in its CPIO; the other
four boot images are byte-identical to v22. The RSA-4096 AVB footer and
unpacked ramdisk were verified offline. `init_boot.img` SHA-256 is
`2be46065baebb384818f75e2765381f068f5bd67aec040253e6b333c7cbb4d5a`.
Those offline checks preceded the attended result below.

###### Attended Composer UIC capture-only trial

On 2026-11-30 the owner approved the v23 trial. Exact D1 stock A passed
preflight. The guarded B rescue copied all nine NV partitions
(3,392,151,552 bytes) privately; phone-side and independent Mac SHA-256,
size, read-only, unmounted and permission checks passed. Stock Android did
not boot between the backup and v23. Both five-image B stages and their
full 64 MiB `vendor_boot_b` readbacks passed. The v23 fixture then booted
once on B. Its 93,989-byte `console-ramoops-0` retained PID 1 startup,
the complete UIC export, the NV guard, and the 50-second warm return.

The seven probes armed before factory `ufs.ko` loaded. The exporter reported
`entries=25/25 matches=25 omitted=0 malformed=0 lost=0 lane_dispatch=2`
and `probes=7 missed=0`. Both `DME_SET 0x1560=2` calls have an ordered
dispatch, send, `IS=0x400` IRQ, zero-error reply and waiter return 0.
The read-only NV guard completed for five parents and nine targets; the
fixture reported `capture_ok=yes nv_guard=passed`. The independent timer
requested the warm return at 50 seconds. Fastboot returned, A was selected,
and exact D1 stock Android completed boot with enforcing SELinux and verity
and the original VBMeta digest. The backup and raw trace remain private.

The intermittent lane-command timeout did **not** reproduce. This trial
shows that the capture-only return retains the evidence when UFS succeeds;
it does not establish whether a failed command loses its IRQ, receives an
error reply, or times out after completion. Any further powered trial needs
a fresh verified NV backup after this stock A boot and separate approval.

###### Offline v24 Composer outer-linker diagnostic

The v22 trace proves that an `open_exec` of
`/system/bin/bootstrap/linker64` failed for a stock-init subcontext, while
the later PID 1 root check found that path. An outer-root lookup is one
possible explanation, not a finding: AOSP's subcontext normally inherits
PID 1's root, and the exact D1 child's root at the failed open has not
been observed. The verified v22 factory initramfs prefix contains
`/system/bin` but no `/system/bin/bootstrap`; the appended inventory
CPIO likewise adds no outer `/system` path. Thus the interpreter would be
missing if that child used the outer initramfs root.

The v24 diagnostic adds a regular, fail-closed marker. Only with that
marker and the Composer NV guard, it verifies that outer `/system` and
`/system/bin` are directories on the same filesystem as `/`, that
`/system/bin/bootstrap` is
absent, and that the exact bound Runtime APEX linker exists under the
private RAM root. It creates only the outer rootfs
`/system/bin/bootstrap/linker64` symlink to that already verified inode
and checks its device/inode. The normal stock-init chroot's interpreter
path and the v22 exec trace, UFS probes, NV guard and 120-second return
remain in place. If the correlated interpreter open becomes a file
return, that supports an outer-root lookup; if it remains `ENOENT`, this
single alias did not address the failure. Neither outcome by itself
proves that Composer started or that the child root is identified.

The private v24 bundle was repacked from the hash-verified v22 images.
Only `init`, `stock-composer-runtime.sh`, and the added marker differ in
its appended CPIO; the other four images are byte-identical to v22.
Archive extraction and LZ4 roundtrips, exact ramdisk readback,
SHA256_RSA4096 AVB verification, all five hashes, shell syntax and
ShellCheck excluding pre-existing cross-file diagnostics passed. The
8 MiB `init_boot.img` SHA-256 is
`701edc24999462af8bff9db1c15fe68307af790433d1877eb25e1aa3b591fc0d`.
The slot checker passed against a saved healthy-A Fastboot snapshot with
both D1 bootloader versions measured. The attended result follows.

###### Attended v24 Composer outer-linker trial

On 2026-12-01 the owner approved one v24 trial. Exact D1 stock A passed
preflight. The guarded rescue copied all nine NV partitions
(3,392,151,552 bytes) privately; phone-side and independent Mac SHA-256,
size, read-only, unmounted and permission checks passed. Stock Android did
not boot between this backup and v24. Both five-image B stages and their
full 64 MiB `vendor_boot_b` readbacks passed. The pinned Composer payload
transferred and verified all 127,569,766 bytes. The 120-second warm return
reached Fastboot; stock A was selected and exact D1 Android completed boot
with enforcing SELinux, the original VBMeta digest and boot completion.

The retained 2 MiB `console-ramoops-0` begins at 110.82 seconds because
the later subcontext restart loop filled the ring. At 114.52 seconds the
intact exec trace reported 62,889 records, 64 init execs and **no failed
init or stock-init exec in its capture window**. The PID 1 root check found
`/system/bin/bootstrap/linker64` and the bound Runtime APEX linker at the
same device/inode. This is a material change from v22's correlated
stock-init interpreter `open_exec` failure with `errno=-2`; it supports
the outer alias hypothesis, but the early alias setup and exact first
interpreter open were overwritten, so this trial does not prove which
root that child used or that Composer started.

The surviving 110.82–120.56-second log instead shows repeated
`vendor_init` denials against rootfs-labelled `ld.config.txt` and
`libbase.so`, followed by subcontext exit status 1 and restart. In that
retained interval there are 6,793 `vendor_init` AVC denials and 1,699
status-1 exits. This is the next observed blocker: the private RAM root's
linker configuration and libraries need an exact SELinux label and access
audit before another fixture. The early UIC and NV guard lines are also
outside the retained ring; their absence is a capture limit, not a UFS or
guard failure finding. No display frame or successful Composer startup was
verified. The raw trace, USB observations and NV backup remain private.

###### Offline v25 Composer root-path diagnostic

The exact D1 `plat_file_contexts` in the private factory extraction maps
`/linkerconfig(/.*)?` to `linkerconfig_file`,
`/system/etc/ld.config.*` to `system_linker_config_file`, and
`/system/lib(64)?(/.*)?` to `system_lib_file`. V24 instead logged
`rootfs` as the target label on its denied linker configuration and
`libbase.so` reads. The saved v24 ring identifies inode 653 for
`/system/etc/ld.config.txt`, inode 266 for
`/linkerconfig/ld.config.txt`, and inode 681 for `libbase.so`, all on
`rootfs`. This suggests a root-view or mount-label mismatch, but the
denial alone does not identify which namespace supplied those inodes.

The v25 collector adds only bounded `stat` calls for those three exact
paths in its original outer RAM root and PID 1's current root at the
existing 114-second export. It logs device and inode numbers for direct
comparison with the AVCs. It does not enter a vendor child, change
labels or mounts, open display or storage devices, or add MMIO reads.
The existing exec trace, NV guard and 120-second return are retained.
The aarch64 static collector compiled with warnings as errors in the
offline D1 build container; its Linux replay and trace-loss checks passed.
The private five-image bundle changes only this collector in the v24
CPIO. CPIO extraction and LZ4 roundtrips, exact ramdisk readback,
SHA256_RSA4096 AVB verification, all five hashes and the saved healthy-A
slot check passed offline. `init_boot.img` SHA-256 is
`defe52ee339ed04f436a222d15c4041108f7f96eeeb2c733b93606270be85499`.
The first approved attempt stopped at the backup rescue, as recorded
below. A later attended attempt completed the revised rescue and booted
v25 once; its result follows the rescue record.

###### Attended v25 backup-rescue failure

On 2026-12-01 the owner approved one fresh NV rescue and v25 trial.
Exact D1 stock A passed preflight. The five checked rescue images were
staged on B, the full 64 MiB `vendor_boot_b` readback matched, and the
rescue boot was requested. The bounded 100-second USB observer saw the
phone leave Fastboot but no verified ACM reader. The host therefore made
no backup request and staged **none** of the v25 images. The screen was
black. The owner used Power and Volume Down to reach Fastboot; A was
selected, both buttons were released, and exact D1 stock Android booted
with enforcing SELinux, the original VBMeta digest and boot completion.

After the button recovery, `/sys/fs/pstore/console-ramoops-0` was absent.
The stock DropBox path yielded no new rescue console entry. A private,
read-only bugreport contained the ABL `bl_data.bin` archive but no
attributable Linux rescue trace; its boot metadata alone does not explain
the missing USB reader. This attempt does not establish whether the
rescue reached its USB setup or stopped earlier. The raw USB observation,
bugreport and Fastboot records remain private. A new approved attempt
must repeat the fresh nine-partition backup before v25 can boot.

###### Offline no-host rescue return

The failed v25 rescue had no attributable console after the owner used
Power and Volume Down. Its independent NV timer waits 1,200 seconds even
when no host ever sends the first `NV1 PROBE`; the Mac's reader discovery
window was only 100 seconds. A guarded rescue variant now asks for a warm
return at 180 seconds if no valid probe completed. Once the restricted
reader replies to a guarded `NV1 PROBE`, it creates a root-owned 0600
marker in RAM; the timer then keeps the original 1,200-second deadline
for the 3.16 GiB copy and independent verification. A marker already
present at boot makes the NV fixture refuse to start. This is a timeout
and log-retention diagnostic, not evidence that the earlier rescue
reached USB setup or that ramoops will survive a warm return.

The private offline repack used the exact previously checked NV rescue
bundle. Only its PID 1 and static NV reader members changed; all other
CPIO members and four boot images compared byte for byte. The new reader
compiled as a static AArch64 executable with warnings as errors. CPIO
record and LZ4 roundtrips, exact factory ramdisk prefix, signed
`init_boot` ramdisk readback, SHA256_RSA4096 AVB verification and the
saved measured-slot image check passed. The new `init_boot.img` SHA-256
is `44b0d4c0ed89760617f6e404f8772612153be8c7ea59d1117c9553ab2f61c2af`.
The revised rescue subsequently booted in the attended v25 trial below.
Its host answered the guarded probe, so the full backup window applied;
this trial did **not** exercise the 180-second no-host return. The private
images, signing key and backup stay off-repo. A live slot and size
preflight, new owner approval, and a fresh independently verified
nine-partition NV backup after the latest stock A boot remain required
for another powered trial. If the no-host timer fires, catch Fastboot
with Volume Down and retrieve any preserved console from stock A;
classify a missing or truncated console as inconclusive.

###### Attended revised NV rescue and v25 Composer root-path trial

On 2026-12-01, after a separate owner approval, exact D1 stock A passed
the live preflight. The five revised rescue images were staged on B;
the full 64 MiB `vendor_boot_b` readback and measured slot check passed.
The rescue answered `NV1 PROBE`. Its reader copied 3,392,151,552 bytes,
and phone-side plus independent Mac checks verified all nine expected NV
partitions, their sizes and SHA-256 hashes, read-only and unmounted state,
and private file permissions. One serial framing recovery occurred during
the copy without invalidating the final verification. The owner caught
the rescue's warm return in Fastboot, and A was selected. Android was
kept off between the verified backup and v25.

The five v25 images then passed live preflight, staging, full
`vendor_boot_b` readback, and measured slot check. The single B boot's
USB sender transferred and verified all 127,569,766 payload bytes. The
120-second timed return reached Fastboot; stock A was selected and
booted. Exact D1 build, boot completion, enforcing SELinux and the
original VBMeta digest were confirmed. Stock A yielded a 2,097,140-byte
`console-ramoops-0` and a `SYSTEM_LAST_KMSG` DropBox record; raw captures
and the NV backup remain private.

The retained console at 114.697 seconds shows the outer RAM root's
`/linkerconfig/ld.config.txt`, `/system/etc/ld.config.txt`, and
`/system/lib64/libbase.so` with device 2 and inodes 266, 653 and 681.
The repeated `vendor_init` AVCs identify those same three inode numbers
as `rootfs`-labelled targets. PID 1's current root instead reports device
1808 for the corresponding paths: inode 839799 for `/linkerconfig`, no
`/system/etc/ld.config.txt` (`ENOENT`), and inode 2052464 for
`libbase.so`. Thus the denied objects match the outer root, rather than
the sampled PID 1 root. The check does not capture the failing child at
the instant of access, so its exact mount namespace remains unproved.
The surviving trace still reports 64 init execs with no failed init exec,
while `vendor_init` repeatedly exits status 1 after the denials. It does
not establish Composer startup, a frame or scanout. The next offline
change should correct the labels or path setup for the actual outer-root
objects and verify the resulting access before another powered boot.

The saved D1 policy permits all domains to read `linkerconfig_file` and
`system_linker_config_file` and to read and execute `system_lib_file`;
it does not give the same access to these `rootfs`-labelled copies. The
private Composer EROFS already contains a generated
`linkerconfig_file` copy under
`/system/etc/grizzly-composer/linkerconfig-root/`, and its system image
contains `libbase.so`. A narrow next fixture can check hashes, file
types and labels, then bind only verified, read-only, already-labelled
sources over the three outer-root files before stock init runs. The
`/system/etc/ld.config.txt` source and effective label need particular
care because that path is absent in PID 1's sampled root. These are
offline design candidates, not a tested fix. No bind or SELinux policy
change has been made.

###### Offline v26 outer-root label diagnostic

Unpacking the exact v25 `vendor_boot` ramdisk clarified why a direct bind
from the existing Composer EROFS is premature. Its outer
`/linkerconfig/ld.config.txt` is an empty regular file, while
`/system/etc/ld.config.txt` is a distinct 356-byte bootstrap file.
`/system/lib64/libbase.so` is 234,984 bytes. The generated, read-only
Composer EROFS linker configuration is 269,056 bytes. Substituting it for
either outer configuration would change file contents as well as labels.
The saved D1 policy and EROFS build rule identify candidate readable
labels, but they do not prove the labels visible from the failing boot's
mount view.

V26 therefore keeps the v25 runtime, NV guard, USB payload and
120-second return intact and changes only the static trace collector.
At its existing bounded export, the collector reports `security.selinux`
for the three outer-root files and the three corresponding source paths
under the Composer root, with explicit errno if an xattr is unavailable.
It also reports source device and inode numbers. It reads no file
contents, changes no labels or mounts, and adds no device or MMIO access.
Its result can select a later byte-preserving repair; it cannot itself
make `vendor_init` work.

The AArch64 collector compiled statically with warnings as errors in the
offline D1 container, and the Linux exec-trace replay and loss checks
passed. The private five-image bundle changed only
`grizzly-composer/trace-collector` in the checked v25 CPIO. CPIO and LZ4
roundtrips, exact ramdisk readback, SHA256_RSA4096 AVB verification, all
five image hashes and comparison of the other four images with v25
passed. `init_boot.img` SHA-256 is
`f225cd9a92ce276ff5c14a373c32f99a1378ebd5c98a96e6bbc0c31038230d40`.
V26 subsequently booted once in the attended trial below. Its images and
signing key remain private. Any later powered trial requires a fresh,
independently verified nine-partition NV backup after the latest stock A
boot, a live slot and size preflight, owner approval, full B readback,
and attended return to stock A.

###### Attended v26 outer-root label diagnostic

On 2026-12-01, exact D1 stock A passed the live preflight. The revised
rescue's five images passed staging and full 64 MiB `vendor_boot_b`
readback. It answered the guarded USB probe and backed up all nine NV
partitions (3,392,151,552 bytes). Phone-side hashes and independent Mac
checks of sizes, SHA-256, read-only and unmounted state, partition
names, and private permissions passed. The bridge recovered serial framing twice
without invalidating final verification. The owner caught the warm
return in Fastboot and selected A; Android stayed off until v26.

The five v26 images then passed live slot preflight, staging, full
`vendor_boot_b` readback and measured slot check. The single B boot's
USB sender transferred and verified all 127,569,766 payload bytes. The
120-second timed return reached Fastboot; stock A was selected and
booted. Exact D1 build, boot completion, enforcing SELinux and the
original VBMeta digest were confirmed. Stock A yielded a 2,097,140-byte
`console-ramoops-0`. The 8,312,347-byte `SYSTEM_LAST_KMSG` DropBox export
contained no matching v26 namespace/context markers; the findings below
come from the retained console. Raw captures and the fresh NV backup
remain private.

The retained console at 114.467 seconds reports the same outer-root
inodes as v25: 266, 653 and 681 on device 2. All three are labelled
`u:object_r:rootfs:s0`. The Composer EROFS candidates are on device
1808: inode 839799 is `linkerconfig_file`, inode 839755 is
`system_file`, and inode 2052464 (`libbase.so`) is
`system_lib_file`. PID 1's sampled root again resolves
`/linkerconfig/ld.config.txt` and `libbase.so` to the EROFS inodes and
lacks `/system/etc/ld.config.txt`. The trace is intact for 61,965
records and reports 64 init execs with no failed init exec in its
capture window. It does not show successful `vendor_init` service work,
Composer startup or scanout. The outer files' measured `rootfs` labels
explain the repeated AVC target labels, but the failing child's instant
mount namespace is still unmeasured. A later repair must preserve each
outer file's exact contents while supplying a label the stock policy
permits; binding the existing 269,056-byte linker config over the empty
or 356-byte outer config would not meet that requirement.

###### Offline v26 byte-preserving repair check

The v26 `vendor_boot.img` matches its private image manifest. Unpacking
its first vendor ramdisk fragment and extracting the exact outer-root
files gives SHA-256 `e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855`
for the empty `/linkerconfig/ld.config.txt`,
`850e6c29e68eec2ca97850084052fe8b379f23406b96dec8187edef7dd595421`
for the 356-byte `/system/etc/ld.config.txt`, and
`8c95f9e5144636eac55491ae3179271bf52ef9ef3b1fff9655bfee8a2b370ce1`
for the 234,984-byte `/system/lib64/libbase.so`. The pinned exact D1
Composer input archive also has that `libbase.so` size and hash, whereas
its generated linker configuration is 269,056 bytes with SHA-256
`aa8733c70fafa3a77eb0618132662222233b5cdf607dc427d32c6a1f65081933`.
Thus the existing labeled system EROFS `libbase.so` is a possible source
for a byte-preserving bind, subject to a runtime hash and inode guard.
Neither linker configuration can be replaced by the generated config
without changing bytes. A later fixture needs separately labeled,
read-only copies of those exact two vendor-ramdisk files, plus verified
source labels and target hashes before binding. No such fixture has
been booted; the failing child's mount view remains unknown.

###### Offline v27 exact-label fixture

The v27 payload packer takes the pinned v26 `vendor_boot.img` and the
pinned four-image Composer stream. It extracts the two exact linker
configurations from the first vendor ramdisk fragment into a separate
16,384-byte EROFS image. Their `security.selinux` xattrs are respectively
`linkerconfig_file` and `system_linker_config_file`; an EROFS extraction
roundtrip with locally cached erofs-utils 1.9.4 checked both labels,
lengths and SHA-256 hashes without network access. The four
original EROFS members remain byte for byte identical. The five-image
payload is 127,570,193 bytes, SHA-256
`72d45fa280311a8e373640a4f8a54b303a68408465238bd2cffcfc89dbcbd0bf`;
an independent rebuild gave the same digest. The new image is uncompressed;
the existing stock images retain their original encoding. The payload,
vendor bytes and build tools remain private.
The local EROFS extractor could not read `libbase.so` from the existing
Zstd-compressed system image, so its source hash is checked by the
first-stage runtime; the pinned Composer input has the exact outer-root
hash, but that alone does not establish the mounted image's bytes.

The v27 RAM fixture accepts the fifth image only with its dedicated
regular-file marker, the existing outer-linker marker and NV guard.
Before stock init, it checks the NV guard again, verifies loop 6 is
read-only, and mounts the new EROFS read-only. It checks the hashes of
all three source and outer-root target files, then checks source SELinux
contexts. It bind-mounts the two exact configs and the existing system
EROFS `libbase.so` over their outer-root counterparts. After each bind,
it checks the EROFS read-only mount record and source/target inode; a
static helper checks the resulting contexts. Any mismatch stops before
stock init while the independent 120-second return remains armed.
The new C helper compiled as static AArch64 with warnings as errors;
both guard modes refused an environment without the marker. Shell
syntax and the changed shell lines passed. CPIO/LZ4 and signed
`init_boot` ramdisk roundtrips, SHA256_RSA4096 AVB verification, all
five boot-image hashes and comparison of the other four images with v26
passed offline. The new `init_boot.img` SHA-256 is
`daf2dbcbc4d7d9122e29db1ba81c20ab16677c8e2abf56b245be52cdf2bc6ceb`.

**v27 trial gate (applied on 2026-12-01):** Obtain new owner
approval, take a fresh independently verified nine-partition NV backup
after the latest stock A boot, keep Android off between rescue and v27,
run the live slot/size preflight, stage only the five B images with full
`vendor_boot_b` readback, and arm the USB sender before booting B once.
Stop if any backup, payload, loop, hash, label, mount or NV guard check
fails; do not retry an image in the same approval. Expect a verified
outer-label bind line and retained `vendor_init` service evidence before
claiming progress. Catch the timed Fastboot return with Volume Down,
select A and verify exact healthy stock D1. A missing or wrapped console
is inconclusive. The failing child's mount view and successful Composer
startup remain unproved until a retained trace demonstrates them.

###### Attended v27 outer-label trial and offline v28 block-size repair

On 2026-12-01, stock A passed the exact D1 build, slot, verified-boot
digest, completed-boot and enforcing-SELinux checks. The rescue's five
B images passed live preflight and full 64 MiB `vendor_boot_b` readback.
Its nine read-only, unmounted NV partitions (3,392,151,552 bytes) passed
phone-side and independent Mac SHA-256 verification. Android remained
off between that backup and v27. The five v27 B images and full vendor
boot readback passed, and the USB receiver verified all 127,570,193
payload bytes. The NV guard passed again before the Composer mounts.

The retained console shows four stock EROFS partitions and both APEX
images mounted, followed by the new loop 6 image. At 27.368477 s the
kernel rejected that image with `erofs_read_superblock: blkszbits 14
isn't supported`; first stage then logged `Composer startup refused at
step=ram-root` and stopped before stock init. The 120-second return
was requested, but UFS reported a UIC command timeout during the
restart. The screen remained black, so the owner used the attended
Power + Volume Down Fastboot fallback. A was selected and exact stock
D1 booted to completion with enforcing SELinux. No outer-label bind,
`vendor_init` service or display success can be inferred from v27.

The private v27 EROFS superblock independently reports 16,384-byte
blocks: macOS arm64's page size was the packer's implicit mkfs default.
The packer now requests 4,096-byte blocks explicitly and rejects any
other EROFS superblock before packaging. The offline v28 image reports
4,096-byte blocks in both the raw superblock and `dump.erofs`; `fsck.erofs`
extracted the two exact configurations and verified their SELinux xattrs,
sizes and hashes. The four original Composer EROFS images remain byte
identical. The five-image payload is 127,570,193 bytes, SHA-256
`751ffe7e3a01161bd67be43ffd7ce30f3432f47cd22163a0d5fee8da808b8890`;
the signed `init_boot.img` is SHA-256
`03c5e2c613bd23058eb9f54fa5d7f58e3f16bc000a59724e8d080fb8accfc529`.
The private build verified the CPIO/LZ4 roundtrip, AVB signature and all
five boot-image hashes.

###### Attended v28 outer-label trial

On 2026-12-01, exact stock D1 on A passed the build, verified-boot digest,
completed-boot and enforcing-SELinux checks. The rescue's five B images
passed live preflight and full 64 MiB `vendor_boot_b` readback. All nine
read-only, unmounted NV partitions (3,392,151,552 bytes) passed phone-side
and independent Mac SHA-256 verification. Android remained off between the
backup and the single v28 boot. The five v28 B images and full vendor boot
readback passed, and the USB receiver verified all 127,570,193 payload bytes.

The retained 2 MiB `console-ramoops-0` starts partway through a line at
about 97.68 s, so the early NV guard, EROFS mount and outer-label bind
markers are lost. It records 3,856 `vendor_init` denials for a rootfs-labeled
`libcutils.so` (`dev=rootfs ino=690`, `{ read }`, enforcing) and repeated
subcontext restarts. Reaching `vendor_init` implies the guarded RAM-root
handoff progressed beyond v27's rejected 16 KiB EROFS mount; the wrapped
log does not independently prove each mount or bind, successful stock
services, storageproxyd or Composer startup. The next fixture must identify
and label the exact outer `libcutils.so` path without broadening SELinux.

The 120-second warm return was requested at 120.004827 s and the kernel
logged `reboot: Restarting system` at 120.030221 s. Fastboot appeared on
the screen; the Mac detected it after the owner released Volume Down and
reconnected USB-C once. A was selected and exact stock D1 booted to
completion with enforcing SELinux. A new slot B trial requires fresh
approval and a fresh nine-partition backup after this stock A boot.

###### Offline v29 exact libcutils label repair

The v28 vendor-boot first ramdisk fragment contains one outer-root
`libcutils.so`, at `/system/lib64/libcutils.so`: 118,464 bytes, SHA-256
`d7e4b6753e20aa3d345324678dfda4f8523197aeaec18ffb1f7652ecf6688acd`.
That length and hash match the pinned exact D1 Composer input's system
library; the vendor library differs in size and hash. The existing
compressed system EROFS also contains a regular 118,464-byte file at
`/lib64/libcutils.so`. The local EROFS reader could inspect its inode but
could not extract its Zstd-compressed bytes, and the local Linux container
could not mount that image. Its byte identity and SELinux label therefore
remain runtime checks, not offline assumptions.

The v29 first-stage helper now requires the existing system EROFS source
and outer-root target to have the exact D1 hash above. It checks the source
is `system_lib_file`, then binds only that file over the byte-identical
outer file and checks the read-only EROFS mount, device/inode and resulting
label. The earlier linker-config and `libbase.so` checks and the NV guard
remain. Any mismatch stops before stock init. The private v29 image keeps
the 127,570,193-byte v28 USB payload and the other four B images unchanged;
only the guarded shell and static runtime helper change in `init_boot.img`
(SHA-256 `c0fcd154adbbbcef45709ef748665a0191bf213531eed4895e8b1f47ea289055`).
The private build verified the CPIO/LZ4 roundtrip, SHA256_RSA4096 AVB
signature, five-image manifest and unchanged marker. No v29 boot has
occurred. A trial requires fresh approval, a fresh independently verified
nine-partition backup after the latest stock A boot, full B readback, and
the attended return to stock A.

###### Attended v29 backup attempt stopped before the fixture

On 2026-12-01, exact stock D1 A passed the build, slot, VBMeta digest,
completed-boot and enforcing-SELinux checks. The verified NV rescue's five
B images passed preflight and full 64 MiB `vendor_boot_b` readback. Its
USB reader enumerated and accepted the host probe. During the nine-partition
copy, a 4 MiB ACM read timed out. The host bridge reopened the port and
reported framing recovery, then rejected an oversized response header.
The incomplete backup was removed; **no fresh NV backup was completed and
v29 was not staged or booted**. Retained rescue ramoops shows the probe and
later acknowledged completion request, without a phone-side storage fault
in that retained interval. A separate verified USB connection sent `DONE`;
Fastboot returned, A was selected, and exact D1 stock Android completed
boot with enforcing SELinux and the original VBMeta digest.

The first host backup revision requested 1 MiB chunks. On a read timeout it
stopped instead of reopening ACM and issuing a new probe while bytes from
the timed-out reply may still be in flight. Its private progress log names
the partition and offset, and an interrupted backup still removes every
partial image and the incomplete directory. An offline fake transport
completed and verified all nine images with 1 MiB reads, then confirmed a
synthetic timeout leaves no manifest or partial directory; script parsing
and the PR checks pass. The smaller chunk is a mitigation to test, not
evidence of a successful live backup. Any retry needs new owner approval,
fresh live preflight and a new nine-partition backup after the latest
stock A boot before v29 can run.

###### Attended 1 MiB NV backup retry stopped before v29

On 2026-12-01, the separately approved rescue retry passed exact stock
D1 A preflight, five-image slot B staging and full 64 MiB
`vendor_boot_b` readback. The revised host requested 1 MiB chunks and
started copying the nine guarded partitions, but an ACM reply timed
out while reading `modem_a` after the 268,435,456-byte progress point.
It stopped without reconnecting or accepting an ambiguous response.
The incomplete backup directory was removed. A new, verified USB reader
connection accepted `DONE`; Fastboot returned, A was selected, and exact
D1 stock Android completed boot with the original VBMeta digest and
enforcing SELinux. **No complete fresh backup and no v29 boot occurred.**
The second live failure rules out 4 MiB chunk size as the sole cause.
The phone's retained rescue console has no UFS error around the host
timeout, but does not expose the missing ACM bytes.

###### Offline bounded ACM resynchronization after the two timeouts

The stock reader rejects an unknown `SHA256` label before opening a
partition and returns `NV1 ERR LABEL`. After a timed-out reply, the revised
Mac bridge reopens only a descriptor-verified ACM port and sends three
unknown-label requests. It discards at most one old reply while scanning
for the three corresponding error markers. Only after those markers does
it request and compare the same guarded nine-partition inventory. A
missing marker, unexpected trailing byte, changed inventory or expired
90-second recovery window stops the copy. The pending read-only chunk may
then be retried within a bounded host window. The phone reader, rescue
image, NV guard and partition allowlist are unchanged; no new MMIO or
phone write is introduced. A local socket test fed stale binary data and
single-marker lookalikes before the three markers, verified recovery,
and checked that a closed endpoint fails. Another test covered a delayed
chunk retry after six recoverable local errors. This is offline protocol
evidence only; the recovery has not run on the Pixel. A further rescue
needs new owner approval and a fresh backup after the latest stock A boot.

###### Attended resynchronizing-host rescue stopped before v29

On 2026-12-01, a separately approved trial started from exact boot-complete
D1 stock A with the original VBMeta digest and enforcing SELinux. The
unchanged rescue's five slot B images passed preflight, and the full 64 MiB
`vendor_boot_b` readback matched. The updated host bridge was armed before
the rescue boot, but no descriptor-verified ACM reader or local bridge socket
appeared within the 100-second discovery window. The macOS observer recorded
the USB device count changing 7 → 6 → 7, with zero Grizzly fixture
descriptors or callouts. Consequently **no NV backup started, the new ACM
resynchronization path was not exercised, and v29 was neither staged nor
booted**.

The handset screen remained black after one USB-C reconnect. The owner used
Power and Volume Down to reach Fastboot; the Mac confirmed B was selected.
A was selected and exact D1 stock Android again completed boot with the
original VBMeta digest and enforcing SELinux. Locked stock A denied direct
`/sys/fs/pstore` access. Its DropBox index had historical
`SYSTEM_LAST_KMSG` records, but the latest printed record ended with the
previous rescue's acknowledged `DONE` and warm return at about 144 seconds;
it supplies no console from this failed startup. The USB observation alone
does not identify whether the rescue stopped at UFS, init or USB gadget
setup. Another trial requires fresh approval and a fresh verified backup;
the host recovery remains live-unverified.

The checked rescue `init_boot.img` has the no-host 180-second return timer.
For a future approved no-reader attempt, start a Fastboot watcher before
booting B and have the owner hold Volume Down through that timer plus a
margin before using the button fallback. A warm return could retain a
startup console; a manual button reset cannot establish whether the timer
armed. Do not start a fixture boot without a completed fresh backup.

###### Attended no-host warm-return capture before v29

On 2026-12-01, a new approved attempt again started from exact healthy D1
stock A. The same checked rescue passed five B-image staging and full 64 MiB
`vendor_boot_b` readback. The host bridge watched for 220 seconds, and a
Fastboot watcher ran from the B boot request. No Grizzly ACM reader appeared,
so no fresh NV backup was created and **v29 was not staged or booted**. The
owner held Volume Down through the no-host timer. Linux requested its warm
restart at 180.876 seconds, logged `reboot: Restarting system` at 180.906
seconds, and the Mac detected Fastboot 224 seconds after the boot request.
A was selected; exact D1 stock Android completed boot with the original
VBMeta digest and enforcing SELinux. Its direct pstore file retained the
105,470-byte rescue console privately.

That console rules out an early UFS or NV-guard stop: all nine target
partitions were found, the five UFS parents and nine targets were made
read-only, and the guard completed at 5.574 seconds before USB setup. The
DWC3 UDC was ready at 5.908 seconds, but `stock_usb2_exchange` reported
status 15 at 5.914 seconds with `current_speed=UNKNOWN` and
`state=not attached`; it tore the gadget down and PID 1 recorded
`NV restricted reader failed` at 5.938 seconds. The no-host timer then
reported that no probe had arrived. Status 15 can also cover another early
reader failure, so this trace does not prove which internal read returned.
It does show that a host reconnect after the helper exited could not
recover this boot. The earlier successful rescue used the same USB helper
and remained configured through the host's `DONE` request.

###### Offline bounded NV reader attach wait

The stock USB helper now waits up to 120 seconds for the UDC core's
read-only `state` to become `configured` at full or high speed before
starting the NV reader.
It logs only validated state and speed changes, keeps the independent
180-second no-host return, and makes no new power, MMIO or storage writes.
An offline delayed-configuration check reached `configured` after the
initial `not attached` state; an unchanged state failed at its bounded test
deadline. The private rescue repack changed only
`grizzly-inventory/usb2-test.sh` in the checked CPIO; the other four images
are byte-identical. CPIO/LZ4 readbacks, signed init-boot AVB verification,
measured slot checks and the five-image manifest passed. Its private
`init_boot.img` SHA-256 is
`5d40202215709ff89f8fae7495a5586c231ff2950b7ff3c7b0847c63939b72e4`.
This is an offline candidate. A powered validation needs new approval and
a fresh nine-partition backup before v29 can boot.

###### Attended configured-UDC rescue and v29 staging hold

On 2026-12-01, a separately approved boot of the revised rescue started
from exact healthy stock D1 A. Its five B images passed preflight and full
64 MiB `vendor_boot_b` readback. The retained console shows the NV UDC
wait reading `state=not-attached speed=UNKNOWN` at 5.937 seconds, then
`state=configured speed=high-speed` at 6.940 seconds. The phone accepted
the guarded host probe, and the 180-second timer observed it and extended
the deadline to 1,200 seconds. The host's bounded ACM handshake recovered
four stalled reads, each after three invalid-label replies and a matching
inventory probe. The restricted reader acknowledged `DONE` at 553.084
seconds and requested a warm return. All nine read-only, unmounted NV
partitions were copied privately: the phone-side hashes and independent Mac
verification matched for 3,392,151,552 bytes. The backup remains private.

Fastboot returned and A was selected while Android stayed off. The v29
stager then **stopped before writing any image**: A's success flag had been
cleared by reselection (`successful=no`, `unbootable=no`, retries 3), and
the operator had omitted the raw `fastboot getvar all` capture from healthy
A immediately before the rescue. The rescue staging log proves its own
preflight saw A successful, but it does not satisfy the stager's required
raw `--before-rescue` capture. Do not synthesize that capture or bypass the
check. Stock A was booted, then verified with the exact D1 build, original
VBMeta digest and enforcing SELinux. **No v29 image was staged or booted.**
Because stock Android booted, another v29 trial requires a new fresh backup
and approval. Capture raw `fastboot getvar all` privately before staging
the rescue, retain its 0600 file, and pass that exact file as
`--before-rescue` when staging v29. The general procedure below already
requires this capture; make its existence a precondition before the rescue
boot so the completed backup can lead to v29 without returning to Android.

###### Attended v29 retry stopped at NV reader startup

On 2026-12-01, a new approved trial captured raw healthy-A `fastboot getvar
all` before the rescue. The checked rescue staged on B, and the full 64 MiB
`vendor_boot_b` readback matched. The NV guard passed for all nine read-only,
unmounted targets. The retained console shows the UDC changing from
`not-attached/UNKNOWN` to `configured/high-speed` at 5.988 seconds. The
restricted reader then exited with status 15 at 5.994 seconds, before any
host `PROBE`; the gadget was unbound at 6.018 seconds. The Mac observed the
ACM fixture during enumeration but could not establish a reader session.
Another host connection attempt found no fixture. The no-host timer requested
a warm return at 180.896 seconds. The screen stayed black, so the owner used
Power and Volume Down to reach Fastboot. Exact healthy D1 stock A was then
booted and verified. **No fresh backup completed and v29 was not staged or
booted.** The private raw pre-rescue Fastboot capture is retained.

UDC `configured` does not prove that the Mac has opened its ACM callout.
The immediate reader exit is consistent with an initial zero-byte tty read
or transient `EIO` before the host open; the saved trace does not prove its
exact exit condition. The reader now tolerates an empty initial EOF, `EIO`
or `EAGAIN`, with a 120-second monotonic deadline. A partial request or any
EOF after the first request still fails. The independent 180-second no-host
return remains armed. An offline AArch64 build and scripted initial `EIO`,
`EAGAIN`, EOF, delayed-`PROBE`, later-EOF and partial-request checks passed.
The private rescue image
replaces only `grizzly-inventory/nv-reader`, re-signs `init_boot`, and keeps
the other four checked images byte-identical. It has not been booted. A new
trial requires fresh approval and a fresh independently verified NV backup
before v29 staging.

###### Attended v29 Composer boot and retained SELinux denial

On 2026-12-01, a new approved trial started from exact healthy stock D1 A.
It saved raw pre-rescue Fastboot variables and staged the revised NV rescue
on B. The full 64 MiB `vendor_boot_b` readback matched. This time the ACM
reader remained available: the guarded host command copied all nine
read-only, unmounted NV partitions, and independent Mac verification passed
all sizes, SHA-256 digests and private permissions for 3,392,151,552 bytes.
The host bridge recovered one stalled serial read. The backup remains
private. The owner caught Fastboot after `DONE`; Android stayed off while
the stager used that raw healthy-A capture to verify and write the five
checked v29 images on B. The full v29 `vendor_boot_b` readback matched.

The v29 USB sender transferred and verified the pinned 127,570,193-byte
Composer payload. The owner caught Fastboot at the 120-second return,
selected A, and exact D1 stock Android booted to completion with the
original VBMeta digest and enforcing SELinux. The retained 2 MiB ramoops
console starts at 97.3 seconds because the early boot log wrapped. It shows
`vendor_init` repeatedly denied `{ read }` on outer-root
`libext4_utils.so` (`tcontext=u:object_r:rootfs:s0`), followed by subcontext
restarts through the timed return. The matching DropBox last-kmsg entry is
also truncated. This establishes the next visible SELinux blocker, but
does **not** by itself prove that v29's earlier `libcutils.so` bind passed;
its first-stage logs were overwritten. The phone did not reach a Composer
modeset or frame-start observation. Another powered trial requires a fresh
verified backup after the latest stock A boot and separate approval.

###### Offline v30 Composer library-label guard

The next offline fixture extends the guarded outer-root bind to the exact D1
`libext4_utils.so` copy from the factory vendor ramdisk. That outer copy is
51,456 bytes with SHA-256
`c200b22e6947a307e4ef09ca4f4f1c8604d0e1a5fbf27d521795b653f955bb34`.
The pinned RAM-system EROFS inode is also 51,456 bytes, but the available
macOS EROFS reader lacks Zstd support, so its decompressed bytes could not be
compared offline. At boot, the helper requires both files to match that hash
before it binds the labeled EROFS source over the outer-root target. The
runtime also requires the source's `system_lib_file` context, exact size,
and the source and target inode to match after binding. Any mismatch stops
the RAM-root handoff. The timed return logs `outer_binds_verified=1` only if
the runtime completed all five outer-label checks; this late marker is meant
to survive the early-log wrap seen in v29. It does not by itself establish
that Composer starts or presents a frame.

The v30 `init_boot.img` was assembled and AVB-verified offline with SHA-256
`1a1e1a7fa9b39d349549cdf845131aa6aecf109cfb6d988c70af922763b5ff16`.
Only the Composer helper and runtime changed inside its inventory CPIO; the
other four images match the checked v29 bundle byte for byte. Shellcheck,
the static AArch64 runtime build, and the archive and ramdisk round-trip
checks passed. The pinned Composer USB payload is unchanged. **No v30 phone
boot or flash has occurred.** A trial needs new approval and a fresh,
independently verified nine-partition NV backup after the latest stock A boot.
The slot B bootloader measurement and image preflight must also be repeated
against live Fastboot observations; the saved v29 capture alone holds because
it does not measure slot B's bootloader version.

###### Attended v30 Composer library-label trial

On 2026-12-01, the owner approved one v30 slot B boot. Exact healthy D1
stock A and the previously measured matching slot B bootloader version passed
preflight. The revised rescue copied all nine read-only, unmounted NV
partitions to private Mac storage; its own checks and a separate Mac pass
verified all 3,392,151,552 bytes, SHA-256 digests, sizes and permissions.
Android remained off between the backup and the fixture. Both five-image B
stages passed, including full 64 MiB `vendor_boot_b` readbacks. The v30 USB
sender transferred and verified the pinned 127,570,193-byte Composer payload.

The latest `SYSTEM_LAST_KMSG` record is truncated to 119.317 seconds onward.
Its 120-second return line contains `outer_binds_verified=1`, which the
runtime emits only after checking all five exact source sizes, labels and
bound inodes. The retained tail has 119 `vendor_init` `{ read }` denials for
outer-root `libfs_mgr.so` (`tcontext=u:object_r:rootfs:s0`) and none for
`libext4_utils.so`. This establishes that v30 cleared the previous visible
label guard and exposes the next denial; the wrapped first-stage log cannot
establish every intermediate service event or a modeset. The owner caught
Fastboot after the timer, selected A, and exact D1 stock Android booted with
the original VBMeta digest and enforcing SELinux. The new backup is now stale
for any subsequent powered trial because stock A booted afterward.

###### Offline v31 exact factory init library closure

The v30 tail identifies `libfs_mgr.so` as the next visible `vendor_init`
read denial, but the early log wrapped. To avoid a succession of single-library
trials, the v31 diagnostic covers the 29 direct and transitive `DT_NEEDED`
libraries of the exact D1 factory `system/bin/init`. The public
`bringup/stock-composer-init-closure.txt` records each factory vendor-ramdisk
member's size and SHA-256. A read-only stock A check found the installed system
copy of every library labeled `system_lib_file`. Five installed copies differ
in bytes from the factory outer-root copies (`libc`, `libcrypto`, `libfs_mgr`,
`libm`, and `libunwindstack`); the RAM-system `libdl.so` path is a symlink.
Consequently, the fixture retains the **exact factory bytes** for all 29
outer-root libraries and puts labeled copies in the fifth, private RAM EROFS
image. It does not substitute the installed system library bytes.

The packer pins the exact D1 `vendor_boot.img`, the existing five-image
Composer payload, and the 29-member manifest. It verifies all source hashes,
EROFS labels, file inventory and 4 KiB block size after a full extraction.
The resulting private payload is 130,935,886 bytes, SHA-256
`d2334aac472b11ced1fb2d4ddafcffd9d6efe31d003b4de496b0360216385d4f`,
below the receiver's 150 MB limit. The labeled EROFS is mounted
`ro,nosuid,nodev` so its shared libraries can be mapped executable; the
helper checks the read-only mount, exact hashes of both sides, source labels,
and the bound inodes before the handoff. The timed return's
`outer_binds_verified=1` requires all 31 bindings, including the two linker
configs, to pass. It does not establish that init, Composer, or scanout runs.

The v31 static AArch64 runtime compiled with warnings as errors; shell
parsing, ShellCheck, payload extraction, all five image hashes, AVB verification,
and init-ramdisk round trip passed offline. The signed `init_boot.img` is
SHA-256 `a06d057acab806b2d819def6b0c85625c803317e8015a1af07b08a96f641258c`;
only the helper, runtime and two payload metadata files changed inside its
inventory CPIO. The other four images are byte-identical to v30. The saved
v30 Fastboot capture cannot satisfy a new trial's live slot B bootloader
measurement. **No v31 reboot or flash has occurred.** A trial requires
separate approval and a fresh, independently verified nine-partition NV
backup after the latest stock A boot.

###### Attended v31 exact factory init library trial

On 2026-12-02, the owner approved one v31 slot B boot. Exact healthy D1
stock A, the previously measured matching B bootloader, five image capacities
and hashes passed preflight. The rescue copied all nine read-only, unmounted
NV partitions to private Mac storage; the phone and an independent Mac pass
verified all 3,392,151,552 bytes, SHA-256 digests, sizes and permissions.
Android remained off between that backup and v31. Both five-image B stages
passed, including full 64 MiB `vendor_boot_b` readbacks. The v31 sender
transferred and verified the 130,935,886-byte Composer payload.

The newest `SYSTEM_LAST_KMSG` entry retained only 119.182–120.032 seconds
because the early console wrapped. Its timed-return marker reads
`outer_binds_verified=1`; the v31 runtime emits that only after all 29
factory init-library and two linker-config source sizes, labels and bound
inodes pass. The retained tail contains 120 `vendor_init` `{ read }` denials
for outer-root `libutils.so` (`tcontext=u:object_r:rootfs:s0`) and no retained
`libfs_mgr.so` denial. It does **not** show whether earlier service startup,
`storageproxyd`, a Composer modeset or scanout occurred. The owner caught
Fastboot after the timer, A was selected, and exact D1 stock Android booted
with the original VBMeta digest and enforcing SELinux. The new backup is now
stale for any subsequent powered trial because stock A booted afterward.

###### Offline v32 RAM-system init library correction

The v31 manifest described the factory vendor-ramdisk `system/bin/init`, while
the Composer payload switches to a different `system/bin/init` in its RAM
`system.erofs`. The factory init is 2,424,416 bytes, SHA-256
`45644996808cad6067535b982f53ed8e24b4ac0d5c7b4eab3ef791f6808990c4`;
the RAM-system init is 2,788,368 bytes, SHA-256
`454d8301d12cba4252860facfdd1d44d230bbc2daad2f6107c5a1c27c440beb4`.
Reading their ELF `DT_NEEDED` entries and transitive library dependencies
shows that the RAM-system init directly needs `libutils.so`. This agrees with
v31's retained `vendor_init` denials. Its closure also names
`libvndksupport.so`, which is absent from the factory outer root but present
as a 51,512-byte `system_lib_file` in the RAM-system EROFS. That file's
presence does not prove that the runtime linker namespace can reach it.

The v32 diagnostic adds the exact factory outer-root `libutils.so` (168,896
bytes, SHA-256
`88eb13c184bc540a6cfc6f9b0e465c807e2979b4fc9a806d7c66c7a8848d8ba7`)
to the guarded labeled EROFS and bind list. The installed stock A system copy
has different bytes, so it was not substituted. The public manifest now has
30 factory libraries; the two linker configs bring the guarded bind count to
32. The v32 runtime still checks source labels, sizes and bound inodes, and
the helper checks source and target hashes and read-only EROFS bind mounts.
The storage guard, timed return and other four boot images are unchanged.

The private five-image RAM payload is 130,996,629 bytes, SHA-256
`8fc743a857b6c4b8e994aee430622a84d58674a154b5c7c3f14a1d49ab885031`,
below the 150 MB receiver limit. The signed `init_boot.img` is SHA-256
`649d949bd2704d9dd44c05a5b2826a4945a14e7b86b2af6baa73a9b5d80a5543`.
Offline checks passed: exact D1 vendor-ramdisk member hashes, EROFS labels
and extraction, 30-entry C and shell guard correspondence, static AArch64
build with warnings as errors, shell syntax and ShellCheck, four-member CPIO
delta, LZ4 and init-ramdisk round trips, AVB verification, all five image
hashes, and saved D1 slot B capacities and matching bootloaders. These checks
do not establish init or Composer startup. **v32 has not booted.** Another
trial needs separate approval and a fresh, independently verified
nine-partition NV backup after the latest stock A boot.

###### Attended v32 RAM-system init library trial

On 2026-12-02, the owner approved one v32 slot B boot. Exact healthy D1
stock A, matching bootloaders, five image capacities and hashes passed
preflight. The rescue copied all nine read-only, unmounted NV partitions to
private Mac storage. Phone-side and independent Mac verification passed all
3,392,151,552 bytes, SHA-256 digests, sizes and permissions. Android stayed
off between that backup and v32. Both five-image B stages and full 64 MiB
`vendor_boot_b` readbacks passed; the v32 sender transferred and verified
the 130,996,629-byte RAM payload.

The latest `SYSTEM_LAST_KMSG` entry retained 36.768–120.031 seconds. Its
return marker reads `outer_binds_verified=1`, which requires the 30 factory
library and two linker-config source labels, sizes and bound inodes to pass.
Unlike v31's wrapped tail, this entry shows stock init starting `logd` at
36.837 s and attempting `servicemanager` at 36.850 s. The child reported
`cannot execv('/system/bin/servicemanager'): Permission denied` at 36.856 s
and exited with status 127. The intact exec trace independently recorded
the first failed init exec as that path with `ret=-13` (`EACCES`); it reported
no failed stock-init exec in its capture window. `logd` emitted later logs,
so its own exec succeeded. No Composer modeset or scanout is established,
and the retained entry does not establish whether `storageproxyd` ran before
36.768 s.

The owner caught Fastboot after the timer, A was selected, and exact D1
stock Android completed boot with the original VBMeta digest and enforcing
SELinux. The new backup is stale for another powered trial because stock A
booted afterward. The next offline check must distinguish executable mode,
mount, interpreter and SELinux transition causes of `EACCES` before changing
the fixture.

###### Offline v33 stock bootstrap-linker check

The v32 RAM-system `servicemanager` is a regular 0755 file labeled
`servicemanager_exec` and names `/system/bin/bootstrap/linker64` in
`PT_INTERP`. The `logd` file is also 0755, is labeled `logd_exec`, and
instead names `/system/bin/linker64`; its exec succeeded in v32. The
RAM-system bootstrap linker is a regular 0755 `system_linker_exec` file,
SHA-256 `18b5e2a6b6eb0cdb63cf95e446529469efc726266054b1e0fb77961906e79930`.
Read-only stock A confirms that same bootstrap-linker hash and label. The
fixture's existing helper nevertheless bound the different Runtime APEX
linker, SHA-256
`fda2d3c32ab245d8b0403977f34b461bb64c8d6b9854c02619b536b977ca60b2`,
over it. That workaround was introduced when the earlier copied RAM
bootstrap linker carried a `rootfs` label; the current labeled system EROFS
no longer has that condition. These facts identify a stock-path difference,
but do not prove that the bind caused v32's `EACCES`.

The v33 diagnostic removes just that bootstrap-linker bind. Before handoff
it checks the original RAM-system file's exact hash, regular 0755 mode and
`system_linker_exec` label; it requires one read-only EROFS `/system` mount
without `nosuid` or `noexec` and no file bind on the linker. The outer
interpreter alias, 32 guarded outer binds, storage guard, payload and timed
return remain in place. The private v33 `init_boot.img` is SHA-256
`d80b1ef0ae7b3d7dd0215a79559d4bd0d317a5ae55412cb1e35dd61218e1a927`;
only the helper and static runtime changed in its CPIO. The other four
images and 130,996,629-byte RAM payload are byte-identical to v32. The
static AArch64 build, shell parsing and ShellCheck, CPIO/LZ4 and init-ramdisk
round trips, AVB verification, all five hashes and saved D1 slot B sizes
passed offline. The attended result follows.

###### Attended v33 stock bootstrap-linker trial

On 2026-12-02, the owner approved one v33 slot B boot. Exact D1 stock A,
matching bootloaders, image sizes and hashes passed preflight. The rescue
copied all nine read-only, unmounted NV partitions to private Mac storage;
phone-side and independent Mac verification passed all 3,392,151,552 bytes,
SHA-256 digests, sizes and permissions. Android stayed off between the backup
and v33. Both five-image B stages and full 64 MiB `vendor_boot_b` readbacks
passed. The v33 receiver verified the unchanged 130,996,629-byte RAM payload.

The latest retained `SYSTEM_LAST_KMSG` entry shows all four labeled RAM
partitions, both Runtime/i18n APEX mounts and the linkerconfig views ready by
28.710 s. At 28.775 s the fixture reported `Composer startup refused at
step=ram-root`. It did **not** emit the new `exact stock bootstrap linker
retained` marker, so the new bootstrap-linker guard failed before the outer
linker and 32-bind checks. The timed return at 120.006 s reports
`outer_binds_verified=0`. This boot did not reach stock init or test whether
retaining its original bootstrap linker fixes v32's `servicemanager` `EACCES`.
The guard currently combines file type, mode, hash, SELinux label and mount
checks without a separate failure code; the retained log cannot identify
which predicate failed. The next offline diagnostic should report each
predicate while preserving the guard, and must not infer a modeset.

The owner caught Fastboot after the timer, A was selected, and exact D1 stock
Android completed boot with the original VBMeta digest and enforcing SELinux.
The backup is stale for another powered trial because stock A booted afterward.

###### Offline v34 bootstrap-linker guard diagnostic

The v34 fixture retains every v33 predicate and the same RAM payload, NV
guard, 32 outer-bind checks and 120-second return. It adds a fixed failure
marker for the bootstrap linker's file, exact hash or mount check. The static
runtime now returns distinct codes for missing/non-regular file (2), mode
other than 0755 (3), and SELinux label mismatch or unreadable label (4).
These markers will identify which v33 guard failed without attempting stock
init when any predicate fails. Only the shell helper and static runtime CPIO
members changed; the other four images are byte-identical to v33. The v34
`init_boot.img` is SHA-256
`c50befdf89760d03ebbe37335016b58022f56cd8b094f6f40cadc3db470ebf25`.
Static AArch64 compilation with warnings as errors, shell syntax and
ShellCheck, CPIO/LZ4 and init-ramdisk round trips, AVB verification, all five
image hashes and the saved D1 slot B capacity checks passed offline. The
attended result follows.

###### Attended v34 bootstrap-linker guard trial

On 2026-12-02, the owner approved one v34 slot B boot. Exact healthy D1
stock A, matching bootloaders, five image capacities and hashes passed
preflight. The rescue copied all nine read-only, unmounted NV partitions to
private Mac storage. Phone-side and independent Mac verification passed all
3,392,151,552 bytes, SHA-256 digests, sizes and permissions. Android stayed
off between that backup and v34. Both five-image B stages and full 64 MiB
`vendor_boot_b` readbacks passed; the receiver verified the unchanged
130,996,629-byte RAM payload.

The latest retained `SYSTEM_LAST_KMSG` entry shows four labeled RAM
partitions ready by 27.403 s and APEX/linkerconfig views ready by 29.874 s.
At 29.934 s the new guard reported `step=mount`, followed by `Composer
startup refused at step=ram-root`. Thus the file, exact-hash, regular 0755
mode and `system_linker_exec` label checks passed; the combined mount test
failed. That test requires exactly one read-only EROFS `/system` mount without
`nosuid` or `noexec` and no file mount on its bootstrap linker. The log does
not say which mount predicate failed. The timed return at 120.006 s reports
`outer_binds_verified=0`; stock init, `servicemanager` and a modeset were not
reached. Do not treat this boot as a result for the v32 `EACCES` hypothesis.

The owner caught Fastboot after the timer, A was selected, and exact D1
stock Android completed boot with the original VBMeta digest and enforcing
SELinux. The new backup is stale for another powered trial because stock A
booted afterward. The offline follow-up below identifies why the mount test
could not run.

###### Offline v35 bootstrap mount-check correction

The v34 mount guard invokes the fixture's BusyBox awk with `-v system=...`.
`system` is an awk built-in function name. Running the exact ARM64 BusyBox
extracted from v34's CPIO in an ARM64 container returns `Unexpected token`
for that invocation; `-v system_mount=...` succeeds. This explains v34's
mount-step refusal before the code could evaluate the actual mount state.
The fixture's earlier per-partition EROFS check used `target`, so it did not
hit this parser collision. The v35 shell change renames only that awk
variable to `system_mount`; it retains all file, hash, label, mode and mount
refusal predicates. With the exact fixture BusyBox, the extracted source
predicate accepts a synthetic single read-only EROFS mount and rejects
`nosuid`, `noexec`, writable, wrong-filesystem, duplicate-system and
linker-bind cases.

Only the shell helper CPIO member changed from v34. The static runtime,
other four images and 130,996,629-byte RAM payload are byte-identical to
v34. The private v35 `init_boot.img` is SHA-256
`b1c07d343fae4392a2f7eb70bd462429c3887555bcf75aa4fadfab15a6273af9`.
Shell syntax and ShellCheck, CPIO/LZ4 and init-ramdisk round trips, AVB
verification, all five image hashes and saved D1 slot B capacities passed
offline. The attended result follows.

###### Attended v35 corrected bootstrap mount-check trial

On 2026-12-02, the owner approved one v35 slot B boot. Exact healthy D1
stock A, matching bootloaders, five image capacities and hashes passed
preflight. The rescue copied all nine read-only, unmounted NV partitions to
private Mac storage. Phone-side and independent Mac verification passed all
3,392,151,552 bytes, SHA-256 digests, sizes and permissions. Android stayed
off between backup and v35. Both five-image B stages and full 64 MiB
`vendor_boot_b` readbacks passed; the receiver verified the unchanged
130,996,629-byte RAM payload.

The latest retained `SYSTEM_LAST_KMSG` entry reports
`outer_binds_verified=1` at the 120.006 s return, which means the corrected
bootstrap mount check and all 32 guarded outer binds passed. Stock init
started `logd` at 36.131 s and tried `servicemanager` at 36.141 s. Its child
reported `cannot execv('/system/bin/servicemanager'): Permission denied` at
36.145 s and exited 127. The intact exec trace again records the first
failed init exec as that path with `ret=-13` (`EACCES`), and no failed stock-init
exec in its capture window. Retaining the exact stock bootstrap linker alone
therefore did not fix the v32 `servicemanager` failure. The trace's later
namespace read shows the source `/system/etc/ld.config.txt` labeled
`system_file` while the outer bound copy is `system_linker_config_file`;
whether that difference causes this exec failure is unproven. There is no
Composer modeset or scanout evidence.

The owner caught Fastboot after the timer, A was selected, and exact D1
stock Android completed boot with the original VBMeta digest and enforcing
SELinux. The new backup is stale for another powered trial because stock A
booted afterward. The next offline check should inspect the exec-time mount
and SELinux path before changing another fixture.

###### Offline v36 failed-service interpreter-open trace

The v35 trace gives the failed `servicemanager` `execve` result but its
collector reports `open_exec` only for failed stock-init re-execs. The exact
D1 platform CIL includes `init` execute permission on `servicemanager_exec`,
the `init` → `servicemanager` process transition, and an entrypoint rule for
`servicemanager_exec`; these policy declarations alone do not prove which
exec-time path returned `EACCES` on the RAM fixture. Its restricted init RC
starts `logd` and `servicemanager` without a service mount namespace option.

The v36 collector correlates the **existing** `open_exec` enter/return
tracepoints with the first failed service exec, reporting a fixed path and
either the open errno, a file result, or the bounded open count. It retains
the prior stock-init report, event-loss checks, NV guard, unchanged boot
behavior and 120-second return. It adds no kernel probe, MMIO read, mount or
SELinux change. ARM64 container replay covers a failed service interpreter
open, a successful open followed by failed exec, stock-init compatibility
and trace loss. Only the collector CPIO member changed from v35; the other
four images and 130,996,629-byte RAM payload are byte-identical. The
private v36 `init_boot.img` is SHA-256
`69c5d4adb7cfa6d748f4f7d38ca30b51bf5a1c8f906537e70655abd4134c77ae`.
Static AArch64 compilation with warnings as errors, CPIO/LZ4 and
init-ramdisk round trips, AVB verification, all five image hashes and saved
D1 slot B capacities passed offline. At this checkpoint, v36 had not
booted. A trial needs separate approval and a fresh, independently
verified nine-partition NV backup after the latest stock A boot.

###### Attended v36 failed-service interpreter-open trial

On 2026-12-02 the owner approved one v36 slot B boot. Exact healthy D1 stock
A, matching bootloaders, five image capacities and hashes passed preflight.
The rescue copied all nine read-only, unmounted NV partitions to private Mac
storage. Phone-side and independent Mac verification passed all
3,392,151,552 bytes, SHA-256 digests, sizes and permissions. Android stayed
off between backup and v36. Both five-image B stages and full 64 MiB
`vendor_boot_b` readbacks passed; the receiver verified the unchanged
130,996,629-byte RAM payload.

The latest retained `SYSTEM_LAST_KMSG` entry begins late in startup, but
includes an intact 5,398-record exec trace with five init exec attempts. Its
first failed init exec is `/system/bin/servicemanager` with `ret=-13`
(`EACCES`); the collector reports `first failed init interpreter open
count=0 complete=0` for that same attempt. Stock init logged the failed
`servicemanager` exec at 36.418 s, while `logd` started and ran. The
120.006 s return reports `outer_binds_verified=1`, confirming the guarded
bootstrap mount check and all 32 outer binds passed. No Composer modeset or
scanout was established.

The zero count means the existing `open_exec` probes recorded no interpreter
open associated with this failed service exec. It narrows the failure to a
stage before that call within the captured path, but does not distinguish
the main executable open from credential, mount or SELinux checks. The
retained log does not include the earlier NV guard marker; the independent
backup verification and checked staged images are recorded separately.

The owner caught Fastboot after the timer, A was selected, and exact D1
stock Android completed boot with the original VBMeta digest and enforcing
SELinux. The new backup is stale for another powered trial because stock A
booted afterward. Trace the main executable open and early exec security
checks offline before another fixture change.

###### Offline v37 main executable-open trace

The [Android 6.12 exec path](https://android.googlesource.com/kernel/common/+/refs/tags/android16-6.12-2025-06_r17/fs/exec.c)
uses `alloc_bprm` to open the main image through `do_open_execat` before
`security_bprm_creds_for_exec` and the ELF interpreter's `open_exec`.
The v36 zero interpreter-open count therefore leaves at least two stages:
the main executable open and later credential or loader checks. The
decompressed exact D1 boot kernel includes `alloc_bprm` in its readable
symbol-name strings, but not `do_open_execat`. Stock A restricts
`/proc/kallsyms` and tracefs, so the exact kprobe availability remains a
boot-time preflight; the fixture stops before stock init if `alloc_bprm`
is absent or ambiguous.

v37 adds an entry and return kprobe pair for `alloc_bprm` to the existing
guarded trace and correlates the first main-image open with the first
failed init exec. A returned `bprm` followed by `ret=-13` moves the
question to the subsequent exec path; `errno=-13` from `alloc_bprm`
points to the main image's file permission, mount or VFS security checks.
The trace reports
only fixed path and result fields, not kernel pointers or argument and
environment data. It retains the v36 interpreter trace, bounded event-loss
check, NV guard, unchanged boot behavior and 120-second return. No display
MMIO, host or PHY TX read is added.

ARM64 static compilation with warnings as errors, ShellCheck, replay of
both main-open outcomes and trace loss, CPIO/LZ4 and init-ramdisk round
trips, AVB verification, all five image hashes and saved D1 slot B
capacities passed offline. Exactly the collector and trace-arm script CPIO
members changed from v36; the other four images and 130,996,629-byte RAM
payload are byte-identical. The private v37 `init_boot.img` is SHA-256
`8bf08e93715209e5487bc0d0fada47ae9dffded51f1e6d083f10513fb62d320e`.
At this offline checkpoint, v37 had not booted. A trial requires separate
approval, a fresh independently verified nine-partition NV backup after
the latest stock A boot, full `vendor_boot_b` readback, and an attended
return to stock A.

| Check | Expect / pass | Stop condition | Rollback | Risk |
| --- | --- | --- | --- | --- |
| Preflight and stage | Exact healthy D1 A, matching bootloaders, five checked B images and full `vendor_boot_b` readback. | Any identity, slot, hash, capacity or readback mismatch. | Leave A selected. | Moderate |
| One v37 boot | `alloc_bprm` guard arms before stock init, then the collector reports the main open and failed exec result without trace loss. | Missing symbol, probe failure, event loss, missing return timer or unexpected write. | Hold Volume Down for Fastboot, select A, then boot stock Android. | High |

###### Attended v37 main executable-open trial

On 2026-12-02 the owner approved one v37 slot B boot. Exact healthy D1
stock A, matching bootloaders, five image hashes and capacities passed
preflight. The rescue saved all nine read-only, unmounted NV partitions
privately on the Mac; phone-side and independent verification passed all
3,392,151,552 bytes, SHA-256 digests, sizes and permissions. Android stayed
off between that backup and v37. Both five-image B stages and full 64 MiB
`vendor_boot_b` readbacks passed. The USB sender verified the unchanged
130,996,629-byte RAM payload.

The direct `console-ramoops-0` capture records the NV read-only guard
completing for five parents and nine targets before stock init. The exec
trace armed and remained intact through 8,102 records and five init execs.
The first failed exec was `/system/bin/servicemanager` with `ret=-13`
(`EACCES`). Its `alloc_bprm` return was a `bprm`, so the main executable
opened successfully; the associated ELF interpreter-open count was zero.
Stock init logged the failed service exec at 36.522 s while `logd` started.
The 120.005 s warm return reported `outer_binds_verified=1`. The retained
DropBox entry agrees with the direct ramoops capture but begins after the
earliest NV-guard lines. There is still no Composer modeset or scanout
evidence.

This places the failure after opening the main executable and before the
recorded interpreter `open_exec` call. The trace does not yet distinguish
`security_bprm_creds_for_exec`, binary preparation, security checks or
loader setup. The owner caught Fastboot after the timer, A was selected,
and exact D1 stock Android completed boot with the original VBMeta digest
and enforcing SELinux. The new backup is stale for another powered trial
because stock A booted afterward. The next offline diagnostic should
identify the first failing return in the post-`alloc_bprm`, pre-interpreter
exec path without changing SELinux or mounts.

###### Offline v38 exec security-return trace

The v37 `alloc_bprm` result excludes failure while opening the main
`servicemanager` executable. In the 6.12 exec path,
`security_bprm_creds_for_exec` runs before `exec_binprm`;
`security_bprm_check` runs during binary-handler search; and
`security_bprm_creds_from_file` can run from `begin_new_exec`. The exact
decompressed D1 boot kernel contains all three function names in its
readable symbol strings. This does not prove that the names remain
available to kprobes at runtime.

v38 adds guarded return probes for those three security functions to the
v37 trace. For the first failed init exec, it reports each call count and
return value alongside the main executable and interpreter-open results.
It prints no kernel pointers, argument vectors or environment values. The
probe guard requires one symbol of each name and stops before stock init
if registration fails. The NV read-only guard, unchanged Composer RAM
payload, 120-second return, outer-bind check and disabled DSI host and PHY
TX reads remain in place. A negative security return can identify the
first rejecting stage; zero calls or nonnegative returns leave that stage
unresolved and must not be interpreted as a permission grant for the
whole exec.

The three symbol names were checked against the exact D1 kernel image.
Static AArch64 compilation with warnings as errors, ShellCheck and trace
replay of normal and early-denial paths passed. The v37 CPIO was repacked
with only the collector and trace-arm script changed; the unchanged
130,996,629-byte RAM payload, CPIO/LZ4 round trips, AVB verification,
five image hashes and saved D1 B capacities passed offline. The private
v38 `init_boot.img` is SHA-256
`53cc600746d4118d3514c8238532ece36bec5074393f8051164177e70932eec6`.
At this checkpoint v38 has not booted. It needs separate approval and a
fresh, independently verified nine-partition NV backup after the v37
return to stock A.

###### Attended v38 exec security-return trial

On 2026-12-02 the owner approved one v38 slot B boot. Exact healthy D1
stock A, matching bootloaders, the checked five-image rescue and v38
bundles, and both full 64 MiB `vendor_boot_b` readbacks passed. The rescue
saved all nine read-only, unmounted NV partitions privately on the Mac;
phone-side and independent Mac verification passed all 3,392,151,552
bytes, hashes, sizes and permissions. Android stayed off between backup
and v38. The USB sender verified the unchanged 130,996,629-byte RAM
payload.

Direct `console-ramoops-0` shows the NV read-only guard completing for
five parents and nine targets. The exec trace remained intact through
12,156 records and five init execs. `/system/bin/servicemanager` opened
successfully (`alloc_bprm` returned `bprm`), then its exec returned
`-13` (`EACCES`). For that same attempt,
`security_bprm_creds_for_exec` returned `-13` once; there were zero
`security_bprm_check`, `security_bprm_creds_from_file` and interpreter
`open_exec` returns. Stock init logged the service failure at 35.560 s.
The 120.005 s return reported `outer_binds_verified=1`. The retained
DropBox tail agrees with ramoops on these results but omits the early
NV-guard lines. No Composer modeset or scanout was established.

This identifies the first rejecting generic LSM stage, not the exact
hook or policy rule inside it. The owner caught Fastboot after the timer,
A was selected, and exact D1 stock Android completed boot with the
original VBMeta digest and enforcing SELinux. The new backup is stale
for another powered trial because stock A booted afterward. Inspect the
RAM payload's `servicemanager` file label, stock D1's transition policy,
and the exact kernel's hook path offline before changing a label or
relaxing any policy.

###### Offline v39 SELinux exec-branch trace

The v38 result is inside `security_bprm_creds_for_exec`, before the ELF
loader checks or interpreter open. Its boot names the active LSMs as
`capability,landlock,safesetid,selinux,bpf`. In the matching 6.12 hook
path, `selinux_bprm_creds_for_exec` can return `-EACCES` from a non-file
inode class, an explicit exec-SID transition blocked by `nosuid`, or an
AVC permission check. A failed default-transition lookup has other
documented error codes in this source. Stock D1 might differ, so v38
does not identify the branch. Its retained log has no AVC for the failed
`servicemanager` exec, but that absence does not prove a non-AVC branch.

The exact D1 platform CIL declares the `init` to `servicemanager`
transition, `init` execute permission and the service entrypoint. Both
the factory `system.img` and the fixture's 65,724,416-byte `system.erofs`
carry `u:object_r:servicemanager_exec:s0` on that file. The v38 boot
loaded the stock policy in enforcing mode and logged PID 1 as
`u:r:init:s0` in a nearby denial. The pre-handoff EROFS guard passed
with the system mount read-only and without `nosuid` or `noexec`.
Those facts do not directly measure the file SID or mount flags at the
failed exec in PID 1's later namespace. The unrelated `vendor_init`
rootfs reads and `/dev` relabel denials are kept as observations, not
assigned as the cause of the service failure.

v39 retains v38's bounded exec trace and adds read-only return probes
for `selinux_bprm_creds_for_exec`, `security_transition_sid`,
`check_nnp_nosuid` and `avc_has_perm`. It correlates only return counts
and error codes with the first failed service exec; it publishes no
kernel pointers or argv/environment contents. The late collector also
reads the service file's label and EROFS, read-only, `nosuid` and
`noexec` flags from PID 1's current root and mount namespace. That
late mount read is a consistency check, not an exec-time snapshot.
The probe guard requires exactly one kallsyms match for each name and
stops before stock init if any registration fails. It keeps the NV
read-only guard, unchanged 130,996,629-byte RAM payload, 120-second
return, outer-bind check and disabled DSI host and PHY TX reads.

All four names occur in the exact D1 kernel's readable symbol strings;
runtime kprobe availability remains unproved. Static AArch64 compilation
with warnings as errors, ShellCheck, replay of an AVC denial and trace
loss, CPIO/LZ4 and init-ramdisk round trips, AVB verification, all five
image hashes and saved D1 B capacities passed offline. Exactly the
collector and trace-arm script CPIO members changed from v38; the
other four images and Composer RAM payload are byte-identical. The
private v39 `init_boot.img` is SHA-256
`cd5f0596123f5861f7ee3695c8b89a0be919aa9a91f7a8e4ce9ceae758221d41`.
On 2026-12-02 the owner approved one attended v39 trial. A fresh rescue
copied all nine NV partitions (3,392,151,552 bytes); phone-side checks and
independent Mac SHA-256 verification passed, and the rescue recorded every
partition read-only and unmounted. The five checked v39 images were staged
only on B, the full 64 MiB `vendor_boot_b` readback matched, and the USB
sender verified all 130,996,629 bytes of the unchanged Composer payload.
The v39 trace armed before stock init, recorded 54,414 intact events and
returned through the 120-second timer. Fastboot selected stock A; Android
then completed boot with the exact D1 fingerprint, original VBMeta digest
and enforcing SELinux.

Direct retained ramoops shows the first failed init exec was
`/system/bin/servicemanager`, with `-13` after the executable opened. Its
`security_bprm_creds_for_exec` and `selinux_bprm_creds_for_exec` returns
were each `-13`; `security_transition_sid` and `check_nnp_nosuid` each
returned 0. Two `avc_has_perm` returns were captured, including `-13`.
No `security_bprm_check`, `security_bprm_creds_from_file`, or interpreter
open followed. The collector's later read of PID 1's current root found
`servicemanager_exec` on read-only EROFS without `nosuid` or `noexec`.
That later read cannot prove the file's label and mount flags at exec.
The retained console contains no matching AVC denial message. The v39
summary records the first negative AVC result, not its argument tuple or
call order, so it does not yet identify the denied permission. In the
matching 6.12 hook, two AVC checks on the transition path would check
`process transition` then file `entrypoint`; an AVC in the NNP/nosuid
helper or another stock-kernel difference remains possible. The next
read-only diagnostic should capture each AVC call's SID, class, requested
bits and result for this exec, without exposing pointers or changing
policy.

###### Offline v40 AVC argument trace

The v39 return probes do not retain which of the two AVC calls denied
the service exec. v40 adds one read-only entry probe on `avc_has_perm`
and pairs its numeric source SID, target SID, class and requested bits
with the existing return probe by init thread and call order. The
collector reports those tuples only for the first failed init exec,
never kernel pointers, argv or environment. An absent, unpaired or
overflowed tuple is reported as incomplete; malformed fields fail the
capture rather than being decoded. The matching 6.12 source takes these
four scalar arguments in
the first four AArch64 registers; exact D1 function-argument behavior
is still a runtime check. The existing unique-symbol and probe-arm
guards stop the handoff if registration fails. The additional event
uses an 8 MiB per-CPU trace buffer and a bounded 262,144-line parser.

Static AArch64 compilation with warnings as errors, a replay with a
successful AVC call followed by a denied call, an unpaired-call replay,
loss checks and ShellCheck passed. The private v40 archive was built
from the verified v39 archive with exactly the collector and trace-arm
script changed. CPIO/LZ4 and init-ramdisk round trips, AVB verification,
all five image hashes and saved D1 B capacity checks passed. The other
four boot images and the 130,996,629-byte RAM payload are byte-identical
to v39; the private v40 `init_boot.img` is SHA-256
`7be35370d2078cf0c0f023c2c72fb98c00f8ef7b0d2aee36a346aee63fccd546`.
The NV read-only guard, timed return, masked mainline frame-start IRQ
and disabled DSI0 host and PHY TX reads remain in place.

On 2026-12-02 the owner approved one attended v40 trial. A fresh rescue
copied all nine NV partitions (3,392,151,552 bytes); phone-side and
independent Mac SHA-256 checks passed, with all targets read-only and
unmounted. The five checked v40 images were staged only on B, the full
64 MiB `vendor_boot_b` readback matched, and the USB sender verified the
unchanged 130,996,629-byte RAM Composer payload. The v40 trace armed
before stock init, recorded 94,156 intact records and five init execs,
and requested its warm return at the 120-second deadline. Fastboot
selected stock A. Android then completed boot with the exact D1
fingerprint, original VBMeta digest and enforcing SELinux; the stock A
preflight and postflight values matched.

The first failed init exec was `/system/bin/servicemanager` with `-13`.
Its executable had opened, and `selinux_bprm_creds_for_exec` returned
`-13`; `security_transition_sid` and `check_nnp_nosuid` each returned
zero. Both AVC calls were paired without loss. The first, source SID
99 to target SID 29 in kernel class 7, requested `0x00040002` and
succeeded. The second used the same SIDs and class, requested
`0x02000000`, and returned `-13`. In the matching 6.12 SELinux class
map, class 7 is `file`, `0x00040002` is `read | open`, and
`0x02000000` is `execute_no_trans`. It is not a denied `entrypoint` or
`process transition` check. The matching `selinux_bprm_creds_for_exec`
source makes this check when the new and old task SIDs are equal. The
transition lookup returned successfully but did not select a different
SID in the matching source path: `check_nnp_nosuid` returned zero, so
its fallback did not restore the old SID. The exact D1 platform CIL
declares the `init` to `servicemanager` transition and entrypoint rule,
but the later `servicemanager_exec` label read cannot establish the
exec-time task SID, inode SID, or loaded policy result. Do not grant
`execute_no_trans` as a workaround. Resolve the exec-time SID and policy
selection before changing the fixture.

###### Offline v41 parent and child transition input trace

The v40 AVC arguments identify the denied operation but leave the
default-transition inputs unexplained. In the matching kernel,
`security_compute_sid` uses the source and file SIDs to look up a type
transition; without a matching rule it retains the source type for a
process. [AOSP init's service-start source](https://android.googlesource.com/platform/system/core/+/refs/heads/main/init/service.cpp)
computes a service context
from its own `getcon` and `getfilecon` view before forking, while its
child can enter a selected mount namespace before `execve`. That is a
source model, not proof of the exact D1 binary's branch or of a
namespace mismatch. A different file inode/SID in the child is one
testable explanation for the successful parent start and failed child
exec. The saved late PID 1 file-label check does not settle it.

An independent offline conversion of the exact D1
`vendor/etc/selinux/precompiled_sepolicy` (SHA-256
`4e8b5b357ec380f708357da1a96d2554ae57f2187d992a6fefe95a854646770b`,
policy version 30) with [pinned libsepol](https://github.com/SELinuxProject/selinux/commit/aa67f3a15d6a396ccf106adc61d5e7cb6acf9f39)
confirmed three rules in the compiled binary: `init` may execute
`servicemanager_exec`,
`servicemanager` has its entrypoint permission, and
`(typetransition init servicemanager_exec process servicemanager)` exists.
The factory binary therefore contains the transition. This does not
show that the fixture loaded that binary or identify the child's exec-time
source and file SIDs. Keep the v41 parent/child input trace and do not add
`execute_no_trans`.

v41 adds read-only entry probes for the numeric inputs to
`security_transition_sid_user` in PID 1 and
`security_transition_sid` during the child exec. The collector retains
the four most recent PID 1 queries at each init exec and reports them
as candidates, without assigning one to `servicemanager` without
timing or context evidence. It pairs the child transition entry with
its return and keeps the v40 AVC tuples. The exact D1 kernel symbol
guard refuses the handoff if either new symbol is absent or ambiguous;
no new MMIO, policy write, or SELinux permission is introduced.

The AArch64 static build passed with warnings as errors; replay covered
the parent/child input separation, paired AVCs, missing AVC arguments
and trace loss. ShellCheck and CPIO/LZ4 and init-ramdisk round trips
passed. The private v41 archive changes exactly the collector and
trace-arm script from v40. AVB verified, all five image hashes matched,
and the saved D1 B partition sizes were sufficient. The saved Fastboot
capture does not measure slot B's bootloader version, so the slot
checker correctly holds any staging without the separately confirmed
bootloader match. The other four boot images and the
130,996,629-byte RAM payload are byte-identical to v40; private v41
`init_boot.img` is SHA-256
`4b2b963be8e0f25f0b4582eecc929b7ad95433cd3862021753ef22e68478a931`.
The NV read-only guard, timed return, masked frame-start IRQ, and
disabled DSI0 host and PHY TX reads remain in place.

###### Attended v41 transition-input trace

On 2026-12-03, an attended rescue saved a fresh nine-partition NV
backup and both phone-side and independent Mac verification passed for
all nine images. Android stayed off between the verified backup and the
single v41 slot B boot. The five staged images passed hash and partition
readback checks, including the full 64 MiB `vendor_boot_b`; the USB
sender verified the 130,996,629-byte RAM Composer payload. The collector
armed before stock init, retained 95,319 intact records and five init
execs, and the fixture requested its warm return at 120 seconds.
Fastboot selected stock A. Android completed boot with the same D1
fingerprint and VBMeta digest as preflight and enforcing SELinux.

The first failed exec was `/system/bin/servicemanager` with `-13`.
Its executable opened, and the paired child `security_transition_sid`
query used source SID 99, file SID 29 and process class 2. The two
preceding PID 1 `security_transition_sid_user` queries used source SID
99 with target SIDs 610 and 618, also for process class 2; the probe
cannot associate either parent query with this service. The child's
SELinux hook returned `-13` after the transition lookup returned zero.
Both AVC calls were captured without loss: SID 99 to SID 29, file class
7, `read | open` allowed and `execute_no_trans` denied. There was no
interpreter open. A late PID 1 root inspection again found the
read-only, executable EROFS `servicemanager` inode labeled
`servicemanager_exec`; it does not identify the inode or label used at
exec time. The saved DropBox `SYSTEM_LAST_KMSG` begins after early boot
for this trial, so it cannot independently replay the fixture's early
NV guard output; the fresh rescue verification and fixture's completed
payload handoff passed their own checks. No modeset or first scanout
was reached.

The child and parent used the same source SID but observed different
target SID numbers. This supports investigating their file-context
views or the parent query association. It does not prove a namespace
mismatch: SID 29 has not been decoded to a context at exec time, and
the loaded fixture policy has not been compared with the factory
precompiled policy. Follow-up diagnostics should associate the PID 1
service query, decode the child source, file and computed process SIDs
at the failed exec, and identify the loaded policy before changing any
SELinux rule. Do not grant `execute_no_trans` as a workaround.

###### Offline v42 PID 1 context-input trace

v42 addresses the parent-query association first. The exact stock D1
kernel symbol guard now also requires `security_context_str_to_sid`.
The saved D1 factory kernel image contains that symbol name once; the
runtime guard still requires one live `/proc/kallsyms` match.
An entry probe records the context strings converted by PID 1 immediately
before each `security_transition_sid_user` call; a tracefs filter limits
this event to PID 1. The collector stores at most the two most recent
strings for each query, clears them after that query, and prints
`unavailable` if only one was captured. They remain ordered candidates,
not an assertion that the later service exec used either context.
The child transition and AVC probes are unchanged. v42 adds no policy
rule or permission, display MMIO, or IRQ action.

The AArch64 static collector compiled with warnings as errors; replay
checked complete and partial parent-context pairs and preserved the
trace-loss checks. ShellCheck passed. The private v42 CPIO changes only
the collector and its trace-arm script from v41; CPIO/LZ4 and init-ramdisk
round trips, AVB verification, all five image hashes, and the unchanged
other four images passed offline checks. The private v42 `init_boot.img`
is SHA-256
`01ff92bec9d58ace6c1a7f874de00e19223c54cd9316ce38d560da7f57f1a420`.
The NV guard, 120-second return, masked frame-start IRQ, and disabled
DSI0 host and PHY TX reads remain in place. Before any attended trial,
take a fresh, independently verified nine-partition NV backup after the
previous return to stock A and obtain separate approval.

###### Attended v42 PID 1 context-input trace

On 2026-12-03, the rescue saved a fresh nine-partition NV backup. Its
phone-side verification and an independent Mac SHA-256 check passed for
all nine images; the backup and checksums remain private. Android stayed
off between that backup and the single v42 slot B boot. All five staged
images passed hash and partition checks, including a full 64 MiB
`vendor_boot_b` readback. The USB sender verified the unchanged
130,996,629-byte RAM Composer payload. The collector reported 95,581
intact trace records and five init execs, and the fixture requested its
warm return at 120 seconds. Fastboot selected stock A; Android then
completed boot with the same D1 fingerprint, VBMeta digest, and
enforcing SELinux as preflight.

The first failed exec was `/system/bin/servicemanager` with `-13`. The
two preceding PID 1 `security_transition_sid_user` queries used source
SID 99 and target SIDs 610 and 618, both for process class 2. v42's
new context probes pair them with `u:r:init:s0` to
`u:object_r:logd_exec:s0` and `u:r:init:s0` to
`u:object_r:servicemanager_exec:s0`, respectively. The ordering is
consistent with PID 1 preparing the servicemanager context, but the
probe still does not prove which query produced that service's launch
context. The child `security_transition_sid` query used source SID 99,
file SID 29 and process class 2. Its executable opened; the SELinux
hook returned `-13` after the transition lookup returned zero. Both AVC
calls were complete: SID 99 to SID 29, file class 7, `read | open`
allowed and `execute_no_trans` denied. No interpreter open was recorded.

The late PID 1 root inspection again found the read-only, executable
EROFS `servicemanager` inode labeled `servicemanager_exec`; it cannot
identify the file label seen by the child at exec time. The saved
`SYSTEM_LAST_KMSG` begins after early boot, so the NV guard's early
messages cannot be replayed independently from this capture. The
verified rescue, completed fixture payload handoff, intact collector
report, and timed return have separate evidence. The log also contains
a scheduler deadline warning at 38.682 seconds and a
`hsios_gpio_ref_clk` timeout during the 120-second restart; neither
explains the earlier exec denial. No modeset or first scanout was
reached.

The parent context probes show that PID 1 sees the expected
`servicemanager_exec` label when it computes a candidate transition.
They do not decode child file SID 29. Decode the child's source, file,
and computed process SIDs at the failed exec and identify the loaded
fixture policy before changing any SELinux rule. Do not grant
`execute_no_trans` as a workaround.

An offline extraction of the unchanged v42 RAM payload found that its
vendor EROFS `precompiled_sepolicy` is byte-identical to the verified D1
factory policy (SHA-256
`4e8b5b357ec380f708357da1a96d2554ae57f2187d992a6fefe95a854646770b`).
The system, system_ext, and product policy identity files and their
vendor sidecars also match the factory copies. This supports stock
precompiled-policy selection but does not prove which policy the v42
kernel loaded; the retained log begins after that selection. A follow-up
can hash the live loaded policy through a guarded read-only path in the
fixture and decode the exec-time SID separately.

###### Offline v43 SID 29 conversion trace

v43 adds a return probe on the exact D1 kernel's
`security_context_to_sid_core`. Its arguments provide the original
context string and the output SID after conversion. Tracefs retains only
successful conversions to SID 29, and the collector reports the string
only if every captured conversion agrees. It reports `unavailable` if
the SID was created by another path, no conversion was captured, or
the strings conflict. The runtime symbol and probe-registration guards
refuse handoff if this probe is unavailable. The probe does not call
SELinux functions, write policy, or inspect new MMIO. The v42 parent,
child, AVC, and namespace reports remain. The NV guard, 120-second
return, masked frame-start IRQ, and disabled DSI0 host and PHY TX reads
are unchanged.

The exact D1 kernel image contains the target symbol once. The AArch64
static collector compiled with warnings as errors, and replay passed
including a SID 29 event from a non-init thread, conflicting strings,
and the existing loss checks. ShellCheck and shell parsing passed. The
private v43 CPIO changes only the collector and trace-arm script from
v42; CPIO/LZ4 and init-ramdisk round trips, AVB verification, all five
image hashes, and the saved slot B size check passed. The other four
boot images and RAM payload are byte-identical to v42. The private v43
`init_boot.img` is SHA-256
`b37616044cc1a0fdf5e6a8fee62fa7a1aee86d1d969a2fb41db8373e6e3c9117`.
v43 has not booted. The saved Fastboot capture is an offline input, not
an attended staging approval; obtain a fresh nine-partition NV backup
after the v42 stock A boot and separate approval before a trial.

###### Attended v43 backup gate stopped before the fixture

On 2026-12-03, a separately approved v43 attempt started from
boot-complete stock A with the same D1 fingerprint, VBMeta digest, and
enforcing SELinux as the preceding trial. The unchanged backup rescue's
five images passed staging and full 64 MiB `vendor_boot_b` readback.
Its retained `SYSTEM_LAST_KMSG` confirms the NV guard changed all nine
target partitions to read-only and found them unmounted before USB
setup. The UDC reached configured high-speed state, but the restricted
reader exchange exited with status 15. The Mac observed one verified
ACM callout; its first probe failed and a same-boot host reconnection
found no reader. The retained log does not identify which step inside
the restricted reader failed. No NV image was copied or verified, so
the v43 fixture was neither staged nor booted.

With no acknowledged host probe, the rescue requested its 180-second
warm return. The Mac confirmed Fastboot, selected stock A, and Android
completed boot with the same preflight slot, fingerprint, VBMeta digest,
and enforcing SELinux. Preserve the private USB observations and kernel
log. Diagnose the reader exit before another backup attempt; a new
rescue or v43 boot needs separate approval and a fresh verified backup.

###### Offline rescue failure-stage diagnostic after the v43 gate

The guarded reader now writes fixed stage and numeric error markers to
`/dev/kmsg` at entry, each preflight gate, the first host request, and
the PROBE acknowledgment. Read failures distinguish an empty disconnect,
a partial request, an invalid byte, and the bounded initial host timeout.
It writes no request text, partition content, device path, or identifier.
The macOS bridge also reports the fixed stage and exception class of an
initial connection failure without displaying the device path or reply.
Neither change relaxes the NV guard, the 180-second no-host return, the
request protocol, or the read-only access rules.

The static AArch64 reader compiled twice with identical SHA-256
`366d3c2d855cf8a23539f7b9eb15b1060b12e712736bccabb573c35d062cc424`.
The initial EOF/EIO framing regression and host transport tests passed.
The private rescue CPIO changes only `grizzly-inventory/nv-reader` from
the last checked rescue. Its CPIO/LZ4 and init-ramdisk round trips,
AVB verification, all five image hashes, and the saved healthy-A slot
size check passed. The other four images are byte-identical. The new
`init_boot.img` SHA-256 is
`538beb9e0f51f3f69c8f683a62ae93dc5a84d79d778e6be89ebc301b088c7240`.
This diagnostic has not booted. Obtain separate approval and a fresh
independently verified nine-partition backup before booting v43.

###### Attended v43 SID 29 trace

On 2026-12-03, the separately approved diagnostic rescue booted once
on slot B after live healthy-A and five-image checks, including a full
64 MiB `vendor_boot_b` readback. Its restricted reader connected over
USB, and the Mac saved all nine NV partitions privately. The reader's
phone-side SHA-256 replies matched each copied image; a separate Mac
`shasum -c` passed all nine. The manifest lists all targets read-only
and unmounted, and their measured total is 3,392,151,552 bytes. The
reader acknowledged `DONE` and returned to Fastboot with stock A
selected. Android stayed off between the backup and the fixture trial.

The single v43 boot then passed the five-image staging and full
`vendor_boot_b` readback checks. Its USB sender verified the unchanged
130,996,629-byte RAM Composer payload. The collector reported 95,591
intact trace records and five init execs, but zero captured conversions
to SID 29; it correctly reported `context=unavailable`. The first
failed init exec was again `/system/bin/servicemanager` with `-13`.
Its executable opened, the SELinux transition lookup returned zero,
and the complete AVC pair allowed read/open but denied
`execute_no_trans` from source SID 99 to file SID 29. The two
preceding PID 1 context-input queries still targeted `logd_exec` and
`servicemanager_exec`, but this trace does not identify SID 29. No
interpreter open, modeset, or first scanout was captured.

The retained `SYSTEM_LAST_KMSG` starts after the early NV guard and
ends before the timed-restart marker. The verified backup and payload
handoff, the collector's intact-record report, and the attended
Fastboot return are separate evidence. After stock A was selected,
Android booted with the same slot, D1 fingerprint, VBMeta digest, and
enforcing SELinux as preflight. A further trial needs a new approval
and a fresh backup after this stock A boot.

###### Offline v44 SID table context-ID trace

The v43 trace retained zero `security_context_to_sid_core` conversions to
SID 29. v44 also probes `sidtab_context_to_sid` on return, retaining only
successful results whose output SID is 29. Its collector accepts those
events from any thread and reports the context's numeric user, role, type,
and string length only when all captured values are consistent, nonzero
where required, and the length is zero. Otherwise it reports zero IDs;
zero captured events leave the context unavailable. This is a passive
read of the existing SELinux lookup, not a policy change or a decoded
context string. The exact D1 kernel image contains the probe symbol once.
The first four `struct context` fields and offsets follow the 6.12
mainline source; the exact vendor D1 structure layout has not been
independently verified. Probe registration is guarded at runtime, but
the numeric IDs still need validation against the exact D1 policy before
they can identify a label or justify a policy change.

The existing init-exec, parent-context, AVC, and interpreter probes remain.
The NV guard, 120-second return, masked frame-start IRQ, and disabled
DSI0 host and PHY TX reads are unchanged. The static AArch64 collector
built with warnings as errors; replay passed for a SID 29 event from a
non-init thread, conflicting numeric IDs, and the existing loss checks.
Shell parsing, ShellCheck, five image hashes, AVB verification, CPIO/LZ4
and init-ramdisk round trips, and the saved healthy-A slot B size check
passed. The private v44 CPIO changes only the collector and trace-arm
script from v43. The other four boot images and the RAM payload are
byte-identical to v43. Its private `init_boot.img` SHA-256 is
`16d76c51e20730359c8ffed1c08a661406a618df52216b005ce660026316e4c0`.
This was the offline handoff state before the separately approved trial.

###### Attended v44 SID table trace

On 2026-12-04, a separately approved diagnostic rescue staged five checked
images on slot B after live healthy-A preflight and full 64 MiB
`vendor_boot_b` readback. Its guarded reader copied all nine NV partitions
privately (3,392,151,552 bytes). The phone-side SHA-256 replies matched
each image, a separate Mac checksum pass verified all nine, and the
manifest recorded every target read-only and unmounted. The reader
acknowledged `DONE` and returned to Fastboot with stock A selected.
Android stayed off between the backup and v44.

The single v44 boot passed the five-image staging and full
`vendor_boot_b` readback checks. Its USB sender verified all
130,996,629 payload bytes. The latest retained `SYSTEM_LAST_KMSG` reports
95,582 intact trace records and five init execs. It captured one
consistent SID 29 `sidtab_context_to_sid` result:
`user=1 role=1 type=341 len=0`. A read-only parse of the exact D1
factory `precompiled_sepolicy` (SHA-256
`4e8b5b357ec380f708357da1a96d2554ae57f2187d992a6fefe95a854646770b`)
maps those numeric IDs to `u:object_r:rootfs` before the MLS suffix.
This mapping assumes the D1 kernel's `struct context` offsets match the
6.12 source model and that the fixture loaded this exact compiled policy;
neither condition was independently proved by this trace.

The first failed init exec remains `/system/bin/servicemanager` with
`-13`. Its executable opened, the default process transition from source
SID 99 to file SID 29 completed, and the AVC pair allowed read/open but
denied `execute_no_trans`. The two preceding PID 1 context-input queries
targeted `logd_exec` and `servicemanager_exec`; their association with the
child's actual inode is unproved. The numeric result makes a child-visible
`rootfs` label a concrete hypothesis to check against the child's mount
view and file inode, not a basis to grant `execute_no_trans`.

The retained kernel log starts after the early NV guard but includes the
120-second warm return. The backup verification and attended Fastboot
return supply separate evidence for the guard and recovery. Stock A was
selected, and Android booted with the same slot, D1 fingerprint, VBMeta
digest, and enforcing SELinux as preflight. A further trial needs new
approval and a fresh backup after this stock A boot.

###### Offline v45 SID lookup and namespace correlation

The v44 numeric `rootfs` mapping needs a thread-level check. In AOSP init,
the [parent computes a service's executable context before forking](https://android.googlesource.com/platform/system/core/+/android16-release/init/service.cpp),
while the [child enters its selected mount namespace before exec](https://android.googlesource.com/platform/system/core/+/android16-release/init/service_utils.cpp).
That source is
only a model for D1: the saved trace has not proved which child inode or
mount view supplied SID 29. v45 keeps the v44 probes and records the TID
of each successful `sidtab_context_to_sid` return for SID 29 and SID 618.
It prints numeric IDs only for a consistent, nonempty sample; a single-TID
flag and match against the first failed init exec make cross-thread results
explicit. SID 618 is a proposed cross-check because v44's parent query
reported it for `servicemanager_exec`; the exact factory policy maps its
numeric type 1571 to that label under the same unverified D1 structure
layout assumption. A zero or conflicting sample remains inconclusive.

The fixture also traces `__arm64_sys_setns` returns from init threads and
counts only same-TID returns before the failed child's exec entry. The
return probe does not identify the namespace kind or prove which inode was
opened. No `setns` event is evidence only that none was captured by this
trace. The exact D1 Image contains the symbol once. The existing NV guard,
120-second timed return, masked frame-start IRQ, and disabled DSI0 host and
PHY TX reads remain in place. No SELinux allow rule was added.

The static AArch64 collector built with warnings as errors. Synthetic
replay passed the SID29 child-TID, SID618 parent-TID, pre-exec `setns`,
unrelated-TID, and loss checks. Shell parsing, ShellCheck, five image
hashes, AVB verification, CPIO/LZ4 and init-ramdisk round trips, and the
saved healthy-A slot B size check passed. The private v45 CPIO changes
only the collector and trace-arm script from v44; the other four images
and 130,996,629-byte RAM payload are byte-identical to v44. Its private
`init_boot.img` SHA-256 is
`dd1fcd693b432a8780915208b29f4f23a06cb4e4384d93688df18cdae627d47b`.
This is an offline handoff, not an attended v45 boot. A new approval and
fresh nine-partition NV backup are required after the v44 stock A boot.

###### Attended v45 SID lookup and namespace trace

On 2026-12-04 the separately approved rescue staged five checked images
on B and passed the full 64 MiB `vendor_boot_b` readback. Its guarded
reader copied all nine NV partitions privately (3,392,151,552 bytes).
The phone-side manifest and separate Mac SHA-256 pass verified all nine;
the inventory recorded each partition read-only and unmounted. The reader
acknowledged `DONE`, returned to Fastboot, and stock A was selected.
Android remained off between the rescue and v45.

The one v45 boot passed five-image staging and full `vendor_boot_b`
readback. Its USB sender verified all 130,996,629 payload bytes. The
latest retained `SYSTEM_LAST_KMSG` reports 95,586 intact trace records
and five init execs. SID 29 had one consistent sidtab return with
`user=1 role=1 type=341 len=0`, from TID 1, **not** from the first
failed init child. SID 618 had two consistent returns with
`user=1 role=1 type=1571 len=0`, also from TID 1. Under the read-only
parse of the exact factory policy and the still-unverified D1 `struct
context` layout, these map to `rootfs` and `servicemanager_exec`
respectively. SID 618 cross-checks the numeric interpretation but does
not establish what inode the child opened.

The first failed child, TID 10998, called `setns` successfully once before
its `/system/bin/servicemanager` exec returned `-13`. The return probe
did not capture the namespace type, target, or child mount view. Its
default transition used file SID 29, and the complete AVC pair again
allowed read/open and denied `execute_no_trans`; no interpreter open
occurred. Together with the parent-only SID 29 insertion, this supports
testing a parent-versus-child mount-view difference next. It does not
prove that `setns` caused the label difference or justify a policy allow.

The retained log includes the 120-second warm return but starts after
the early NV guard; the verified rescue backup and attended Fastboot
return supply separate guard and recovery evidence. Stock A was selected
and booted with the same slot, D1 fingerprint, VBMeta digest, and
enforcing SELinux as preflight. Another powered trial needs new approval
and a fresh backup after this stock A boot.

###### Offline v46 `setns` argument trace

v45 established that PID 1 inserted SID 29 and that the first failed
child had one successful `setns` return before exec, but did not identify
the namespace. v46 adds a read-only entry probe for
`__arm64_sys_setns`, paired by TID with the existing return probe. It
reads the `fd` and `nstype` syscall arguments from the first two ARM64
`pt_regs` slots and reports them only for the failed child before its
exec entry. A zero return with `nstype == CLONE_NEWNS` reports a mount
namespace switch; a zero flag or any other value remains an observed
argument without a namespace inference. The
[ARM64 syscall wrapper](https://android.googlesource.com/kernel/common/+/f42039d10b0f1d0075568df1d64df31f5cc90e92/arch/arm64/include/asm/syscall_wrapper.h)
and [register prefix](https://android.googlesource.com/kernel/common/+/9c39d5ab450f7181775957000f4aff33bfef9f7b/arch/arm64/include/asm/ptrace.h)
are the source model; the exact D1 vendor `pt_regs` layout has not been
independently checked. Probe registration remains guarded.

The static AArch64 collector built with warnings as errors; replay passed
same-TID pairing, unrelated-TID exclusion, post-exec-entry exclusion and
the existing loss checks. Shell parsing, ShellCheck, five image hashes,
AVB, CPIO/LZ4 and init-ramdisk round trips, and the saved healthy-A slot B
size check passed. The private v46 CPIO changes only the collector and
trace-arm script from v45; the other four images and RAM payload are
byte-identical to v45. Its private `init_boot.img` SHA-256 is
`a0d4aff95e78599827bb3d664f4a1695fccb5b011e9710c7308db01ca9c0a667`.
The NV guard, 120-second return, masked frame-start IRQ, and disabled
DSI0 host and PHY TX reads remain. No reboot or flash was done for v46;
its trial needs a new approval and fresh nine-partition NV backup.

###### Attended v46 `setns` argument trace

On 2026-12-04 the separately approved rescue staged five checked images
on B and passed full 64 MiB `vendor_boot_b` readback. Its guarded reader
copied all nine NV partitions privately (3,392,151,552 bytes). The
phone-side manifest and independent Mac SHA-256 pass verified all nine;
the inventory recorded every target read-only and unmounted. The reader
acknowledged `DONE`, returned to Fastboot, and stock A was selected.
Android remained off between the rescue and v46.

The single v46 boot passed five-image staging and full `vendor_boot_b`
readback. The USB sender verified all 130,996,629 payload bytes. The
latest retained `SYSTEM_LAST_KMSG` has 95,606 intact records and five
init execs. SID 29 again had one consistent sidtab return from TID 1;
SID 618 had two consistent returns from TID 1. The first failed init
child was TID 11009, whose `/system/bin/servicemanager` exec returned
`-13`. Before its exec entry, it made one paired `setns` call with
`fd=15`, `nstype=0x20000` (`CLONE_NEWNS`) and return 0. This verifies a
successful mount-namespace `setns` request under the ARM64 syscall
argument layout described above. It does not show whether FD 15 named a
different mount namespace from the child's previous one.

The child's default transition used file SID 29. The complete AVC pair
again allowed read/open but denied `execute_no_trans`; no interpreter
open occurred. The parent had queried `servicemanager_exec` (SID 618)
shortly before this child, but the trace still does not identify the
child's actual executable inode. Do not add a policy allow based on the
parent query or the conditional SID 29 type mapping. The retained log
includes the 120-second return but begins after the early NV guard;
the verified backup and attended Fastboot return are separate evidence.
Stock A booted with the same slot, D1 fingerprint, VBMeta digest, and
enforcing SELinux as preflight. A further trial needs new approval and
a fresh backup after this stock A boot.

###### Offline v47 child executable and namespace trace

v46's successful `setns(15, CLONE_NEWNS)` did not prove that the target
namespace differed from the child's previous one. The later PID 1 FD
scan also could not identify FD 15 at the syscall time. In the
[Android 16 init source](https://android.googlesource.com/platform/system/core/+/android16-release/init/service.cpp),
`servicemanager` is explicitly assigned the default mount namespace;
the child enters namespaces before exec. This is a source model, not
proof of the exact D1 binary's branch or the child executable inode.

The exact factory D1 kernel Image SHA-256 is
`1b9514dd3e43a4a2d86f07787dc6334cea41d3918467316a62ab5e3596f4e4c3`.
Its embedded BTF was parsed to completion, and
[`check-stock-composer-btf.py`](bringup/check-stock-composer-btf.py)
verified the offsets used in v47, including the previously checked
`struct kprobe` offsets. The relevant byte offsets are
`task_struct.nsproxy=2384`, `nsproxy.mnt_ns=24`,
`mnt_namespace.ns=0`, `ns_common.inum=16`,
`linux_binprm.file=64`, `file.f_inode=40`,
`inode.i_sb=40`, `inode.i_ino=64`,
`super_block.s_dev=16`, and `super_block.s_magic=96`.
The first offline v47 image used `$current` in three dynamic kprobe
fetches. Although [current kernel documentation](https://www.kernel.org/doc/html/latest/trace/kprobetrace.html)
describes that syntax, the **exact D1 stock Image rejects it** with
`Invalid $-variable specified` in a QEMU boot. That image was never
used on the Pixel and is superseded by the corrected fixture below.

The corrected trace samples the child executable's filesystem device,
inode, and filesystem magic at `security_bprm_creds_for_exec` entry.
It also samples the old and new mount namespace IDs at
`switch_task_namespaces`, using its task and new-nsproxy arguments,
and pairs that event with `setns` entry and return from the same init
TID before the failed exec. A changed namespace is reported only for
a successful `setns` return, exactly one switch event, and distinct
nonzero IDs. A missing or ambiguous switch is reported as unavailable;
the result alone never implies a changed mount view. File identity is
reported only if all samples for that exec agree. Its inode and
filesystem type can then be compared with the late PID 1 EROFS
`servicemanager` observation; the raw kernel `s_dev` must be decoded
before comparing it with a userspace `stat` device number. These
samples do not independently identify an SELinux label.

The static AArch64 collector compiled with warnings as errors. Replay
passed distinct and same namespace IDs, unrelated TID exclusion,
missing and ambiguous switch handling, child inode sampling,
conflicting inode rejection, and the existing loss checks. The exact
stock Image accepted registration of all corrected probe definitions
in offline QEMU. That virtual machine rejected enabling even a baseline
`security_bprm_creds_for_exec` probe, so QEMU establishes registration
syntax only; the arm path still needs an attended D1 check. The BTF
check, ShellCheck, shell syntax, five image
hashes, AVB, CPIO/LZ4 and init-ramdisk round trips, and the saved
healthy-A slot B size check passed. The private corrected v47 CPIO
changes only the collector and trace-arm script from v46; the other
four images and 130,996,629-byte RAM payload are byte-identical to
v46. Its private `init_boot.img` SHA-256 is
`fcf3d72cbbce6da2da40d73c81fe3e0ab4205bc4bfa419596d4a0aa77d2700b9`.
The NV guard, 120-second return, masked
frame-start IRQ, and disabled DSI0 host and PHY TX reads remain.
The live child identity remains untested. No reboot or flash was done
for v47; its trial needs a new approval and fresh nine-partition NV
backup.

###### Attended v47 child executable and namespace trace

On 2026-12-04 the rescue saved all nine NV partitions read-only and
unmounted (3,392,151,552 bytes). The phone-side hashes and independent
Mac verification both passed. The corrected v47 image was then staged
on B with five-image checks and a matching full 64 MiB `vendor_boot_b`
readback. Android stayed off between the backup and this one fixture
boot. The USB sender transferred and verified the complete
130,996,629-byte RAM Composer payload. The earlier, invalid `$current`
v47 image was never booted.

The retained `SYSTEM_LAST_KMSG` contains 96,948 intact trace records
and five init execs. The first failed child, TID 11207, tried
`/system/bin/servicemanager` and received `-13`. Its paired
`setns(15, CLONE_NEWNS)` returned 0 before exec. The new
`switch_task_namespaces` probe produced no event in that child's open
`setns` interval, so the trace reports `switch_count=0`,
`available=0`, and **does not establish which mount namespace the child
entered**. The first failed exec has one consistent `bprm->file`
sample: kernel `s_dev=0x2`, inode 576, and `s_magic=0x01021994`
(`TMPFS_MAGIC`). The late PID 1 view of the same pathname instead
resolved to inode 341 on read-only EROFS with
`u:object_r:servicemanager_exec:s0`; it was not a byte-for-byte
same-time check of the child's path. Do not compare the raw kernel
`s_dev` with userspace `stat.st_dev` without decoding their formats.

The child's default transition used SID 29; the exact D1 policy parser
conditionally maps its numeric type to `rootfs`. Its complete AVC pair
allowed read/open and denied `execute_no_trans` (`-13`), with no
interpreter open. PID 1 had previously queried
`servicemanager_exec` (SID 618), but the trace does not prove that
query selected the child's executable. The fixture's added CPIO and
the retained factory init-ramdisk prefix contain no
`system/bin/servicemanager` member. The RAM-root shell does not copy
that binary into rootfs. The vendor-ramdisk reconciliation below
identifies a matching outer-root source. It still does not prove the
child's mount view or why that source was selected; a policy allow
remains unjustified.

The retained kernel log begins after the early NV guard markers. The
fresh backup, checked staging, complete USB transfer, attended timed
Fastboot return, and stock A postflight are separate evidence. Stock A
booted with the same slot, exact D1 fingerprint, VBMeta digest, and
enforcing SELinux as preflight. The [rescue](https://github.com/omamobile/omamobile/pull/1002#issuecomment-7408485094)
and [v47 trial](https://github.com/omamobile/omamobile/pull/1002#issuecomment-7408485547)
were reported on PR #1002 the same day. Another powered trial needs
separate approval and a fresh nine-partition NV backup after this
stock A boot.

###### Offline v47 vendor-ramdisk inode reconciliation

The retained v47 `vendor_boot.img` has SHA-256
`43e5eb394fc4490c26e9c87f9dee7c7d4fde51920260b6340a588b51ae087f23`.
Its first vendor ramdisk contains `system/bin/servicemanager`, an
executable 120,680-byte file with SHA-256
`5d081f13014847e2e44c063a033b062bd7f0d98f76d1a9b972289e79bf792bbc`.
That member is absent from both the factory init-ramdisk prefix and
the fixture's added CPIO. The RAM system EROFS has a different
`/bin/servicemanager`: inode 341 and size 137,144 bytes. These are
distinct file sources with the same pathname once different mounts
are considered.

The first vendor ramdisk's CPIO order predicts its unpacked rootfs
inodes in this boot. Four previously observed outer-root files have
the same difference of 207 between the live inode and their CPIO
ordinal: `/linkerconfig/ld.config.txt` (266 versus 59),
`/system/etc/ld.config.txt` (653 versus 446),
`/system/lib64/libbase.so` (681 versus 474), and
`/system/lib64/libcutils.so` (690 versus 483).
`system/bin/servicemanager` is CPIO member 369, which predicts
rootfs inode **576**. V47 measured exactly inode 576 with
`TMPFS_MAGIC` for the failed child's `bprm->file`. This strongly
identifies the child executable as the vendor-ramdisk rootfs copy,
consistent with the conditional SID 29 `rootfs` mapping. The parent
had queried `servicemanager_exec`, and the late PID 1 path resolved to
the EROFS copy, but neither result measures the child's mount or root
at exec time. The next passive diagnostic should capture that view
while the child executes before changing mounts or policy. No phone
operation was performed for this reconciliation.

###### Offline v48 child mount-view diagnostic

The v48 fixture keeps the corrected v47 passive exec trace and adds
the failed child's executable size and mount ID/namespace at
`security_bprm_creds_for_exec`. It also counts a plain
`switch_task_namespaces` probe separately from the pointer-fetching
namespace probe. This should distinguish the 120,680-byte vendor
ramdisk `servicemanager` from the 137,144-byte EROFS copy and show
whether the namespace helper runs during the successful `setns` call.
It does not change mounts, policy, stock init, or the Composer payload.

The exact D1 factory `Image` SHA-256
`1b9514dd3e43a4a2d86f07787dc6334cea41d3918467316a62ab5e3596f4e4c3`
passed the BTF offset check for `file.f_path`, `mount.mnt_ns`,
`mount.mnt_id` and `inode.i_size`. The exact Image in QEMU accepted
registration of the new file, mount and plain namespace probes. QEMU
could not enable even the unchanged baseline exec probe, so this is a
registration check, not a live trace. The collector's replay and loss
checks passed in an AArch64 Debian container; ShellCheck passed. If a
probe cannot arm on the phone, the fixture's guard refuses to start
stock init and the timed return remains available.

The private v48 package was built from the verified corrected v47
image, with only `trace-collector` and `stock-composer-trace.sh`
replaced in the added inventory CPIO. The 130,996,629-byte RAM
Composer payload, other four images, NV guard, and 120-second return
are retained. The new `init_boot.img` SHA-256 is
`f5589ae0966dba2309bf96e65d58c67fb029a91ad762a2d0499e0c0d4795ed29`;
its AVB signature, CPIO roundtrip, image manifest and size checks
passed offline. No phone operation was performed for v48. A trial
requires separate approval and a fresh verified nine-partition NV
backup after the v47 return to stock A.

###### Attended v48 child mount-view trial

On 2026-12-05, the guarded rescue saved all nine NV partitions
read-only and unmounted (3,392,151,552 bytes). Phone-side hashes and
independent Mac SHA-256, inventory, size and permission checks passed.
Android stayed off between the backup and the single v48 slot B boot.
All five images passed the live Fastboot preflight, and the full 64 MiB
`vendor_boot_b` readback matched. The USB sender transferred and
verified all 130,996,629 bytes of the RAM Composer payload.

The retained `SYSTEM_LAST_KMSG` reports 98,282 intact trace records
and five init execs. The first failing child, TID 11008, attempted
`/system/bin/servicemanager` and received `-13`. Its successful
`setns(15, CLONE_NEWNS)` preceded exec, but neither the plain
`switch_task_namespaces` entry probe nor the pointer-fetching probe
recorded an event in that interval. The before/after namespace IDs
remain unavailable; the zero probe count does not prove that `setns`
left the child in its prior namespace.

The child's `bprm->file` is tmpfs `s_dev=0x2`, inode 576,
**size 120,680 bytes**. Its mount sample reports mount ID 1 and
namespace 4026531841. This agrees with the exact vendor ramdisk's
`system/bin/servicemanager` member and rules out the 137,144-byte
EROFS copy as the executable selected for this failure. The SELinux
AVC again denied `execute_no_trans` before any interpreter open.
PID 1's earlier `servicemanager_exec` query still does not identify
the child's file. A mount-root change is a plausible explanation,
including the mechanism proposed in [the contributor's offline
analysis](https://github.com/omamobile/omamobile/pull/1002#issuecomment-7433976303),
but this trace does not establish which kernel path selected mount 1.

The 120-second warm return fired with `outer_binds_verified=1`.
Fastboot returned, stock A was selected, and stock D1 completed boot
with the same preflight fingerprint and VBMeta digest and enforcing
SELinux. The [backup rescue](https://github.com/omamobile/omamobile/pull/1002#issuecomment-7442962361)
and [v48 trial](https://github.com/omamobile/omamobile/pull/1002#issuecomment-7442963921)
were reported on PR #1002 the same day. A further powered trial needs
separate approval and a new verified NV backup after this stock A boot.

###### Offline v49 Composer mount-root correction

The v48 child selected the vendor-ramdisk `servicemanager` inode after a
successful `setns(CLONE_NEWNS)`. A plain `chroot` leaves that mount
namespace's root on the outer ramdisk. An isolated privileged Linux test
reproduced the failure: the child saw the inner file and its child mount
before `setns`, then saw the outer file and lost the child mount. Moving
the already verified RAM-root self-bind mount onto `/` before `chroot`
kept the inner file and child mount visible after the same call. This is
evidence for the proposed fix, not a D1 hardware result.

The v49 runtime now moves the prepared mount onto `/` immediately before
the restricted stock-init exec. The independent return process opens the
outer inventory directory before the move and checks its bind marker
through that dirfd after the deadline. The isolated test also confirmed
that an already-running process retains access to its outer root after
the move. The existing NV recheck, trace collector, USB payload check,
120-second warm return and host-read restrictions remain in the image.
Only `grizzly-composer/runtime` changed in the private CPIO; the other
four boot images are byte-identical to v48. The AArch64 static runtime
compiled with `-Wall -Wextra -Werror`, the CPIO round trip and AVB
verification passed. v49 has **not** booted on the Pixel.

| Step | Expect / pass | Stop and rollback |
| --- | --- | --- |
| Offline image and live Fastboot preflight, after separate approval | Five-image hashes, AVB and the full `vendor_boot_b` readback match the checked private v49 set; stock A recovery is available. | On any mismatch, leave stock A selected and do not boot B. |
| Fresh read-only rescue backup | All nine NV partitions remain unmounted and read-only; phone-side and independent Mac hashes, sizes and inventory verify. Keep Android off afterward. | On any failure, return to stock A; do not boot v49. |
| One attended v49 B boot | The USB payload verifies; trace shows the child selecting the RAM-root `servicemanager` inode after `setns`, with no outer-root exec denial. The independent 120-second return still reports its bind marker. | On missing payload, unexpected write, missed timer or missing trace, hold Volume Down for Fastboot, select A and investigate privately. |
| Recovery | Fastboot reports stock A selected and stock D1 boots with its baseline fingerprint, VBMeta and enforcing SELinux. | Stop further trials if stock A does not return. |

No v49 phone operation is authorized by this offline build. The next
trial requires separate approval and a fresh verified nine-partition
NV backup after the v48 return to stock A.

###### Attended v49 Composer mount-root trial

On 2026-12-05, the guarded rescue saved all nine NV partitions
read-only and unmounted (3,392,151,552 bytes). Phone-side hashes and
independent Mac SHA-256, inventory, size and permission checks passed.
Android stayed off between the backup and the single v49 slot B boot.
All five images passed the live Fastboot preflight, and the full 64 MiB
`vendor_boot_b` readback matched. The USB sender transferred and
verified all 130,996,629 bytes of the RAM Composer payload.

The retained `SYSTEM_LAST_KMSG` begins with `[[TRUNCATED]]`, so it does
not establish the entire early sequence. Its intact tail shows stock
init start `logd` and `servicemanager` at about 37.85 s. Unlike v48,
`servicemanager` entered `u:r:servicemanager:s0`, reached its Binder
open, and reported `EACCES` on `/dev/binder`. The matching AVC denies
`read` on a `tmpfs`-labeled `binder` **symlink**. This supports the
mount-root correction's effect on service exec and identifies the next
blocker; it does not establish a successful display modeset.

The 120-second warm return logged `outer_binds_verified=1`. Fastboot
returned, stock A was selected, and stock D1 completed boot with the
same preflight fingerprint and VBMeta digest and enforcing SELinux.
The [backup rescue](https://github.com/omamobile/omamobile/pull/1002#issuecomment-7443440199)
and [v49 trial](https://github.com/omamobile/omamobile/pull/1002#issuecomment-7443441466)
were reported on PR #1002 the same day. A further powered trial needs
separate approval and a new verified NV backup after this stock A boot.

###### Offline v50 Binder device view

The v49 AVC identifies `/dev/binder` as a tmpfs symlink. The saved
exact D1 SELinux policy instead assigns `binder_device`,
`hwbinder_device` and `vndbinder_device` to the corresponding binderfs
character inodes; `servicemanager` is in the domain set allowed to
open `binder_device`. The v50 runtime keeps the same private binderfs
instance and `BINDER_CTL_ADD` calls, but bind-mounts each verified
character inode directly onto a new regular-file mountpoint in the
private `/dev`. It checks that the result is a character device with
the source device, inode and `rdev`. It creates no block device.

A privileged Linux test confirmed that binding a character inode onto
a regular-file mountpoint preserves its device and inode identity.
That test does not establish D1's SELinux outcome; the next attended
trace must check the actual Binder open and subsequent service state.
The AArch64 static runtime compiled with `-Wall -Wextra -Werror`.
Only `grizzly-composer/runtime` changed in the private v50 CPIO; the
other four boot images and the RAM Composer payload are byte-identical
to v49. The CPIO round trip, AVB verification and five image hashes
passed offline. v50 has **not** booted on the Pixel.

| Step | Expect / pass | Stop and rollback |
| --- | --- | --- |
| Separate approval and live preflight | Exact stock A baseline, five checked images, AVB and full `vendor_boot_b` readback match the private v50 set. | Leave stock A selected on any mismatch. |
| Fresh guarded rescue | All nine NV partitions remain read-only and unmounted; phone-side and independent Mac verification pass. Keep Android off until the trial. | On any failure, return to stock A; do not boot v50. |
| One attended v50 B boot | USB payload verifies; no `tmpfs` symlink AVC for `/dev/binder`; record whether `servicemanager` opens Binder and what service starts next. The 120-second return still reports its marker. | On unexpected write, missing payload, timer or Binder trace, hold Volume Down for Fastboot, select A and inspect the private log. |
| Recovery | Fastboot reports stock A selected and stock D1 boots with its baseline fingerprint, VBMeta and enforcing SELinux. | Stop further trials if stock A does not return. |

A v50 phone trial requires separate approval and a fresh verified
nine-partition NV backup after the v49 return to stock A.

###### Attended v50 Binder-view trial

On 2026-12-05, the guarded rescue saved all nine NV partitions
read-only and unmounted (3,392,151,552 bytes). Phone-side hashes and
independent Mac SHA-256, inventory, size and permission checks passed.
Android stayed off between the backup and the single v50 slot B boot.
All five images passed the live Fastboot preflight, and the full 64 MiB
`vendor_boot_b` readback matched. The USB sender transferred and
verified all 130,996,629 bytes of the RAM Composer payload.

The retained `SYSTEM_LAST_KMSG` begins with `[[TRUNCATED]]` at about
47.7 s, so it does not directly show the first Binder opens or all
service starts. Its intact tail shows `SurfaceFlinger`'s RenderEngine
running as `u:r:surfaceflinger:s0`, then repeatedly denied `read write`
on the `tmpfs`-labeled private `card0` and `renderD128` character
nodes. Repeated Binder `cannot find target node` messages also remain;
the caller needs identification. The v49 `/dev/binder` symlink denial
is absent from the retained v50 tail, but its absence there is not
proof of a complete Binder startup. No display modeset is established.

The 120-second warm return logged `outer_binds_verified=1`. Fastboot
returned, stock A was selected, and stock D1 completed boot with the
same baseline fingerprint and VBMeta digest and enforcing SELinux.
The [backup rescue](https://github.com/omamobile/omamobile/pull/1002#issuecomment-7443743086)
and [v50 trial](https://github.com/omamobile/omamobile/pull/1002#issuecomment-7443744420)
were reported on PR #1002 the same day. A further powered trial needs
separate approval and a new verified NV backup after this stock A boot.

###### Offline v51 labeled DRM device view

The v50 retained tail shows `SurfaceFlinger` in `u:r:surfaceflinger:s0`
denied `read write` on `card0` and `renderD128`, both labeled `tmpfs`.
Earlier complete D1 traces show that stock init's
`restorecon_recursive /dev` attempts to relabel these private nodes but
gets `Permission denied`. The exact D1 vendor file contexts assign
`graphics_device` to `/dev/dri/card0` and `gpu_device` to
`/dev/dri/renderD128`; the stock policy permits `surfaceflinger` to
access both types. The v50 tail does not prove a modeset.

The v51 RAM payload repacks only `outer_labels.erofs` with two labeled
character inodes at DRM major 226, minors 0 and 128. Its existing 32
labeled files remain byte-identical. The outer-label mount is read-only
and `nosuid`, and the fixture checks that it is not `nodev`, contains
exactly those two character nodes and no block nodes. Once the live
kernel registers the matching DRM devices, the runtime bind-mounts the
labeled EROFS inodes over the private `/dev/dri` nodes. It checks each
device number, inode identity and SELinux context before and after the
bind. The private `/dev` still has no block node, and the NV guard,
payload digest, absence of new host or PHY TX reads, and 120-second return are
retained.

The public exact-input packer reproduced the private payload byte for
byte: 130,997,600 bytes, SHA-256
`46c9b733f51acfd0a6f6e9d8ee4a64d3a38bde4ffd358a477ea1b0d106e07634`.
A privileged local Linux mount test verified the two EROFS device numbers
and labels, their identity after individual bind mounts, and no block
nodes. The AArch64 static runtime compiled with `-Wall -Wextra -Werror`,
the shell passed ShellCheck, and the CPIO round trip and AVB check
passed. The new `init_boot.img` hash is
`440cb928be6435835c4b4cee54778706de118dde64c33183477a04dc77eeedc6`;
the other four slot B images are byte-identical to v50. **v51 has not
booted on the Pixel.**

| Step | Expect / pass | Stop and rollback |
| --- | --- | --- |
| Separate approval and live preflight | Exact stock A baseline, five checked images, AVB, and full `vendor_boot_b` readback match the private v51 set. | Leave stock A selected on any mismatch. |
| Fresh guarded rescue | All nine NV partitions remain read-only and unmounted; phone-side and independent Mac verification pass. Keep Android off until the trial. | On any failure, return to stock A; do not boot v51. |
| One attended v51 B boot | USB payload verifies; the two DRM inode labels survive the bind and no `tmpfs` AVC for `card0` or `renderD128` appears. Record Composer startup and any modeset or fence evidence separately. The timed return still reports its marker. | On unexpected write, missing payload, timer, or device-label check, catch Fastboot, select A, and inspect the private log. |
| Recovery | Fastboot reports stock A selected, then stock D1 boots with its baseline fingerprint, VBMeta, and enforcing SELinux. | Stop further trials if stock A does not return. |

###### Attended v51 labeled DRM device trial

On 2026-12-05, the guarded rescue saved all nine NV partitions read-only
and unmounted. Phone-side SHA-256 checks and an independent Mac pass
verified every image and size. Android remained off between the rescue
and the single v51 slot B boot. The five staged images passed the live
preflight and full 64 MiB `vendor_boot_b` readback.

The stock D1 UFS driver timed out while setting lane attribute `0x1560`
to 2 (`-110`). The bounded UIC trace recorded dispatch and send at
2.698683–2.698691 seconds, the `-110` wait result at 3.200027 seconds,
and an interrupt with `IS=0x400`, `IE=0x470`, `cmd=0` at 3.574296 seconds.
It retained all four selected rows with seven probes and no missed
probe or loss. No reply row identified that later interrupt as the
timed-out command. The NV inventory remained incomplete. No verified
USB Composer endpoint appeared, so no payload transferred and the DRM
inode-label bind was not exercised. This is an inconclusive label trial. The
120-second timed return fired, Fastboot returned, and stock A booted
with the expected D1 fingerprint, VBMeta digest, and enforcing SELinux.
The backup and retained log remain private on the Mac. A repeat trial
requires separate approval and a fresh verified NV backup after this
stock A boot.

###### Attended v51 retry: DRM labels and `pvr_sync`

On 2026-12-06, a separate approval covered one retry of the unchanged
v51 images after a new guarded rescue. The rescue copied all nine NV
partitions from read-only, unmounted sources; phone-side and independent
Mac SHA-256 and size checks passed. Stock Android stayed off until the
retry. The five B images and full 64 MiB `vendor_boot_b` readback passed
live checks, and the USB sender transferred and verified all 130,997,600
payload bytes.

The private `console-ramoops-0` covers the boot from kernel uptime zero
through the 120-second return without a truncation marker. It shows the
nine-target NV read-only guard completing twice, then the private
`/dev` preparation and stock Android handoff. The runtime's
`dri-binds` step fails closed before that handoff unless both nodes
have the expected device numbers, inode identities and SELinux labels;
handoff therefore establishes that the bind checks passed. Stock init
still logged `Could not stat` for both `/dev/dri` nodes during its own
relabel pass. `SurfaceFlinger` started, and this record contains no
`card0` or `renderD128` AVC. It does not show successful userspace
opens of either device or a display commit.

At 38.015967 seconds `RenderEngine` received a `read write` AVC on
`/dev/pvr_sync`, whose private node still had the `tmpfs` label. The
exact D1 vendor file contexts assign `gpu_device` to that path.
`SurfaceFlinger` received SIGABRT at 38.049535 seconds. The record
establishes their order, but lacks a tombstone proving the denial
caused the abort; crash-dump execution itself was denied. No modeset,
CRTC fence or first scanout is demonstrated. The 120-second return
fired, Fastboot returned, and exact stock A booted with its baseline
fingerprint, VBMeta digest and enforcing SELinux. The complete pstore,
truncated DropBox `SYSTEM_LAST_KMSG`, USB observations and fresh NV
backup remain private. Any further powered trial needs new approval
and a fresh verified NV backup after this stock A boot.

###### Offline v52 labeled `pvr_sync` fixture

The v51 retry exposed a `tmpfs` denial on the private `/dev/pvr_sync`.
Stock A presents that character device as `10:289`, mode `0666`, owned
by `system:graphics`, with the `gpu_device` label. The exact D1 vendor
file contexts also assign `gpu_device` to `/dev/pvr_sync`. The new
`pack-stock-composer-pvr-label.py` pins the verified v51 payload and
rebuilds its `outer_labels.erofs` with a third, read-only labeled
character inode. It first reproduces the v51 EROFS byte for byte and
verifies that all 32 existing regular files and the other four EROFS
members remain unchanged. The resulting private payload is
130,997,616 bytes, SHA-256
`d9248bd58be45ac2ba6b40ee894d20021fc75f578626bdfe22358d7da955e911`.

The v52 inventory adds `ram-composer-pvr-labels`. Only when this marker
is present does the private-device preparation require the kernel's
`pvr_sync` registration, require the extra EROFS character inode, and
bind the labeled inode over the private tmpfs node. The runtime checks
both source and target character-device numbers against `10:289`, the
source `gpu_device` label, and the bound inode and label before stock
Android starts. If the device number differs on B, the bind fails closed;
the stock A observation does not establish that it is invariant. The
fixture performs no new host or PHY TX read, display commit, or mount of
a UFS partition. The 120-second return and NV guard remain in the v51
base image.

The offline v52 image set changed four init-boot CPIO members and added
one guarded marker. The signed 8 MiB `init_boot.img` passed AVB and
ramdisk roundtrip checks; the other four images are byte-identical to
v51. No v52 image has been flashed or booted. A powered trial needs
separate approval, a new independently verified nine-partition NV backup
after the latest stock A boot, live image preflight and full
`vendor_boot_b` readback, followed by an attended return to stock A.

###### Aborted v52 attempt: rescue `devinfo` scan order

On 2026-12-06, approval covered a fresh NV backup rescue and one v52
boot conditional on all nine backup partitions verifying. The exact
stock A baseline, five rescue images, staging and full 64 MiB
`vendor_boot_b` readback passed. The rescue's NV guard set and verified
five parents and all nine targets read-only, with `devinfo` enumerated
as `sdc1`. The restricted reader exited at 5.763096 seconds with
`stage=snapshot-check-failed errno=0`, before accepting any backup
request. Its saved source required `devinfo` on `sdd1`, as in the
successful v51 retry. The Mac's first ACM connection consequently
failed during serial drain; a same-boot reconnect found no reader.
No NV backup was made and v52 was not booted. The rescue requested its
180-second no-host return, Fastboot appeared, and exact stock A
completed boot with the original fingerprint, VBMeta digest and
enforcing SELinux. Private pstore and USB observations remain local.

The reader now permits the uniquely labeled, 16-sector `devinfo` on
either observed SCSI disk position, `sdc1` or `sdd1`. It still requires
the exact UFS sysfs path, matching parent, unique device numbers,
read-only and unmounted guard state, and the other eight targets on
`sda`. A private rescue repack changes only the reader CPIO member;
its signed `init_boot.img` has SHA-256
`103243696bf3a5adb8232f82a99ddf057bfb10332e217804e76ba27299a51596`.
The new reader is a static AArch64 musl build, while the previous
reader was a static GNU/Linux build. AVB, CPIO roundtrip, five image
hashes and saved D1 slot-capacity checks passed offline. This build
subsequently ran on the Pixel in the attended retry below.

###### Attended v52 retry: private device label bind guard

On 2026-12-06, a separate approval covered the corrected rescue and one
v52 boot. The rescue completed a fresh, phone-side and independently
Mac-verified backup of all nine read-only, unmounted NV partitions
(3,392,151,552 bytes). Stock Android stayed off between that backup and
the fixture boot. The five v52 images passed the live slot checks, and
the full 64 MiB `vendor_boot_b` readback matched. The Mac transferred
and verified the 130,997,616-byte Composer payload. Ramoops and
`SYSTEM_LAST_KMSG` agree that the fixture mounted the labeled EROFS
parts read-only, kept the NV guard active, armed the 120-second return,
and bound the outer linker and 30 factory libraries.

At 35.108408 seconds the private-device preparation reported
`step=dri-label-binds`, followed by `startup refused at step=private-dev`.
The optional `dma_heap/system-secure` absence was reported just before
this; the failure was at the subsequent guard. The combined
`dri-binds` check does not identify which of `card0`, `renderD128`, or
`pvr_sync` failed or which predicate rejected it. Stock init and
Composer were not started, so this run does not test the proposed
`pvr_sync` label fix or establish a modeset or fence result. The
independent timer requested a warm return at 120.006072 seconds.
Fastboot returned with A selected, and stock D1 then completed boot
with the original fingerprint and VBMeta digest and enforcing SELinux.
The backup, full traces and USB observations remain private on the Mac.
The next fixture should retain the fail-closed bind guard while reporting
the failing node and check before another attended trial.

###### Offline v53 private device bind diagnostic

The v53 fixture retains the exact v52 payload and its `pvr_sync` label
inode. Only the private runtime helper and its caller change. The helper
keeps every `dri-binds` predicate and returns a distinct code for the
failed node and check: bases 20, 40 and 60 select `card0`,
`renderD128` and `pvr_sync`; offsets 1 through 12 cover source and
target metadata, device numbers, SELinux label, the bind mount, and
post-bind identity and label. A device-number mismatch also records the
source and target major/minor values in ramoops. The caller records the
code and still refuses startup. No UFS partition, DSI0 host, PHY TX or
new display register is read, and the NV guard and 120-second return are
unchanged.

The static AArch64 helper compiled with warnings treated as errors.
The private repack verified the v52 base hashes, preserved all other
CPIO members and both guarded markers, changed only the two named
members, round-tripped the new ramdisk, and verified the signed 8 MiB
`init_boot.img` (SHA-256
`ac837f324072b6ac557c6a96c1cbd23316df6d7b65d3950bfb4588c5024162d2`).
The other four images are byte-identical to v52. The image manifest and
saved D1 slot-capacity checks passed offline; current live acceptance
and a fresh backup were required before the attended v53 boot below.

###### Attended v53: `pvr_sync` device number differs on B

On 2026-12-06, a separate approval covered a fresh, independently
verified nine-partition NV backup (3,392,151,552 bytes) and one v53
boot. The five B images passed live checks and the full 64 MiB
`vendor_boot_b` readback matched. The Mac transferred and verified the
130,997,616-byte payload. At 33.495 seconds, the new guard reported
`dri-label-binds code=65`: the `pvr_sync` EROFS source was `10:289`
but the private target created from this B boot's kernel registration
was `10:266`. The device-number diagnostic was split across two
adjacent ramoops records; both numbers were captured. Code 65 is the
target-versus-source device-number check for `pvr_sync`. This explains
the v52 fail-closed stop. Stock init and Composer did not start, and
the label fix and any modeset or fence remain untested.

The independent timer requested return at 120.005816 seconds.
Fastboot returned with A selected, and stock D1 completed boot with
the original fingerprint and VBMeta digest and enforcing SELinux.
Private backup, traces and USB observations remain on the Mac. A
follow-up may carry separate read-only labeled sources for the two
observed device numbers, select one only after matching the kernel's
`pvr_sync` registration, and continue to refuse any other number.

###### Offline v54 dual `pvr_sync` label fixture

The v54 payload adds a second `gpu_device` character inode named
`pvr_sync-266` with device number `10:266` to the read-only outer-label
EROFS. It retains `pvr_sync` at `10:289` and all 32 existing regular
files. The repacker reproduced the v52 EROFS byte for byte before the
change, then checked both character-device numbers against the compact
EROFS inode fields using the kernel's `new_decode_dev` layout. The
other four EROFS members are unchanged. The new private payload is
130,997,668 bytes, SHA-256
`90777861a6399f8df6874ada2f167e37764b142e60b08f04a5ae86cae720e654`.

The new guarded marker requires both `pvr_sync` sources in the exact
read-only EROFS character-inode inventory. The runtime first reads the
private target metadata created from the kernel's existing
`pvr_sync` sysfs registration. It selects the `10:266` source only
when that target is `10:266`; otherwise the existing `10:289` source
must match. Any other device number still fails closed at code 65.
The source label and bound inode, device number and label checks remain
in place. There is no new UFS, DSI0 host, PHY TX or display MMIO read,
and the NV guard and 120-second return are unchanged.

The v54 helper compiled as a static AArch64 binary with warnings treated
as errors. The repack changed four named CPIO members, added the one
marker, round-tripped the ramdisk, and verified the signed 8 MiB
`init_boot.img` (SHA-256
`01cdcb0caaa1e0831a3c1df165ea1014a419abc788c2143cdd66fdfdb85d45d5`).
The other four images are byte-identical to v53. This fixture has not
been flashed or booted; it needs separate approval, a fresh verified
nine-partition NV backup after the latest stock A boot, and live image
and full vendor boot readback checks before one attended B trial.

###### Attended v54: dual `pvr_sync` bind passes; SurfaceFlinger aborts

On 2026-12-06, a separate approval covered one v54 boot after a fresh
3,392,151,552-byte NV backup. The rescue and an independent Mac pass
verified all nine images and their SHA-256 manifest; each source was
read-only and unmounted. All five B images passed live slot checks, and
the full 64 MiB `vendor_boot_b` readback matched. The Mac transferred
and verified all 130,997,668 payload bytes.

The NV guard passed. At 35.129968 seconds, the private `/dev` bind
stage completed without block nodes, so the v53 `pvr_sync` device-number
failure did not recur. Stock init began at 36.913089 seconds and started
`servicemanager`, the graphics allocator, `vendor.hwcomposer-3`,
`surfaceflinger`, and `bootanim`. The trace also records SELinux
`getattr` denials for `/dev/pvr_sync` and `/dev/vndbinder` during init's
`restorecon_recursive /dev`. Composer then repeatedly logged Binder
`cannot find target node` errors. SurfaceFlinger received SIGABRT after
0.559 seconds at 38.005675 seconds. The ramoops log does not establish
the cause of that abort or show a modeset, frame-start, or CRTC fence;
the previous boot's logcat was unavailable after return.

The independent timer requested return at 120.005143 seconds with
`outer_binds_verified=1`. Fastboot returned with A selected, and stock
D1 completed boot with the original D1 fingerprint and VBMeta digest,
SELinux enforcing, and `sys.boot_completed=1`. The private backup and
captures remain on the Mac. The next offline investigation should
identify the SurfaceFlinger abort and the Composer Binder target before
another trial; the observed SELinux denials need separate assessment.

###### Offline v55 bounded logd and Composer Binder diagnostic

The v54 kernel trace shows SurfaceFlinger receiving SIGABRT after
0.559 seconds, but does not contain its fatal user-space message.
Composer's Binder ping to handle zero also lacks a device identity.
The v55 collector reads only main, system and crash records from the
private RAM root's `logdr` socket, selects at most 64 error-or-higher
records from display and crash tags, and sends bounded, sanitized
messages to the private kernel log. It counts Composer's open
`/dev/binder` and `/dev/vndbinder` character-device descriptors
through `/proc`, without changing either device or logd's buffers.
Socket refusal, an absent process or malformed records are reported
and do not alter the independent return timer. This is diagnostic
evidence; the Binder ping alone does not establish a missing vendor
service or the cause of the SurfaceFlinger abort.

The collector exports at 50 seconds, after v54's 37-second Android
handoff and 38-second abort, rather than at 114 seconds. The 120-second
return, fresh nine-partition NV guard, read-only and unmounted UFS
checks, and all host and PHY TX read prohibitions remain in place.
No new MMIO or display commit is added. A Linux replay covers valid,
malformed and filtered logd packets and the existing exec trace cases;
the static AArch64 collector builds with warnings as errors. The
repacker verified the signed 8 MiB `init_boot.img` (SHA-256
`f1f259b14531bdb16de6f1032f294701a2a44c5c47090cfc106950a318215eda`),
its ramdisk round trip and the two changed CPIO members. The other
four images are byte-identical to v54, and the 130,997,668-byte
Composer payload is unchanged. At this offline checkpoint, the fixture
had not been booted. An
attended trial needs separate approval, a fresh verified NV backup
after the latest stock A boot, and live image readback checks.

###### Attended v55 bounded logd and Binder diagnostic

On 2026-12-08, the rescue saved all nine NV partitions (3,392,151,552
bytes). Phone-side checks and independent Mac SHA-256 verification passed;
all nine partitions were read-only and unmounted. The verified v55 images
passed staging checks, including a full 64 MiB `vendor_boot_b` readback,
and the unchanged 130,997,668-byte Composer payload transferred and
verified. The fixture booted once on B. Stock init handed off to the
restricted Android root at 37.777 s, and SurfaceFlinger received SIGABRT
at 38.805 s after running for 0.548 s. Composer again reported Binder
`cannot find target node`.

At 50.006 s, the collector was in init context but could not open the
pre-chroot SELinux enforcing path. It exited before the new logd and
Composer Binder probes, so this trial produced no new evidence about the
abort or Binder endpoint. The same path failure was present in the v54
trace at 114.006 s. The independent timer requested return at 120.005 s
with `outer_binds_verified=1`. Fastboot returned with stock A selected;
stock D1 completed boot with the expected fingerprint and VBMeta digest,
SELinux enforcing, and `sys.boot_completed=1`. The private backup and
captures remain on the Mac.

###### Offline v56 collector path correction

The v55 trace shows the original `/grizzly-composer-root` SELinux path
unavailable at 50 s; other source paths under that root returned
`ENOENT`, while `/proc/1/root` resolved stock init's RAM system and its
read-only EROFS files. The v56 collector first
tries the original enforcing path and, only on `ENOENT`, opens
`/proc/1/root/sys/fs/selinux/enforce`. It still requires init context,
a real SELinux filesystem and an enforcing value before stopping or
reading the trace. Its logd socket and Binder device identity checks
also use PID 1's current root. If trace parsing fails after these
guards, the bounded read-only logd and Binder probes still run and
the collector reports the trace failure separately.

The static AArch64 collector compiles with warnings as errors, and the
Linux replay passes. The repacker verified the signed 8 MiB v56
`init_boot.img` (SHA-256
`67987a7716c2192bfc7ed8580f7562bc1acb781cd00023e1daa4c24564595354`),
its ramdisk round trip and the one changed CPIO member. The other four
images and 130,997,668-byte Composer payload are unchanged from v55.
The fresh NV guard, all read-only and unmounted partition checks,
50-second export and independent 120-second return are unchanged.
This is an offline fixture only; a new attended boot needs a fresh
verified NV backup and separate approval.

###### Attended v56 collector path trial

On 2026-12-08, the rescue again saved all nine NV partitions
(3,392,151,552 bytes) with read-only, unmounted inventory and phone-side
hash checks. Independent Mac SHA-256 verification passed for each image.
The v56 images passed the live slot B preflight and full 64 MiB
`vendor_boot_b` readback; the 130,997,668-byte Composer payload
transferred and verified. One B boot reached the restricted Android root.
The retained `SYSTEM_LAST_KMSG` entry is truncated at its beginning, so
the available excerpt is incomplete.

The collector verified enforcing SELinux through `/proc/1/root` at
50.006 s, proving the v55 path correction reached the new probes. The
trace parser then reported lost or unparseable exec events at 58.510 s.
The probes still ran: Composer was found, but all five of its FD stats
failed and the kernel reported `sys_ptrace` denials for the init-domain
collector. A `/dev/vndbinder` `getattr` denial also makes the reported
`nodes=1/0` inconclusive about that node. The logd socket connect
returned `EACCES`, with an init-domain `logdr_socket` write denial.
No fatal user-space message or reliable Binder FD identity was captured.
SurfaceFlinger again received SIGABRT after 0.551 s at 39.502 s; its
cause remains open. The timer requested return at 120.005 s with
`outer_binds_verified=1`. Fastboot returned with A selected, and stock
D1 completed boot with the expected fingerprint and VBMeta digest,
SELinux enforcing, and `sys.boot_completed=1`.

The next offline step is to identify a stock-policy-compatible reader
for the fatal user-space log or a passive capture at the existing
allowed service boundary. Do not treat the blocked FD counts as evidence
that Composer lacked a Binder node.

###### Offline v57 SurfaceFlinger fatal-message uprobe

The exact D1 `system/lib64/liblog.so` used by the RAM fixture has SHA-256
`2cda1f4202431f27f7b331ee5505a565263c8e24a093018dd13b5c2ab95bffcd`.
Its `__android_log_write_log_message` starts at ELF file offset `0x9c60`:
the D1 instructions read priority at argument offset `+12`, compare it
with fatal priority 7, and read the message pointer at `+40`. The exact
SurfaceFlinger and `libbase.so` import that function; D1 `libbase.so`'s
fatal destructor calls it before its aborter. The exact stock kernel
configuration has `CONFIG_UPROBE_EVENTS=y`. Stock init chroots into the
inner RAM system EROFS before launching services; its `liblog.so` is a
different inode from the outer bind copy used during early init. The
probe therefore targets the inner EROFS inode. Linux's uprobe interface
takes an ELF file offset and permits a user-space string fetch; the
tracefs event filter selects priority 7 and task names
`surfaceflinger` or `RenderEngine` before recording. The v56 crash
window includes a `RenderEngine` task in the SurfaceFlinger domain.

The v57 probe uses a separate 256 KiB non-overwriting trace instance.
At the existing 50-second export, the init-domain collector first
verifies enforcing SELinux, then stops and reads that buffer separately
from the noisy exec trace. It emits at most four sanitized 200-character
fatal messages with the task name to the private kernel log and reports hit count and
completeness. A zero-hit result is inconclusive: a direct `abort()`,
another task name, an unavailable user string, or probe rejection
could all bypass this capture. Probe registration or filter failure
stops the fixture before the Android handoff. The known-denied logdr
and Composer FD checks remain bounded and their zero counts remain
inconclusive.

The v56 collector rebuilt byte-identically with the pinned Zig musl
flags before compiling v57. Linux replay covers the fatal filter,
unrelated-message rejection, and incomplete-buffer reporting; the
static AArch64 collector compiles with warnings as errors, and the
trace helper passes ShellCheck. The private v57 repack changes only
`grizzly-inventory/stock-composer-trace.sh` and
`grizzly-composer/trace-collector` in the inventory CPIO. CPIO and LZ4
round trips, signed `init_boot` ramdisk readback, SHA256_RSA4096 AVB
verification, all five image hashes, and the saved healthy-A slot and
capacity check passed. The new signed 8 MiB `init_boot.img` has SHA-256
`f0ba84ea3a0f4979f0ad1addff029fb78e3c97f01fc3b24b28d4fe2dbd94b375`;
the other four images and Composer payload are byte-identical to v56.
The nine-partition NV guard, read-only and unmounted checks, 120-second
return, frame-start IRQ mask, and DSI0 host and PHY TX read holds are
unchanged. This is an offline fixture only. An attended B boot needs
separate approval, a fresh verified NV backup after the latest stock A
boot, and live image readback checks.

###### Attended v57 Composer fatal-message trial

On 2026-12-08, the separately approved rescue saved a fresh
3,392,151,552-byte copy of all nine NV partitions. The phone verified
each source read-only and unmounted and checked its digest; an
independent Mac SHA-256 pass matched all nine private images. Stock A
remained off between that backup and the single v57 slot B boot. The
five images passed live staging checks and a full 64 MiB
`vendor_boot_b` readback. The 130,997,668-byte Composer payload
transferred and verified.

The saved `SYSTEM_LAST_KMSG` entry is truncated at its beginning, but
the separate fatal buffer is intact. SurfaceFlinger started at
38.304 s and received SIGABRT at 38.876 s after 0.57 s. At the
50.006-second export, the collector verified enforcing SELinux through
PID 1's root and reported one complete fatal uprobe event:
`RenderEngine` logged `EGLContext creation failed`
(`hits=1 reported=1 complete=1`). This identifies the immediate
user-space failure; the trace does not include the EGL error code or
establish why context creation failed. The crash-dump SELinux denials
follow the failure and do not establish its cause. The old exec trace
again reported loss or a parse failure, and the denied logdr and FD
checks remain inconclusive.

The 120-second timer requested a warm return. Fastboot came back, A
was selected, and stock D1 completed boot with the same factory
fingerprint and VBMeta digest, enforcing SELinux, and
`sys.boot_completed=1`. The private backup and full trace remain off
repo. The [same-day PR trial report](https://github.com/omamobile/omamobile/pull/1002#issuecomment-7515005536)
records the result. The next offline check is the exact RenderEngine
EGL context path and a bounded way to obtain its error code. Another
slot B trial requires fresh approval and a fresh NV backup after this
stock A boot.

###### Offline v58 EGL context failure status fixture

The saved v57 fatal record identifies `EGLContext creation failed` but
does not identify the EGL error. The exact D1 RAM payload contains
`vendor/lib64/egl/libEGL_powervr.so`, whose exported `eglCreateContext`
branches to `IMGeglCreateContext` in `vendor/lib64/libIMGegl.so`. The
inner vendor EROFS file has SHA-256
`b48cb035e7ea2034964a3bce8bfd58ec477f68edc3da1badc3bc89e1ec703a09`.
Its executable ELF segment maps virtual address and file offset
`0x33410` equally for `IMGeglCreateContext`. Disassembly shows that
`TLS_Open` returns the thread state, saved in `x19` at `0x33468`;
status is initialized to `0x3000` at `0x33470`, and failure paths can
store another code at `[x19]`. The instruction at file offset
`0x3445c` forces a null context return, and `x19` has not been
reassigned on the path through that instruction. A passive uprobe at
that offset reads the 32-bit status word at `[x19]` only for
`RenderEngine`. A missing event remains inconclusive: EGL can fail
before reaching this vendor function or take another return path.
`0x3000` would indicate that this sampled word alone did not identify
an error. The probe never calls `eglGetError()` or modifies the thread
state.

A separate 512 KiB non-overwriting trace instance uses the proven
inner `liblog.so` uprobe to select warnings and errors from
`RenderEngine` and `surfaceflinger`. The collector stops it at the
existing 50-second export and reports at most 12 sanitized, bounded
messages plus eight context-failure status values and completeness
counts. The v57 fatal-only instance remains separate and unchanged.
The exact library hashes, probe registration and event filters are
guards before stock init; any failure stops the fixture. The v57 NV
guard, read-only and unmounted partition checks, 120-second return,
masked frame-start IRQ, and DSI0 host and PHY TX read holds remain.

The v57 collector rebuilt byte-identically with the pinned Zig musl
flags before compiling v58. The v58 static AArch64 collector has
SHA-256 `a9680c7f549181bee91f11fad28c1284b5c8b10332f7f79fb54bd7291d12de4d`.
Native replay covered warning, error, and context-failure parsing;
ShellCheck and the AArch64 warnings-as-errors build passed. The private
repack changes only the trace shell helper and collector in the v57
inventory CPIO. CPIO and LZ4 round trips, signed ramdisk readback,
SHA256_RSA4096 AVB verification, all five image hashes, and the 8 MiB
`init_boot` capacity check passed. The new signed `init_boot.img` has
SHA-256 `43655f8b30bb39e05e8fb4855e2e3db1e4ba11b761ed7871a64dd8d08e64053d`;
the other four images and Composer payload are byte-identical to v57.
This is an offline fixture only. Another attended slot B trial needs
separate approval and a fresh independently verified nine-partition NV
backup after the latest stock A boot.

###### Attended v58 Composer EGL-status trial

On 2026-12-08, the separately approved rescue saved a fresh
3,392,151,552-byte copy of all nine NV partitions. The phone verified
each source read-only and unmounted and checked its digest; an
independent Mac SHA-256 pass matched all nine private images. Stock A
remained off between that backup and the single v58 slot B boot. The
five images passed live staging checks and full 64 MiB
`vendor_boot_b` readback. The 130,997,668-byte Composer payload
transferred and verified.

The saved `SYSTEM_LAST_KMSG` entry is truncated at its beginning, but
both new trace buffers reported complete. SurfaceFlinger received
SIGABRT after 0.596 s. At the 50.006-second export, the v57 fatal
buffer still reported one `RenderEngine` message,
`EGLContext creation failed` (`hits=1 reported=1 complete=1`). The new
exact-vendor `IMGeglCreateContext` probe recorded two null returns,
each with the thread-local status `0x3004` (`EGL_BAD_ATTRIBUTE`;
`hits=2 reported=2 complete=1`). The [Khronos EGL 1.5 specification](https://registry.khronos.org/EGL/specs/eglspec.1.5.pdf#page=20)
defines this status as an
unrecognized attribute or attribute value in an attribute list. The
warning buffer reported three complete messages, including failures
to apply the RenderEngine cgroup task profile. The trace does not show
that those warnings caused the EGL rejection. It does not record the
context attribute list or identify which attribute the D1 driver
rejected.

The 120-second timer requested a warm return. Fastboot came back, A
was selected, and stock D1 completed boot with the same factory
fingerprint and VBMeta digest, enforcing SELinux, and
`sys.boot_completed=1`. The private backup and full trace remain off
repo. The [same-day PR trial report](https://github.com/omamobile/omamobile/pull/1002#issuecomment-7522153954)
records the result. The next offline check is the exact
SurfaceFlinger attribute list and `IMGeglCreateContext` validation
branches. A further slot B trial requires separate approval and a
fresh NV backup after this stock A boot.

###### Offline v59 Composer EGL attribute fixture

The v58 null-return status `0x3004` narrows the failure to an EGL
attribute or value but does not name it. The exact D1
`libIMGegl.so` disassembly shows the parser loading one key into `w2`
and its value into `w21` at offsets `0x33614` and `0x33624`. The
instruction at file offset `0x33628` follows both loads and precedes
the comparisons that dispatch the pair. The file offset equals the
virtual address in this ELF executable segment. A second passive
uprobe records those two 32-bit registers for `RenderEngine` only;
it never follows the caller's attribute pointer. The existing
`0x3445c` null-return status probe remains. The collector reports at
most 16 key/value pairs and eight null returns, with task IDs, hit
counts and buffer-completeness checks so two context attempts can be
distinguished. This does not itself establish that any captured pair
caused the failure; the parser branch and status must agree.

The exact vendor parser recognizes the context-priority key `0x3100`
and values `0x3101`, `0x3102`, `0x3103` and `0x3357`. That rules out
rejecting those values merely because the key is unknown. The exact
SurfaceFlinger call's attributes are not yet observed, so no key is
attributed as the cause. The v58 fatal and warning probes, 512 KiB
non-overwriting EGL buffer, 50-second collection, nine-partition NV
guard, read-only and unmounted partition checks, 120-second return,
masked frame-start IRQ, and DSI0 host and PHY TX read holds remain.

The v58 static collector rebuilt byte-identically with the pinned
Zig ARM64 musl `-Oz` flags before the v59 collector was compiled with
warnings as errors. Its SHA-256 is
`200fa02ef28a795e5dc612abf82d057e7f522d4e90152cd9a371c16860ed8e6d`.
Linux replay covered complete and malformed attribute events and the
unchanged exec-trace loss checks; ShellCheck and shell syntax checks
passed. The private repack changes only the trace helper and collector
in the verified v58 inventory CPIO. CPIO and LZ4 round trips, signed
ramdisk readback, SHA256_RSA4096 AVB verification, all five image
hashes, and the 8 MiB `init_boot` capacity check passed. The v59
signed `init_boot.img` has SHA-256
`86587117798a50d74f2bbe4a7e1c55e848618227f6dfc0e90e89366d0609529b`;
the other four images and Composer payload are byte-identical to v58.
The saved v58 Fastboot capture and full `vendor_boot_b` readback pass
the offline bundle checker. This is not a new live device check. An
attended v59 boot requires separate approval and a fresh independently
verified NV backup after stock A booted at the end of v58.

###### Attended v59 Composer EGL attribute trial

On 2026-12-16 the rescue saved and independently verified all nine NV
partitions (3,392,151,552 bytes), with each read-only and unmounted.
Android stayed off between that backup and the single v59 slot B boot.
The five staged images and full 64 MiB `vendor_boot_b` readback passed
the bundle checker. The USB sender transferred and verified all
130,997,668 bytes of the byte-matched Composer payload. The NV guard
completed before stock init.

The retained v59 ramoops has one `RenderEngine` fatal message,
`EGLContext creation failed`. Its `IMGeglCreateContext` probes recorded
the following two calls from one thread, in order:

| Attribute key | Value | Null-return status |
| --- | ---: | --- |
| `0x3098` (`EGL_CONTEXT_CLIENT_VERSION`) | `3` | `0x3004` (`EGL_BAD_ATTRIBUTE`) |
| `0x3098` (`EGL_CONTEXT_CLIENT_VERSION`) | `2` | `0x3004` (`EGL_BAD_ATTRIBUTE`) |

The EGL attribute and failure probes each reported two hits, two
records and `complete=1`. This establishes the complete captured
attribute pairs and null returns for these calls, not which internal
check returned `0x3004`. The exact D1 parser compares `0x3098` at
`0x336b0` and takes its recognized-key branch at `0x336f0`; for an
internal API field below 2 it selects the nonnegative value at
`0x33704` without rejecting `2` or `3` there. Several later paths
set `0x3004`, so a branch-specific probe is needed before changing
the caller or attributing the failure to the client version. The
separate init-exec trace reported lost or unparsed events and is
incomplete; no display modeset or first scanout is claimed.

The timed warm return requested at 120 seconds, Fastboot returned,
and stock A was selected before booting Android. The stock D1
fingerprint and VBMeta digest matched the preflight; stock boot
completed with SELinux and verity enforcing. The private backup,
readback checks and retained ramoops remain off repo. A further
slot B trial requires separate approval and a fresh NV backup after
this stock A boot.

###### Offline v60 Composer EGL error-site fixture

The v59 trace captured the only attribute pair in each failed
`IMGeglCreateContext` call but not the branch that set `0x3004`.
The exact D1 function has fourteen direct `EGL_BAD_ATTRIBUTE`
assignments. Its `0x33ba0` use of `0x3004` is a comparison with the
`CFG_GenerateVariant` result, not a direct assignment. v60 adds
read-only uprobes at the fourteen assignment instructions, at
`0x336f4` for the recognized-key internal API mode, and at
`0x33b9c` for the variant result. Each event is filtered to
`RenderEngine` in the existing 512 KiB non-overwriting EGL trace
instance. The collector reports bounded events with task IDs,
per-kind counts and buffer-completeness checks. It calls no EGL
function and changes no attribute, error state, display register or
clock. The v59 NV guard, DSI0 host and PHY TX read holds, masked
frame-start IRQ and independent 120-second return remain.

The probe-site list was checked against the exact D1 disassembly:
all fourteen direct assignments match the shell registration and
collector allowlist; the variant comparison is excluded. Rebuilding
the unchanged v59 collector with the pinned Zig ARM64 musl `-Oz`
flags reproduced its SHA-256 exactly. The v60 static collector has
SHA-256
`79dd20945f9ccc67b84f0e2d4178b1ce2cbd453a11fb98d23cc7ee4b3acbda10`.
Linux replay covered direct-site, API-mode and variant-return events,
an invalid site and the existing buffer-loss checks. ShellCheck and
shell syntax checks passed. The private repack changes only the
trace helper and collector in the verified v59 inventory CPIO;
its CPIO and LZ4 round trips, signed ramdisk readback, AVB
SHA256_RSA4096 verification and 8 MiB capacity check passed. The
v60 `init_boot.img` has SHA-256
`a16496186eacb462c88bbb8ee0c4caec12a06eb73521c990e95b847261e0c75f`.
The other four images and the Composer payload are byte-identical to
v59. The five-image checker passed against the **saved v59** Fastboot
capture and full `vendor_boot_b` readback; that is an offline size
and provenance check, not current device acceptance.

| Step and risk | Command or procedure | Expect and pass condition | Stop and return |
| --- | --- | --- | --- |
| Offline source and bundle, low | Run `test-stock-composer-exec-trace.py` in Linux, `shellcheck stock-composer-exec-trace.sh`, and `check-slot-b.py` against the v60 manifest and saved capture. | Replay, static checks, all image hashes, AVB and slot sizes pass. | Correct any failure offline; keep stock A running. |
| Fresh backup rescue, high | After a new explicit approval, follow the guarded nine-partition NV rescue and independently verify `SHA256SUMS`, size, `ro=1` and unmounted state for every source. | All nine pass after the most recent stock A boot. | If any check fails, do not boot v60. Catch Fastboot, select A and boot stock Android. |
| Single v60 boot, high | Recheck live Fastboot with `check-slot-b.py --require-healthy-a --before-rescue`, stage only the five suffixed B images, verify full `vendor_boot_b` readback, start `send-stock-composer.py`, then boot B once. Collect the existing ramoops after the 120-second return. | Pair each attribute and null-return with an API mode, direct error site or variant result by task ID and event order; require EGL buffer `complete=1`. | On any mismatch, failed guard, missing event or missed timer, make no inference from an incomplete trace. Catch Fastboot with Volume Down, select A and boot stock Android. |

This fixture is not authorized for a device boot by the offline build.
A new attended trial requires separate reboot/flash approval and a fresh
independently verified NV backup because stock A booted after v59.

###### Attended v60 Composer EGL error-site trial

On 2026-12-16 the rescue saved and independently verified all nine NV
partitions (3,392,151,552 bytes), with each read-only and unmounted.
Android stayed off between that backup and the single v60 slot B boot.
The five staged images and full 64 MiB `vendor_boot_b` readback passed
the bundle checker. The USB sender transferred and verified all
130,997,668 bytes of the byte-matched Composer payload. The NV guard
completed before stock init.

The retained `SYSTEM_LAST_KMSG` contains one v60 `RenderEngine` fatal
message, `EGLContext creation failed`. Its new probes recorded two
`IMGeglCreateContext` calls on one thread, in order:

| Attribute key and value | Internal field at `x19 + 40` | Direct `0x3004` site | Null-return status |
| --- | ---: | --- | --- |
| `0x3098` (`EGL_CONTEXT_CLIENT_VERSION`) = `3` | `2` | `0x33ab0` | `0x3004` (`EGL_BAD_ATTRIBUTE`) |
| `0x3098` (`EGL_CONTEXT_CLIENT_VERSION`) = `2` | `2` | `0x33ab0` | `0x3004` (`EGL_BAD_ATTRIBUTE`) |

For each event kind, the attribute, internal-field, direct-site and
null-return probes reported two hits, two records and `complete=1`.
The variant-result probe reported zero hits and `complete=1`. At
`0x336f4`, the exact D1 library compares the internal field to `2`
and branches on `>= 2` to `0x33ab0`, which assigns `0x3004`.
This establishes that the observed rejection is controlled by the
internal field before the parser evaluates whether either requested
client version is acceptable. The trace does not establish how that
field became `2`, or that changing the client-version attribute would
help. The separate init-exec trace reported lost or unparsed events,
so no display modeset or first scanout is claimed.

The 120-second timed warm return requested, Fastboot returned and
stock A was selected before booting Android. The exact stock D1
fingerprint and VBMeta digest matched preflight; stock boot completed
with SELinux and verity enforcing. The private backup, readback checks
and retained trace remain off repo. A further slot B trial requires
separate approval and a fresh NV backup after this stock A boot. The
next offline check is to trace the source and meaning of the field at
`x19 + 40` in the exact D1 `libIMGegl.so` and its API-binding path.

###### Offline v61 Composer vendor link

On 2026-12-16 a read-only stock A check showed that `/system/vendor`
links to `/vendor` with label `u:object_r:vendor_file:s0`. The v60
system image lacked this entry. Its vendor image already contained
`libGLESv1_CM_powervr.so` and `libGLESv2_powervr.so` under `/lib64/egl`.

D1's `GlobalDataInit` tries both libraries under `/system/vendor/lib64/egl`.
The call at `0x65ca8` resolves through relocation `0x69530` to
`PVRSRVLoadLibrary`, which passes the path to `dlopen`. The two
handle checks populate global bytes `0x2104` and `0x2105`. When both
are zero, `_TlsInit` stores 2 at thread offset 40. `IMGeglQueryAPI`
maps 2 to `EGL_NONE`. A successful GLES bind would store 1.
This explains how a missing link could produce v60's rejection.
The loader results and bind order were not captured in v60.

Extract only `outer_labels.erofs` from the private v54 payload.
Run `repack-stock-composer-erofs.py INPUT OUTPUT --v61-outer-labels
outer_labels.erofs --offline-tools --docker-image IMAGE` with the
original restricted `composer-egl.tar.zst` and the pinned arm64 mkfs.
Two builds produced 130,997,712 bytes with SHA-256
`34fed639b60828805fc1f4795619acf773d1c202abacadab27295c7ea9537590`.
Only `system.erofs` changed. Its extracted tree matched v60 apart
from the added link. The inode contains the stock vendor label.
Only `payload.bytes` and `payload.sha256` changed in the v60 inventory
CPIO. This keeps the NV guard, EGL probes, 120-second return, masked
mainline frame-start IRQ and DSI0 host and PHY TX read holds.

The signed 8 MiB v61 `init_boot.img` has SHA-256
`34b814ffe016120814f8a9cacd192251b7c0665cc661b9312d40b16fe2b153cb`.
AVB, ramdisk readback and the five-image checker passed with saved
v60 Fastboot observations and vendor boot readback. No v61 boot ran.
For an approved trial repeat the v60 rescue and staging procedure
with a fresh independently verified nine-partition backup, live slot
checks and full vendor boot readback. Stop on any failure and return
to stock A. Compare complete RenderEngine events for key `0x3098`
against v60's mode 2 and site `0x33ab0`. A missing failure alone
cannot establish context creation or first scanout. Check the timed
return and verify stock A boot, fingerprint, VBMeta and enforcing state.

###### Attended v61 Composer vendor link trial

On 2026-12-16 the rescue and independent Mac verification passed for
all nine read-only, unmounted NV partitions (3,392,151,552 bytes).
Both staging checks included the complete 64 MiB `vendor_boot_b`
readback. Android stayed off between the backup and the single v61
slot B boot. USB verified the 130,997,712-byte payload.

The latest retained `SYSTEM_LAST_KMSG` shows RenderEngine parsing
`0x3098=3` in mode 1 (GLES), then `0x3100=0x3357` on the same thread.
With the vendor link restored, v60's mode 2 rejection at `0x33ab0`
and version 2 fallback disappeared. At 50 seconds the complete EGL
and fatal buffers reported two attributes, one mode and zero direct
bad-attribute, variant-result, null-return or fatal hits. A successful
context return and first scanout remain unverified.

Stock init started logd, servicemanager, the allocator, Composer,
SurfaceFlinger and bootanim. The excerpt shows no `storageproxyd`
start and the separate init-exec trace was incomplete. Servicemanager
reported ready on `/dev/binder` before Composer started. Composer's
PID repeatedly logged Binder calls to handle zero with code
`1599098439` (`_PNG`) and `cannot find target node` from 38.436 to
119.464 seconds. All five descriptor checks failed. The next step
is to identify which Binder device receives these pings before
changing service configuration.

The timer requested a warm return at 120.005 seconds with
`outer_binds_verified=1`. After USB reconnection, Fastboot reported
B. The operator selected A and verified it before booting Android.
Stock A completed boot with matching D1 fingerprint and VBMeta digest,
SELinux and verity enforcing. Another trial requires fresh approval
and a new verified backup.

###### Offline D1 Binder investigation after v61

The latest retained boot has 75 failed handle-zero Composer pings
with code `0x5f504e47` and error `-22`. System servicemanager was
ready on `/dev/binder`. The fixture exposes separate binderfs devices
for binder, hwbinder and vndbinder. Restricted init starts no vendor
service manager and the payload lacks `/vendor/bin/vndservicemanager`.
The collector's denied stat does not tell us whether Composer can
open `/dev/vndbinder`.

The exact D1 payload's vendor linker namespace resolves native
`libbinder.so` locally and imports `libbinder_ndk.so` from the system
side. System libbinder defaults to `/dev/binder`. Vendor libbinder
defaults to `/dev/vndbinder` and falls back to `/dev/binder` if
the driver readability check fails. When the driver is readable,
a missing vendor manager executable only triggers a warning.

Composer constructs the name `libdisplaycolor.so` and calls the loader
at `0x9eb80`, which calls dlopen at `0x155958`. This plugin is the
only other vendor binary in the payload referencing the native
`android::defaultServiceManager` symbol besides libbinder itself.
It calls that function at `0x4ac28` before using the name
`displaycolor`, listed in vendor vndservice_contexts. Vendor libbinder
requests the context object at `0x51ad0` and can sleep one second
at `0x51cac` before retrying. Its handle-zero ping at `0x82cec`
matches the logged code. The HIDL path uses `0x0f504e47`, but system
libbinder can send the same ping as vendor libbinder.

An unserved vendor Binder context during display color setup is the
leading hypothesis. The log cannot establish plugin execution or the
selected driver. For a passive follow-up, arm before Composer starts
and correlate by process, thread and time. These D1 ELF file offsets
match virtual addresses in the executable LOAD segments.

- Check the display color call at `0x4ac28` and return at `0x4ac2c`.
- In vendor libbinder capture the driver path in x0 at `0x6effc`
  and the signed open result in w0 at `0x6f000`.
- Filter IPCThreadState::transact at vendor `0x82f40` and system
  `0x90b80` for w1 zero and w2 equal to `0x5f504e47`. Match the
  emitting library to the kernel failures and check trace loss.

Keep the nodes distinct and leave service startup unchanged until
the driver is identified. No device operation was part of this check.

###### Offline v62 Composer Binder fixture

On 2026-12-17 v62 reused the verified v61 payload and changed only
the pre-init trace script and static arm64 collector in the inventory.
Service configuration, Binder nodes, enforcing checks, NV guard and
120-second warm return are unchanged. No device operation was run.

Before stock init, verify all three inner D1 library hashes and arm
a separate non-overwriting monotonic trace. Record the driver argument
and signed open result at vendor offsets `0x6effc/0x6f000` and system
offsets `0x7a280/0x7a284`. Filter transactions to handle zero and
`_PNG` at `0x82f44` and `0x90b84`, four bytes into each function
after PACIASP. Bracket the display color manager call with the two
sites above. At the 50-second export, retain at most 96 sanitized
events with TID and original time. Check the Binder completion summary
separately from the exec trace.

Match the Composer main TID from this boot to a driver open, a
nonnegative descriptor result and a ping in the same library. Compare
its time to the kernel failure on that TID. A vendor ping can still
use `/dev/binder`. A color call without a return only bounds the wait
through export. Treat missing, ambiguous, malformed or lost evidence
as inconclusive. Do not infer the driver from library identity alone.

Offline checks reproduced the previous collector byte for byte,
verified all eight instructions and replayed both driver paths,
vendor fallback, failed opens, malformed records and trace loss.
BusyBox emitted the expected definitions and filters against a mock
tracefs. Live probe acceptance remains untested. The signed init_boot
passed AVB verification and ramdisk readback. The other four images
match v61 byte for byte. A trial requires separate approval and a
fresh independently verified nine-partition backup.

###### Attended v62 backup rescue stopped before the Binder trial

On 2026-12-17 the rescue passed staging and full 64 MiB vendor_boot_b
readback. The latest retained rescue log showed a UFS power control
command `0x2` completion timeout in mode `0x44` at 2.081 seconds.
Link startup and asynchronous scan failed with `-110`. At 21.591
seconds init reported incomplete inventory before USB reader setup.
Neither host discovery window found a verified reader. No fresh
backup was made and v62 was neither staged nor booted. The retained
rescue excerpt shows no Android service starts or storageproxyd.

The rescue requested its timed restart at 180.859 seconds. Fastboot
reported B. The operator selected and confirmed A before starting
stock Android. Boot completed with matching D1 fingerprint and VBMeta
digest, SELinux and verity enforcing. The Binder question remains
open. A retry requires new approval and a fresh verified NV backup.

###### Attended v62 retry stopped at UFS lane setup

On 2026-12-17 the rescue and independent Mac verification passed for
all nine read-only, unmounted NV partitions (3,392,151,552 bytes).
Both staging checks matched the full 64 MiB vendor_boot_b readback.
Android stayed off between rescue and the one v62 boot.

The retained UIC trace had four of four records with zero loss,
omissions or malformed entries. D1 dispatched `DME_SET 0x1560=2` at
2.650614 s, sent it at 2.650623 s and returned `-110` at 3.164027 s.
The timeout dump showed `IS=0x400`, `IE=0x470` and command registers
`2 / 0x15600000 / 0 / 0`. At 3.579474 s the IRQ probe saw
`status=0x400 enable=0x470 cmd=0 arg1=0`, 415 ms after the timeout
result. The driver logged an unhandled interrupt and the next dump
showed IS clear. Zero command fields alone do not prove a null
pointer. The samples do not establish when the bit first asserted
or why the handler ran late. Compare IRQ delivery and completion
handling with the successful lane traces offline.

Inventory stopped incomplete at 22.717 s. No verified USB endpoint
appeared and no Composer payload transferred. The retained excerpt
shows no Android service starts, storageproxyd or Binder samples.
The timer requested warm return at 120.007 s with outer binds
unverified. After USB reconnection Fastboot reported B. The operator
selected and verified A. Android completed boot with matching D1
fingerprint and VBMeta digest, SELinux and verity enforcing.
Another trial requires separate approval and a fresh verified backup.

###### Offline D1 lane completion comparison after v62

On 2026-12-17 a comparison of retained records found seven successful
first lane commands and two timed-out first lane commands with UIC
probes. Count each dispatch timestamp once across overlapping DropBox
and pstore copies. Require zero lost, omitted or malformed rows and
seven probes with zero misses. These are command outcomes, not boot
success rates. Six second lane commands also succeeded, with a different
interrupt enable mask (`0x171ef5`). Keep them out of the first-lane
comparison.

All first commands below set `0x1560=2`. Times are differences between
trace events in microseconds. The IRQ column measures the probe after
IS and IE reads. It cannot measure hardware assertion time.

| First lane sample | Send to IRQ probe | Dispatch to wait result | IRQ after timeout result |
| --- | ---: | ---: | ---: |
| First inventory success | 152 | 685 | — |
| Second inventory success | 13 | 37 | — |
| v23 | 14 | 39 | — |
| v59 | 38 | 64 | — |
| Other three successful first commands | 10–292 | 35–878 | — |
| Earlier timeout at trace dispatch 2.698683 s | 875605 | 501344 | 374269 |
| v62 retry | 928851 | 513413 | 415447 |

Every successful first command recorded `IS=0x400 IE=0x470` with
the lane command active, a reply with ARG2 and ARG3 zero and a zero
wait result. Both failures had the same IS and IE at the late probe,
zero command fields and no lane reply. Across six distinct retained
lane timeout timestamps, including four without these probe sequences,
the timeout dump already showed `IS=0x400 IE=0x470` and command words
`2 / 0x15600000 / 0 / 0`. All six later logged an unhandled
`0x400` on CPU 0. A separate rescue power-mode timeout also showed
pending enabled status (`0x410 & 0x70`) before a late CPU 0 warning.
That command used a different completion path.

The exact D1 boot kernel explains the missing reply. On the observed
timeout path `ufshcd_wait_for_uic_cmd` logs the timeout, sees the
command still active and selects `-110`. It clears the HBA active
command pointer at offset `+0x50` under the lock before the existing
result probe at `+0x68`. In `ufshcd_intr`, the existing `+0xe0` probe
precedes the status acknowledgement at `+0xf0`. Only afterwards does
the handler lock and load the active pointer at `+0x110`. A null
pointer skips the ARG2/ARG3 reply and wakeup. Thus the late warning
is consistent with timeout cleanup. The probe's nested reads alone
cannot distinguish a null pointer from a failed fetch.

The controller had completion pending by the dump. A zero status in
the later warning is the handler's reread after acknowledgement.
Neither the dump nor the previous interrupt timestamp proves that
this command completed before the wait expired. The filtered probe
also misses unrelated commands and does not mark handler entry.
Do not subtract printk timestamps from trace timestamps.

For the next passive diagnostic, retain the lane probes and bracket
the first IS read, acknowledgement, locked pointer test and waiter
cleanup on one clock. Correlate CPU and IRQ entry/exit with the
existing status values, including earlier commands in a bounded
window. Record only pointer presence. This can separate late handler
entry from delay inside the handler without new MMIO, interrupt mask
changes or longer waits. No device operation was part of this review.

###### Offline v63 D1 UFS IRQ timing fixture

On 2026-12-17 v63 reused the verified v62 boot chain. Add
`--ram-composer-uic-irq-timing` to the Composer UIC, exec-trace and
late-USB options. This puts `irq-timing-v1` and a newline in the UIC
marker. An empty marker keeps the original seven probes. The timing
mode retains the independent 120-second return, including its fallback.
It exports the trace before the final partition scan. If the scan
succeeds it runs the unchanged NV guard and stops before the USB
receiver. Do not start a Composer sender for this fixture. A failed
scan cannot establish an NV guard pass.

The additional fourteen probes sample registers and command RAM on
the same monotonic clock. No extra MMIO, interrupt enable writes or
wait extensions are needed. Match events by CPU, handler boundaries,
status, command and time. One handler can loop over several statuses.

| D1 site | What it bounds |
| --- | --- |
| `ufshcd_intr+0x4`, `+0x3c`, `+0x44` | Handler entry after PACIASP and either side of the first IS read |
| `+0xe0`, `+0xec`, `+0xf8` | IS and IE, acknowledgement call and its nonzero enabled-status path |
| `+0x104`, `+0x110` | Before and after acquiring the host lock |
| `+0x118`, `+0x1c8` | Active command present or absent after the locked load. The absent probe requires enabled bit 10 to exclude the other path into this block. |
| `+0x184`, `+0xac8` | Reply and handler return value |
| `ufshcd_wait_for_uic_cmd+0x80`, `+0x40`, `+0x50`, `+0x54`, `+0x68` | Timeout branch before logging, waiter lock acquisition start, either side of active-pointer clear and signed result |

Require `complete=1`, `profile probes=21 missed=0` and the relevant
ordered events. The export keeps up to 16 preceding and 16 following
rows per lane wait and follows a timeout through a late absent-command
exit. More than 128 selected rows, dropped records, unparsed input or
an unfinished wait invalidate the timing summary. A complete buffer
alone does not prove a unique match.

If the matching handler enters after waiter cleanup, the delay precedes
that entry. If it entered earlier, check for a gap across the IS read,
acknowledgement or lock before attributing the delay. A late entry
cannot distinguish late hardware assertion from delayed CPU delivery.
Treat missing or overlapping evidence as inconclusive. Probe overhead
can change the race.

Only init, the UIC marker and its trace helper changed in the inventory.
The four other images matched v62. Offline checks covered the D1 probe
sites, BusyBox replay of both timing patterns and success, loss and
profile rejection, mock registration and cleanup, CPIO and ramdisk
readback, AVB verification and image checksums. No live probes were
armed. An attended run needs separate approval and a fresh verified
nine-partition backup.

###### Attended v63 D1 UFS IRQ timing trial

On 2026-12-17 the rescue and independent Mac verification passed for
all nine read-only, unmounted NV partitions (3,392,151,552 bytes).
The reader recovered a serial framing error and all hashes matched.
Both stages passed full 64 MiB vendor_boot_b readback. Android stayed
off between the verified rescue and the single v63 slot B boot.

The latest retained SYSTEM_LAST_KMSG shows UIC arming at 2.097087 s
before factory ufs.ko loaded at 2.464567 s. The trace parsed 622/622
entries, selected 98, lost none and reported no malformed rows.
All 21 probes reported zero misses. CPU 6 issued both lane commands.
IRQ 365 on CPU 0 saw IS bit 10 set on the first read in both cases.
Both locked pointer tests took the present path. Both replies had zero
ARG2 and ARG3, followed by handled exits, waiter cleanup and result 0.

| Lane DME_SET | IE | Send to entry | Entry to reply | Lock interval | Entry to exit | Dispatch to result |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| First | `0x470` | 1,707 µs | 18 µs | 2 µs | 25 µs | 1,748 µs |
| Second | `0x171ef5` | 5 µs | 22 µs | 1 µs | 28 µs | 49 µs |

The first command spent most of its time before handler entry.
Neither command expired. This successful comparison cannot locate
the v62 timeout or separate device completion from CPU delivery.
The intervals include probe overhead.

At 5.429772 s the capture and NV guard passed for five parents and
nine targets. Capture-only init stopped before the Composer receiver.
The retained excerpt shows no Android service starts or storageproxyd.
The timer requested warm return at 120.006048 s. After USB reconnection
Fastboot reported B. The operator selected and confirmed A. Stock Android
completed boot with matching D1 fingerprint and VBMeta digest, SELinux
and verity enforcing. Another trial requires separate approval and a
fresh verified backup.

###### Offline D1 CPU 0 interrupt delivery comparison

On 2026-12-17 the saved v62 and v63 boot, vendor_kernel_boot and
DTBO images compared byte for byte equal. Applying overlay 19 to
each of the two supplied base trees gives the same UFS route.

* D1 `ufs.ko` calls `ufshcd_pltfrm_init` at module offset `0xe61c`.
  In the uncompressed kernel, `0xecf034` calls `platform_get_irq`
  with index zero. The result passes through `0xecf6dc` to the
  init call and into `devm_request_threaded_irq` at `0xeb9a64`.
  The primary function is `ufshcd_intr` (`0xebb52c`), with a null
  thread function and action name `ufshcd`. The later multi-queue
  interrupt setup is separate.
* The first `3c2d0000.ufs` interrupt specifier selects level SGIA
  `0x3c272040` input 26. The parent is level-high GICv3 SPI 378
  (INTID 410). HSIO pinctrl also references this SGIA on input 31.
  A parent entry alone cannot identify a UFS completion.
* In D1 `irq-gia-lib.ko`, `gia_irq_handler_chained` calls
  `gia_process_each_status_reg` at `0x3c38`. The latter passes
  the domain and selected input to `generic_handle_domain_irq`
  at `0x67ac`. Linux IRQ 365 is the v63 leaf number observed
  at UFS entry. Resolve it again on each boot.

All eight retained v63 UFS entries ran on CPU 0 with IRQ 365.
These selected windows do not cover the whole boot or establish
the affinity mask. The previous command's handler exited 18 µs
before the first lane send. The lane handler entered 1,707 µs
after send and reached the older post-IS/IE probe 6 µs later.
That gives 1,713 µs to the same probe that took 875,605 and
928,851 µs in the two instrumented failures.

For each distinct failed lane timestamp, subtract the printk time
of the pending IS/IE dump row from the CPU 0 unhandled warning
time within that same log. All six rows show `0x400 / 0x470`.

| Lane error (s) | Pending row (s) | CPU 0 warning (s) | Gap (µs) |
| ---: | ---: | ---: | ---: |
| 3.136753 | 3.137091 | 3.547185 | 410094 |
| 3.168847 (v62 retry) | 3.169186 | 3.584285 | 415099 |
| 3.200748 | 3.201074 | 3.308783 | 107709 |
| 3.200770 | 3.201103 | 3.542542 | 341439 |
| 3.200787 | 3.201105 | 3.456859 | 255754 |
| 3.204799 | 3.205144 | 3.579061 | 373917 |

The warning follows acknowledgement. These gaps include any
remaining handler work. No failure recorded the Linux IRQ number,
parent entry or UFS entry time. CPU 0 could have entered earlier.
The saved evidence cannot place hardware assertion relative to the
deadline or establish a CPU stall, masking or idle wake delay.

For a passive follow-up, first verify tracefs formats and availability
before UFS probe. The stock module contains `gia_domain_map` and
`gia_irq_handler_entry` / `gia_irq_handler_exit` events. Match the
controller and input to the same-boot leaf, then correlate parent
entry, input 26 dispatch, the `ufshcd` action and v63 probes on one
trace clock. Keep bounded CPU 0 idle and other IRQ samples as a
liveness check. An early parent with late input dispatch warrants
checking SGIA handling. A late parent still leaves source timing
and upstream delivery unresolved. Avoid synthetic trigger events,
affinity changes and additional register reads.

###### Offline v64 D1 UFS interrupt delivery fixture

On 2026-12-17 v64 added `--ram-composer-uic-delivery` to the v63
IRQ timing options. Its marker is `irq-timing-v2` with a newline.
The private image differs from v63 only in init, the marker and
the UIC helper inside init_boot. Keep the v63 NV guard, capture-only
stop and independent 120-second return. No Composer sender is needed.

Before factory UFS load, enable six filtered stock events in the
same non-overwriting 512 KiB per CPU monotonic instance as the 21
probes. Failure to arm stops inventory. No IRQ routing, affinity,
mask, timeout or MMIO changes are involved.

| Evidence | Check |
| --- | --- |
| GIA domain map or unmask | Resolve input 26 on the controller at `0x3c272040`. Never assume IRQ 365. |
| GIA handler entry and exit | Match parent INTID 410 and the same parent virtual IRQ on one CPU. Other inputs share this parent. |
| IRQ action entry | Match `ufshcd` to the mapped leaf and the UFS entry argument inside the parent. Inspect IS, command and reply before assigning a completion. |
| CPU 0 activity | Summarize idle transitions and other action entries from dispatch to result or late absent-command exit. Counts after expiry start at the waiter timeout probe. The widest gap between other action entries includes the window edges. |

Require paired and closed counts to agree, at least one pair in
each lane window, `complete=1`, zero missed probes and the NV guard
pass separately. At most four windows and 192 selected event rows
are accepted. CPU 0 activity is summarized outside that row budget.
A quiet interval cannot prove interrupts were disabled. An early
parent with a late UFS action can include sibling handling. Late
parent entry alone cannot time the controller signal.

Offline checks passed AVB verification, all five image checksums,
archive comparison and arm64 BusyBox replay. Adding synthetic routing
events to the saved v63 windows yielded 123/123 parsed rows and two
lane windows. Negative cases included a missing event format, missing
parent boundaries, wrong CPU, wrong IRQ and an incomplete late exit.
Live event availability, filter acceptance and timing remain untested.
A hardware trial requires separate approval and a fresh verified NV
backup. Return to stock A after the single boot.

###### Attended v64 D1 UFS delivery trial

On 2026-12-17 the rescue reader recovered framing twice in the
same session. All nine unmounted read-only NV targets passed
phone-side and independent Mac verification. Both staging checks
matched the full vendor_boot readback. One v64 slot B boot ran
`6.12.81-android16-6-gf5369e7496cb-ab16467452-4k`.

In the latest retained SYSTEM_LAST_KMSG the delivery events armed
at 2.144861 s and the UIC trace at 2.151606 s, before factory
ufs.ko loaded at 2.541741 s. The exporter parsed 10523/10523
events, selected 104 and reported zero lost or malformed rows.
All 21 probes reported zero misses. Both chains paired and closed.
CPU 6 sent both commands. CPU 0 handled parent INTID 410 (virtual
IRQ 69), the mapped input 26 action and UFS IRQ 365.

| Lane | Send to parent | Parent to action | Action to UFS entry | UFS entry to exit | Dispatch to result |
| --- | ---: | ---: | ---: | ---: | ---: |
| First | 130 µs | 3 µs | 2 µs | 26 µs | 175 µs |
| Second | 259 µs | 5 µs | 1 µs | 28 µs | 306 µs |

Both first IS reads showed `0x400`. Both locked tests found the
command present. Both replies had zero ARG2 and ARG3 and both
waiters returned zero. CPU 0 recorded four and six idle transitions
respectively and no other action entries in those short windows.
The measured interval was mostly before parent entry. Neither lane
timed out, so the earlier failures remain unexplained.

Capture and the NV guard passed at 6.418054 s for five parents
and nine targets. The retained excerpt shows no Composer receiver,
Android service starts or storageproxyd. After the 120.006013 s
warm return request, shutdown logged a separate `0xd085=1` timeout
at 120.545831 s, a CPU 0 unhandled `0x400` at 120.546713 s and an
`hsios_gpio_ref_clk` timeout at 120.558743 s. The trace had closed
before shutdown. These messages cannot establish the shutdown IRQ
route or its latency.

Linux restarted at 120.565755 s. Fastboot reported B. After
selecting and verifying A, stock Android completed boot with matching
D1 fingerprint, VBMeta digest, SELinux and verity enforcing. Another
trial requires separate approval and a fresh verified backup.

###### Offline D1 shutdown and lane timeout comparison

On 2026-12-17 the saved D1 logs and binaries showed a shared
completion path. They do not establish a shared initiating fault.
The v64 boot itself completed both lane commands before the later
shutdown failure.

In stock `ufs.ko`, `ufs_google_link_startup_notify` calls
`ufshcd_dme_set_attr` at text offset `0xa5a4` for `0x1560=2`.
Failure branches to the lane error at `0xa690` before the power
mode change. The shutdown sequence fits `ufs_google_suspend`.
Its pre-change path sets `0x8118=0` at `0xac68` and only on
success calls the same helper for `0xd085=1` at `0xac84`.
The latter return code goes unused. The driver clears bit 16
at host offset `0xc0` and returns zero via `0xae4c`. The power
change callback also issues `0xd085=1` at `0xa7b8`, so the
attribute alone cannot identify the caller.

Both are local DME_SET commands with no peer retries. In the
uncompressed D1 kernel the helper calls the common sender at
`0xeb4a28`. The send and wait calls at `0xeb38cc` and `0xeb38dc`
use the same active-command slot. The image default is 500 ms.
After expiry the waiter logs the timeout, rechecks command activity
and clears the slot under lock at `0xeb39f4`. A later bit 10
completion can find no waiter and produce the CPU 0 warning.
The warning timestamps do not measure interrupt entry.

Count each error timestamp once across overlapping retained logs.
Pair the completion timeout with the subsequent unhandled interrupt
in the same record. All 29 warnings ran on CPU 0 with original
and enabled status `0x400`. Times below use printk timestamps.

| Phase | Distinct errors | Timeout message to warning | First retained register dump |
| --- | ---: | ---: | --- |
| First lane, `0x1560=2` | 6 | 108,065–415,470 µs | Before warning, IS/IE `0x400/0x470`, command and selector retained |
| Shutdown, `0xd085=1` | 23 | 72–1,667 µs | After warning, IS/IE `0/0x171ef5`, command words zero |

These dumps sample different stages. The shutdown dump cannot
date completion or show whether IS was pending at expiry. In v64
the warning followed the timeout by 882 µs. The startup trace
had closed, so neither the shutdown IRQ number nor the parent
entry time was observed.

All 23 shutdown attribute errors preceded an `hsios_gpio_ref_clk`
timeout by 6,501–12,927 µs and a restart by 13,083–21,456 µs.
Another 42 distinct clock warnings preceded restart without a
recorded `0xd085` error in the preceding second. No lane failure
had that clock warning within one second. These are retained
observations, not failure rates.

D1 maps `gpio_ref_clk` to HSIO LPCM 8 clock 0. The device-off
path conditionally disables and unprepares this clock at
`0xdef8` and `0xdf00`. In `clk-cpm.ko` the exact timeout string
comes from `goog_cpm_clk_send_mba_mail` after transport success
and a reply status of -13, translated to -110 at `0x240`.
The log does not identify the clock operation. Its later timestamp
and occurrence without a UIC timeout do not support blaming that
warning for the earlier lane failures.

Keep the two populations separate. The most useful comparison
would be a failing first lane with v64 parent, action, handler,
waiter and CPU 0 timestamps. Reproducing a shutdown warning alone
cannot distinguish controller delay from interrupt delivery.

###### Attended v64 D1 delivery retry

On 2026-12-17 the rescue recovered serial framing once. All nine
read-only, unmounted targets passed phone-side and independent Mac
verification. Both staging checks matched full vendor_boot readback.
One unchanged v64 slot B boot ran
`6.12.81-android16-6-gf5369e7496cb-ab16467452-4k`.

The new SYSTEM_LAST_KMSG shows HSIO tracing armed at 2.098147 s
and UIC tracing at 2.112002 s before factory ufs.ko at 2.478725 s.
All 10102 events parsed, with 104 selected, zero lost or malformed
and zero misses on 21 probes. CPU 6 issued both commands. CPU 0
handled both complete chains from parent INTID 410 (virtual IRQ 69)
through input 26 and UFS IRQ 365.

| Lane | Send to parent | Parent to UFS entry | UFS entry to exit | Dispatch to result |
| --- | ---: | ---: | ---: | ---: |
| First | 133 µs | 3 µs | 28 µs | 176 µs |
| Second | 131 µs | 4 µs | 30 µs | 179 µs |

Each first IS was `0x400`. Both locked tests found the command,
both replies had zero ARG2 and ARG3 and both waiters returned zero.
Each window had four CPU 0 idle transitions and no other action
entries. The early lane failure remains uncaptured with v64.

Capture and the NV guard passed for five parents and nine targets
at 6.338125 s. The retained excerpt shows no Android service starts
or storageproxyd. After the 120.005760 s return request the completion
timeout at 120.544847 s identified with `0xd085=1` was followed by
the CPU 0 unhandled `0x400` warning 900 µs later (first v64 boot,
882 µs). The dump again showed IS/IE `0/0x171ef5` and zero command
words. The clock timeout at 120.557421 s preceded restart at
120.562628 s. The warning interval is not a measurement of shutdown
IRQ delivery because tracing had stopped.

Fastboot returned on B. After selection and verification of A,
stock Android completed boot with matching D1 fingerprint and
VBMeta digest, SELinux and verity enforcing. Another boot requires
separate approval and a fresh verified backup.

###### Offline D1 shutdown trace retention investigation

On 2026-12-17 the saved v64 kernel, its embedded configuration,
factory modules and two retained logs identified a candidate for
capturing `0xd085=1` during a normal return. Live scheduling and
console retention during device shutdown remain unverified.

**Where v64 stops.** After the initial scan loop,
`stock_ufs_power_trace_close` stops tracing, exports the static trace,
removes the probes and instance and unmounts tracefs. The final scan
and NV guard follow. PID 1 then sleeps in `end_inventory`. The
independent Composer timer writes its marker and calls
`reboot(RB_AUTOBOOT)` at 120 seconds. It cannot export a trace after
a successful restart syscall. Extending the pre-reboot wait cannot
capture a command issued inside that syscall.

**Ordering in the D1 image.** Offsets below refer to the uncompressed
`6.12.81-android16-6-gf5369e7496cb-ab16467452-4k` Image unless
marked as module offsets.

* `kernel_restart` disables new usermode helpers and calls
  `device_shutdown` at `0x4ff964`, before migration to the reboot CPU,
  `syscore_shutdown` and the restart message. `machine_restart` calls
  `smp_send_stop` later. An already running reader is a candidate.
  No direct call to `tracing_off` was found in the restart sequence.
  Neither fact guarantees that a reader will run in time.
* `ufshcd_wl_shutdown` calls `__ufshcd_wl_suspend` with operation 2
  at `0xec2f84`. Its pre-change callback at `0xec34f4` uses variant
  slot `+0x80`. In `ufs.ko`, the relocation at `0xe028` in
  `ufs_hba_google_vops` selects `ufs_google_suspend`. The conditional
  host suspend at `0xec2fa0` and its `disable_irq` at `0xeb81ac`
  come later. That disable cannot by itself explain an earlier
  pre-change command timing out.
* D1 has trace events and kprobes. The 4 MiB ramoops node assigns
  2 MiB each to console and pmsg, with no ftrace area. The ordinary
  trace buffer is volatile. The `tracepoint_printk` sysctl at
  `0x5d63b4` resets the switch to zero if the formatter is absent.
  Its allocation at `0x219eab8` depends on the early boot flag.
  Avoid global event printing and changes to boot arguments or
  reserved memory.

**Time available.** These intervals use printk timestamps from the
same retained record. They measure log spacing, not IRQ latency.

| v64 boot | Timer marker to timeout | Timeout to CPU 0 warning | Warning to restart message |
| --- | ---: | ---: | ---: |
| First | 539,818 µs | 882 µs | 19,042 µs |
| Retry | 539,087 µs | 900 µs | 16,881 µs |

In the earlier 23 shutdown samples the last interval ranged from
12,295 to 20,484 µs. A final shell dump after the warning could
miss the entire window.

**Proposed passive follow-up, not implemented or booted.**

1. Keep v64 startup capture and cleanup, the unchanged independent
   deadline and fallback, and the capture-only stop before Composer.
   Only after successful capture, final scan and NV guard, prepare a
   second isolated tracefs instance with its own event group. The
   original startup helper rejects an already loaded UFS module.
   Use a separate late-arm path that checks the loaded D1 modules,
   exact kernel, event formats and same-boot input 26 mapping.
2. Start a bounded RAM-resident reader before shutdown. Pre-open
   nonblocking `trace_pipe` and `/dev/kmsg`, preallocate storage and
   verify a trace marker round trip. Use one monotonic trace clock,
   low wakeup threshold and a short late window, for example from
   boot time 118 s. Keep the 120 s timer independent of the reader.
   Do not change IRQ masks, affinity, clocks, UIC waits or MMIO.
3. Distinguish the two module call sites by sampling existing
   registers before and after the calls at `0xac84` (suspend) and
   `0xa7b8` (power change). Include the preceding `0x8118`, send,
   expiry, pointer clear, result, HSIO parent, mapped UFS action,
   first IS/IE, acknowledgement, locked pointer test and exit.
   Keep the post-clear handler even when command fields are zero.
   Do not reuse the lane-only filters or wait for a lane dispatch.
4. Stream compact, numbered numeric records immediately. D1
   `devkmsg_write` checks a 1024-byte limit and can rate limit.
   Budget a few small writes, omit names and pointers, and preserve
   original trace times separately from printk times. Avoid logging
   every CPU 0 interrupt. Require a live marker, ordered command and
   IRQ records, loss checks and a terminal record covering the late
   handler. A partial tail or missing IRQ is inconclusive. Never
   delay or cancel the return to finish tracing.

A first retention test should verify that records from inside
`ufshcd_wl_shutdown` survive in the new SYSTEM_LAST_KMSG even if the
timeout does not recur. Require fresh approval and a verified NV
backup before any trial. No device action was taken for this review.

###### Offline v65 D1 UFS shutdown collector

On 2026-12-17 v65 added a second trace window to the checked v64
delivery fixture. Build the static reader in the private output
directory with the following command from the bring-up directory.

```sh
zig cc -target aarch64-linux-musl -static -Os -s -Wall -Wextra -Werror \
    stock-ufs-shutdown.c -o "$OUT/ufs-shutdown"
```

Add `--ram-composer-uic-shutdown "$OUT/ufs-shutdown"` to the v64
delivery options. The marker is `irq-timing-v3` followed by a newline.
The private build used the verified v64 archive, replacing PID 1,
the marker and the UIC helper and adding the reader and shutdown
script. The other four images, NV guard, timer and 120-second
selection markers are unchanged. PID 1 still stops before Composer
or USB payload reception. The reader has no control over the return.

Require successful startup capture and cleanup, the final scan,
the NV guard and a validated input 26 mapping from this boot. The
background watcher checks the D1 kernel and live UFS module. Around
117–118 s it creates a fresh mono trace instance with 512 KiB per
CPU, a zero wakeup threshold and the separate `grizzly_end` group.
The 25 probes use existing register values and RAM. There are no
additional controller reads, IRQ changes or UIC commands.

* `wl_begin` and `wl_end` at `ufshcd_wl_shutdown+0xa0/+0xc8`
  bracket the suspend calls. Pair `suspend_call` and `suspend_ret`
  around the call at module offset `0xac84`. The alternative call at
  `0xa7b8` has a shared join at `0xa7c0`. Require `power_call` before
  attributing `power_join` to that command.
* Follow local SET for `0x8118` through its result, then `0xd085=1`
  through dispatch, send, any expiry, pointer clear and result.
  For each completion match parent 410 entry and exit on the same
  CPU and virtual IRQ, the mapped UFS action and handler entry,
  first status, IS/IE, ack, lock, presence test and handler exit.
  Preserve bit 10 with an absent pointer even after timeout.
* In the new retained kernel log require consecutive `UFS65` records
  from sequence 1 with a live marker through `end`. Each header gives
  sequence, state and cumulative row count. Count pipe delimiters
  and use each row's mono seconds and CPU for comparisons. The
  reader caps output at nine writes under 960 bytes each. A trace
  loss indication, malformed row, failed profile check, missing
  terminal record or broken event chain is inconclusive. The end
  record only indicates transport completion after the closing
  probe and a 2 ms drain interval. Check the IRQ chain separately.
  The reader stops at 123 s if the kernel is still running.

Static ARM64 compilation, BusyBox mock arming and cleanup,
`test-stock-ufs-uic-timing.sh`, `python3 test-stock-ufs-shutdown.py`,
ARM64 success and timeout replays, archive comparison, signed
ramdisk readback, AVB verification and all five checksums passed.
These tests do not establish live probe acceptance, reader scheduling
or console retention. Require separate approval and a fresh verified
nine-partition backup before a single slot B trial and return to A.

###### Attended v65 shutdown collector trial

On 2026-12-17 the rescue recovered one framing error. All nine
unmounted, read-only images passed phone and independent host digest
checks. After returning to Fastboot and selecting A, the checked v65
bundle passed staging and vendor boot readback. One B boot parsed
9,654/9,654 startup records with zero misses across 21 startup probes.
Both lane commands succeeded. All five NV parents and nine targets
reported read-only and the guard passed.

The marker arrived at 117.360141 s and the independent timer requested
return at 120.006367 s (printk times). Five consecutive collector
messages retained 58 rows through `wl_end`. After `0x8118=0` succeeded,
CPU 6 entered the suspend call site for `0xd085=1`. The table uses
mono trace time relative to its send at 120.014076 s.

| Offset (µs) | Observed event |
| ---: | --- |
| 33 | CPU 0 entered HSIO parent IRQ 69 |
| 37 | Action 365 and UFS handler entered on CPU 0 |
| 41–48 | First IS 0x400, IE 0x171ef5, ack, lock and command present |
| 53 | Matching 0xd085 reply with ARG2 zero |
| 60–63 | Handled exit and parent exit |
| 65–71 | Pointer cleared, waiter returned zero at +67 and suspend call returned zero |

The target timeout did not recur. A later interrupt had IS 0x440,
IE 0x171af5 and pending 0x40. The separate `hsios_gpio_ref_clk`
timeout still occurred, so it can occur without a failed 0xd085.
There is no terminal `end` record. Only 1,384 µs separated the
last batch printk from the restart message, less than the reader's
2 ms quiet interval. This is consistent with a missed drain window.
Shutdown loss checks remain unconfirmed. A follow-up could emit a
profile summary immediately at `wl_end` and mark later rows separately.

The truncated SYSTEM_LAST_KMSG tail showed no service starts, Composer
launches or storageproxyd references. Earlier service coverage is
incomplete. Stock A completed boot with the preflight D1 fingerprint.
Verified boot metadata, verity mode and enforcing state matched the
previous stock A postflight. The [trial report](https://github.com/omamobile/omamobile/pull/1002#issuecomment-7817357816)
was posted and checked. Private images and captures remain local.

###### Offline v66 D1 shutdown confirmation

The v65 window for a final write was short. Its last retained
batch contained `wl_end`, then the restart message followed 1,384 µs
later. v66 checks the pre-opened kprobe profile as soon as it parses
`wl_end`. It writes that row and the `end` confirmation in the same
console message. The independent 120-second return never waits for
the reader. Only the reader changed in the v65 archive. Use the same
static build command, packing options and NV guard as v65.

Require consecutive `UFS66` sequences from `live`, correct cumulative
row counts and one `end` message ending in `wl_end`. This requires
all 25 expected probe names exactly once, zero reported misses and
one hit each on the opening and closing probes. Inspect command,
reply and IRQ ordering separately. The optional 2 ms drain now
follows confirmation. Later IRQ rows use `tail` messages outside
the profile snapshot. Flag any loss, gap or `incomplete` message.
If an expected late IRQ is missing, its fate remains unknown.

Offline ARM64 replay reconstructed the 58 retained v65 rows with a
synthetic clean profile. Message five contained `end 58` and the
closing row. Open-pipe replay confirmed the boundary before EOF
and retained a subsequent absent-command IRQ. Invalid profiles,
loss and truncated input were rejected. BusyBox routing tests,
signed ramdisk readback, AVB verification and five image checksums
passed. The v4 header matched except for ramdisk size. The private
packaging tool deferred its missing legacy GKI import to the unused
legacy signing path. The AVB signing path was unchanged.

Live profile availability and console retention remain unverified.
A device run needs separate approval and a fresh verified NV backup.

###### Attended v66 D1 shutdown confirmation

On 2026-12-17 the rescue recovered one USB framing error. All nine
unmounted, read-only partitions passed phone and independent host
digest checks. Fastboot returned to A before staging. The v66 image
checks and vendor boot readback passed. One B boot parsed 9,958/9,958
startup events with zero missed hits across 21 startup probes. Both
lane commands returned zero. The guard passed with five parents and
nine targets read-only.

The live marker arrived at 117.390222 s. The independent warm return
request appeared at 120.004779 s. Six consecutive collector messages
closed with `UFS66 6 end 58` and `wl_end`, confirming the 25-probe
profile through that row. No tail messages were retained. The final
write preceded the restart message by 1,545 µs (printk times).

After the successful 0x8118 command the suspend path issued 0xd085=1.
Offsets below use the mono trace clock relative to the send on CPU 6
at 120.009356 s.

| Offset (µs) | Observation |
| ---: | --- |
| 530,659 | Wait expired |
| 530,696–530,715 | Command pointer cleared, waiter and suspend call returned -110 |
| 531,729 | CPU 0 entered HSIO parent IRQ 69 |
| 531,742–531,746 | IRQ 365 action and UFS handler entered |
| 531,754–531,769 | IS 0x400, IE 0x171ef5, ack, lock and absent command |
| 532,001–532,009 | Unhandled exit and parent exit |

CPU 0 entered the parent 1,033 µs after pointer clear. Parent entry
to UFS handler took 17 µs versus 4 µs on v65. The wait had already
expired before this parent entry. The trace cannot separate late
controller assertion from delayed delivery to CPU 0 or identify the
command from a cleared slot alone. A later handled IRQ had pending
0x40. The separate hsios_gpio_ref_clk timeout recurred.

The retained SYSTEM_LAST_KMSG tail contained no service starts,
Composer launches or storageproxyd references. Earlier service
coverage is incomplete because the log was truncated. Stock A
completed boot and matched preflight including vbmeta digest, verity
and SELinux state. The [trial report](https://github.com/omamobile/omamobile/pull/1002#issuecomment-7817798521)
was posted and checked. Private captures and backups remain local.

###### Offline D1 shutdown comparison after v66

The difference is upstream of the first observed HSIO parent entry.
The two captures cannot distinguish a controller that finished late
from an interrupt that was pending but reached CPU 0 late. A third
possibility is a delay between the controller and the aggregator.
No change to the UIC deadline or IRQ routing follows from these data.

**Timing.** Replaying the saved console batches yielded 58 rows per
boot. Only v66 has the closing profile confirmation. Use mono row
timestamps throughout, independent of the console write times.
The previous 0x8118 command completed on both boots. Its parent
exited exactly 23 µs before the next send on each boot. Its waiter
returned 15 µs before send on v65 and 13 µs before send on v66.

| Interval in µs | v65 | v66 |
| --- | ---: | ---: |
| 0x8118 send to parent | 365 | 186 |
| 0xd085 send to next parent | 33 | 531,729 |
| Parent to UFS handler | 4 | 17 |
| Parent to first IS sample | 8 | 25 |
| Parent to locked pointer branch | 15 | 40 |
| Pointer clear to parent (signed) | −33 | +1,033 |

On both boots parent IRQ 69 enclosed the mapped action 365 on CPU 0.
The handler observed IS 0x400 and IE 0x171ef5. Those samples establish
the state at service time only. On v65 the reply identifies 0xd085.
On v66 the command pointer was already null. The next bit 10 event
fits a late completion, but its command identity is unavailable.
The later IS 0x440 event had only 0x40 enabled in the pending mask.

**Reconstructed D1 control flow.** This is a manual translation of
the saved ARM64 instructions and ELF relocations. Names for values
and operations below describe their roles. Offsets are relative to
the uncompressed Image or the named module's text section.

```text
ufs_google_suspend, shutdown pre-change branch in ufs.ko
    if (variant_flags & 0x14) != 0x14: return 0
    rc = local_set(0x8118, 0)
    if rc != 0: return rc
    local_set(0xd085, 1)                 # return value ignored
    clear bit 16 in HCI word at +0xc0
    return 0

D1 local command path, simplified
    serialize send and wait with the UIC mutex
    publish the active command, write arguments and issue command
    if wait expires: log timeout and recheck command activity
    under host lock: clear active pointer
    return result

D1 interrupt path, simplified
    on parent entry: dispatch SGIA status intersected with enabled inputs
    on UFS entry: read IS, intersect with IE and acknowledge IS
    for bit 10 under host lock:
        if active pointer exists: copy result and complete waiter
        otherwise: no matching waiter to complete
```

* Operation 2 branches at `0xab98` to `0xac34`, bypassing the
  operation 1 auto-gate calls. The SET calls are at `0xac68` and
  `0xac84`. The latter flows straight to the HCI update and the
  zero return at `0xae4c`. The trace label `suspend_ret` measures
  that second SET's return, **not the callback's return**. The update
  follows the expiry on v66. Its effect on subsequent delivery is
  unknown. The traces do not timestamp that write.
* The send landmark at `0x254554` follows the command write at
  `0x254530`. The wait branches on expiry at `0xeb39dc` and clears
  HBA slot +0x1b0 at `0xeb39f4`. There is no intervening IS sample in
  the waiter. The handler reads IS at `0xebb56c`, IE at `0xebb608`,
  acknowledges at `0xebb61c` and tests that same slot at
  `0xebb63c–0xebb640`. The host dump follows acknowledgement.
* The local mainline-based UFS review tree at `fe3040121` has the
  same core wait and null-pointer behavior. Its Malibu link callback
  sets 0x8118 to **one** and commits 0xd085 at link startup.
  Its variant table has no matching shutdown suspend callback.
  The D1 failure alone does not establish a mainline shutdown bug.

**Pending-state readback.** The stock DT routes UFS input 26 to
`google,level-sgia` at 0x3c272040, SPI 378 (INTID 410). The
`irq-gia-google.ko` match relocation at rodata +0x3e8 selects
`level_sgia_data` at +0x688. Its status offset is zero and the
second status bank flag is clear. In `irq-gia-lib.ko`, the map
installs the chip at data +0x1d28. The +0xc8 callback relocation
points to `gia_irq_get_irqchip_state` at 0x55fc. For pending state
(selector zero) it reads the existing status word at 0x56b0 and
extracts the input bit at 0x56b4–0x56c4. The masked selector uses a
different word. The chained handler reads status at 0x66bc, applies
the software enable mask and dispatches at 0x67ac. Its sample is
already downstream of the delay.

The D1 kernel exports `irq_get_irqchip_state`. No direct call from
the UFS wait path was found. Of 199 saved vendor ramdisk modules,
only the DesignWare I2C core and vs_drm import that symbol. Neither
is part of this inventory load. The local mainline-based SGIA tree
at `2d4a1730a` accepts only the masked selector. Its API cannot
substitute for the stock pending query.

**Next discriminator.** A passive follow-up can retain CPU 0 idle
and other interrupt activity during the wait, plus SGIA mask and
unmask events for input 26. This tests CPU liveness and routing
changes. It cannot date the controller signal. A positive pending
sample before expiry would place the signal at the SGIA by that
time. A negative sample would leave the source and routing unresolved.
Calling the stock query adds an MMIO read. First establish a supported
caller, powered lifetime and safe locking outside the interrupt and
probe contexts. No such call or device operation was made here.

###### Offline D1 pending-query safety and CPU 0 coverage after v66

**Decision.** Leave active SGIA polling out. Although the pending
callback reads bit 26, the complete call can change power and IRQ
state. No safe passive caller during the 0xd085 wait was established.

* The D1 GKI permitted-import table includes `irq_get_irqchip_state`.
  BTF confirms pending selector 0 and chip offsets 0x70, 0x78 and
  0xc8 for bus lock, sync unlock and state query. At Image
  0x3f13d8–0x3f13e8 the getter requests bus locking. The descriptor
  helper invokes the bus hook at 0x18e6f4 before the raw IRQ-save
  lock. The getter calls the state hook at 0x3f1444. Unlock restores
  IRQ state at 0x18e83c before the sync hook at 0x18e86c.
* GIA chip relocations select 0x53a4 and 0x547c for the bus hooks.
  With a PM domain attached (device +592), `gia_get_power` calls
  synchronous `__pm_runtime_resume(dev, 4)` at 0x5c48. A negative
  result reaches a warning at 0x5c84. The void bus lock cannot veto
  the subsequent read. Unlock updates last_busy at 0x54b4 and
  requests an asynchronous autosuspend put at 0x54c0 (flags 0xd).
  The SGIA DT references HSIO-S 0x1a. Its force-on initialization
  gives no lifetime guarantee through shutdown.
* Runtime resume calls `gia_restore_state` at 0x3170 with register
  writes at 0x39c0 and 0x3a10. Suspend and resume can disable and
  enable the parent IRQ (0x3088 and 0x31ac). These are possible
  effects. The v66 trace does not show whether they occurred.
  Avoid queries from probes, timers and IRQ context. A sleepable
  worker still lacks a proven powered interval, can perturb PM
  and can run after the waiter exits. Avoid direct MMIO.

**Passive alternative.** Reuse the startup CPU 0 idle and IRQ
filters in the same monotonic shutdown instance. Keep the mapped
ufshcd action and parent on every CPU. Count other CPU 0 IRQ entries
and idle entries/exits separately before the existing row whitelist.
Keep counts, first/last offsets and the longest gap including both
edges from send to first matching parent or expiry. Separate any
expiry-to-parent activity. Treat missing initial idle state as
unknown and reject loss markers. Preserve the 25-probe profile check
and reserve room for the summary in the same write as `wl_end`.
Activity shows CPU progress. Silence cannot prove masking or date
the controller signal.

A host replay reconstructed both 58-row streams with a synthetic
clean profile. A temporary collector model summarized injected IRQ
and idle events through first parent (v65, 33 us) or expiry (v66,
530659 us). With 0, 3 and 30 events for v65 and 0, 3 and 30000 for
v66, stripping the summary reproduced baseline replay output byte
for byte. The runs used five and six writes respectively within the
nine-write budget and rejected an injected loss marker. This checks
packing only. Live buffer retention, scheduling and restart timing
remain untested. The NV guard, 120-second return and device images
are unchanged.

###### Offline v67 D1 CPU 0 activity during the shutdown wait

Use the v65 build command and packing options with the current
reader and shutdown script. Only these two archive members changed
from v66. The verified startup mapping still selects the UFS leaf
on any CPU. Keep both existing HSIO-S parent tracepoints on all
CPUs. In the same monotonic instance also enable IRQ action entries
on CPU 0 and idle transitions for CPU 0. No direct SGIA query,
new MMIO access, power vote or additional kprobe is involved.
The NV guard and independent 120-second return are unchanged.

Apply the v66 sequence, profile, loss and tail checks to `UFS67`.
The checked `end` message carries one summary on its `wl_end` row.
Only retained rows contribute to the cumulative row count. Never
export other IRQ names, task names or individual CPU activity rows.

* `idle` records the last observed CPU 0 idle state at the 0xd085
  send (-1 unknown, 0 exited, 1 entered). State 4294967295 is exit.
* `wait` spans send to the first matching parent entry, 0xd085
  expiry or wl_end, whichever comes first. If expiry comes first,
  `late` spans expiry to parent entry or wl_end. Both tuples give
  other IRQ entries, idle entries, idle exits, first and last
  activity offsets and longest gap including the two edges. Times
  are microseconds relative to each window's start. For an empty
  window first and last are zero and the gap covers its duration.
* `expiry` and `parent` give absolute monotonic microseconds for
  observed closing edges, zero if absent from these windows.
  Examine any later tail separately. Check parent-to-leaf pairing
  before attributing an entry to UFS. Other IRQ activity shows
  progress on CPU 0. Silence cannot establish IRQ masking or when
  the controller asserted its signal.

ARM64 replay of the reconstructed v65 and v66 streams with a
synthetic clean profile retained all 58 rows each. The v65 parent
arrived 33 us after send. The v66 wait lasted 530659 us followed
by 1070 us to parent entry. Injecting 30000 activity events into
the v66 wait produced 10000 of each type in six total writes.
Host tests checked the expiry split, loss rejection and immediate
confirmation with an open pipe. BusyBox filter tests, AVB verification,
signed ramdisk readback and all five image checksums passed.
These replays do not measure actual CPU 0 activity or prove live
buffer retention. A trial requires separate approval and a fresh
verified NV backup.

###### Attended v67 D1 CPU 0 activity during the shutdown wait

On 2026-12-17 the backup rescue recovered one USB framing error.
All nine fresh read-only, unmounted targets passed phone and
independent host digest checks. Fastboot returned to A before
staging. Image checks and full vendor boot readback passed.
One v67 B boot parsed 10101/10101 startup events with zero loss
and zero misses across 21 probes. Both lane results were zero.
The NV guard passed with five parents and nine targets read-only.

The timer requested the warm return at 120.004835 s. Ramoops
retained kernel start through restart. DropBox truncated earlier
output but matched all five collector messages through
`UFS67 5 end 58` with no tail. The checked closing write preceded
the restart message by 1337 us. Neither capture showed service
starts or storageproxyd. The fixture stopped before Composer.

After 0x8118 succeeded, CPU 6 sent 0xd085=1 at 120.011161 s.
The summary recorded `idle=1`, `wait=0,1,2,217,224,217` and no
expiry. CPU 0 last reported idle before send. One idle entry and
two exits fell between +217 and +224 us with no other IRQ actions.
CPU 0 entered parent 69 at +227 us and UFS IRQ 365 at +230 us.
IS was 0x400, IE was 0x171ef5 and the command was present.
The reply arrived at +245 us and the waiter returned zero at
+259 us. The 217 us gap measures tracepoint silence. It cannot
date controller assertion or explain v66's timeout. The
`hsios_gpio_ref_clk` timeout recurred despite successful UIC
completion, so that message alone cannot identify a failed wait.

Stock A completed boot with the same fingerprint, VBMeta digest,
verity and SELinux state as preflight. The [trial report](https://github.com/omamobile/omamobile/pull/1002#issuecomment-7818763223)
was posted and verified. Captures and backups remain private.

###### Attended unchanged v67 retry

On 2026-12-17 the fresh rescue recovered one USB framing error.
All nine read-only, unmounted targets passed phone and independent
host verification. After returning to Fastboot and selecting A,
the unchanged v67 images passed staging and full vendor boot
readback. The host issued one B boot request. The Mac did not
detect Fastboot in the expected return window. The screen was
black. Power and Volume Down recovered Fastboot. Stock A then
completed boot with matching fingerprint, VBMeta digest, verity
and SELinux state.

No fresh console was available from ramoops or last_kmsg.
DropBox changed its entry timestamps. Comparing all 11
`SYSTEM_LAST_KMSG` bodies against the first v67 capture after
removing the entry header and outer whitespace gave an identical
set, including the five earlier collector messages. The 259 us
result belongs to the first trial only. For repeat boots compare
content against the prior capture before accepting any new sample.
A changed header alone is insufficient.

The retry provides no evidence of fixture guard completion, UIC
outcome, service starts, storageproxyd activity or timer execution.
The point of interruption is unknown. The [trial report](https://github.com/omamobile/omamobile/pull/1002#issuecomment-7819251433)
was posted and verified.

###### Offline D1 console retention after the v67 retry

**Finding.** There is no second shutdown sample. The retry's two
DropBox dumps agree byte for byte. All 11 ordered SYSTEM_LAST_KMSG
bodies match the first trial's set after stripping entry headers,
separators and outer whitespace. The newest excerpt's kernel text
matches the final 65536 bytes of the first v67 ramoops console,
including all five UFS67 messages. The total DropBox entry count
rose from 35 to 36 across all tags, while this tag stayed at 11.

**Clock evidence.** The 11 distinct November dates all moved to
2026-10-27 03:39:18 local time. At retrieval Android reported
02:39:27 UTC on that date. A saved D1 bugreport from the earlier
v25 rescue recovery shows Europe/Paris time, an RTC starting in
2020 and Android explicitly advancing the clock to D1 build time
(2026-10-27 02:39:15 UTC). The retry's common timestamp is three
seconds after that build time in the same zone. This strongly
suggests existing future-dated entries were retimed after a clock
rollback. The earlier bugreport is a control. The retry lacks its
own RTC startup log. Timestamp changes explain the false freshness
signal but do not establish why a new console was absent.

**Ramoops lifetime.** Both direct console-ramoops-0 attempts
returned ENOENT. The unnumbered console, console-ramoops-1,
dmesg-ramoops-0 and /proc/last_kmsg were absent too. Directory
listing was denied separately. D1 reserves 4 MiB at 0x95200000
split equally between console and pmsg, without a dedicated
crash-record bank. Absence of a dmesg file adds little here.

The saved kernel matched the factory boot kernel before and after
LZ4 expansion. In the decompressed Image, ramoops_probe initializes
the console at 0x8da9d4. The helper supplies signature seed zero
and flag 2 (zap old) at 0x8db1f8–0x8db204. At 0x8dc264–0x8dc2d0
the kernel checks the persistent signature and ring bounds.
An empty ring supplies no old data. A signature mismatch or
invalid bounds resets the ring without saving it. A valid nonempty
ring is copied to kernel memory at 0x8dc2b4 before the live indices
are reset. The console read path skips a missing or zero-length
old copy at 0x8db580–0x8db5a0. A normal read does not consume it.
A later kernel initialization can replace the retained console.
This is a one-boot handoff, not a history of boots.

Loss of retained RAM across recovery, another kernel starting,
or an absent, invalid or removed old record could all leave no
console to import. Earlier v25 button recovery also lacked a new
record, while v27 retained a console despite button recovery.
The buttons alone do not identify the cause. No retry-specific
reset record establishes a reset type, intermediate boot, pstore
probe result or Android import decision. Neither the UIC wait nor
the user's timing can be blamed from this evidence.

**Capture rule.** Save a private preflight DropBox baseline.
On return preserve the direct console first and compare every
candidate body and collector stream with that baseline before
checking its event chain. Reject reused streams even if metadata
changed. The local parser accepted the first v67 against v66 and
rejected both retry dumps, metadata-only changes and an ambiguous
double candidate. For a future attended trial, capture the
bootloader reset history and stock RTC, pstore and import messages
before another restart if available. A per-trial marker can help
identify a new stream but cannot recover lost RAM.

###### Offline D1 timed return comparison

The two December black-screen sessions with retained timer requests
both reached Linux's `reboot: Restarting system`. Neither has a matched
firmware record showing where the following boot went. The other three
cases cannot establish even the request. Keep the attended fallback.

| Black screen requiring Power + Volume Down | Last evidence | Successful control |
| --- | --- | --- |
| v25 rescue | The 100 s USB search ended before the old 1,200 s timer was due. No fresh console. | The revised rescue completed the v25 retry via DONE. That exercised the reader exit path only. |
| v27 fixture | Request at 120.005959 s, shutdown `0xd085=1` timeout, CPU 0 unhandled `0x400`, restart at 120.560351 s and GCDD context saved at 120.560990 s. | Both v64 boots and v66 had the same shutdown timeout and reached Fastboot. |
| v29 resynchronizing rescue | No reader in 100 s. No attributable console. The USB deadline cannot establish expiry of the 180 s no-host timer. | [No-host v29 control](#attended-no-host-warm-return-capture-before-v29) reached Fastboot 224 s after the host boot request. |
| v29 configured rescue | Reader exited with status 15 before PROBE. Timer requested restart at 180.896201 s and Linux logged restart at 181.458010 s. | The no-host control also exited with status 15, with USB unattached. Request at 180.875768 s, restart at 180.906205 s. |
| Unchanged v67 retry | No fresh console or DropBox body. B had three tries at staging and one at the next healthy-A preflight. | First v67 requested restart at 120.004835 s and logged restart at 120.029462 s. Two B tries remained at the next preflight. |

Measure request to Linux restart on the same kernel clock. The v27
interval was 554.392 ms. The two v64 controls and v66 took 559.742,
556.868 and 554.022 ms. Five other returns (v65, first v67, v68, v69
and v70) took 18.428–26.800 ms. All eight controls logged the GPIO
reference clock timeout and GCDD context save. Neither warning alone
predicts a failed return. The configured rescue's 561.809 ms interval
resembles the slower group, but the retained excerpt does not identify
the intervening operation. Do not subtract kernel uptime from a host
stopwatch to estimate firmware latency.

**Possible second B attempt.** In the saved pre-rescue snapshots from
v61 through v71, only v68 showed one B try remaining. It followed the
v67 retry. The B slot was still bootable and unmarked. This supports
an extra consumed try. The snapshots bracket recovery and a stock A
boot, so they cannot date the decrement or prove a second kernel ran.
The [v71 receive history](#attended-d1-composer-v71-trial) independently
shows why a later B entry matters. It can replace the original console.

**What to change first.** Keep the NV guard, warm policy and Composer
120 s deadline. The rescue already shortens its no-probe wait to 180 s.
A verified probe extends the timer to 1,200 s. DONE can request an
earlier return. An expired USB search alone is no reason to force a
reset. Keep the Volume Down cue through the bootloader handoff. Earlier
D1 logs show a warm reset followed by an automatic cold reboot before
Fastboot. Distinguish a visible Fastboot screen with missing host USB
from a black display.

On the next approved run, record the host boot request, USB detach,
any fixture reappearance, screen observation and first Fastboot sighting
on one monotonic timeline. Keep observing after payload acknowledgement.
Never resend on reappearance. Preserve the staged B retry count. On
Fastboot return, before reselecting A if immediately available, save
`current-slot`, `enter-reason`, `slot-retry-count:b`, `slot-successful:b`
and `slot-unbootable:b` privately. Prioritize selecting A if capture
fails. Compare with the staged values before another flash resets the
count. Verify stock A and compare fresh console content and trial IDs
against baseline. A Volume Down entry reason also occurs after button
recovery and cannot by itself certify a timed return.

The Composer helper sleeps to an absolute CLOCK_BOOTTIME deadline and
calls `reboot(RB_AUTOBOOT)`. The rescue uses BusyBox `reboot -f`.
Neither explicitly selects Fastboot. Extending the timer cannot fix a
missed handoff after Linux shutdown. The inventory excludes
`pixel-reboot.ko`, whose named bootloader path writes a GBMS tag.
Do not substitute a named reboot or change persistent slot metadata
to test this hypothesis.

###### Offline v68 D1 trial IDs and reset evidence

Build the shutdown reader as for v65 and also rebuild the runtime
from the same revision. Pass that runtime in the Composer bundle
and the reader via `--ram-composer-uic-shutdown`.

```sh
zig cc -target aarch64-linux-musl -static -Os -s -Wall -Wextra -Werror \
    stock-composer-runtime.c -o "$OUT/runtime"
python3 test-stock-ufs-shutdown.py
```

Only these two static binaries changed in the private v67 archive.
The timer generates a fresh 128-bit random ID per shutdown fixture
boot using nonblocking getrandom and writes 32 lowercase hex digits
into the existing private RAM timer marker. The reader requires
exactly that format. Missing entropy or a short marker write leaves
the return independent and the sample unusable. There is no new
persistent store, USB payload, hardware register read or SGIA query.
The NV guard, startup checks, CPU 0 filters and 25 shutdown probes
are unchanged.

Keep a private preflight `dumpsys dropbox --print SYSTEM_LAST_KMSG`
baseline before rescue. At stock A return, preserve the direct
console first, then a second dump and available reset history.
Compare the two dumps locally from the bring-up directory.

```sh
python3 check-stock-ufs-shutdown.py "$BEFORE" "$AFTER"
```

Require one previously unseen ID shared by the reader and timer.
Treat an empty baseline, reused ID, mixed stream, multiple candidates,
incomplete profile or missing request as inconclusive. The checker
screens freshness and transport. Inspect the event chain and NV
guard separately. Keep IDs and captures private.

* `grizzly-reset` records arming against CLOCK_BOOTTIME. The early
  marker may be outside the DropBox tail. Near 117 s the reader
  samples the existing kernel reboot policy from sysfs before its
  live marker. Only `mode=warm` confirms the expected policy.
* Every `UFS68` batch carries the ID after the cumulative row count.
  Apply the v67 wait and late interpretation. The final profile
  check and summary still share the closing write.
* At the absolute 120-second deadline the timer logs the same ID
  immediately before requesting restart. Check for wait errors or
  a returned reboot call. Compare the request with the kernel
  restart message, GCDD context save and any later firmware reset
  record. No single marker proves a completed warm reset.
* If the console is lost entirely the ID cannot recover it. Do
  not substitute a historical sample or infer a specific failure
  from an absent marker.

Offline ARM64 replay retained both 58-row streams in five and six
writes, including 30000 simulated CPU 0 events in the timeout case.
A temporary ARM64 harness substituted the clock wait and reboot
call, verified distinct IDs and checked interrupted waits, wait
failure, unavailable entropy, failed ID writes and a returned
reboot error. Host tests rejected the stale v67 dumps and synthetic
mixed IDs. BusyBox routing, signed ramdisk readback, AVB and all
five image checksums passed. Live retention is untested. A trial
requires separate approval and a fresh verified NV backup.

###### Attended v68 D1 trial ID and reset evidence

On 2026-12-17 the NV rescue recovered one USB framing error.
All nine fresh read-only, unmounted targets passed phone and
independent host digest checks. Fastboot returned to A before
staging. All five images and the full vendor boot readback passed.
One B boot parsed 10290/10290 startup events without loss or
malformed records. The 21 startup probes reported zero misses.
Both lane results were zero. The guard passed with five parents
and nine targets read-only.

DropBox grew from 11 to 12 SYSTEM_LAST_KMSG entries. The truncated
excerpt and direct console agreed on one previously unseen trial
ID and all five batches through `UFS68 5 end 58`. The timer armed
at 0.949464 s. The reader confirmed warm policy at 117.826939 s.
The request at 120.004896 s preceded the checked closing message
at 120.030400 s, kernel restart at 120.031696 s and GCDD context
save at 120.032216 s. No wait or reboot error was logged. These
markers establish the software sequence through context save.
They do not independently classify the hardware reset.

After 0x8118 succeeded, CPU 6 sent 0xd085=1 at 120.010859 s.
CPU 0 last reported idle. One entry and two exits fell between
+186 and +193 us with no other IRQ actions before parent 69 at
+197 us. IRQ 365 entered at +202 us. IS was 0x400, IE was
0x171ef5 and the command was present. The reply arrived at
+218 us and the waiter returned zero at +232 us. There was no
expiry. The separate hsios_gpio_ref_clk timeout recurred.

The direct console covered kernel start through context save
with no service starts or storageproxyd references observed.
Stock A completed boot with matching fingerprint, VBMeta digest,
verity and SELinux state. The [trial report](https://github.com/omamobile/omamobile/pull/1002#issuecomment-7820043776)
was posted and verified. Captures, ID and backup remain private.

###### Offline D1 GPIO reference clock shutdown after v68

The persistent hsios_gpio_ref_clk warning is a CPM reply error.
The intermittent 0xd085 failure is a Linux UIC completion wait
expiry. The saved evidence puts the likely clock disable later in
shutdown and provides no evidence that it caused the earlier delay.

Compare the four original v65–v68 shutdown captures. Exclude the
v67 retry with stale evidence. Use embedded mono event times for
the first three intervals and printk times for the last column.
Parent 69 and the waiter are relative to the 0xd085 send. Hibern8
is the next pre-ack pending 0x40 relative to the waiter result.

| D1 | Parent 69 (µs) | Waiter (µs, result) | Hibern8 (µs) | Clock warning to restart (µs) |
| --- | ---: | ---: | ---: | ---: |
| v65 | 33 | 67, 0 | 5739 | 6929 |
| v66 | 531729 | 530698, -110 | 6355 | 7414 |
| v67 | 227 | 259, 0 | 5951 | 7044 |
| v68 | 197 | 232, 0 | 8357 | 7153 |

On v66 the completion timeout printk at 120.544634 s lies between
uic_expired and uic_wait_lock (120.540015–120.540048 s mono).
The attribute error at 120.544664 s lies between uic_read_result
and suspend_ret (120.540054–120.540071 s). D1 Image calls _dev_err
at 0xeb3a38 and 0xeb4ab4 respectively. Assuming a stable local
offset, the overlapping bounds give printk minus mono of about
4593–4610 µs. That puts the clock warning at 120.551387 s roughly
368–385 µs after pending 0x40 at 120.546409 s, still inside
wl_shutdown before wl_end at 120.550242 s mono. This estimates
log placement only. Neither the CPM send time nor the duration
of a firmware poll was measured.

D1 Image 0xec2f84 selects shutdown (2). In ufs.ko the PRE_CHANGE
path calls ufshcd_dme_set_attr at 0xac84. The suspend_ret probe
at 0xac88 observes that call's result. The driver overwrites it
and returns zero via 0xaca4 and 0xae4c. This explains how shutdown
can continue after -110. A successful link transition at Image
0xec3534 leads via 0xec3594 to POST_CHANGE at 0xec30e0.
The shutdown branch at ufs.ko 0xac34 reaches 0xadcc and
ufs_google_set_device_off. When the device state and flag at
private offset 2028 bit 3 permit it, 0xdef0–0xdf00 disables and
unprepares the gpio_ref_clk handle saved at 0x9b38 (offset 1832).
The separate system suspend auto-gating branch is skipped.

D1 DT maps that handle to phandle 0x402, LPCM 8 selector 0,
without use-smc. On the last unprepare, clk-cpm.ko 0xcd0–0xcd8
and 0xd44–0xd54 select MBA operation 1 with argument 1. Packing
at 0x104–0x14c yields 0x01000802. A negative cpm_send_message
return takes the transport error branch at 0x164. The observed
message instead comes from reply word 1 at 0x170, status -13
at 0x228, logged at 0x23c and translated to -110 at 0x240.
The warning omits the opcode. Disable is the leading candidate.
Either the selector-0 Q-channel or gate acknowledgment poll in
CPM 0x18d14–0x18de8 can produce that status.

The warning occurs even with prompt IRQ delivery. A shared
earlier HSIO condition remains possible. To test the ordering,
trace the existing device-off call, clock request words, transport
return and reply status on the same mono clock as parent 69 and
IRQ 365 through wl_end. Distinguishing the two firmware polls
would still require CPM-side evidence. No new MMIO is needed
for the Linux comparison.

###### Offline v69 D1 reference clock and IRQ timing

Use the v68 build procedure with the v69 reader and matching
stock-ufs-shutdown.sh. The v68 runtime, 120-second return, guard,
service configuration, payload and other four images are unchanged.
The private init_boot passed AVB verification and CPIO comparison.
There are four additional probes in the shutdown mono instance.
Require both ufs and clk_cpm live and all 29 profile entries with
zero misses. Keep the existing CPU 0, parent and mapped leaf events.

| D1 symbol | Offset | Existing value sampled |
| --- | --- | --- |
| ufs_google_suspend | +0x250 | Device-off branch, active byte and flags in UFS RAM |
| goog_cpm_clk_send_mba_mail | +0xec | Packed command and argument in the stack frame before send |
| goog_cpm_clk_send_mba_mail | +0xf4 | Signed transport return in w0 before its sign test |
| goog_cpm_clk_send_mba_mail | +0x104 | Signed reply in w0 after the existing load, before its sign test |

The three clock sites filter on LPCM 8 and clock 0 from the
provider in x19. Operation is in w22. D1 places the two request
words at x29 minus 20 and minus 16. No probe reads MMIO or sends
a request. The observations bracket Linux processing and include
probe overhead. They cannot time an individual firmware poll.

Use the v68 private before/after procedure with UFS69 batches.
The checker reports microseconds from the 0xd085 send to each
mapped UFS IRQ entry (365 previously), device-off, request,
transport return and reply. Inspect pending bits and the active
command to distinguish UIC completion from Hibern8. Require one
device-off path with active 1 and flag bit 3, then one disable
0x01000802 argument 1 through wl_end. A negative transport return
has no firmware reply. Missing, mismatched or ambiguous evidence
is inconclusive. Keep the raw stream for other opcodes.

Offline replay used saved v65 and v66 timing with synthetic
clock rows and up to 30,000 injected CPU events. The arm64 replay
retained the original wait summaries. Synthetic checks covered
firmware success and -13, transport failure, missing replies,
incorrect targets, profile loss and stale IDs. Live arming and
clock ordering remain unverified.

###### Attended v69 D1 GPIO reference clock and IRQ timing

On 2026-12-18 the rescue recovered two USB framing timeouts.
All nine fresh read-only, unmounted targets passed phone and
independent host verification. Fastboot returned to A before
staging. Both image sets and both 64 MiB vendor boot readbacks
passed. One v69 B boot parsed all 10,502 startup events without
loss or malformed records. The 21 startup probes had zero misses.
Both lane results were zero. The NV guard confirmed five parents
and nine targets read-only.

The direct console covered kernel start through GCDD context save.
One ID absent from the preflight baseline tied the timer and reader
to five ordered batches through UFS69 5 end 62. The checked end
confirms the 29-probe profile. The timer armed at 0.860018 s,
the reader reported warm policy at 117.374020 s and the return
request at 120.005857 s preceded kernel restart at 120.030937 s.
After unlock, BootReceiver imported the console and DropBox grew
from 12 to 13 SYSTEM_LAST_KMSG entries. The truncated excerpt and
direct console matched on the fresh trial ID and all 62 rows.
The checker confirmed the warm request and restart markers.

Use the embedded mono timestamps relative to CPU 6 sending
0xd085=1 at 120.011950 s.

| Offset (µs) | Observation |
| ---: | --- |
| 186, 189 | CPU 0 entered parent 69 and leaf 365 |
| 206, 225 | UIC reply and successful waiter result |
| 6034, 6052 | Second IRQ 365 and Hibern8 pending 0x40 |
| 6098 | Device-off branch, active 1, flags 0xef |
| 6104 | LPCM 8 selector 0, command 0x01000802, argument 1 |
| 6411, 6413 | Transport returned 0, firmware status was -13 |

The disable request came 5,879 µs after successful UIC completion.
The 309 µs request-to-reply interval includes Linux and probe time.
The warning corresponds to a firmware timeout of disable even
when UIC delivery is prompt. Neither the failing CPM poll nor the
cause of intermittent late UIC delivery is identified.

No service starts, Composer launches or storageproxyd references
appeared in the direct console. Fastboot reported B after USB
reconnection. A was selected and verified before Android boot.
Stock A matched preflight and Android marked the slot successful.
The [trial report](https://github.com/omamobile/omamobile/pull/1002#issuecomment-7838211954)
was posted and verified. Captures and backups remain private.

###### Offline D1 Composer Binder follow-up after v69

The missing vendor manager explains the v61 failures if Composer
sent the pings on vndbinder while its context manager slot was empty.
Neither condition is proven by the error text. The latest v61 record
pairs 75 missing targets with 75 handle-zero calls from the Composer
main thread (code 1599098439, reply 29189, errno -22, line 3453).
The system manager readiness wait finished at 38.250389 s and the
first failed ping followed at 38.436312 s. The v62 retry stopped
before Composer. The v69 shutdown trial launched no Android services.

The saved D1 Image distinguishes two ways to get the same failure.
Offsets below are Image byte offsets. The symbol offsets are specific
to this D1 kernel.

* binder_open stores the device context in the process at +0x260
  (0x3c9e50). binder_transaction starts at 0xa1e18, keeps the
  transaction in x24 and the context in x21. The log path at
  0xa1f54 reads the context name pointer at context +0x40.
* Handle zero at 0xa2090 selects the locked manager lookup. A null
  node at 0xa4080 branches to 0xa6dd4, unlocks and sets 29189.
  A non-null node with a vanished owner at 0xa40ac can also set
  29189 via 0xa4b90 and 0xa4168. Both join the missing-target path
  at 0xa6de4, with line 3453 and -22. Neither reaches the transaction
  permission check at 0xa236c. The separate light and thermal call
  rules do not supply a missing manager.

**First test, unchanged services.** Retain the v62 driver open,
descriptor, ping and display color probes. Add passive evidence
in the same monotonic trace before restricted init starts.

| Candidate D1 probe | Observation |
| --- | --- |
| binder_ioctl_set_ctx_mgr+0xf8 | After unlock, signed w19 result and context name via x23 +0x40. Zero confirms registration. |
| binder_transaction+0x4fc4 | After unlock on the empty-manager path only, context name via x21 +0x40 and transaction code at x24 +0x10. |
| binder_transaction+0x226c | Non-null lookup branch. Count filtered handle-zero pings separately if needed. |

Validate live probe arming, zero misses and trace loss before
interpreting absence. Keep only allowlisted context names, numeric
results, TIDs and timestamps. Do not log addresses or Parcel contents.
Pair a Composer ping with the empty-manager branch on the same thread
and context, then check the kernel error. A system Binder result,
vendor fallback to binder or an owner loss requires a different test.
The collector's denied stat is in the init domain. It cannot establish
the driver's accessibility to Composer.

**Conditional comparison.** If the empty context is vndbinder, add
only the D1 vendor manager to the restricted RAM fixture. Stock D1
passes /dev/vndbinder explicitly. The executable calls initWithDriver
at 0xf410 and becomeContextManager at 0xf5a0. Preserve the executable
label vndservicemanager_exec, system user, system and readproc groups
and existing vndservice_contexts. Start it explicitly before graphics
as a disabled oneshot. Do not import class restarts or shutdown-critical
behavior. Require successful vendor registration before the first
Composer ping. The system ready property alone cannot establish that.

The v61 payload and saved D1 vendor image match on precompiled policy,
vendor CIL and vndservice_contexts. The policy covers the init transition,
vendor manager registration, Composer device access, manager calls and
displaycolor add/find. The D1 manager's ten direct dependencies resolve
to five vendor libraries and five system imports. All 154 strong imports
have matching direct exports, including the 88 versioned imports checked
against their named providers. The static dependency walk found 17
libraries including runtime APEX targets. Actual loading and registration
remain untested. No policy change is indicated.

Compare identical trace windows and require successful open on the
same driver, disappearance of the matched failures and return from
the color manager call. Check the subsequent displaycolor registration
result separately. A stopped process or a lost trace is inconclusive.
Keep the NV guard, 120-second return and existing hardware access limits.
Neither variant has been booted with these new kernel probes.

###### Offline D1 Composer Binder context fixture v70

Use the v62 Composer baseline with the unchanged v61 payload, restricted
init, system manager and graphics startup. No vendor manager was added.
This is a separate experiment from the v69 shutdown collector. The NV
guard, 120-second return and hardware access limits remain in place.

Before service startup the private monotonic Binder ring now combines
the eight existing user probes with three D1 kernel probes. All three
sample after the context mutex unlock. The non-null path uses +0x2350
instead of the earlier candidate +0x226c so the owner check has finished.
Both transaction probes filter the kernel copy of the header for
handle zero and code 1599098439. No Parcel data is fetched.

| Event | D1 site | Interpretation |
| --- | --- | --- |
| ctx_register | binder_ioctl_set_ctx_mgr+0xf8 | Context name and signed registration result. Zero indicates success at that point. |
| ctx_empty | binder_transaction+0x4fc4 | The manager node was absent at lookup. |
| ctx_lookup | binder_transaction+0x2350 | A node existed. Result 29189 means its owner was gone. Zero means the lookup found an owner, with delivery still unproven. |

Require an armed trace, intact Binder profile, complete=1 and matching
retained row counts. The profile check requires all three counters,
zero misses and at least one registration hit. Profile hits can include
filtered transactions. The export accepts binder, hwbinder and vndbinder
only. Its 256-row bound accommodates both sides of the 75 v61 retries.
A missing profile, rejected row, truncated export or absent matching ping
leaves the diagnosis open.

Match the driver open and descriptor, color call, user ping and kernel
branch by thread and monotonic order against the D1 failure log. Only a
matched ctx_empty on vndbinder supports testing a vendor manager next.
Check registration timing separately. A manager can exit after registering.

Offline checks covered all eleven instruction sites, simulated tracefs
setup and cleanup, arm64 replay including loss and malformed records,
NV transport, image checksums and the signed init_boot footer. Of 46
archive members only the collector and tracing script changed from v62.
Live probe acceptance and the failed context remain unverified.

The rebased v70 collector reads /proc/1/attr/current as a file after
the collector domain and SELinux enforcing checks, before namespace
inspection. The pid1-current-scontext record reports init or vendor_init
in full, unknown for other or malformed input, and errno on open or read
failure. This is a snapshot at export time. Use the transition probes
for an earlier child's source SID. The arm64 replay covered both expected
domains, empty and oversized input, embedded data, symlinks and I/O errors.
Only the collector changed in the rebuilt v70 archive.

###### Attended D1 Composer v70 Binder context trial

On 2026-12-18 the rescue verified nine unmounted read-only NV targets.
Independent verification matched all nine sizes and SHA-256 sums
(3,392,151,552 bytes). Both staging passes matched the full 64 MiB
vendor_boot_b readback. The single B trial logged six completed NV
guards (five parents and nine targets each) and verified the unchanged
130,997,712-byte payload.

The direct console and the truncated DropBox SYSTEM_LAST_KMSG tail
both show init starting logd, servicemanager, pixel.graphics.allocator-aidl,
vendor.hwcomposer-3, surfaceflinger and bootanim. Neither shows a
storageproxyd or vndservicemanager start. The Binder profile was intact
and both copies agree on all 34 records (complete=1). The separate exec
trace was incomplete. PID 1 reported u:r:init:s0 at export.

System binder registration succeeded at 38.446654 s. The Composer
main thread entered the color call at 38.621823 s, opened /dev/vndbinder
and got fd 4. Its first ping at 38.622382 s hit ctx_empty on vndbinder
33 microseconds later. All 12 captured pings had same-thread empty
lookups within 4 to 54 microseconds. Ten have matching line 3453
failures (29189, -22) within 5 ms of lookup. The other two gaps precede
Binder suppression notices. Do not extrapolate to all 73 printed
failures across the boot. No owner-loss lookup, vendor registration or
color return appeared in the Binder window ending near 50 s.

The empty vendor manager slot explains the captured failures. The
next comparison can add only the D1 vendor manager as described above,
requiring registration before the first ping and checking the color
call return and service registration separately.

The warm return request at 120.005033 s preceded restart at 120.023461 s.
Stock A completed boot with matching D1 fingerprint and VBMeta digest,
verity and SELinux enforcing. The [trial report](https://github.com/omamobile/omamobile/pull/1002#issuecomment-7841537759)
covers both boots. A further trial needs fresh approval and backup.

###### Offline D1 Composer v71 vendor manager comparison

Keep the v70 boot chain, trace probes, stock policy, service definitions,
NV guard and independent 120-second return. Use the private v61 inputs
with repack-stock-composer-erofs.py, --v61-outer-labels, --offline-tools,
the pinned erofs-utils 1.9.4 build and --v71-manager pointing at the
exact D1 vendor executable. Build the static arm64 exec collector with
-DVND_MANAGER_GATE. Replace only the collector, payload.bytes and
payload.sha256 in the v70 inventory. The rebuilt RAM stream is
131,027,802 bytes, SHA-256
`52aac6583924f86476c4bf36f7e127652a1f9acd4626a5763e69f0c2a4ebe88f`.

Only the restricted init.rc and /vendor/bin/vndservicemanager differ
in the extracted payload. The executable has the vndservicemanager_exec
label and mode 0755. Init starts it explicitly as a disabled oneshot
with /dev/vndbinder, user system and groups system and readproc after
servicemanager.ready. It waits for sys.grizzly.vnd_registered=true
before starting the allocator, Composer, SurfaceFlinger and bootanim.
The property has no preset value in the fixture.

At the existing 50-second collector deadline, after the init-domain
and enforcing checks, read the probe profile and a non-consuming
Binder snapshot. Require a complete trace, one successful system
registration followed by one successful vendor registration, and no
color call or return. Close the snapshot before sending the single
nonpersistent readiness flag to PID 1's system property socket.
No registration evidence means no release. The collector waits another
12 seconds on acknowledgement before freezing the trace. This shifts
graphics startup relative to v70. A missing acknowledgement makes the
test inconclusive even if init received the request. The independent
return timer runs regardless.

Two offline builds agreed on the payload. Extracted images, executable
label, arm64 replay, simulated PID 1 socket success and rejection,
NV transport, image hashes and init_boot AVB verification passed.
Live property delivery, registration and graphics startup remain untested.

For an attended run require a fresh verified backup and separate approval.
Check the actual init service starts and storageproxyd evidence. Require
ctx_register ctx=vndbinder rc=0 before the gate log and the init start
of vendor.hwcomposer-3. Match subsequent Composer pings to ctx_lookup
result=0 on the same thread, check color_return and verify displaycolor
registration separately. A startup line alone cannot prove registration.
Treat an incomplete trace, early manager exit or missing order as inconclusive.

###### Attended D1 Composer v71 trial

The fresh rescue verified nine unmounted read-only NV targets and
independent host hashes. Both vendor_boot_b readbacks matched 64 MiB.
One B boot was requested. The sender received the final OK for
131,027,802 bytes about 34 seconds later. The receiver issues OK only
after checking the payload hash and moving the file into place.
The diagnostic USB device was visible again after the expected return
window. No second payload was sent.

The retained console shows a different receive history. USB was ready
at 10.482129 s, exchange ended with status 137 at 101.482654 s and
startup stopped at receive. Two NV guard passes completed. The timer
requested return at 120.005873 s with outer_binds_verified=0 and the
kernel logged restart at 120.043344 s. BootReceiver copied that console
to the only new SYSTEM_LAST_KMSG entry, a truncated tail. Neither copy
shows init service starts, storageproxyd, vendor manager registration,
the Binder gate or Composer startup. The other fourteen entries predate
the trial. A later automatic B boot likely displaced the payload boot's
console. The number of boots and the registration order remain unknown.
This result cannot establish a vendor manager failure.

Fastboot confirmed selection of A. Android completed boot on A with
the preflight D1 fingerprint, VBMeta digest, enforcing verity and SELinux.
SurfaceFlinger and the default graphics Composer service were present.
See the [trial report](https://github.com/omamobile/omamobile/pull/1002#issuecomment-7843242279). Preserve registration and
startup evidence before a subsequent boot can replace the console.

###### Offline D1 Composer v72 return observer

Reuse the five checked v71 images and identical Composer payload. Only
the Mac changes. Keep the vendor registration gate, fresh independent
nine-partition NV backup, on-device guard and 120 s return. This is a
sampling experiment. It cannot guarantee Fastboot or count kernel starts.

For a separately approved attended run, finish the normal live staging
and readback checks. After selecting and confirming B, **before the
single boot request**, start the observer in a separate terminal from
this directory. Use the private checked Fastboot capture from staging
while A was still selected and a new private log path.

```sh
python3 observe-stock-return.py "$STAGED" "$CAPTURE/return.jsonl"
```

Wait for `armed`. It requires the staged serial, a matching Grizzly
bootloader with B selected, bootable and unmarked with three tries, and
no existing diagnostic USB device. If arming fails, stop and restore A.
The observer issues only host USB inventory, Fastboot enumeration and
serial-targeted `getvar all`. It never opens the ACM port. Keep the
existing one-shot Composer sender separate. Record the boot request
and sender result using the Mac's monotonic clock for alignment.

The observer allows 60 s for departure, then watches for up to 300 s
even after payload acknowledgement. These are host limits. Cue Volume
Down on the existing schedule independently. At Fastboot return keep
the phone in the bootloader until the observer exits after its single
bounded read (4 s timeout). Then select and verify A immediately.
If one B try remains, act on the warning even if the observer also
reports an inconclusive trace. Do not wait for another sample.
If the phone is visible but USB is missing, use the attended reconnect
procedure. Never delay recovery for the observer or wait out its entire
window on a black screen. Record button use and screen observations.

* `possible_b_reentry` follows a sampled diagnostic detach and return.
  `late_fixture_visible` flags a fixture visible at least 120 s after
  observed Fastboot departure. A cable reconnect or startup latency
  can also produce these signals. Never send another payload.
* `extra_b_try` means the active B count fell by more than one before
  reselection. Compare both counters and slot flags with the armed row.
  `one_b_try` alone cannot validate a return. Gaps, ambiguous USB,
  missing fixture, unknown entry reason, timeout or inconsistent slot
  state require review. Even a clean exit only covers sampled events.
* After recovery verify stock A and compare fresh logs as for v71.
  Keep JSONL private. Run `python3 test-stock-return.py` offline for
  simulated USB and Fastboot cases.

###### Attended D1 Composer v72 return observation

The rescue recovered two framing errors. All nine fresh read-only,
unmounted NV targets (3,392,151,552 bytes) passed phone and independent
Mac verification. Fastboot reported two B tries before A reselection.
Both stages matched the full 64 MiB vendor boot readback. Android stayed
off between backup and the single requested fixture boot.

Relative to the Mac boot request, the diagnostic USB device appeared
at +24.002 s, the sender confirmed 131,027,802 bytes at +34.109 s and
the device disappeared at +35.560 s. Fastboot appeared on USB at
+162.339 s. No second diagnostic enumeration or sampling error was
observed. Before A reselection the observer and a separate read agreed
on B active, Volume Down entry, A still at three tries and B down from
three to two, bootable and unmarked. This supports one B attempt.
The screen reports varied during the window. USB detection time cannot
date screen entry, and polling can miss a short disconnect.

The direct console and new truncated SYSTEM_LAST_KMSG tail agree on
all 16 Binder rows. Init started logd, servicemanager, vndservicemanager,
pixel.graphics.allocator-aidl, vendor.hwcomposer-3, surfaceflinger and
bootanim. No storageproxyd start appeared. On the kernel timeline
vendor registration succeeded at 38.911280 s, gate verification at
50.008075 s and readiness acknowledgement at 50.009110 s preceded the
Composer start at 50.017368 s. Its color call included a vendor ping
at 50.189191 s and a same-thread vndbinder lookup with result zero at
50.189224 s, followed by color return. This resolves the empty manager
observation from v70 for this boot. The separate init exec trace lost
events or failed parsing. Displaycolor registration, modeset and first
scanout remain unconfirmed.

The timer requested restart at 120.004969 s. Linux logged restart at
120.024432 s and GCDD saved context at 120.024654 s. Stock A completed
boot with matching D1 identity and VBMeta digest, enforcing verity and
SELinux, SurfaceFlinger running and the default Composer service present.
The [trial report](https://github.com/omamobile/omamobile/pull/1002#issuecomment-7844334360)
was posted and verified.

###### Offline D1 displaycolor and Composer publication after v72

**First missing evidence.** The vendor Binder manager answered. The
next unmeasured operation is registering the plugin's own service.
The HAL also needs to publish IComposer on system Binder before
SurfaceFlinger can create a client through that service.

The console and new DropBox tail agree on all 16 Binder rows through
the collector freeze at about 62 s. Matching init's service PIDs to
the recorded TIDs gives exactly three system driver opens, from
servicemanager, SurfaceFlinger and bootanim. The Composer main thread
has six rows ending with `color_return` at 50.190539 s, with no system
open. The later FD scan failed on all nine descriptors, and logdr
returned EACCES. Neither establishes which devices were open. The
separate init trace was incomplete. There is no evidence here of a
particular policy denial blocking Composer, or of what happened after
the Binder window.

**Two service registrations.** The following offsets are in the D1
ELF executable segments where file offsets equal virtual addresses.
Checked the v72 payload inputs against the existing HAL and plugin
hashes. The v72 `color_return` site at `0x4ac2c` follows
`defaultServiceManager` in libdisplaycolor.so. It precedes construction
of the String16 name at `0xd8d9`. The two virtual slots match the D1
libbinder_ndk addService and checkService wrappers. The vendor service
contexts map displaycolor to vendor_displaycolor_service.

| Passive follow-up site | What to check |
| --- | --- |
| Plugin `0x4ac88` and `0x4ac8c` | Pair addService entry with signed w0 on return. Nonzero skips lookup. |
| Plugin `0x4ace0` and `0x4ace8` | After a zero add result, checkService returns through an output slot. Record only whether x8 is nonzero after the load. Null sets status to INT32_MIN. |
| Plugin `0x4ad3c` | Signed w19 combines the two results. Failure can log and return normally. A completed constructor alone cannot certify registration. |
| HAL `0x155b2c`, `0x106d54`, `0x1069ac` | Check GetDisplayColorRdo return and the later virtual result for null, then signed w0 from initialization. The first two calls are distinct. Only zero init status takes the publication path. |
| HAL `0x106ab0` and `0x106ab4` | Pair AServiceManager_addService with signed w0. The IComposer descriptor relocation at `0x2936d8` and suffix `/default` identify this site. Exclude the other call at `0x1c5c08`. Zero reaches thread pool setup and join at `0x106bd0`. |
| HAL `0xf5224` | Match createClient entry to its AStatus_newOk path at `0xf5630` or service errors at `0xf5440` and `0xf5564`. |

The vendor namespace imports libbinder_ndk from system. Its addService
wrapper calls the system default manager at `0x23a74` for valid inputs.
First initialization runs through the once callbacks at `0x98ac0`,
`0x74b10` and `0x7a120` in system libbinder to the monitored open at
`0x7a280`. The missing Composer open makes initialization or publication
the first place to investigate. It cannot prove a hang, an add error
or permanent absence. Pair by thread, keep only statuses and boolean
presence, and require complete probe coverage before interpreting silence.

**First scanout.** The panel and vs-drm probed. RenderEngine reached
EGL attributes without a captured fatal or null-return event. Neither
proves an active display. The packed v72 script was the exec collector
and omitted the older pending and DMA fence probes. After confirming
client creation, correlate the existing MODE_ID path at `0xa4af8`,
flags w2 at `0xa529c` and signed return w0 at `0xa52a0`. Exclude
TEST_ONLY and cleanup commits. Require a matching present fence and
frame-start evidence before claiming first scanout. Keep services,
policy, NV guard, timer and hardware access unchanged for diagnosis.

###### Offline D1 Composer v73 passive startup trace

Use the v72 return observer and the same five-image layout. Rebuild
the static arm64 stock-composer-exec-trace.c collector with
`-DVND_MANAGER_GATE` and replace only grizzly-composer/trace-collector
and grizzly-inventory/stock-composer-trace.sh (from
stock-composer-exec-trace.sh) in the verified v72 inventory. Preserve
the four other images and the v71/v72 payload byte for byte. The
services, policy, nine-target guard, 50 s registration check, 12 s
post-acknowledgement window and 120 s return stay unchanged.

The script checks the exact D1 HAL and plugin hashes. Nineteen new
uprobes share the non-overwriting Binder instance. Match the startup
thread against init's vendor.hwcomposer-3 PID and use the embedded
monotonic times. A client transaction may run on another Binder
worker. Require the existing manager gate, intact profile, matching
counts, complete capture and unambiguous thread pairing.

* Follow hal_init into color_call and color_return. Pair color_add
  with color_added rc. Zero should lead to color_check and either
  color_found or color_missing. The branch records presence without
  copying a pointer. Check color_status independently. A missing
  lookup result produces -2147483648. A failed add skips lookup.
* hal_plugin marks return from GetDisplayColorRdo. hal_loader reports
  the loader status. Neither proves plugin registration. hal_device
  and hal_no_device distinguish the subsequent virtual call branches.
  Require hal_initialized rc=0 before hal_publish, then hal_published
  rc=0. hal_join marks entry to the thread pool join call.
* Pair client_create with client_ok or client_error_a/client_error_b
  on the same thread. These mark status construction paths. A service
  error code is distinct from a signed publication status. A client
  success path alone cannot confirm delivery to SurfaceFlinger or
  scanout. Missing rows after the window are inconclusive.

Offline checks compared all 46 archive members, the unchanged payload,
the image hashes and init_boot AVB signature. The fixture BusyBox
emitted the expected definitions against mock tracefs. The arm64
replay covered success, nonzero results, null lookup, malformed fields,
pre-gate graphics activity and loss. NV transport and return observer
tests passed. The saved v72 slot variables and unchanged vendor boot
readback are offline controls only.

###### Attended D1 Composer v73 startup trace

On 2026-12-18 the first rescue verified the nine partitions but
missed the attended return. The last console and DropBox show a
subsequent rescue with no host probe and restart at 180.907211 s.
Android reported ab_recovery_switch_slots. Stock A matched baseline
and Fastboot later showed zero B retries remaining. No Composer
fixture ran on that attempt.

The retry used a fresh backup. All nine targets were read-only and
unmounted and passed both phone and independent host verification.
Both staging checks included the complete 64 MiB vendor boot
readback. The fixture verified 131,027,802 payload bytes. The last
guard check reported five parents and nine targets at 33.534119 s.

The direct console shows init starting logd, servicemanager and
vndservicemanager. Vendor context registration succeeded at
33.941489 s. The gate acknowledged readiness at 50.008006 s before
init started pixel.graphics.allocator-aidl, vendor.hwcomposer-3,
surfaceflinger and bootanim. No storageproxyd start appears in the
retained console. The separate init exec capture reported loss or a
parse failure and the later Composer fd sample had nine errors.

The new DropBox entry and direct console agree on all 27 Binder
rows. The profile was intact and hits, written and reported matched
with complete=1. Init's Composer PID matched the startup TID.

* hal_init at 50.087921 s led to a successful vendor lookup.
  color_added returned zero at 50.101257 s, followed by color_found
  and color_status zero at 50.101394 s.
* hal_plugin, hal_loader zero and hal_device preceded hal_initialized
  zero at 50.101879 s. The IComposer/default publication call began
  at 50.101992 s. No hal_published, hal_join or client_create appeared
  before the 12 s window closed. Publication is the first unresolved
  step. This cannot establish a permanent stall or first scanout.

The timer requested restart at 120.004796 s. Linux logged restart at
120.554976 s and GCDD saved context. USB monitoring saw Fastboot
162.704 s after the host boot request with no observed B re-entry.
Before selecting A, B retries fell from three to two and A stayed at
three. Stock A matched the preflight baseline with SurfaceFlinger
running and the Composer service present.

###### Offline D1 Composer v73 publication boundary

The last Composer marker at 50.101992 s is the call instruction.
About 11.9 s remained in the capture. The 27 matching Binder rows
contain only three system opens. Init's service PIDs identify them
as servicemanager (33.901410 s), SurfaceFlinger (50.118691 s) and
bootanim (50.373784 s). Composer used vendor Binder for displaycolor.
It has no observed system open on any traced thread. A successful
vendor registration does not provide the system manager.

Compared the HAL, system libbinder_ndk and libbinder, restricted
init.rc, property contexts and precompiled policy against the system
and vendor EROFS images in the transferred payload. The HAL calls
AServiceManager_addService through the PLT at 0x106ab0. Its next
instruction at 0x106ab4 preserves w0 for the return probe. The NDK
wrapper rejects null arguments early. Otherwise it gets the default
manager before converting the name and Binder object and calling
the virtual add method. v73 cannot establish that a publication
transaction reached servicemanager.

Two repeatable waits precede a first system open in this D1 build.
Neither was instrumented in v73.

* System libbinder defaultServiceManager at 0x64030 uses nested
  call_once callbacks through 0x98ac0 and 0x74b10. If
  servicemanager.installed (default true) is true, the callback
  waits for servicemanager.ready=true in 1000 ms intervals. False
  returns log and loop at 0x74fa0. Init observed readiness at
  33.910988 s. The earlier property relabel warning at 33.812122 s
  does not measure Composer's read. Both properties map to
  servicemanager_prop. The packaged policy allows the expected
  hal_graphics_composer_default domain to read and map that type.
* When installed, selfIfKernelBinderEnabled checks /dev/binder
  with access(R_OK) before ProcessState opens it. A failure returns
  null and selects the RPC path at 0x74fa4. The restricted rc
  declares no /dev/socket/rpc_servicemanager listener. A failed
  connection can lead to a one-second sleep and retry. The fixture
  bind-mounts the mode 0666 Binder inode and the expected domain
  has binder_device read, open and ioctl permissions. There is no
  direct evidence that this check failed.

For a passive follow-up, pair by Composer TID and monotonic time.
Use the exact system inodes and check profile completeness. Record
only branch markers, booleans and signed results.

| File | D1 offsets and interpretation |
| --- | --- |
| libbinder_ndk.so | 0x23a74 and 0x23a78 bracket manager acquisition. 0x23ab8 and 0x23abc bracket virtual add, with signed w0 on return. |
| libbinder.so | 0x64080 and 0x64084 bound the outer once call on the cold path. Check installed at 0x74cd8 and 0x74de4, readiness at 0x74d58 and 0x74d5c, and the timeout path at 0x74f84. |
| libbinder.so | Check signed access results at 0x74b4c and 0x7a168. Pair RPC connect at 0xa2f0c with signed w0 at 0xa2f10 and look for sleep at 0x7509c. Sleep alone also fits a missing kernel manager. |

If access succeeds but open is absent, bracket the ProcessState
once call at 0x74b94, atfork registration at 0x7a1a0 and mutex
lock at 0x7a1b0. If manager acquisition returns, follow the virtual
add boundary before investigating the remote handler. Keep services,
policy, guard and timer unchanged. The saved trace cannot distinguish
a blocked call from a later return outside the window.

###### Offline D1 Composer v74 system Binder trace

Rebuild the static arm64 collector with `-DVND_MANAGER_GATE`.
Replace only grizzly-composer/trace-collector and
grizzly-inventory/stock-composer-trace.sh in the v73 inventory.
Use the same payload, service list, policy, nine-target guard,
50 s gate, 12 s observation window and 120 s return.

The arm script also checks the system libbinder_ndk.so digest.
The 23 additional uprobes use the shared Binder ring. Other clients
can hit these libraries before the graphics gate. Require one
successful registration per context in order before graphics, an
intact profile, complete capture and matching counts. More than
256 records makes the report incomplete. Use init's Composer PID
and the hal_publish TID and monotonic time for the sequence below.

* Pair ndk_manager with ndk_acquired. Between them sm_once marks
  the cold path. sm_resolved can also occur on a cached lookup.
* sm_installed, sm_ready and sm_recheck accept only zero or one.
  Repeated sm_wait, sm_ready zero and sm_timeout a second apart
  identify the readiness loop. A zero installed flag can skip it.
* sm_access returning -1 followed by sm_rpc, a nonzero sm_connected
  and sm_retry identifies failed RPC fallback. The access result
  alone does not give errno. Sleep alone is ambiguous.
* For kernel Binder, follow sm_process, sm_driver_access, the
  sm_atfork and sm_lock pairs, system_open and system_fd. Look
  for sm_process_done and sm_context. Cached state can skip setup.
* After ndk_acquired, pair ndk_add with signed ndk_added and
  compare with hal_published. Keep client creation and actual
  scanout separate. A missing return at cutoff remains inconclusive.

Offline verification compared all 46 archive members, the payload
digest, four unchanged images and the signed init_boot round trip.
Fixture BusyBox emitted 50 unique Binder uprobes with matching
cleanup on mock tracefs. A mismatched NDK library stopped setup.
Arm64 replay covered both retry loops, publication results, malformed
fields, gate behavior and loss. NV transport and return tests passed.
Saved v73 slot variables and vendor boot readback are offline
controls only.

###### Attended D1 Composer v74 system Binder trace

On 2026-12-19 the fresh rescue verified nine read-only, unmounted
targets on the phone and independently on the Mac. Both stages
passed the 64 MiB vendor boot readback. The fixture verified
131,027,802 payload bytes. The last NV guard check at 38.226767 s
covered five parents and nine targets.

The direct console shows init starting logd and servicemanager.
The system context registered at 38.664645 s. Init observed
servicemanager.ready=true at 38.670053 s and started vndservicemanager.
The vendor context registered at 38.713246 s. Both returned zero.
The gate acknowledged readiness at 50.007871 s before init started
pixel.graphics.allocator-aidl, vendor.hwcomposer-3, surfaceflinger
and bootanim. No storageproxyd start appears in the retained console.
The separate init exec capture reported loss or a parse failure.

The console and new DropBox entry agree on all 256 exported Binder
rows. Eleven belong to the two managers. The remaining 245 match
the allocator PID. After sm_once and sm_installed=1, 81 consecutive
sm_wait, sm_ready=0 and sm_timeout triples span 50.084505 to
50.087705 s. Entry to return took 2 to 12 microseconds with a
median of 3 microseconds. The sm_timeout marker identifies the
false branch. The requested 1000 ms interval did not elapse.

The profile was intact but the collector reported hits=4084,
written=76821, reported=256 and complete=0. The parser and export
limits both applied. The remaining writes cannot be attributed from
this prefix. No Composer thread rows survived export. Its readiness,
access, RPC fallback, publication and client creation remain unknown.
The manager's successful access and open do not answer for Composer.
Investigate the D1 WaitForProperty early returns and bound repeated
events at collection before another trial.

The timer requested restart at 120.004842 s. Linux logged restart at
120.021712 s and GCDD saved context. Fastboot appeared on USB
162.151 s after the host request. Before selecting A the B counter
went from three to two and A stayed at three. No B re-entry was
observed. Stock A matched baseline with SurfaceFlinger running and
Composer present.

###### Offline D1 v74 property wait and trace limits

The allocator's 81 failed waits took 2 to 12 microseconds each.
Init had already observed readiness. Those observations can coexist
because each process initializes its own view of the property areas.
The allocator is the only graphics caller in the exported prefix.
Do not infer Composer's state from it.

Compared both EROFS images against the v74 payload. The system and
vendor libbase.so wait code matches byte for byte from 0x19040 to
0x192df. The libc offsets below refer to the inner runtime APEX
lib64/bionic/libc.so (SHA-256
`5993e246dbad76466df543bbecbeb25ebc106981c4f44229c6fe49e69bf22fcf`).
The outer bootstrap libc is a different file.

* System libbinder sets 1000 ms at 0x74d38. In libbase, a miss at
  __system_property_find (0x1924c) leads to a global serial wait
  with a null property at 0x19234. False returns a null lookup,
  then WaitForProperty returns false at 0x19178. A found property
  with a different value takes the per-property wait at 0x190f8.
  Both paths compute the remaining duration from a steady clock.
* In Bionic, an unset initialized flag at 0x798fc makes Find return
  null. The global wait checks the same flag at 0x7a740 and returns
  false before futex if unset. A null serial area at 0x7a75c also
  returns false immediately. With a valid area or property, the
  syscall at 0x7a704 checks for ETIMEDOUT. Other errors recheck
  the serial and retry if unchanged. A missing key alone does not
  explain repeated immediate failures with a valid serial area.
* Failed process initialization explains both a missing lookup and
  an immediate false wait. The serialized reader requires a serial
  mapping at 0x78774 to succeed before setting the initialized flag
  at 0x794a4. Common libc startup continues after the init call at
  0x8a450. The packaged policy permits the expected allocator and
  Composer domains to search and stat the properties directory and
  read and map property_info, properties_serial and servicemanager_prop.
  Init's relabel warnings do not establish the clients' live labels
  or a read denial. v74 captured neither client's initialization
  result. This remains a hypothesis.

**Passive follow-up.** The runtime APEX is mounted before trace
arming. Verify its digest and match startup TIDs against init's
service PIDs. Capture signed w0 after __system_properties_init at
0x8a454 (zero or -1). For failure localization, record stat and
access results at 0x7950c and 0x79534, serialized metadata and node
results at 0x786a0 and 0x786ac, and the final boolean at 0x78744.
Keep addresses, names and property contents out of the trace.
Verify the probe sites on the actual mapped inode before drawing
conclusions from missing records.

Remove sm_wait, sm_ready and sm_timeout at source. Keep sm_installed
and mark 0x74d00 once on entry and 0x74da4 after the wait or bypass.
The failure back edge targets 0x74d30. Only interpret the second
marker as readiness when installed was true. The RPC retry jumps
back to 0x74db4. Keep its repeated access, connect and sleep events
in a separate bounded instance if needed. Reserve the existing
guarded ring for manager registration and HAL, displaycolor and
client markers. Preserve the pre-graphics gate and report loss
separately for each ring. Filtering by Composer PID after launch
risks missing startup, and filtering only at export cannot reclaim
a full ring.

Offline arm64 v74 replay used a synthetic burst of 76,821 loop
events between two initial and eight later records. Even with all
input available, the 4096-line parser and 256-record export lost
the late publication marker. Omitting the burst retained all ten
records. A control burst of 257 unrelated markers also lost the
tail. This tests the collector limits only. The 76,821 writes on
the phone cannot all be attributed to the allocator.

###### Offline D1 Composer v75 property initialization trace

Build the static arm64 collector with `-DVND_MANAGER_GATE`.
Replace only grizzly-composer/trace-collector and
grizzly-inventory/stock-composer-trace.sh in the v74 inventory.
Keep the same payload, service list, policy, nine-target guard,
50 s registration gate, 12 s graphics window and 120 s return.

Match each property sequence to the service PID in the retained
init log. Compare allocator and Composer separately with SurfaceFlinger
and the managers. The arm script checks the runtime APEX libc digest
before installing seven probes on the mounted read-only image.
They report only status or boolean results.

| Marker | D1 libc offset | Interpretation |
| --- | --- | --- |
| prop_stat | 0x7950c | Property path stat result, zero or -1. Zero alone does not establish a directory. |
| prop_access | 0x79534 | Metadata access check. Zero selects serialized contexts. Failure can select split contexts. |
| prop_metadata | 0x786a0 | Reader loaded the property metadata when one. |
| prop_nodes | 0x786ac | Context node initialization result. |
| prop_serialized | 0x78744 | Serialized initialization result. On the reader path a zero after both earlier successes points to serial mapping failure. |
| prop_contexts | 0x7947c | Result from InitContexts, one for success. |
| prop_init | 0x8a454 | Common libc startup saw zero for success or -1 for failure. |

A failed prop_init supports the immediate false path. Success alone
cannot prove the caller read servicemanager.ready. The three v74
probes inside the readiness retry loop are absent. When sm_installed
is one, pair sm_wait_enter at 0x74d00 with sm_wait_done at 0x74da4.
The retry jumps to 0x74d30, past entry. Installed zero bypasses
the wait and still reaches sm_wait_done. Missing exit at cutoff
cannot establish a permanent stall.

Both trace instances use monotonic time and disable overwrite.
Binder retains the registration gate, property setup, wait boundaries
and HAL, NDK and client markers. BinderRetry receives the two pings,
ctx_empty, ctx_lookup, sm_resolved, sm_recheck, sm_access,
sm_process_done, sm_context, sm_rpc, sm_connected and sm_retry.
Correlate by TID and embedded time since export prints startup first.
Check both summaries. The respective limits are 256 and 64 records
with 4096 input lines each. Retry overflow leaves the startup budget
intact but makes missing retry events inconclusive. Require an intact
profile and complete startup capture for startup conclusions.

Offline checks compared all 46 archive members, the signed ramdisk,
unchanged payload and four other images. Fixture BusyBox on mock
tracefs emitted 56 uprobes and three kprobes, routed 12 events to
the retry instance and rejected a different libc before arming.
Arm64 replay covered failed property setup, malformed fields, gate
refusals and a synthetic 76,821-event retry burst. Retry export
stopped at 64 with complete=0. The independent startup replay
retained hal_published with complete=1. NV transport and return
tests passed. The v74 slot capture and vendor boot readback are
offline controls only.

###### Attended D1 Composer v75 property initialization trace

On 2026-12-19 the fresh rescue verified nine read-only, unmounted
targets on the phone and independently on the Mac. Both stages
passed the 64 MiB vendor boot readback. The fixture verified
131,027,802 payload bytes. The last NV guard at 37.161790 s
covered five parents and nine targets.

Init started logd and servicemanager. System Binder registration
returned zero at 37.627322 s. Init observed servicemanager.ready=true
at 37.632930 s and started vndservicemanager. Vendor registration
returned zero at 37.709765 s. The gate acknowledged readiness at
50.009726 s before init started pixel.graphics.allocator-aidl,
vendor.hwcomposer-3, surfaceflinger and bootanim. No storageproxyd
start appears in the retained console. The separate init exec
capture reported loss or a parse failure.

The profile was intact. The direct console and new DropBox entry
match on all 97 startup and two retry rows. Each instance reported
equal hit, write and export counts with complete=1. Matching init
PIDs to main threads shows the same sequence in all seven services
including both managers. The property path stat succeeded, but
prop_access returned -1, prop_contexts returned zero and prop_init
returned -1. PID 1 earlier reached prop_serialized=1. A separate
thread at 37.567636 s passed the access check and completed
prop_init=0. The console reports context-setting permission errors
including properties_serial. The access probe gives no errno.
Check property_info visibility and labeling in the service mount
namespace before attributing the failure to permissions.

The allocator entered the readiness wait at 50.081599 s. Composer
pinged vndbinder and its context lookup returned zero. Displaycolor
registration and lookup succeeded. HAL initialization returned zero
at 50.173687 s. Composer entered publication, requested the NDK
manager and entered the wait at 50.173838 s. Both threads saw
sm_installed=1, also the default when the property is unavailable.
Neither reached sm_wait_done before the 62 s cutoff. This supports
the early false return seen in v74. Publication completion, client
creation and first scanout remain unconfirmed.

The timer requested restart at 120.004939 s. Linux logged restart at
120.024544 s and GCDD saved context. Fastboot appeared on USB
165.025 s after the host request. Before selecting A the B counter
went from three to two and A stayed at three. No B re-entry was
observed. Stock A matched baseline with SurfaceFlinger running
and Composer present.

###### Offline D1 v75 property directory access

The leading explanation is a missing directory search bit. Check
the live mode before changing policy. The v75 payload's system and
vendor EROFS copies of init, libbase, restricted init.rc, platform
and vendor file contexts and precompiled policy matched the files
used for this check.

* The running inventory script in the v75 archive starts with
  umask 077. The NV guard also sets 077. The fixture mounts private
  tmpfs on /dev with mode 0755, moves the RAM root onto / and
  execs stock init with selinux_setup. No mask reset was found
  in that handoff. D1 init dispatches the zero mask at 0x117134
  via the ueventd basename branch at 0x76bc4. The other imported
  mask call at 0xb28f0 sets 077.
* D1 init requests mkdir("/dev/__properties__", 0711) at 0xee314.
  On a fresh directory with the inherited mask this gives 0700.
  It writes property_info as root with mode 0444 at 0xee7bc.
  Libbase fchmod at 0x12790 applies the file mode explicitly.
  Init calls restorecon on the file at 0xee7fc. File read bits
  alone cannot provide search through the parent.
* SetupMountNamespaces completed at 37.474638 s after PID 1's
  serialized setup. The restricted RC binds APEX and linker
  views and has no later mount over the property path. Init
  identifies the successful reader at 37.567636 s as the newly
  forked vendor_init subcontext. All seven named services use
  non-root users. Allocator and Composer both run as system.
  Reaching prop_access proves each saw a directory because
  Bionic tests S_IFDIR at 0x79514 through 0x79520 before calling
  access on property_info with R_OK at 0x79530. This rules out
  a missing parent there. It cannot establish identical inodes
  or child visibility across namespaces.
* The expected labels are properties_device for the directory
  and property_info for the metadata. The compiled policy grants
  both graphics domains directory getattr and search, file read,
  open and map on property_info and properties_serial, and read,
  open and map on servicemanager_prop. The retained properties_serial
  AVC shows init denied relabelfrom on an already properties_serial
  file during recursive restorecon. It gives no client read errno
  or live property_info label.

An isolated Linux tmpfs replay created the directory under 077
and explicitly set the file to 0444. Root could read it. UIDs
1000, 1003 and 1036 could stat the directory but failed R_OK and
open returned EACCES. Changing only the directory to 0711 let all
three read it. This tests Unix permissions independently of D1
SELinux. Neither the live directory mode nor the client's errno
was captured on v75.

For a follow-up, sample the existing successful stat buffer at
0x7950c for directory mode, owner and inode identity in each
process. Compare with init's view and check the two labels before
graphics. If confirmed, test a directory-only mode correction to
0711 after property setup and before service starts. Preserve
the restrictive inventory mask, file labels, policy, services,
NV guard and timer. Require both clients to pass prop_access,
prop_init and the readiness wait before evaluating publication.

###### Offline D1 Composer v76 property directory diagnostic

Build the static arm64 collector with `-DVND_MANAGER_GATE` and
replace only grizzly-composer/trace-collector and
grizzly-inventory/stock-composer-trace.sh in the verified v75
inventory. Keep the payload, services, policy, permissions, NV
guard, 50 s gate, 12 s graphics window and 120 s return unchanged.

After both Binder registrations and before sending the existing
graphics release, the collector samples three fixed paths under
/proc/1/root/dev/__properties__. Match the properties pid1 rows
for the directory, property_info and properties_serial. Each
reports device, inode, octal mode, UID, GID and the security.selinux
label or an explicit error. Expected types are properties_device,
property_info and properties_serial respectively. An unavailable
label leaves that check open. No property contents are collected.

The new prop_dir uprobe is on the D1 libc nop at 0x79524 after
successful stat and the directory test. At 0x794d4 x29 is sp+144.
The stat buffer passed at 0x794f0 starts at sp. Device and inode
are 64-bit fields at offsets 0 and 8. Mode, UID and GID are 32-bit
fields at 16, 24 and 28. Only this metadata is sampled. A failed
stat skips this site. No additional client syscall is injected.

Require an intact profile and complete startup capture. For each
allocator and Composer main thread match prop_stat, prop_dir,
prop_access and prop_init to the init service PID. Compare the
directory device and inode with PID 1 before using its label as
evidence for the same object. Matching identities do not establish
identical child mounts. Root-owned 0700 with non-root service users
and failed access supports the search permission hypothesis.
A searchable mode, conflicting identities or missing labels require
further checks before any correction. Check the retry summary
separately and retain the v75 readiness and publication criteria.

Offline verification covered all 46 archive entries, signed ramdisk
readback, AVB, payload digest and four unchanged images. Fixture
BusyBox emitted 57 uprobes and three kprobes on mock tracefs with
unchanged retry routing. The wrong libc was refused. Arm64 replay
covered directory modes, malformed records, gate checks and retry
overflow. A container snapshot test used simulated labels and
access errors. NV transport and return tests passed. Live probe
installation, permissions and labels remain unverified. Any trial
requires approval, a fresh verified backup and attended return
with counters recorded before selecting A.

###### Attended D1 Composer v76 property directory trial

On 2026-12-19 the fresh rescue verified all nine read-only,
unmounted NV targets (3,392,151,552 bytes) on the phone and
independently on the Mac. Fastboot returned after USB reconnection.
A was selected before staging v76. Both stages passed the full
64 MiB vendor boot readback.

The host issued one v76 boot request. USB appeared at 23.919 s,
the fixture verified 131,027,802 bytes by 34.138 s and detached
at 35.329 s. The observer saw the fixture again at 184.142 s
and a second detach at 275.110 s. No second payload was sent.
The observer timed out at 301.300 s. The operator saw the Google
logo during recovery and later confirmed Fastboot. The subsequent
Fastboot capture before selecting A showed B still active with
one try remaining from three. A stayed at three. The two B attempts
are confirmed. The first restart path and the reason for missing
Fastboot remain uncertain.

The direct console and the only new SYSTEM_LAST_KMSG entry both
show the second boot. The NV guard covered five parents and nine
targets. Composer startup stopped at receive at 101.616327 s.
The timer requested a warm return at 120.006433 s and Linux logged
restart at 120.041178 s. Neither copy contains the first boot's
directory metadata, SELinux labels or Binder events. The payload
receipt alone cannot establish that the probes ran. Keep the
permissions hypothesis open. Stock A matched the preflight baseline
with boot complete, SELinux enforcing, SurfaceFlinger running and
Composer present. Review trace retention before another trial.

###### Offline D1 v76 property trace retention

**Recovery window.** D1 ramoops retains one previous console as
described in the [v67 investigation](#offline-d1-console-retention-after-the-v67-retry).
In a B to B to A sequence the second B can potentially read the
first console before A replaces it. The Mac saw the first fixture
detach at 35.329 s. The graphics gate and export are scheduled for
50 and 62 s on the phone's clock. The one-shot USB receiver releases
the gadget after delivery. The host observer only samples USB and
Fastboot state. Neither currently collects the later diagnostic.
The first v76 console cannot be reconstructed from the second one.

**Where to read.** In the checked v76 inventory, only the mainline
path calls check_mainline_previous_boot. That path prepares /run
and uses a read-only pstore mount. Composer skips it. Its independent
timer was armed at 1.892939 s on the second boot and ramoops console
registration was checked at 1.893836 s. Use a separate, private
mountpoint in the RAM root after verifying Grizzly B, the timer,
console and disabled module autoload, before supplier loading.
The archive includes mount, umount and timeout. Mount pstore with
ro,nosuid,nodev,noexec, inspect only console-ramoops-0, bound the
read to the 2 MiB console bank and unmount on every path. Do not
unlink records or write a partition. Registration alone does not
prove the old record is present or accessible.

**Budget check.** Each new v75 and v76 SYSTEM_LAST_KMSG entry
contained the exact final 65,536 bytes of its direct console.
Inserting bytes just after the v76 registration line left 54,299
subsequent bytes, or 11,237 bytes of space. An 8 KiB insertion
survived and 12 KiB was clipped. Only 612 bytes followed the receive
refusal line. The v75 console alone had 104 Binder-related lines
taking 9,797 bytes before adding v76 metadata or relay framing.
A size model using the two v75 service identities and client rows,
gate and summary records, six simulated PID 1 metadata and label
rows and two synthetic directory rows cost 7,450 bytes for 47 rows
with 96 extra bytes per row and 512 framing bytes. This tests space
on saved logs only. Future log traffic may differ.

**Proposed next fixture.** Give each attended trial a fresh public
diagnostic tag in the signed image, recorded on the Mac. Use a
separate per-boot identifier. The v68 timer ID depends on the
ufs-shutdown marker, absent from v76. Emit the tag before starting
the receiver. On the first boot export a compact, versioned summary
as soon as the rings freeze. Include the two init PID mappings,
directory device, inode, mode and owners, PID 1 labels or errors,
property and readiness results, profile state and both completeness
counts. Include source boot ID, sequence, row count and an end
digest. Keep the whole framed export within 8 KiB including kernel
prefixes. Mark overflow or missing fields explicitly. Keep the
original detailed trace for normal B to A recovery.

On a matching prior attempt, report re-entry immediately. Skip
another payload, graphics startup and storage bring-up. Keep the
independent 120 s return alive. Carry only strictly parsed, bounded
diagnostic fields into the new console, clearly marked as previous
boot evidence. Retain the original ID across another restart and
avoid nesting copies. Emit early for manual recovery and repeat the
same summary near the deadline if still running, deduplicating by
source ID and digest on the Mac. Do not forward arbitrary console
text. A prior tag without a complete record establishes an attempt
only. Reject stale, mixed, duplicate or truncated records. Preserve
the NV guard for normal startup. Keep failures isolated from timer
execution and treat missing evidence as inconclusive.

Test the parser and tail budget with stale and partial inputs,
multiple restarts, absent pstore and reset before export. A cold
reset, invalid ring or failure before capture can still lose the
trace. Independent host capture would require a separately tested
USB lifetime and protocol change. No device operation or fixture
change was made for this investigation.

###### Offline D1 Composer v77 prior console gate

Use the verified v76 archive as the base. Generate a fresh 32-digit
lowercase hex RETAIN_TRIAL for each attended trial, record it privately
with the image digest and compile it as a C string in both translation
units. For example, from the bringup directory:

```sh
tag=$(openssl rand -hex 16)
zig cc -target aarch64-linux-musl -static -Os -s -Wall -Wextra -Werror \
  -DVND_MANAGER_GATE "-DRETAIN_TRIAL=\"$tag\"" \
  stock-composer-exec-trace.c stock-composer-retain.c -o "$out/trace-collector"
```

Replace grizzly-composer/trace-collector. Insert the exact contents
of stock-composer-retain.sh once in the v76 /init immediately before
the fixture case beginning with handoff-only, after disabling module
autoload. Removing that block must restore the v76 /init byte for
byte. Do not replace the rest of the pinned init with a newer version.
Keep the existing return process, service definitions, SELinux policy,
permissions, trace sites, payload, NV guard and four other images.

**First boot.** The independent 120 s timer runs before the gate.
The PID 1 child has a five-second alarm, emits the trial tag and a
random boot ID, mounts pstore read-only with nodev, nosuid and noexec,
reads at most the 2 MiB prior console plus one oversize check byte,
then unmounts before parsing. Only a preceding stock Grizzly B rescue
with the five-parent nine-target guard, reader acknowledgement and
warm return markers in order permits normal startup. These markers
do not establish backup freshness. Require the usual fresh phone
and independent host checks before staging, plus staging readback
and attended Fastboot recovery. Missing console or mismatched tag,
parse failure and helper errors stop startup with the timer still
running. Do not send a second payload if USB fails to appear.

**Re-entry.** For a matching trial with a different boot ID, the
helper reads the original v76-format rows directly from the prior
console. It filters the two service PIDs, PID 1 path and label
results, client property and wait events, profile and both counts.
It emits one bounded summary early and skips supplier loading,
USB receive and Android startup. This avoids adding work to the
first graphics export or depending on a second late write.
No data partition, NV write, pstore deletion or new MMIO is needed.

Read only the grizzly-retain records in the new console for a
recovered trace. Do not count embedded Binder text as new activity.
Check the boot tag against the staged image. Require one source ID,
consecutive rows from zero and a matching end count and CRC32.
Compute standard CRC32 over the original source ID then each row
body without its sequence prefix, each followed by a NUL byte.
Another re-entry checks the framing and retains the original ID.
The CRC detects damage only. At most 48 rows fit the 8 KiB budget.
A valid frame can carry label errors or incomplete trace counts.
Apply v76 completeness and identity checks before drawing conclusions.
Missing fields, reset before export, console loss or an interrupted
relay can leave no usable trace. The timer still requires Volume
Down and manual confirmation of Fastboot. Check both retry counters
before restoring stock A even if the observer misses the return.

**Offline checks.** test-stock-composer-retain.py exercised rescue
admission, stale and mixed tags, invalid rows, overflow, truncation,
checksum failure and repeated recovery. Arm64 replay of the saved
v75 console with synthetic v76 directory and label samples produced
a 3,424-byte framed block including the simulated boot line and
kernel prefixes. It survived insertion in the saved v76 console's
final 64 KiB and a second pass returned identical source and rows.
The archived BusyBox allowed only status zero to proceed. Status
1, 2, 127 and 142 stopped startup. The signed ramdisk, AVB, payload,
46 archive members, NV transport, return tests and Binder replay
were checked offline. Live rescue marker retention, mount access,
alarm margin and recovery remain untested.

###### Attended D1 Composer v77 property directory trial

On 2026-12-19 the fresh rescue verified all nine read-only,
unmounted NV targets on the phone and independently on the Mac.
Both stages passed the full 64 MiB vendor boot readback. The v77
console matched the staged trial tag and confirmed prior rescue
evidence at 1.983987 s. The fixture verified 131,027,802 payload
bytes. The last NV guard at 37.781378 s covered five parents and
nine targets.

System and vendor Binder registrations returned zero at 38.228035
and 38.302793 s. Init observed servicemanager.ready=true at
38.233801 s. After verifying vendor registration and before releasing
graphics at 50.008940 s, the collector measured the following
through PID 1's root. Both console copies agree on all six rows.

| Object | Mode | UID:GID | SELinux type |
| --- | --- | --- | --- |
| /dev/__properties__ | 0700 | 0:0 | properties_device |
| property_info | 0444 | 0:0 | property_info |
| properties_serial | 0400 | 0:0 | properties_serial |

All seven service main threads and the vendor_init subcontext
reported the same directory as PID 1 (device 24, inode 21).
The subcontext passed access and initialization. All seven services
saw prop_stat=0, prop_access=-1, prop_contexts=0 and prop_init=-1.
The system UID allocator and Composer lack directory search under
0700. Even with search restored, the measured 0400 serial file
would still deny ordinary non-root reads. The labels match policy.
The probe does not supply the access errno or establish the modes
of individual property areas. Check creation modes and the inherited
mask before testing a fix. No permissions or policy changed here.

The allocator entered the readiness wait at 50.078671 s. Composer
registered displaycolor, initialized the HAL and entered publication
and then the wait at 50.155044 s. Neither wait exited before the
62 s cutoff. Publication completion and first scanout remain open.
The intact profile and both complete traces agree across the direct
console and the new DropBox entry (105 startup and two retry rows).
The separate init exec capture reported loss or a parse failure.
No storageproxyd start appeared in the retained console.

The timer requested restart at 120.004891 s. Linux logged restart at
120.025612 s and GCDD saved context. Fastboot appeared on USB
162.142 s after the host request with Volume Down recorded. Before
selecting A the B counter went from three to two and A stayed at
three. Stock A matched baseline with SurfaceFlinger running and
Composer present. No B re-entry was observed.

DropBox retained the exact final 65,536 console bytes, excluding
the early trial marker. Offline arm64 replay of the full console
returned recovery status 2. All 26 relay rows passed sequence and
CRC checks including both client directory samples and all six
PID 1 rows. Live recovery after a repeated boot remains untested.

###### Offline D1 v77 property creation modes

**Where the mask diverges.** The saved factory D1 init_boot matched
the pinned extraction hash. In its static first-stage /init the entry
path passes 0x325070 at 0x28c090. That branches to 0x31e250.
At 0x31e284 the argument is zero. The call at 0x31e290 reaches
the checked mask wrapper at 0x2ea270 and arm64 syscall 166 at
0x301884–0x301888 before /dev setup. This is separate from the
ueventd branch in /system/bin/init.

The v77 archive starts PID 1 with 077 and skips the factory first
stage. Its stock-composer-runtime.sh and NV guard match the checked
sources. The guard sets 077 inside a subshell. The parent already
has 077 from inventory init. The Android branch of boot_android
moves the RAM root and execs /system/bin/init selinux_setup without
resetting the mask. Exec preserves it. This predicts the live v77
modes. The actual mask at exec has not yet been sampled.

**Which files need access.** D1 init and the Bionic serialized
writer both request mkdir mode 0711. Bionic's second request at
0x786bc cannot repair an existing directory. The context loop calls
ContextNode::Open at 0x786f0. Its writer at 0x77590 and the serial
creator at 0x78724 both call map_prop_area_rw. It passes 0444 to
open at 0x78ac4–0x78acc with exclusive creation, sets the xattr
at 0x78b00 and has no corresponding fchmod. The separate libbase
metadata writer explicitly applies 0444. This explains why
property_info survived the mask while properties_serial did not.
The packaged property contexts map servicemanager.ready to
servicemanager_prop. Its file mode is predicted, unmeasured on v77.

**Offline arm64 Linux tmpfs replay.** A child inherited 077, execed
a test writer and reproduced the creation calls, including the
metadata fchmod. The last two cases changed the child mask just
before exec. After dropping supplementary groups and switching
to UIDs 1000, 1003 and 1036, each reader checked stat, R_OK, open
and denial of writes. The parent retained 077 in all cases.

| Case | Directory | Metadata | Serial | Modeled readiness area | Readable files |
| --- | --- | --- | --- | --- | --- |
| Inherited 077 | 0700 | 0444 | 0400 | 0400 | None |
| Repair directory | 0711 | 0444 | 0400 | 0400 | Metadata |
| Also repair serial | 0711 | 0444 | 0444 | 0400 | Metadata and serial |
| Handoff 022 | 0711 | 0444 | 0444 | 0444 | All three |
| Factory 000 | 0711 | 0444 | 0444 | 0444 | All three |

This exercises Unix permissions only. Separate compiled D1 policy
queries confirmed both expected graphics domains have directory
search and getattr plus read, open and map on all three expected
file types. Existing policy and per-area labels remain essential.

**Proposed next trial.** Use 022 only in the Composer PID 1 Android
branch after the final NV recheck, deadline check and successful
RAM root move and chroot, immediately before execve. Record and
require the prior mask to be 077. Restore it on unexpected state
or failed exec and use the existing failure path. Keep the change
out of inventory, rescue, the NV subshell, collector and independent
120 s timer. Retain the v77 prior-console gate with a fresh trial tag.
Avoid recursive chmod, relabeling or policy changes.

022 is the most restrictive mask preserving both requested modes.
It differs from factory 000. A 0666 control file became 0644 under
022, 0666 under 000 and 0600 under 077. This affects subsequent
creation by Android and inheriting children, including unrelated
files. Check socket availability and service startup for regressions.
Measure the exact servicemanager_prop file alongside the existing
three paths without logging values. Verify owner, mode and label,
matching client directory identities, successful access and libc
initialization, both readiness exits and HAL publication separately.
Require enforcing SELinux, the unchanged NV checks, verified return
and healthy stock A. No image or device state changed in this study.

###### Offline D1 Composer v78 Android handoff

The opt-in COMPOSER_PROPERTY_MASK runtime changes the mask only in
PID 1 after the final guard and deadline checks, root move and chroot.
It requires 0077, records the transition to 0022 on the open log and
execs stock init. An unexpected mask or failed exec restores the
original mask and takes the existing PID 1 failure path. The message
records an attempt. Require independent proof of service startup.
The mask affects later Android creations until changed by the creator.
Check unrelated sockets and service startup as well as properties.

**Rebuild.** Keep the v77 archive including its prior-console gate.
The v77 runtime reproduces byte for byte with the source at 118ae9b
and the flags below without COMPOSER_PROPERTY_MASK. Apply only the
runtime diff from the v78 handoff commit to that source to preserve
the exact timer implementation preceding the v68 shutdown diagnostics.
From the repository root with v78 set to that commit and out private:

```sh
src=device/grizzly/bringup/stock-composer-runtime.c
git show "118ae9b:$src" > "$out/runtime.c"
git diff "$v78^" "$v78" -- "$src" | patch "$out/runtime.c"
zig cc -target aarch64-linux-musl -static -O2 -s -Wall -Wextra -Werror \
  -DCOMPOSER_PROPERTY_MASK "$out/runtime.c" -o "$out/runtime"
```

Replace grizzly-composer/runtime and rebuild the collector as in v77
with a fresh tag and the v78 sources. The fourth PID 1 snapshot path
is /dev/__properties__/u:object_r:servicemanager_prop:s0, the D1
area for servicemanager.ready. Record metadata and SELinux context
or errors only. The bounded relay requires exactly one metadata and
one context record per path. Treat error records as diagnostic evidence
only. A repeated B must still suppress Composer.

**Offline checks.** The arm64 exec harness rejected 0027, restored
0077 on ENOENT and observed 0711, 0444 and 0644 after exec for creation
requests of 0711, 0444 and 0666. Snapshot tests used simulated xattrs.
A private v77 console extended with synthetic fourth-path records
relayed successfully. Missing or duplicate fourth-path rows failed
closed. Trace replay, recovery, NV transport and return checks passed.
Only runtime and collector changed across 46 archive members. The
SELinux policy, service payload, NV guard, 120 s return and four other
images remain unchanged. The signed init_boot image passed AVB checks.

###### Attended D1 Composer v78 property handoff trial

On 2026-12-19 the fresh rescue verified all nine read-only, unmounted
NV partitions on the phone and independently on the Mac. Both stages
passed the full 64 MiB vendor_boot_b readback. The host requested one
v78 boot and sent one verified 131,027,802-byte RAM payload.

**Unexpected B re-entry.** Fastboot returned to the USB observer
261.410 s after the request with three retries left on A and one on B.
The observer flagged an extra B try. The second console confirmed the
120 s return was armed and suppressed startup at 2.361797 s after
recovering the prior trace. The trial tag matched, source and current
boot IDs differed, and all 37 sequential rows passed CRC32. The direct
console and one new SYSTEM_LAST_KMSG entry agreed on all 40 retention
markers. The rows below describe the first boot. The relay omits the
original handoff message, final NV log and restart request. The reason
Fastboot was missed on the first return remains unknown.

**Property access and publication.** PID 1 saw root-owned objects
with the expected SELinux types. The directory was 0711 with type
properties_device. The property_info, properties_serial and
servicemanager_prop files were 0444 with their respective named types.
The allocator and Composer main threads saw the same directory device
and inode as PID 1. Both reported zero for prop_stat, prop_access and
prop_init, with successful metadata, node, serialized and context
checks. Both readiness waits completed.

Composer entered AServiceManager_addService for IComposer/default at
50.176437 s. Its readiness wait ran from 50.176550 to 50.176565 s.
The paired hal_published returned zero at 50.179482 s. Binder and
BinderRetry counts were complete at 157/157 and 58/58. This proves
publication in the RAM fixture. Client creation, first scanout and
the matching CRTC fence remain unverified because the recovery filter
does not retain them. Preserve those milestones in a bounded relay
before relying on another attended boot.

After recording the counters the host selected A. Stock D1 completed
boot with the preflight fingerprint, vbmeta digest, verified boot state,
enforcing verity and enforcing SELinux. Keep the attended return and
fresh backup requirements for any further trial.

###### Offline D1 Composer v79 frame retention

Start with the verified v78 archive. From the bringup directory, with
a private output directory and a fresh tag for each build:

```sh
tag=$(openssl rand -hex 16)
cat stock-composer-frame.sh stock-composer-exec-trace.sh > "$out/stock-composer-trace.sh"
zig cc -target aarch64-linux-musl -static -Os -s -Wall -Wextra -Werror \
  "-DRETAIN_TRIAL=\"$tag\"" -DFRAME_CAPTURE -DVND_MANAGER_GATE \
  stock-composer-retain.c stock-composer-frame.c stock-composer-exec-trace.c \
  -o "$out/trace-collector"
```

Replace grizzly-inventory/stock-composer-trace.sh and
grizzly-composer/trace-collector only. Keep the v78 runtime, initial
ramdisk script, prior-console gate, NV guard, 120 s return, payload,
service definitions and enforcing policy. No new MMIO or DRM client.
The script requires the exact D1 HAL already checked by Binder arm.
After module loading it locates output 0 by the stock BE action and
GIA input 4 at f46e020. Never assume a fixed Linux IRQ number.

**Capture.** A separate non-overwriting 4096 KiB per CPU mono ring
records TGIDs from before Android starts until the existing graphics
window closes. Check the five ordered frame rows in the direct log or
the CRC-verified relay. Match the HAL main PID at hal_init with
vendor.hwcomposer-3 from init. Independently require successful
publication and complete Binder and BinderRetry records.

* client tracks the first client_create worker. Path 1 means the
  same thread reached client_ok, 2 and 3 mark error branches A and B,
  and 0 means no paired outcome. This tests status construction only.
* mode tracks the first successful ordinary mode submission observed
  at D1 HAL offsets 0xa4af8, 0xa529c and 0xa52a0 on one thread.
  Require a nonzero MODE_ID, ALLOW_MODESET, no TEST_ONLY and a zero
  return. The cleanup site is excluded. Zero timestamps mean absent.
* fence requires exactly one non-null kernel mode blob and one vs-drm
  CRTC output-0 out-fence initialized inside that submission. Match
  timeline, context and seqno. A later commit cannot replace the first.
* irq reports the matching signal inside a handled output-0 IRQ on
  the same CPU and interrupted thread as the existing pending sample
  at dc_hw_get_be_interrupt+0x98. Require bit 0 before the signal.
  A blocking call can return after the signal.
* end reports event counts and the earliest observed bit-0 sample
  inside the selected IRQ independently of the commit. Require joined=1
  for frame-start evidence tied to that mode. This cannot prove visible
  pixels or delivery of the client to SurfaceFlinger. Check timestamp
  order before relating the mode to client creation. A missing match
  within the 12 s graphics window is inconclusive.

A missing HAL identity, malformed trace, counter loss or unavailable
capture produces frame unavailable. The relay accepts that diagnostic
or exactly five ordered rows with the expected PID. Preserve the v77
identity, CRC and size checks. Never interpret a relay as new activity.

**Offline evidence.** Native and arm64 replays exercised both signal
orderings, test-only and failed calls, duplicate fences, mismatches,
missing pending or exit, dropped events and damaged relays. Extending
the 37 recovered v78 rows with five synthetic frame rows used 6687
of 7680 budgeted bytes and preserved all 42 rows through another
relay. The packed BusyBox emitted the probe definitions on mock tracefs.
Archive comparison, signed ramdisk readback, AVB, image checksums,
NV transport and return tests passed. Live probe availability and
scanout remain unverified. Require fresh approval, a new verified
nine-partition backup and attended recovery before testing.

###### Attended D1 Composer v79 stopped at UFS lane setup

On 2026-12-19 the fresh rescue and independent Mac checks verified
all nine read-only, unmounted NV partitions (3,392,151,552 bytes).
Both staging checks matched the full 64 MiB vendor_boot_b readback.
The prior rescue gate passed at 1.976627 s. One B try was consumed.

The direct console and one new SYSTEM_LAST_KMSG entry matched the
v79 tag and UFS evidence. All four UIC records were present with
zero loss and no missed probes. D1 dispatched DME_SET 0x1560=2 at
2.754359 s and sent it at 2.754367 s. The result was -110 at
3.260025 s, 505.658 ms after send. The asynchronous scan failed.
At 3.548116 s the IRQ probe saw status 0x400, enable 0x470, cmd 0
and arg1 0, 288.091 ms after the timeout. CPU 0 logged an unhandled
interrupt. As in the v62 retry, this cannot date the initial status
assertion or establish the cause of the delay.

Inventory stopped incomplete at 22.819571 s with all nine labels
missing from discovery. No verified USB endpoint appeared and no
payload transferred. The trial did not reach the new frame probes,
client creation, scanout or CRTC fence matching. The timer requested
warm return at 120.006018 s with outer binds unverified. Fastboot
reported two B tries remaining before selection of A. Stock D1 A
completed boot with the preflight fingerprint, vbmeta digest, verified
boot state, enforcing verity and enforcing SELinux. A further trial
requires fresh approval and a new verified backup.

###### Attended v79 retry stopped in backup rescue

On 2026-12-19 the unchanged v79 bundle passed host verification.
Only the backup rescue was staged and booted. Its full 64 MiB
vendor_boot_b readback matched. Neither USB discovery window saw
a reader. No fresh backup was created, so the host did not stage
or boot the Composer fixture or send a payload.

The direct console and one new SYSTEM_LAST_KMSG entry agreed.
The rescue logged a UIC command 2 timeout at 2.112808 s and
asynchronous scan failure (-110) at 2.114171 s. Its first dump
showed IS=0x400, IE=0x470 and command words 2 / 0x15600000 / 0 / 0.
CPU 0 logged an unhandled 0x400 interrupt at 2.453285 s, 340.477 ms
after the timeout message. The next dump showed IS clear. Both
dumps match the corresponding registers from the original v79
trial. This reproduces the failure without the v79 frame probes.
The log interval does not measure IRQ delivery latency. Neither
dump identifies when the bit first asserted.

Inventory reported all nine labels missing and stopped at 21.610847 s.
The no-host timer requested restart at 180.857168 s. Fastboot showed
two B tries remaining before the host selected A. Stock D1 A completed
boot with the preflight fingerprint, vbmeta digest, verified boot
state, enforcing verity and enforcing SELinux. All v79 display checks
remain pending a separately approved trial and fresh verified backup.

###### Offline comparison of both v79 UFS stops

Both boots failed on the first DME_SET of 0x1560 to 2, before
the block inventory could finish. The second boot ran only the
backup rescue. Its full vendor_boot_b readback matched the rescue
that backed up the phone immediately before the first v79 boot.
It also matched the v73 rescue that reached the nine-target guard.
The two failing bundles share byte-identical boot.img and
vendor_kernel_boot.img. The failure can occur without Composer
or the v79 probes. A missing USB reader alone cannot identify it.

The retained direct consoles for v70, v71, v72, the v73 retry
and v74 through v77 each contain two successful lane writes and
a completed five-parent, nine-target guard. All eight and the v79
fixture have complete UIC exports with zero lost, omitted or
malformed rows and zero misses across seven probes. These are
selected storage controls. Other commands or later stages can fail.

| From uic_sent (µs) | To uic_irq | To uic_read_result |
| --- | ---: | ---: |
| First lane, eight controls | 17–7,351 | 34–7,368 (0) |
| Second lane, same controls | 7–9,007 | 18–9,031 (0) |
| First lane, v79 fixture | 793,749 | 505,658 (-110) |
| Backup rescue retry | No probe | No probe |

Every first-lane control saw IS 0x400, IE 0x470, command 2 and
a zero ARG2/ARG3 reply. The detailed v64 control reached parent
INTID 410 at +130 µs, IRQ 365 at +133, UFS entry at +135 and
uic_irq at +142. On v79 the status probe came 288,091 µs after
the failed result with command 0 and no reply. D1 clears the
active slot at Image offset 0xeb39f4. The handler acknowledges
status at 0xebb61c before checking that slot. A late interrupt
can therefore clear the bit without completing the original wait.

On the separate printk clock, the first pending/enabled dump
preceded the CPU 0 unhandled warning by 287.736 ms on v79 and
340.099 ms in rescue. Both dumps followed timeout. Neither
timestamps assertion, parent entry or the first handler read.
The intervals from the ufs.ko load message to the warnings
(1.006 and 1.101 s) also cannot establish a link to PID 1's
one-second inventory sleep. Neither image logs that wakeup.
Extending inventory polling cannot recover an aborted async scan.

D1's built-in `ufshcd_core.uic_cmd_timeout` parameter has mode
0644 and defaults to 500 ms (Image descriptor 0x1aa7ae8, data
0x27a0bc4). The setter at 0xebcea0 accepts 500–5,000 ms. The
same word feeds ready polling (0x254468), command completion
(0xeb39c4) and power transitions (0xdca9c). A longer wait could
cover the observed 794–929 ms status probes but also changes
shutdown waits. Runtime writability is unverified. Keep sysfs
read-only during discovery and leave the timeout unchanged.

For the next diagnostic, port the existing irq-timing-v2 startup
capture to the Composer bundle. Keep the rescue minimal. Retain
the input 26 mapping, parent and leaf entries, CPU 0 activity,
first IS, expiry, slot clear and late handler exit. Bound capture
through the late parent exit so the 20 inventory sleeps cannot
overwrite the early window. Reject loss or incomplete pairing.
The host exporter passed synthetic loss tests and a 25-row replay
using v79 send, result and status times with simulated routing.
That validates parsing only. An early parent with a late first
read would localize a software delay. A late parent with other
CPU 0 interrupts continuing would narrow the search to UFS or
its route, while still leaving assertion time unknown. Preserve
the NV guard and 120-second fixture return. No new MMIO is needed.

###### Offline D1 v80 UFS lane interrupt delivery

Use the verified v79 bundle and a fresh private 128-bit tag. Repeat
the v79 collector build. Replace only these five init_boot members,
preserving their modes, owners and the rest of the signed image inputs.

| Member | Source |
| --- | --- |
| init | stock-inventory-init with stock-composer-retain.sh inserted once before the handoff-only case, after module autoload is disabled |
| grizzly-inventory/ufs-uic-trace | `irq-timing-v2` followed by one newline (14 bytes total) |
| grizzly-inventory/stock-ufs-uic-trace.sh | stock-ufs-uic-trace.sh |
| grizzly-inventory/ufs-power-trace.sh | stock-ufs-power-trace.sh |
| grizzly-composer/trace-collector | Retagged v79 collector for the prior-console check |

This is a storage-only trial. Leave the rescue unchanged. Require a
fresh independently verified nine-partition backup before staging B.
Keep both exec-trace and late-USB markers for the independent 120 s
return. Do not start a Composer sender. After successful discovery,
the existing NV guard must pass before the timing-only stop. Missing
inventory stops after trace export. Neither path starts Android on B.

The v2 trace arms before ufs.ko. It keeps the stock 500 ms UIC wait,
IRQ routing and power policy. No extra MMIO reads. Use 2,048 KiB per
CPU for the mono instance. If discovery is still pending after four
one-second sleeps, stop recording in that instance and check readback.
Keep all 20 inventory attempts and the existing dump and cleanup path.
Earlier discovery closes the trace normally. A freeze failure invalidates
the capture. A later event beyond the cutoff cannot be ruled out.

Resolve the leaf from input 26 at 0x3c272040. For each 0x1560 write
compare send, parent 410, mapped leaf action, handler entry, first IS,
acknowledgement, active slot and waiter result on the same trace clock.
On timeout also locate expiry, clear and the late parent exit. Check
CPU 0 idle and other IRQ activity across the gap. Require complete
parent pairing, no loss, no malformed records and 21 probes with zero
misses. Require both lane results for a successful two-lane control.
A single closed late path can document a failure. No software event
here timestamps the controller's original assertion.

Offline checks covered the signed ramdisk round trip, all 46 archive
members, four unchanged companion images, the prior-console gate,
the packed timing branch and synthetic IRQ delivery and loss cases.
The packed BusyBox also exercised early discovery, freeze failure,
missing inventory, an NV refusal and capture failure with a passing
guard. Hardware timing and the return still need an attended trial.

###### Attended v80 UFS delivery result

The fresh rescue verified all nine unmounted read-only NV targets
against independent host hashes. Both 64 MiB vendor_boot_b readbacks
matched. The capture-only boot confirmed the prior rescue and armed
the 120 s return. No Composer payload was sent. Direct ramoops and
the single new SYSTEM_LAST_KMSG entry matched the private trial tag
and UIC rows. All 10,289 entries parsed, 104 were selected, both
parent pairs closed and all 21 probes reported zero misses. The NV
guard passed for five parents and nine targets at 6.463 s.

CPU 6 sent both DME_SET writes of 2 to 0x1560. CPU 0 handled input
26 through INTID 410 (IRQ 69) and leaf IRQ 365. The mono deltas
below are microseconds from each uic_sent probe.

| Write | Parent | Leaf | Handler | First IS | Reply | Handler exit | Result |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| First | 3 | 7 | 8 | 12 | 28 | 34 | 40 |
| Second | 4 | 7 | 8 | 13 | 30 | 35 | 43 |

Both first reads showed 0x400. Each active command received zero
ARG2 and ARG3 before slot clear and returned zero. Each window had
two CPU 0 idle transitions and no other action entries. This adds
a successful control. The v79 lane delay did not recur.

The return request at 120.005867 s preceded a 0xd085=1 timeout
at 120.544771 s and an unhandled 0x400 on CPU 0 at 120.545679 s.
The startup trace had closed, so those log times cannot localize
the shutdown delay. Fastboot reported Volume Down and two B tries
remaining from three. The USB observer marked continuity inconclusive
because this mode has no Composer gadget. Stock D1 A booted with
the original fingerprint and vbmeta digest, verity and SELinux
enforcing. Keep the 500 ms wait unchanged.

###### Offline Fastboot return comparison through v80

Compare the saved Mac timelines with the raw Fastboot captures taken
before selecting A. Times below are seconds since the host boot request,
on the Mac monotonic clock. They measure detection, including any cable
reconnection. They do not measure key sampling or firmware latency.

| Boot | Host evidence | Recovery evidence |
| --- | --- | --- |
| First v73 rescue | Backup verified. No Composer boot request or fixture timeline. | A later rescue had no host probe and restarted at 180.907 s on its kernel clock. Android recorded slot fallback. The next preflight showed zero B tries. |
| v76 | Fixture detached at 35.329 and reappeared at 184.142. Observer expired at 301.300. | Later Fastboot capture showed `DBL request` and one B try left. Only the second console survived. |
| v78 | Fixture detached at 35.71. No repeat USB fixture before Fastboot at 261.410. | `DBL request`, one B try left. Distinct boot IDs and 37 CRC-checked rows confirm re-entry. The gate suppressed the second startup. |
| v72, v73 retry, v74, v75, v77, v79 and v80 fixtures | First Fastboot detection at 162.14–165.03. | All seven reported `vol down pressed` and two B tries left from three. |

One host boot request consumed two tries on both v76 and v78. The
counters and second consoles rule out a mere delay in Mac enumeration
as the whole explanation. USB reappearance alone misses v78. Its
second console ends at 10.978 s without a restart marker. The operator
recovered v76 after seeing the Google logo. The final entry reason
describes recovery only. No first-reset firmware log or button-state
record survives for any of the three misses. The v73 retry and v80
both reached Fastboot on one try despite shutdown UFS timeouts.
Changing the UIC wait would not address the evidence here.

An earlier D1 guard log shows a warm reset followed by an automatic
cold reboot before Volume Down entry. A gap in key coverage across
those stages is plausible but unproven. Before another Composer test,
prefer a separately approved attended return check without a payload.
Record the cue, confirmed hold, screen transitions and host sightings
on one clock. Hold Volume Down continuously until Fastboot is visible,
including through a logo or black screen. If visible without USB,
release the key and reconnect once. Never send a second payload.
Restore A immediately on recovery. Preserve the bootloader reset
history after stock A starts if available. Compare the first reset
and key decision with a single-try return before changing boot policy.

The passive observer now records the exact `DBL request` reason as
`dbl request` and still marks that return inconclusive. Other unknown
strings stay redacted. The one-try warning uses the existing bounded
snapshot and issues no slot command.

###### Attended Fastboot return check after v80

The 2026-12-20 rescue passed the full 64 MiB vendor_boot_b readback
with stock A selected. One B boot ran. No verified USB reader appeared,
so no fresh backup was taken. The host did not stage or start v80.

**Mac observations.** Times in seconds from the rescue boot request.
Button and screen rows timestamp the host cue or recording of an
operator reply. They include messaging delay and do not measure key
edges, display refresh or the bootloader's sampling window.

| Seconds | Event |
| ---: | --- |
| 0.420 | First sample without the Fastboot device |
| 55.164 | Operator reported Google logo then black, still black after one USB reconnect |
| 132.635 | Volume Down cue |
| 159.497 | Operator confirmed holding Volume Down on a black screen |
| 222.316 | Last of 443 consecutive samples without the tracked USB devices |
| 222.816 | First configured Fastboot USB sample on return |
| 223.398 | Host Fastboot tool detected the phone |
| 223.729 | Stock A selected and verified |
| 239.396 | Operator reported black directly to Fastboot and button released |
| 254.488 | Stock A boot request |
| 277.678 | Stock A health check complete |

The pre-selection return snapshot reported `vol down pressed` and
two B tries left from three. The confirmed hold preceded USB return
by 63.319 s on the host timeline. There was no reported reconnect at
return. This provides a single-try rescue control. It does not explain
the missed first returns or test the 120 s Composer timer.

**Storage.** The direct console and one new SYSTEM_LAST_KMSG agreed.
The rescue armed its 180 s timer at 0.943235 s of kernel uptime.
DME_SET `0x1580=2` timed out at 2.176901 s. The first dump showed
IS/IE 0x400/0x470 and command words 2 / 0x15800000 / 0 / 0. CPU 0
reported an unhandled 0x400 at 2.529151 s. The following IS was zero.
These logs cannot date the original assertion. All nine labels were
missing. Inventory stopped at 21.672021 s. With no host probe, the
rescue requested restart at 180.945921 s and GCDD reached restart
at 180.953291 s. Keep host and kernel timebases separate.

D1 ufs.ko calls ufshcd_dme_set_attr at 0xa588 for 0x1580 and
branches away on error at 0xa58c before the 0x1560 call at 0xa5a4.
The v80 timing filter only opens a lane window for 0x1560. A future
tracer needs separate selector matching for both writes. The rescue
itself carried no v80 timing probes.

**Firmware control.** The private board boot log shows one B Linux
handoff between selection of B and restoration of A. After the GDMC
warm reset (0xcafe), ABL logged ramdump disabled and rebooted. DBL
forced DRAM training on the cold boot following that warm boot.
Training took 19.22 s. ABL reported Volume Down at 20.643911 s on
that cold boot's clock. This explains a substantial delay before
Fastboot on a successful return. Keep holding through the black
screen. The log does not show the exact key sampling instant.

DBL reported a decrement from two B retries to one early in that
cold boot. Later, both ABL's Fastboot response and the independent
host capture showed two remaining before selection of A. Do not infer
a second Linux entry from a DBL decrement alone. Use the actual
pre-selection Fastboot count and boot evidence. If Fastboot reports
one B try left, select and verify A immediately.

Stock A completed boot with the original D1 fingerprint, vbmeta digest
and verified boot state, with verity and SELinux enforcing. Another
trial needs separate approval and a fresh verified backup.

###### Offline comparison of both D1 lane attributes after v80

The earlier tables count the first and second **observed 0x1560**
commands in a boot. There is also an earlier 0x1580 command. In
D1 ufs.ko, ufs_google_link_startup_notify sets up a local DME_SET
of 2 for each selector. The calls to ufshcd_dme_set_attr at 0xa588
and 0xa5a4 use 0x15800000 and 0x15600000 respectively. The nonzero
branch at 0xa58c bypasses the second call. Both errors converge at
0xa698 with the failing attribute, before power mode 0x44 or 0x88.
Thus a 0x1560 failure on this path follows a successful 0x1580.
The return-check rescue stopped one command earlier.

| Retained startup errors | Count | Timeout message to CPU 0 warning |
| --- | ---: | ---: |
| 0x1580, return-check rescue | 1 | 352,250 µs |
| 0x1560, through the v62 retry | 6 | 108,065–415,470 µs |
| 0x1560, v79 fixture and retry rescue | 2 | 288,113 and 340,477 µs |

For all nine, the first dump after timeout showed IS/IE 0x400/0x470,
command 2, the corresponding shifted selector and zero ARG2/ARG3.
The CPU 0 warning reported unhandled 0x400. On the last three boots,
IS was still set 357–378 µs after the timeout message and clear in
the dump following the warning. These printk intervals overlap.
They cannot date hardware assertion, establish a successful command
reply or distinguish controller delay from interrupt delivery delay.
A defect specific to the 0x1560 write cannot explain all nine.

**Positive controls.** In v63, both v64 runs, v65 through the first
v67, v68, v69 and v80, all nine complete timing exports had 21 probes
with zero misses. The pre-dispatch history contains the CPU 0 IRQ
probe for command 2 with 0x15800000, IS/IE 0x400/0x470, a present
slot and handled exit. The first 0x1560 dispatch followed that
0x1580 status probe by 22–44 µs. This is a gap between probes.
The 0x1580 send time was filtered out. First 0x1560 send to result
took 30–1,740 µs with return zero. Later 0x1560 IRQs used 0x171ef5.
The D1 kernel also builds 0x1580 and 0x1560 commands at Image offsets
0xeb4dc0 and 0xeb4ea8. Preserve phase and occurrence alongside the
selector rather than treating every write as initial link setup.

**Diagnostic fix checked offline.** The current lane filter and both
export paths match only 0x15600000. A private BusyBox replay widened
the filter to cmd 2 and either exact selector, tracked the selector
from dispatch to result and kept the late interrupt window open for
a cleared slot. Test an early 0x1580 timeout alone, a 0x1560 timeout
after 0x1580 succeeds, and two successful pairs. Reject mismatched
results, missing sends, missing success replies and unclosed parents.
Keep explicit zero-command IRQs after expiry. Never assign those to
a new command by selector alone.

With four separated synthetic windows and 240 input rows, 16 rows
of context per side selected 208 rows, exceeding the 192-row cap.
Eight per side selected 144 and retained all four dispatches, sends,
IRQ probes, replies, results and parent exits. A larger in-window
burst still failed closed. Check each lane independently and require
the mapped parent to close in the exported evidence. This replay
does not validate live filters, buffer capacity or probe timing.

Keep the stock 500 ms wait, IRQ routing, rescue, NV guard and return
policy unchanged. Do not retry a write with an outstanding completion.
A future timing fixture should cover both selectors using the existing
probes and compare parent, leaf, handler entry, first IS and slot clear
on one clock. It cannot observe an earlier failure in a separate
unmodified backup rescue.

###### Offline D1 v81 dual lane delivery

Start from the verified v80 bundle. Repeat its collector build with a
fresh private 128-bit tag. Replace only grizzly-composer/trace-collector
and grizzly-inventory/stock-ufs-uic-trace.sh in init_boot. Repack and
verify as for v80. Keep the irq-timing-v2 marker, stock 500 ms wait,
NV guard, four-sleep capture cutoff and independent 120 s return.
Require a fresh independently verified nine-partition backup before
any B trial. No Composer sender. The separate rescue is unchanged.

Only standalone delivery widens the command 2 filter to 0x15800000
or 0x15600000. Use the existing 21 probes and eight rows of context
per side within 192 rows. Read attr and occurrence in the CPU 0
summaries alongside the chronological lane index. Compare the first
0x1580 and following 0x1560 using the v80 delivery checks above.
Keep later occurrences separate and check IE and surrounding power
events for phase. A complete capture can document an early failure
with no second write. Require both startup results to be zero for a
successful control. A late cmd=0 after expiry is evidence of a cleared
slot. It cannot identify the original selector by itself.

Offline verification covered all five image hashes, AVB, the two
changed members out of 46, the stock timeout word, guard failure,
missing inventory, re-entry and freeze paths. Packed BusyBox replay
covered either timeout, four separated successes (144 selected rows),
wrong selectors, missing replies or parent exits, overflow and the
unchanged shutdown filter. Live filter acceptance and timing remain
untested.

###### Attended v81 dual lane delivery result

The rescue verified all nine read-only, unmounted NV targets on the
phone and independently on the Mac. Both 64 MiB vendor_boot_b
readbacks matched. The capture-only boot confirmed the prior rescue.
Direct ramoops and the new SYSTEM_LAST_KMSG entry matched the trial
tag and UIC rows. All 9,787 records parsed, 128 were selected, all
four parent pairs closed and all 21 probes reported zero misses.
The NV guard passed with five parents and nine targets at 6.471 s.

CPU 6 sent each DME_SET of 2. CPU 0 handled input 26 via parent 410
(IRQ 69) and leaf IRQ 365. Times are µs after each uic_sent.

| Selector | IE | Parent | Leaf | Handler | First IS | Reply | Handler exit | Result |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 0x1580 | 0x470 | 163 | 166 | 168 | 173 | 190 | 196 | 203 |
| 0x1560 | 0x470 | 2 | 5 | 7 | 10 | 22 | 26 | 42 |
| 0x1580 | 0x171ef5 | 11 | 14 | 16 | 21 | 36 | 43 | 51 |
| 0x1560 | 0x171ef5 | 129 | 133 | 134 | 139 | 156 | 162 | 169 |

All first IS values were 0x400. Each reply matched the selector,
with zero ARG2, ARG3 and waiter result. Parent entry to result took
40 µs in all four cases. The variation preceded parent entry in
this control. The trace cannot timestamp hardware assertion or
explain the intermittent 500 ms failures.

The timed return was requested at 120.005030 s. The clock timeout
on hsios_gpio_ref_clk recurred at 120.028191 s without a logged
0xd085 timeout. Restart readiness followed at 120.038186 s.
Fastboot appeared on USB 162.5 s after observer start and reported
Volume Down and two B tries remaining from three. USB continuity
was inconclusive without a Composer gadget. Stock A booted with
the original D1 fingerprint and vbmeta digest, verity and SELinux
enforcing. A new backup is required before another B trial.

###### Offline pre-interrupt comparison after v81

Use the mono uic_sent probe as zero. Match each active selector to
its response and the CPU 0 parent 410 enclosing the mapped IRQ 365
action. A previous parent may exit between dispatch and send, as for
the second v81 0x1580. Do not assume adjacent rows or pair by
timestamp alone. The following 20 successful writes in nine captures
(v64 twice, v65 through the first v67, v68, v69, v80 and v81) have
complete exports and zero misses across 21 probes. Only v81 retained
sends for both selectors. Ranges are µs, grouped by the interrupt enable value.

| Selector | IE | Writes | Send to parent | Parent to result |
| --- | --- | ---: | ---: | ---: |
| 0x1580 | 0x470 | 1 | 163 | 40 |
| 0x1560 | 0x470 | 9 | 1–133 | 29–41 |
| 0x1580 | 0x171ef5 | 1 | 11 | 40 |
| 0x1560 | 0x171ef5 | 9 | 4–259 | 37–44 |

Parent to UFS entry took 3–7 µs and parent to first IS 6–11 µs.
In all eleven windows with send to parent of 129–133 µs, the first
recorded CPU 0 idle transition was 117–121 µs after send and 11–14 µs
before parent entry. This correlation cannot identify wake latency.
The first v81 0x1560 had its first idle event 39 µs **after** parent
entry. The v66 first idle event preceded send by 3 µs.

**Failure bounds.** Compare startup only. Across eight 0x1560
failures, the pending IS/IE dump to CPU 0 unhandled warning spans
107,709–415,099 µs on the printk clock. The single 0x1580 failure
falls inside that range at 351,893 µs. Eight logs were rechecked
directly. The 3.204799 s case uses the retained
[earlier table](#offline-d1-cpu-0-interrupt-delivery-comparison)
and saved analysis because its original excerpt was unavailable.
Both selectors were pending and enabled by the dump. None of these
failures records parent entry. The three timed 0x1560 failures
reached the post-IS/IE probe 793,749–928,851 µs after send with a
cleared command. No such send interval exists for the failed 0x1580.
Do not apply control handler durations to failures or combine clocks.

D1 stores first IS and a timestamp at HBA offsets 0x2b0 and 0x2b8
(Image 0xebb574–0xebb57c). The last-interrupt print loads that pair
at 0x3ffd7c and 0x3ffd8c without a selector. It cannot date assertion
or exclude a handler delayed before the stores.

**Fix the measurement first.** The current CPU 0 summary covers
dispatch through result or late exit. In a private packed BusyBox
replay, moving just the middle of three idle transitions across
parent entry produced byte-identical exports. A prototype snapshot
at candidate parent entry, selected at the mapped UFS action,
distinguished two versus one pre-parent transitions in that replay.

For a follow-up, retain the last idle state at send (unknown if
missing), then count idle entries, exits and other IRQs with first,
last and longest quiet interval up to the matching parent. Split at
expiry if it comes first. Keep unmatched parents and overlapping
handlers inconclusive. Preserve cleared-slot evidence and require
the parent to close. Reuse existing events without new MMIO. No
evidence supports changing CPU idle, routing, the 500 ms wait or
retrying either write while a completion might still arrive.

###### Offline v82 CPU 0 activity around UFS interrupt delivery

Start with the checked v81 images. Repeat the v81 repack with a fresh
private collector tag and the updated stock-ufs-uic-trace.sh. Keep
irq-timing-v2, both lane filters, the 21 probes, 192 selected rows,
four-window limit and existing CPU 0 tracepoints. No new MMIO or
routing changes. Retain the stock 500 ms wait, NV guard, capture
cutoff and independent 120 s return. No Composer sender. A B trial
requires a fresh independently verified nine-partition backup.

Use the phase rows only after a complete export with zero misses
and matching parent exits. Group by lane, attr and occurrence.
The provisional boundary is parent 410 entry. Require the mapped
input 26 action and UFS entry on that same CPU. Reject unmatched
or overlapping candidates during the window. An earlier parent
exit between dispatch and send is not a new entry.

| Part | Start | End |
| --- | --- | --- |
| pre_parent | Lane send probe | First parent entry or earlier waiter expiry |
| expired_wait | Expiry before parent, if any | Parent entry |
| post_parent | Parent entry | Wait result on success or late absent-slot handler exit on timeout |

Expiry during the handler stays in post_parent. Check the original
expiry and slot rows for ordering. Each interval reports the last
observed CPU 0 idle state at its start (numeric state, awake or
unknown), counts of other IRQ actions and idle entries and exits,
and first and last activity offsets in µs (-1 if empty). The longest
gap includes both boundaries. An empty interval of activity has a
gap equal to its duration. Silence cannot prove masking or date
hardware assertion. The older cpu0 totals start at dispatch and may
include activity before send.

Packed BusyBox tests distinguished the two previously identical
idle replays and covered early and late parent entry, missing or
overlapping parents, both selectors, loss, budget and shutdown
filters. Replaying the saved v81 selected rows with a reconstructed
mapping reproduced pre-parent durations of 163, 2, 11 and 129 µs
and four 40 µs post-parent intervals. Individual CPU 0 events were
not retained in v81, so this checks timing boundaries only.
Offline checks also covered the kernel timeout word, guard rejection,
incomplete inventory, freeze and re-entry paths, AVB and all five
hashes. Only the helper and collector changed in the 46-member
archive. Live capture remains untested.

###### Attended v82 backup rescue stopped at UFS NOP OUT

The rescue passed the full 64 MiB vendor_boot_b readback. The first
Mac USB discovery pass failed parsing an IORegistry property list.
A fresh discovery pass during the same rescue found no reader, even
after reconnection. Direct ramoops and the new SYSTEM_LAST_KMSG
entry agree on the phone-side failure.

| Rescue time (s) | Event |
| ---: | --- |
| 2.132767 | ufshcd_verify_dev_init reported NOP OUT failure -11 |
| 2.143297 | HC PSM transition to 0x11 timed out with status 0x10 |
| 2.143326 | ufshcd_async_scan returned -11 |
| 21.519104 | Inventory incomplete with all nine labels missing |
| 180.829571 | No-host timer requested restart |

The storage failure prevented reader startup independently of the
host parsing error. No lane attribute failure was logged. The HC
PSM message followed the NOP error and cannot establish its cause.
The rescue has no v82 phase probes. No fresh backup was created
and v82 was neither staged nor booted. Fastboot showed two B tries
remaining. Stock A was selected and Android completed boot with
the original fingerprint and vbmeta digest, verity and SELinux
enforcing. A retry requires separate approval and a fresh backup.

###### Offline D1 NOP OUT comparison after the v82 rescue

The rescue boot kernel matched the saved D1 kernel and the
vendor_kernel_boot ramdisk contained the same ufs.ko bytes.
The direct console and new DropBox record agree. This failure
occurred after lane setup. The Google workaround success message
at 1.574101 s follows both lane writes and the automatic power
request. The v79 fixture, v79 retry rescue and post-v80 return
rescue stopped before that message.

| Interval from workaround log | Time |
| --- | ---: |
| ESI configured, first v64, v65, v69, v80 and v81 controls | 10,493–13,600 µs |
| SCSI host registration, same controls | 10,625–13,697 µs |
| Final NOP error, v82 rescue | 558,666 µs |

These are printk milestones across different fixtures. The last
interval includes setup, retries and cleanup. It is not a measured
interrupt latency. No ESI or MCQ configuration was logged in this
rescue. The HC PSM warning followed the NOP error by 10,530 µs.
The scan returned the original -11 another 29 µs later.

**What -11 means here.** Image offsets below are for this D1 build.

- The initial async scan passes 1 at 0xebc2ac. That flag reaches
  0xebe75c and skips the re-enable path. Verification at 0xebe774
  precedes the normal MCQ enable calls at 0xebf39c or 0xebf3a8.
  The code order and missing configuration logs support the legacy
  transfer path. The rescue did not sample the live mode flag.
- The host allocation initializes 50 at 0xeb8f44–0xeb8f48 and
  returns the HBA at allocation +0x9a8. The verifier loads the
  same word at HBA +0x9e8. Ten type-zero calls from 0xec0090
  through 0xec01b0 stop early on success or -110. A final -11
  therefore reached the tenth attempt. Earlier individual results
  are unknown. The default 50 ms converts to 13 ticks at 0xf5ef4.
  This is separate from the 500 ms UIC wait.
- The legacy send sets the outstanding bit and rings the transfer
  doorbell (+0x58) at 0x3bbf90–0x3bbfac. A zero completion wait
  at 0x3bc310–0x3bc314 leads to clear at 0x3bc37c. The clear
  helper writes +0x5c and polls +0x58. With clear successful
  and the tag still outstanding in software, 0x3bc430–0x3bc45c
  drops the waiter, removes the bit and returns -11 (EAGAIN).
  An already removed tag takes a one-tick recheck. The MCQ
  cleanup branch can also return -11. A successful clear alone
  cannot establish whether the device had already responded.

**Shared interrupt path, unproven shared cause.** D1 ufshcd_intr
reads IS and IE and acknowledges enabled status before dispatch.
Lane commands use bit 10 (0x400) at 0xebb684. Legacy transfers use
bit 0 (0x1) at 0xebba28/0xebba40 and call 0xebdf48. That path
reads the doorbell at 0xebdfb0 and reconciles it with outstanding
tags. The device command completion uses HBA +0x9a0 at
0x122aac–0x122adc. Either path could be delayed before the same
handler. The lane failures showed pending enabled status after
expiry and a later CPU 0 warning. Here there is no corresponding
pending dump, IRQ timing, tag history or late warning. Transfer
noncompletion and delayed servicing both remain possible. Do not
assign a Linux IRQ number from a different boot.

**Next discriminator.** The current lane exporter opens on DME_SET
and its status filter (0x470) misses a pure bit 0. An unchanged v82
run can test the lane windows only. For a separate offline diagnostic,
check probe availability and retain up to ten NOP attempts by tag
and occurrence. Confirm queue mode and timeout argument. Correlate
the existing doorbell write, parent and mapped leaf, first IS,
pending mask before acknowledgement, existing doorbell read,
completion, wait return, clear result and outstanding-bit test.
Include CPU 0 activity on the same mono clock and reject losses or
ambiguous pairing. A doorbell first seen clear after software clear
does not date a device response. Keep the rescue and NV gate intact.
No extra MMIO, retry loop, timeout increase or IRQ change is justified.

###### Offline v83 D1 NOP OUT timing

Use the verified v82 capture image as the base. Replace init with the
current inventory init including the retention gate, refresh the private
collector tag, set the marker to irq-timing-v4 and append stock-ufs-nop.sh
to stock-ufs-uic-trace.sh with a separating newline. For a fresh pack add
`--ram-composer-nop` to `--ram-composer-uic-delivery` without shutdown
tracing. This selects 21 NOP probes in place of the lane probes. Leave
the backup rescue unchanged. A trial requires a fresh independently
verified nine-partition NV backup. No Composer sender or service startup.

Keep the stock 50 ms default per NOP attempt, stock retry decisions,
500 ms UIC timeout, freeze after four inventory sleeps, NV guard and
independent 120 s return. No additional MMIO, IRQ changes or commands.
Probe acceptance and timing overhead still need a live check. This
fixture cannot observe a failure in a separate backup rescue boot.

Read the UFS NOP rows in mono time order. Require complete=1, all 21
probes with zero misses and successful trace cleanup. Check the mode
and actual timeout argument. Group by attempt (1 through 10) and tag.
The submission probe precedes the stock write and nop_sent follows it.
The CPU 0 summaries split at parent 410 entry and also at wait expiry
if it precedes entry. Require input 26 mapped to the observed ufshcd
action and handler on the parent CPU. IRQ and idle gaps alone cannot
establish masking. The trace dates software entry, not line assertion.

| Legacy observation | Interpretation |
| --- | --- |
| Wait expired, then parent and enabled bit 0, tag clear in the doorbell and matching completion before nop_clear | Late servicing observed. Hardware completion time remains unknown. |
| Tag still set at nop_poll before clear | Transfer still pending at that sample. Check for later completion. |
| Silent wait, or first clear bit only after nop_clear | Cannot distinguish stalled transfer from delayed service. |

Compare nop_cleared with bit 0 of the shifted software outstanding
word and any one-tick recheck. Attempt 0 after final failure is
unattributed context only. A reused tag cannot identify a previous
response. Do not apply legacy doorbell tests to MCQ. Reject losses,
ambiguous routing or more than 256 selected rows.

Offline checks covered D1 probe offsets, the packed BusyBox replay
(test-stock-ufs-nop.sh), retries, clear failures, loss and cleanup.
Verified all five image hashes and the init_boot signature. Four of
46 archive entries changed and the other four images match v82.

###### Attended v83 D1 NOP OUT result

The fresh backup passed both sets of checks for all nine read-only,
unmounted partitions. Both full vendor_boot_b readbacks matched.
The direct console and one new SYSTEM_LAST_KMSG entry share the v83
trial marker and identical NOP rows. All 10,294 entries parsed, with
20 selected rows, no lost or malformed records and no misses across
21 probes. Capture cleanup and the five-parent, nine-target guard
passed.

One legacy attempt on CPU 6 used tag 31 and the stock 50 ms wait.
Times below are relative to the probe before the doorbell write at
2.759752 s. The write and unlock had returned by +7 µs.

| µs | Observation |
| ---: | --- |
| 568 | CPU 0 exited idle state 1 |
| 594 | Parent 410 entered on CPU 0 |
| 606 | Input 26 action, Linux IRQ 365 on this boot |
| 613 | UFS handler entered |
| 621–630 | First status 1, enable 0x71ef5, pending 1 before acknowledgement |
| 637–640 | Doorbell zero, completed mask 0x80000000 |
| 647 | Completion call for tag 31 |
| 664–668 | Wait returned with 12 ticks left and the command returned zero |
| 671 | Verification returned zero and the matching parent exited |

The exporter labels the closing parent exit attempt 0 because it follows
nop_end in trace order. There was no second submission, software clear
or retry. The handler reached completion in 34 µs. The 594 µs before
parent entry includes unknown device and interrupt delivery times.
This successful control cannot identify the cause of the v82 rescue
failure.

No lane or 0xd085 timeout was logged. The separate hsios_gpio_ref_clk
timeout at 120.026235 s preceded restart at 120.033372 s. USB continuity
was inconclusive without a Composer gadget. Fastboot recorded Volume
Down and two B tries remaining from three. Stock A was selected and
boot completed with matching fingerprint and vbmeta digest, verity and
SELinux enforcing.

###### Offline CPU 0 idle exit and UFS delivery after v83

**What the idle timestamp measures.** In the saved D1 Image,
cpuidle_enter_state calls the idle driver at 0x12d282c. On the
normal return path it checks IRQ flags, reports state -1 through
trace_cpu_idle at 0x12d2860, calls the Android exit hook and clears
the scheduler idle state. It reaches arch_local_irq_enable at
0x12d287c, via broadcast exit first if needed. The exit event
therefore precedes local re-enable on this path. It cannot date
the hardware wake, interrupt assertion or first unmasked instruction.

**Controls.** Compare intervals on the mono clock within each boot.
The v83 NOP ring probe precedes the write at 0x3bbfac. The lane
uic_sent probe at 0x254554 follows the write at 0x254530. The two
commands use different status bits. The shared handler sample at
0xebb60c follows the IS and IE reads and precedes acknowledgement.

| Successful command | Send to last recorded idle exit (µs) | Exit to parent 410 (µs) | Other CPU 0 IRQ entries between |
| --- | ---: | ---: | ---: |
| v83 legacy NOP, tag 31 | 568 | 26 | 0 |
| v81 first 0x1580 | 148 | 15 | 1, at send +151 µs |
| v81 second 0x1580 | 6 | 5 | 0 |

v83 started with CPU 0 last reported in state 1. Its one exit
accounts for the only recorded CPU 0 activity before the parent.
The UFS handler entered 19 µs after the parent, sampled status and
enable at +34 µs and called completion at +53 µs relative to parent.
The clear doorbell and matching completed mask establish progress
by the poll, not when the interrupt became pending.

Replaying the [20 lane controls](#offline-pre-interrupt-comparison-after-v81)
found only the two rows above with an explicit final exit before
the parent. All 18 successful 0x1560 summaries end in state 0 or 1
after parent entry. They preserve the first and last transition
times but only the last state. In particular, the eleven 11–14 µs
first-transition gaps are not measured exit latencies. No other
IRQ action was counted in those 18 windows. These counters do not
cover every exception or prove continuous idle.

**Failures.** Eight directly available lane failures (seven 0x1560
and one 0x1580) already showed IS 0x400 and IE 0x470 in the dump.
On the printk clock the CPU 0 warning followed by 107,709–415,099 µs,
with no intervening C0 printk lines. A quiet log cannot establish
that CPU 0 slept or masked interrupts. The ninth is available only
in the earlier analysis. On the separate mono clock, the v62 retry
and v79 reached the shared status probe 415,447 and 288,091 µs
after their failed wait results, with the command slot clear.
Neither captured idle exit or parent entry. The v66 shutdown
parent arrived 531,729 µs after send and reached the handler in
17 µs. Its command slot was already clear too. That is a separate
shutdown observation, without an idle trace or proven command ID.

The v82 rescue failed after lane setup. Its final NOP -11 lacks
even the pending dump, so the v83 success cannot tie that failure
to the lane delays. No evidence supports changing idle policy, IRQ
affinity, either timeout or retry behavior.

**Next measurement.** Keep the existing passive CPU 0 filters and
the v82 phase boundaries. Retain the last explicit exit and any
subsequent idle entry and other IRQ action timestamps up to the
matched parent, carrying them across wait expiry. Report missing
samples as unknown. Require the mapped UFS action, closed parent
and loss-free capture. This separates observed CPU activity during
the wait from handler time without polling hardware. A fixture
cannot observe a failure in the preceding backup rescue.

###### Offline v84 CPU 0 events across UFS wait expiry

Repack the checked v82 standalone delivery fixture with current init
and its retention gate, the updated stock-ufs-uic-trace.sh and a fresh
private collector tag. Keep irq-timing-v2 for both 0x1580 and 0x1560.
The v83 NOP mode stays off. No Composer sender. Keep the 21 probe sites,
existing CPU 0 filters, four-sleep freeze, NV guard and independent
120 s return. No changes to the stock 50 ms NOP or 500 ms UIC waits,
power settings, routing or MMIO. Any trial still requires a fresh
independently verified nine-partition rescue backup.

Read the new edges rows alongside the v82 phase rows. Group by lane,
attribute, occurrence, part and expired flag. Times are absolute mono
seconds from the trace. Each record gives the last exit, idle entry
and other IRQ action in that segment, followed by its last eight events
in trace order. For example, irq:2@2.650625:44 means event two in the
segment was IRQ 44 at 2.650625 s. Entry records end with the idle state.
No task or IRQ names are copied. The ordinal distinguishes events at
the same timestamp. Unknown means no sample in that segment.

- If expiry comes first, read pre_parent then expired_wait through
  parent entry. If the parent comes first, post_parent can have two
  edges rows split by expiry, while its phase totals stay continuous.
- To find the last exit before the parent, carry the latest known exit
  across expiry within that send only. Check for later entries and IRQs.
  A nonzero omitted count means the ordered tail is partial. Never
  reconstruct missing events or equate an exit with IRQ enable.
- Require a complete loss-free export, zero probe misses, matched
  parent and mapped action, closed handler and successful cleanup.
  A cleared command slot cannot identify a late response.

Packed BusyBox replays covered both event orders, equal timestamps,
four windows, missing and overlapping handlers and 30,000 unrelated
IRQ entries after expiry. The burst retained the earlier segment,
both idle timestamps and the final eight actions with 29,994 events
omitted from that tail. Verified the 21 offsets, both timeout defaults,
all five hashes, init_boot signature and guard failure paths. Only
three of 46 archive entries changed from v82. The four images other
than init_boot matched byte for byte.

###### Attended v84 CPU 0 idle and IRQ result

All nine fresh NV copies passed phone and independent host checks.
Both full 64 MiB vendor_boot_b readbacks matched. The v84 marker and
UIC records agree between the direct console and one new DropBox
entry. All 10,495 entries parsed, 129 rows were selected and no
events were lost or malformed. All 21 probes reported zero misses.
Four parent 410 pairs closed around the mapped IRQ 365 on CPU 0.
All eight event segments matched their phase totals without omissions.

Times in µs from each uic_sent on the trace clock. Idle numbers are
state indices. Each result was zero with ARG2 and ARG3 both zero.

| Write | CPU 0 before parent | Parent | UFS entry | Result |
| --- | --- | ---: | ---: | ---: |
| 0x1580 first | State 1, exit +139, enter 1 +141, exit +146 | 148 | 152 | 176 |
| 0x1560 first | Last awake, no transition | 6 | 10 | 35 |
| 0x1580 second | Last awake, no transition | 2 | 7 | 42 |
| 0x1560 second | State 0, exit at send timestamp | 3 | 9 | 45 |

The first exit on the first write preceded the parent by 9 µs.
Re-entry put the last exit just 2 µs before the parent. The second
0x1560 exit shares the printed send timestamp, so finer timing is
unknown. No other CPU 0 IRQ action was recorded from send through
result on any write. No lane expired. These samples validate ordering
on successful writes only. They cannot establish the wake source or
explain the intermittent startup failures.

Capture cleanup and the five-parent, nine-target guard passed.
The independent timer requested return at 120.006052 s. On the printk
clock, shutdown logged a completion timeout at 120.544805 s, a failed
0xd085=1 at 120.544840 s and an unhandled CPU 0 bit 10 interrupt
68 µs later. The hsios_gpio_ref_clk timeout followed at 120.552082 s
and restart at 120.557856 s. The startup trace was already closed.
The warning cannot establish when that interrupt arrived or which
command caused it.

USB continuity was inconclusive without a Composer gadget. Fastboot
recorded Volume Down with two of three B tries remaining. Stock A was
selected and boot completed with matching fingerprint and vbmeta
digest, verity and SELinux enforcing.

###### Offline shutdown trace design after v84

**Use two capture windows.** v84 closed startup tracing at inventory
and passed the guard at 6.500218 s. The shutdown timeout at 120.544805 s
preceded the CPU 0 warning by 103 µs (68 µs from the attribute error).
Neither timestamp measures interrupt assertion. Keep the 120 s
CLOCK_BOOTTIME return independent. Reuse the v69 private mono trace_pipe
instance near 117 s after successful startup capture, cleanup, complete
inventory and the five-parent, nine-target guard. Use its dynamic leaf
from input 26, parent 410, CPU 0 idle and IRQ action filters and 29
existing probe sites. No additional MMIO, clock votes or IRQ changes.

**Image dependency.** The packed v84 runtime lacks the shutdown ID
writer. Adding the reader alone would fail its 32-byte .timer-armed
check. A fresh static arm64 build of stock-composer-runtime.c matched
the v69 runtime byte for byte. It generates that ID when ufs-shutdown
is present with the 120 s deadline. Both archives have the current
timer shell helper. Keep both timer markers and the newer prior-console
gate with a fresh retention tag. The timer generates its own ID.
Never substitute one for the other. ID failure invalidates the trace
without cancelling return.

Use the delivery and shutdown pack options together (irq-timing-v3).
This deliberately selects the older single-selector startup mapping
path with a 512 KiB per-CPU buffer. It does not run v84 dual-lane
summaries or the four-sleep freeze. Preserve the existing capture-only
exit before Composer. Check the packed branches for startup trace
failure, missing inventory, failed guard, re-entry and absent leaf.
None should arm the watcher. Keep the independent deadline on all paths.

**Why change the reader.** The current C summary reduces the idle
state to a boolean and stops on the first parent entry. Replaying
the retained v66 sequence with synthetic activity gave identical
output when the middle idle exit moved from +2 to +89 µs and the
competing action changed from IRQ 42 to 43. Adding an action after
parent entry was invisible. Moving just parent entry ahead of expiry
left a raw uic_expired row but expiry=0 in the summary. The existing
clock checker validates transport and reset evidence, not this pairing.

**Proposed segment boundaries.** Anchor at the single 0xd085=1 send
after the matched 0x8118 transaction. In the retained v66 timeout,
expiry was +530659 µs, the failed result +530698 and the next parent
+531729. The first absent-slot branch followed at +531769. A second
parent arrived at +537023. Do not select the last parent by default.

- Split at expiry and first candidate parent in trace order, whichever
  comes first. Keep counting through the later of waiter result and
  paired parent exit, bounded by wl_end. If no parent arrives by
  wl_end, record that explicitly. Keep any later IRQ tail separate.
- Keep the numeric initial idle state, explicit exit sentinel and
  unknown distinct. Retain per-segment counts, last entry, exit and
  competing IRQ with its number, and a short ordered tail with omission
  count. Use send-relative mono offsets and ordinal ties. Never log
  action names. Exclude the mapped UFS action from competing counts.
- Require the mapped action, same-CPU UFS entry, enabled bit 10,
  pointer branch, handler and matching parent exit. Match a present
  command by selector and reply. A cleared slot permits only a late
  service observation. Reject overlapping or ambiguous candidates.
  Preserve the distinct device-off and firmware reply checks.

**Transport budget, offline only.** Replayed the saved v65, v66 and
v69 event sequences without reconstructing missing CPU activity.
A private sizing variant padded the entire wl_end body to 740 bytes
and enlarged its local formatting buffers. The three streams needed
6, 7 and 6 writes respectively, maximum 908 characters before newline.
The v66 replay with synthetic clock rows and 30,000 additional IRQs
also needed seven. A separate segment model counted 30002, 1 and 1
events and preserved the pre-expiry exit. This tests space and ordering,
not live reader throughput or a finished encoder.

Keep the checked end in the same write as wl_end, within nine writes,
870-byte batches and 960-byte messages. Bound the encoded summary
before writing. Reject missing IDs, losses, malformed or out-of-order
records, profile misses, truncation within the stream and incomplete
pairing. Test both boundary orders, tied events, delayed tail and
restart before EOF. A new attended trial needs separate approval and
a fresh independently verified nine-partition backup.

###### Offline v85 CPU 0 activity through D1 shutdown

Use the v69 shutdown archive layout and current sources. Keep the
v84 prior-console gate, fresh private retention tag, payload checks,
exec and late USB markers, and capture-only exit before Composer.
Build stock-composer-runtime.c for static arm64 with the shutdown
ID writer (byte-identical to the checked v69 runtime). Package
stock-ufs-shutdown.c without REPLAY and stock-ufs-shutdown.sh.
Use `--ram-composer-uic-delivery` with
`--ram-composer-uic-shutdown COLLECTOR` for irq-timing-v3.
This selects the existing single-selector startup mapping path
instead of the v84 dual-lane trace. Keep the independent 120 s
deadline, 50 ms NOP and 500 ms UIC defaults, power settings and
NV guard. A trial requires a fresh independently verified backup
of all nine partitions. No Composer sender.

After successful startup capture, cleanup and guard, the watcher
uses the current boot's mapped leaf and arms near 117 s. The same
29 shutdown probes and existing CPU 0 filters feed the private
mono pipe. No new MMIO. The timer generates its own ID for the
UFS85 stream. The reader writes the checked wl_end immediately,
without waiting for a later tail or affecting the return deadline.

Run `check-stock-ufs-shutdown.py BEFORE AFTER` on private
SYSTEM_LAST_KMSG captures. Compare the new trial ID and batches
with the direct console. The checker still accepts older UFS69
captures without inferring any missing activity.

- S starts at 0xd085 send, X at expiry and P at first candidate
  parent entry. X and P may occur in either order. Stop at the
  later of waiter result and parent exit, capped by wl_end.
  Treat a missing parent before the boundary as inconclusive.
  An IRQ after wl_end cannot fill an earlier interval.
- Initial idle is -2 for unknown, -1 for awake or the state index.
  Segment numbers give other IRQ actions, idle entries, idle exits
  and maximum quiet gap in µs including both endpoints. Within
  each segment I, E and X denote IRQ, idle entry and idle exit.
  The format is kind, one-based ordinal, @ and µs from send, then
  a colon and IRQ number, state index or zero for exit.
- Each segment keeps four ordered events at the end plus the
  latest event of any kind displaced from that tail. Sort by
  ordinal within each segment. Omitted-from-tail counts include
  separately retained last events. Unknown wake source and line
  assertion time remain unknown even with a complete trace.
- Require the mapped action and matching handler on the parent CPU,
  enabled status bit 10, command branch, handler and parent exits.
  A cleared slot is unattributed even if the late handler is intact.
  Reject losses, profile misses, ambiguous routes and broken batches.

**Offline checks.** Replayed saved v65, v66 and v69 event order on
arm64 without assuming unrecorded CPU activity. v66 split at expiry
+530659 µs and parent +531729 µs, closing at +532009 µs with a
cleared slot. Adding synthetic clock rows, idle transitions, a burst
of 30,000 IRQ actions and two later actions used six writes, longest
925 characters before newline. This checks encoding and bounds only.
Separate tests covered parent before expiry, tied events, missing
parent, immediate confirmation, late tail and damaged records.
Timer simulation covered entropy, marker write and wait failures.
Checked the retention gate, inventory and guard branches, init_boot
signature and all five hashes. Against v84 the archive adds two
members and changes three. The other four images match byte for
byte. The attended run below checks the live success path.

###### Attended v85 shutdown and CPU 0 activity result

The shutdown write of `0xd085=1` succeeded in 224 µs. The timeout
count stays at 28. The direct console and the one new DropBox entry
had matching retention markers, shutdown ID and all five batches
(62 rows), including wl_end. DropBox truncated earlier log text.

Times in µs from uic_sent on CPU 6. CPU 0 started in idle state 1,
exited at +175, re-entered state 1 at +176 and exited again at +182.
The parent handler entered at +185 and IRQ 365 at +189. The matching
reply arrived at +210. CPU 0 returned to state 1 at +222 and CPU 6
read result zero at +224. Neither segment recorded a competing IRQ
action or omitted an event. No expiry occurred. The trace cannot
identify the wake source or explain the delayed cases.

Device off at +8763 preceded the clock request at +8768. Transport
returned zero at +9091 and firmware returned -13 at +9092. The
hsios_gpio_ref_clk warning recurred despite successful UIC completion.
Restart was logged at 120.032738 s on the printk clock.

All nine fresh NV copies passed phone and independent host checks.
Both full 64 MiB vendor_boot_b readbacks matched. Startup parsed all
10,627 entries with no loss, malformed rows or probe misses. Both
delivery pairs closed and the five-parent, nine-target guard passed.
USB continuity remained inconclusive without a Composer gadget.
Fastboot recorded Volume Down and two of three B tries remaining.
Stock A was selected and booted with matching fingerprint and vbmeta
digest, verity and SELinux enforcing.

###### Attended v85 retry with unchanged images

The retry had a distinct shutdown ID. The console and one fresh
DropBox entry agreed on all five batches and 62 rows through wl_end
despite earlier DropBox truncation. Times in µs from uic_sent for
`0xd085=1` on CPU 6.

| Run | CPU 0 idle state 1 exit, entry, exit | Parent | IRQ 365 | Reply | Result |
| --- | --- | ---: | ---: | ---: | ---: |
| First | 175, 176, 182 | 185 | 189 | 210 | 224 |
| Retry | 185, 186, 192 | 196 | 199 | 218 | 233 |

CPU 0 re-entered state 1 at +231 on retry. Both writes returned
zero without expiry, competing IRQ actions or omitted events in
either segment. The clock warning recurred after device off with
transport zero and firmware -13. Neither run explains the 28
retained shutdown timeouts.

All nine fresh NV copies verified on phone and host. Both full
vendor_boot_b readbacks matched. Startup parsed 9,715 of 9,715
entries with no losses, malformed events or probe misses. Both
delivery pairs closed and the five-parent, nine-target guard passed.
Restart was logged at 120.031213 s. USB continuity remained
inconclusive. Fastboot recorded Volume Down and one B attempt.
Stock A booted with matching fingerprint and vbmeta digest, verity
and SELinux enforcing.

###### Offline shutdown capture options after the v85 retry

**Prefer two useful measurements in one guarded boot.** Combine
the v84 dual-lane startup trace and v85 shutdown watcher in a new
capture-only mode. This increases the evidence per attended trial.
There is still just one real shutdown per boot. Neither repeating
a live power-down write nor using the NV rescue as a second test
is appropriate. Keep the rescue independent, one fresh verified
nine-partition backup, the 120 s timer, stock power settings and
both timeouts. No new register access or Composer handoff.

**Observed yield.** Of 27 saved trial or retry directories from
v64 through the v85 retry, 21 have a latest DropBox record with
both the clock warning and restart at kernel second 120. Six show
the attribute timeout (both v64 runs, v66, v73 retry, v80 and v84).
The other 15 lack that error in the retained tail. Do not treat
them as 15 matched replies. This filter excludes v67 retry, the
first v73 rescue, v78, both v79 attempts and the v82 rescue. For
v76 only the re-entry console survived. This is a selected sample
across different fixtures, unsuitable for predicting retry counts.
The warning alone cannot select failures. Both v85 writes succeeded
despite it. Keep the full summary even on success.

**Implementation boundary.** Preserve irq-timing-v3. A separate
marker should opt into both selectors, the 2048 KiB per-CPU
startup buffer and freeze after four unsuccessful inventory sleeps.
The three switches are in stock-ufs-uic-trace.sh, stock-ufs-power-trace.sh
and stock-inventory-init. Leave the final inventory and guard checks
in place. The standalone NOP exporter does not pass its leaf back to
the watcher. Keep it separate. The shutdown watcher needs the outer
root, timer ID and tracefs access. Simply continuing into restricted
Android after arming has no verified lifetime or policy coverage.

A private BusyBox mock exercised the combined selector filters,
four lane windows, mapped leaf 99 in the shutdown IRQ filter, 29
shutdown probes and cleanup. The loop froze at sleep four and
retained the failed-freeze indication. Require successful export,
profile, cleanup, inventory and NV guard before using the leaf.
The exporter can assign it before detecting a failed profile.
Use a fresh trace instance near 117 s and the existing 512 KiB
per-CPU shutdown buffer. Live handoff remains untested.

**Keep the last write immediate.** On the printk clock the checked
end preceded the restart message by 1545 µs on v66 and 1315 and
605 µs on v85. These are log intervals, not guaranteed runtime.
Keep the existing send and expiry flushes and immediate checked
wl_end. Never wait for tail or EOF. Replaying v66 through the v85
reader separates expiry at +530659 µs from parent at +531729 µs.
The slot was clear. No replay can restore missing idle events or
attribute that interrupt. Without a checked end retain partial
evidence separately and reject a complete timing verdict.

**Log budget.** The last 65536 console bytes matched the saved
v84 DropBox tail. Starting at the retention marker, v84 used
55307 bytes including its timeout. Adding just the five v85 record
lines (3251 bytes) leaves 6978 bytes. Reserving 9000 bytes for
nine formatted shutdown lines leaves 1229 before other changes.
The v84 exporter selected 129 of a possible 192 events.

A private sizing replay round-tripped all 157 v84 UIC log bodies
in order using 870-byte batches with a reserved 90-byte header
and framing allowance per batch. This replaced 18832 bytes with
11210 in 13 batches. With 63 synthetic additional 64-byte bodies
the model used 18 batches and left 4306 bytes after the shutdown
reserve. This is a sizing example, not a worst-case bound. Batch
only the startup report, reject separators and oversized bodies,
check sequence and final counts, and compare the decoded report
with the original exporter. Retain the direct console first and
check each window independently if DropBox cuts the startup rows.

###### Offline v86 combined startup and shutdown trace

Use the verified v85 layout, a fresh prior-console tag and current
helpers. Add `--ram-composer-uic-combined` to the delivery and
shutdown collector options. The new `irq-timing-v5` marker selects
dual-lane startup with the 2048 KiB per-CPU buffer, four-sleep
freeze and normal inventory deadline. Keep v3 for the older
single-selector shutdown mode. NOP tracing remains separate.

After exporting 0x1580 and 0x1560 activity, remove the startup
probes and instance. Require successful export and cleanup, complete
inventory, the nine-target NV guard and a positive mapped leaf
before starting the v85 watcher. Its separate 512 KiB per-CPU ring
arms near 117 s. No Composer sender or Android handoff. Preserve
the 50 ms NOP and 500 ms UIC defaults, power settings and independent
120 s return. A trial requires approval and a fresh verified backup.

Use `check-stock-ufs-startup.py CONSOLE [NEW_ENTRY]` on a private
console and optionally one fresh DropBox entry. Use `--output FILE`
for a new private decoded report. UFS86 records carry a sequence,
data or end, cumulative count and at most 870 bytes of delimited
rows. Require the final profile, complete summary and paired route.
Check the trial marker and guard separately. Run the existing
`check-stock-ufs-shutdown.py BEFORE AFTER` on the full DropBox
dumps. The unchanged shutdown reader still writes UFS85. Compare
its fresh ID and rows with the console and match its leaf to startup.
Do not infer a shutdown result from startup or a clipped stream.

Offline, the packed helper round-tripped 156 v84 startup rows in
13 batches. Damaged records were rejected. BusyBox replay checked
both selectors, freeze, cleanup and leaf 99 in shutdown filters.
Mocked inventory, capture, guard and mapping failures all prevented
the watcher. Arm64 replay retained the v66 expiry and subsequent
cleared slot separately. The signed init_boot round-trip, all five
hashes and the prior-console gate passed. Five of 48 archive entries
changed. The timer, shutdown reader, guard, payload and other four
images match v85 byte for byte. The attended result below covers
live retention without expiry.

###### Attended v86 combined UFS trace result

Both windows survived in the direct console and one fresh DropBox
entry. The retention tag matched. Despite earlier DropBox truncation,
all 155 startup rows in 13 batches and all 62 shutdown rows in five
batches agreed, including the fresh shutdown ID and checked end.
Startup parsed 10,342 of 10,342 entries, selected 128 events and
reported zero lost, malformed or missed events across 21 probes.
All four pairs closed on mapped leaf 365.

Times in µs from each uic_sent. Parent and IRQ columns give handler
entry, not electrical assertion. All five results were zero.

| Write | Parent | IRQ 365 | Reply | Result |
| --- | ---: | ---: | ---: | ---: |
| 0x1580 first | 101 | 105 | 128 | 140 |
| 0x1560 first | 1168 | 1171 | 1193 | 1205 |
| 0x1580 second | 5 | 9 | 31 | 167 |
| 0x1560 second | 3 | 7 | 29 | 40 |
| 0xd085 shutdown | 207 | 210 | 233 | 251 |

Before the first 0x1560 parent, CPU 0 recorded ten idle exits,
nine entries and no competing IRQ action. The longest quiet gap
was 131 µs. The second 0x1580 took 136 µs from reply to result.
These delays occurred in different phases. Neither reached expiry.

At shutdown CPU 0 exited idle state 1 at +193, re-entered at +195,
exited at +202 and recorded IRQ 6 at +204. It returned to state 1
at +248. The competing action preceded successful delivery and does
not establish the wake source. Device off at +8152 preceded the
clock request at +8157, transport zero at +8477 and firmware -13
at +8478. The clock warning recurred. The checked end preceded the
restart message at 120.030883 s by 684 µs on the printk clock.

All nine fresh NV copies verified on phone and host. Both full
vendor_boot_b readbacks matched. The five-parent, nine-target
guard passed. USB continuity remained inconclusive without a
Composer gadget. Fastboot recorded Volume Down and one B attempt.
Stock A booted with matching fingerprint and vbmeta digest, verity
and SELinux enforcing.

###### Offline first 0x1560 comparison after v86

**The extra time preceded the parent handler.** Use the first
`0x1560=2` with IE 0x470 in each boot. Do not mix in the second
write with IE 0x171ef5. Rechecking the nine v64–v81 delivery
captures above, v84 and both v85 runs gave 12 earlier first writes.
Each had zero misses and a closed parent 410 with the mapped UFS
action. Times in µs on the mono clock from uic_sent unless noted.

| Interval | Earlier 12 | v86 |
| --- | ---: | ---: |
| Send to parent | 1–261 | 1168 |
| Parent to result | 29–41 | 37 |
| Send to result | 30–300 | 1205 |

On v86 CPU 0 entered IRQ 365 at +1171 and UFS at +1172. First
IS was 0x400 at +1177. The post-IS/IE probe at +1179 still saw
command 2 and the correct selector. Acknowledgement was bracketed
at +1181 and +1185, lock at +1186 and +1187, matching reply at
+1193 and CPU 6 result zero at +1205. The second 0x1560 took 40 µs.
The first 0x1580 already succeeded. No slow acknowledgement, lock
or waiter recovery is needed to explain the first 0x1560 duration.

**Use the shared probe for older logs.** The first v63 and v72
writes reached the same post-IS/IE site at +1713 and +7351 and
succeeded at +1740 and +7368. Neither measured the parent. The
earlier 2.698683 s dispatch below uses the retained v62 comparison.
The other two failures were rechecked against saved trace rows.

| Failed first 0x1560 | Send to result | Send to post-IS/IE | Result to post-IS/IE |
| --- | ---: | ---: | ---: |
| Earlier dispatch at 2.698683 s | 501336 | 875605 | 374269 |
| v62 retry | 513404 | 928851 | 415447 |
| v79 | 505658 | 793749 | 288091 |

The first result interval is derived by subtraction. All three
reported a cleared command at the late probe and no matching reply.
Across eight 0x1560 and one 0x1580 startup failures the dumps showed
bit 10 pending and enabled by the time of the dump. None captured
parent entry or the assertion edge. A pending dump after expiry
cannot prove readiness before expiry. Keep printk intervals separate.
The v86 delay is not evidence that these failures have the same cause.

**Measurement gap.** Before parent entry v86 recorded ten CPU 0
idle exits, nine entries, no competing IRQ action and a maximum
131 µs gap. Only the final eight transitions survived individually.
Their four state-1 entry-to-exit spans were 128, 129, 128 and 8 µs.
The final exit preceded parent by 3 µs. Do not extrapolate that
pattern across the eleven omitted transitions.

A private BusyBox replay held the phase length, counts, endpoints,
longest gap and eight-event tail fixed. Two synthetic histories
produced identical packed reports despite 1156 versus 516 µs
inside idle requests. A scratch exporter accumulated time by prior
state before each transition and phase end. It distinguished both
cases (12 versus 652 µs outside requests), with zero unknown time.
The existing dual-lane, loss, batch and shutdown mapping tests passed.
These are examples, not estimates of actual v86 residency.

D1 saves the idle callback return at Image 0x12d2830. The normal
exit event at 0x12d2860 precedes the negative-result check at
0x12d2880 and rejection accounting at 0x12d29c0. An exit therefore
does not prove a successful suspension. For a future diagnostic,
retain requested, outside-request and unknown time separately per
phase. Require their sum to equal duration, split at expiry, preserve
ties and enforce the batch budget. Use existing events only. Keep
the 500 ms UIC and 50 ms NOP waits, IRQ routing, power policy and
stock retry decisions unchanged. A retry while a prior completion
is outstanding risks associating it with the wrong command.

###### Offline v87 CPU 0 idle accounting for lane setup

Use the v86 combined capture options and a fresh retention tag.
The startup exporter charges elapsed mono time to the previous
CPU 0 state at each idle transition and phase boundary. A competing
IRQ alone cannot establish that state. Tied events retain trace
order and contribute zero time between them. The full phase counts
include transitions displaced from the eight-edge tail.

Read `requested_us`, `outside_us` and `unknown_us` in that order.
Their sum must equal duration_us. Requested time spans an idle
request through its exit tracepoint, clipped to the phase. Outside
time starts at a known exit. Unknown covers time before the first
observed state. These are software intervals. They cannot establish
hardware residency, wake source or interrupt assertion time.

Expiry before the parent starts expired_wait. If the parent arrives
first, post_parent retains its full totals and records expiry_us
relative to parent entry plus before_us in the same three-field
order. Subtract each component from its total to obtain the portion
after expiry. Use `check-stock-ufs-startup.py --require-accounting
CONSOLE NEW_ENTRY` on private copies. The UFS86 framing is unchanged.
Older reports remain readable without that flag. Check shutdown
independently with the v86 procedure and unchanged UFS85 reader.

The packed BusyBox exporter distinguished the two synthetic 1168 µs
histories above (1156/12/0 and 516/652/0). Replays covered both
expiry orders, ties, unknown initial state, four writes, displaced
edges, 30,000 competing actions, missing records and failed profiles.
The checker rejected inconsistent totals and splits. The v86 console
and DropBox startup reports still decoded identically.

Verified all five hashes, signed init_boot readback and all 48
archive members. Only the startup helper and tagged collector changed.
The shutdown reader, timer, NV guard, init and four other images
match v86 byte for byte. Keep the 50 ms NOP and 500 ms UIC defaults,
IRQ routing, power settings and independent 120 s return. No new
probes, MMIO or Composer startup. Live expiry remains untested.
An attended trial requires approval and a fresh independently
verified nine-partition backup.

###### Attended v87 CPU 0 idle accounting result

Both windows survived in the console and one fresh DropBox record
despite earlier truncation. The retention tag, all 156 startup rows
in 13 batches, fresh shutdown ID and all 62 shutdown rows in five
batches agreed. All 10,105 startup events parsed with 129 selected,
zero losses or malformed events and zero misses across 21 probes.
All four mapped IRQ 365 pairs closed. No competing CPU 0 IRQ action
was recorded in the five waits.

Times in µs from uic_sent. Each pair is CPU 0 time inside / outside
idle requests, split at parent entry. Unknown time was zero. Each
sum agrees with the corresponding result timestamp. All results
were zero. These intervals do not establish hardware residency.

| Write | Before parent | After parent | Total wait |
| --- | ---: | ---: | ---: |
| 0x1580 first | 112 / 14 | 0 / 53 | 179 |
| 0x1560 first | 3 / 4 | 4 / 31 | 42 |
| 0x1580 second | 4 / 4 | 1 / 39 | 48 |
| 0x1560 second | 123 / 6 | 3 / 38 | 170 |
| 0xd085 shutdown | 191 / 4 | 2 / 33 | 230 |

First 0x1560 parent entry took 7 µs versus 1168 on v86. Time from
parent to result was 35 versus 37 µs. No expiry occurred.

Shutdown totals were reconstructed from the unchanged reader.
CPU 0 started in state 1, exited at +185, entered at +186 and
exited at +192. Parent entry followed at +195, IRQ 365 at +198,
matching reply at +217 and state 1 entry at +228. No transition
was omitted. The clock warning recurred with transport zero and
firmware -13. Restart was logged at 120.030927 s.

The rescue recovered two framing errors. All nine fresh copies
passed phone and independent host verification. Both full
vendor_boot_b readbacks matched and the five-parent, nine-target
guard passed. USB continuity remained inconclusive. Fastboot
recorded Volume Down and one B attempt. Stock A booted with matching
fingerprint and vbmeta digest, verity and SELinux enforcing.

###### Offline CPU 0 idle comparison after v87

**Idle requests overlap most of the longer successful waits.**
They do not establish why UFS service was late. Rechecked 36
successful lane writes across 14 captures with parent 410, mapped
IRQ 365, first IS 0x400 and matching replies. Only v84, v86 and
v87 retained pre-parent transition detail. Split at parent entry
to exclude idle requests during waiter recovery. Times in µs from
send, grouped descriptively across both selectors and occurrences.
No competing IRQ action was recorded before parent in these 12.

| CPU 0 before parent | Writes | To parent | Inside requests | Outside requests |
| --- | ---: | ---: | ---: | ---: |
| No new entry | 7 | 2–8 | 0–4 | 2–6 |
| One re-entry | 4 | 101–148 | 95–144 | 4–14 |
| Nine re-entries, v86 first 0x1560 | 1 | 1168 | 511–1162 | 6–657 |

The last row gives bounds. The first 118 µs and 393 of the final
399 µs were inside requests. The intervening 651 µs cannot be
partitioned from the retained edges. In all five re-entry cases
the last exit preceded parent by 2–8 µs.

All four v87 sends started in state 1. The second 0x1560 took
122 µs longer to parent than the first, with 120 more inside
requests and 2 more outside. For 0x1580 the first took 118 µs
longer, with 108 more inside and 10 more outside. The slower
occurrence switched selectors. The interrupt enables also differed
between passes. A longer controller wait can itself allow re-entry.
D1 emits the exit before checking for rejected idle and before
normal IRQ re-enable. Neither hardware residency nor time from
physical IRQ assertion to wake can be derived from these gaps.

**Expired waits.** None of the nine lane timeouts captured both
idle transitions and parent entry. Status was pending and enabled
at the later dumps. The three timed 0x1560 failures reached the
shared post-IS/IE probe 288091–415447 µs after the failed result,
with the slot already clear. That site is later than parent entry.
There is no timestamp for when completion first became pending.

Keep the 28 shutdown timeouts separate. Both v85 runs, v86 and
v87 completed 0xd085 after an exit, re-entry and exit. Of 185–207 µs
to parent, 181–200 were inside requests and 4–7 outside. The last
exit preceded parent by 3–5 µs. The v66 timeout had expiry at
+530659 and the next parent at +531729, without idle accounting.
The 1070 µs between those events cannot explain the preceding wait.

**Next measurement.** The shutdown reader keeps four recent edges
and the latest of each kind per segment. An offline counterexample
starts in state 1 and alternates exits and entries at 100, 110,
210, 240, 340, 370, 440 and 470 ms. Move only the second and fourth
edges to 200 and 310 ms. At a synthetic expiry of 530659 µs both
reports have identical counts, tail, latest edges and 100 ms maximum
gap, yet requested time changes from 430659 to 270659 µs.

Accumulate requested, outside and unknown time in the shutdown
reader before replacing the prior state. Split at expiry and parent
in observed order and check each sum against segment length.
Retain the tail and validate transport size offline. This can test
whether the same overlap occurs during expiry. It cannot date IRQ
assertion. Keep both timeouts, power settings and IRQ routing intact.

###### Offline v88 CPU 0 accounting through shutdown expiry

The shutdown reader now appends requested, outside-request and
unknown microseconds to each UFS88 segment, separated from the
existing summary by a slash. Charge each interval to its prior
state, carry that state through expiry and parent entry in trace
order, and stop at the existing checked endpoint. Competing IRQs
do not change the idle state. No additional event source is needed.

The host requires each triple to sum to segment length. It checks
the split against all available idle edges when complete and bounds
it using retained intervals otherwise. It accepts older UFS69 and
UFS85 captures separately. Do not infer residency, a wake source or
physical assertion time from these totals.

- ARM64 replay of the saved v65, v66 and v69 sequences preserved
  both successes and the cleared v66 slot. Missing CPU activity
  stayed unknown, including all 530659 µs to v66 expiry and the
  next 1070 µs to parent.
- Adding the two synthetic histories above to v66 timing retained
  430659 versus 270659 µs requested before expiry despite identical
  tails. Both carried the request across expiry and parent entry.
  These are parser tests, not measurements of the failed boot.
- A separate 30000-action burst plus two later competing actions
  used seven of nine writes, 62 rows and at most 902 characters
  before newline. Both boundary orders, tied events, missing parent,
  immediate confirmation, invalid totals and mixed versions were
  tested. Both v85 captures, v86 and v87 still passed the host check.

The private image passed AVB and archive checks. Only the shutdown
reader and freshly tagged retention collector changed among 48
entries. The four companion images are identical to v87. Startup
accounting, 500 ms UIC and 50 ms NOP waits, power settings, IRQ
routing, NV guard and 120-second return are unchanged. No device
trial yet. Require separate approval and a fresh independently
verified nine-partition backup before a trial.

###### Attended v88 shutdown idle accounting result

**No expiry in this run.** Both the console and one fresh DropBox
record retained the same trial tag and five shutdown batches (62
rows) despite earlier truncation. All 9946 startup events parsed,
128 selected, zero malformed or lost, 21 probes with no misses and
four closed IRQ 365 pairs. All five writes returned zero. Times are
µs from send, split at parent entry into CPU 0 time inside / outside
idle requests. No unknown time or competing IRQ actions were recorded.

| Write | Before parent | After parent | Total wait |
| --- | ---: | ---: | ---: |
| 0x1580 first | 94 / 20 | 0 / 72 | 186 |
| 0x1560 first | 27 / 5 | 1 / 41 | 74 |
| 0x1580 second | 1 / 3 | 0 / 29 | 33 |
| 0x1560 second | 0 / 3 | 2 / 28 | 33 |
| 0xd085 shutdown | 181 / 5 | 6 / 34 | 226 |

First 0x1580 started in state 1, exited at +94 and reached parent
at +114 without re-entry. This breaks the earlier separation by
re-entry. The first 0x1560 started outside a request and entered
at +2. Neither observation establishes the IRQ assertion time.

Shutdown began in state 1. Exit at +175, entry at +177, exit at
+183 and entry at +220 reproduce the reader totals. Parent arrived
at +186, IRQ 365 at +189 and matching reply at +208. The expiry
segment remains tested only by replay. Clock transport returned
zero and firmware -13. Restart was logged at 120.030065 s.

All nine fresh NV copies passed phone and independent host checks.
Both full vendor_boot_b readbacks matched. The guard passed five
parents and nine targets. USB continuity was inconclusive. Fastboot
recorded Volume Down and one B attempt. Stock A booted with matching
fingerprint and vbmeta digest, verity and SELinux enforcing.

###### Offline first 0x1580 comparison after v88

**The 114 µs interval is typical for the first pass in this sample.**
Rechecked five paired 0x1580=2 captures with all 21 probes reporting
zero misses. Each pair reached CPU 0 parent 410, mapped IRQ 365,
first IS 0x400, a matching reply and result zero. Times are µs on
the mono clock from uic_sent unless a different origin is given.
Prior gap runs from the preceding parent exit to this send.

| Boot | Prior gap | First idle exit | Final idle exit | Parent | Parent to result | Second pass to parent |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| v81 | 76 | 148 | 148 | 163 | 40 | 11 |
| v84 | 72 | 139 | 146 | 148 | 28 | 2 |
| v86 | 70 | 89 | 96 | 101 | 39 | 5 |
| v87 | 71 | 90 | 118 | 126 | 53 | 8 |
| v88 | 79 | 94 | 94 | 114 | 72 | 4 |

The first pass followed service of 0x15a8 with a 70–79 µs gap
and used IE 0x470. The second followed 0x1583 with a 2–12 µs gap
and used IE 0x171ef5. Dispatch to send took 6–7 µs on both passes.
The prior gap falls outside the measured wait. The passes differ
in command sequence, spacing and enables, so they cannot isolate
an idle effect. Compare parent entry separately from the result.
For instance v86's second parent arrived at +5 but its result was
another 162 µs later.

v81 recorded just one idle event, an exit, and another IRQ action
at +151. Its summary lacks state at send. The other four started
in state 1 with no competing action before parent. v84, v86 and
v87 re-entered idle and exited 2–8 µs before parent. v88 spent
94 µs inside the existing request and 20 outside. Against v87,
18 fewer requested and 6 more outside give 12 fewer to parent.
Re-entry is unnecessary for a wait over 100 µs. The exit trace
precedes normal local IRQ re-enable. The 20 µs cannot be assigned
to hardware wake or to a pending interrupt without an assertion
timestamp.

**Separate handler cost.** On v88 IRQ 365 appeared at +118, UFS
entry +122, first IS +133, post-IS/IE +140, acknowledgement
bracket +143 to +150, lock +152 to +155, reply +168 and result
+186. Parent to result grew by 19 µs versus v87, comprising 14
more to reply and 5 more from reply to result. The increase more
than offsets the 12 µs saved before parent. None of these later
steps accounts for the initial 114 µs.

**Failure comparison.** The return-check rescue's first 0x1580
timeout has no send, idle or parent timing. Its printk dump showed
IS/IE 0x400/0x470 at +357 µs from the timeout message. The CPU 0
unhandled warning followed the dump by 351893 µs, within the eight
0x1560 failures' 107709–415099 µs range. In the three timed 0x1560
failures the shared post-IS/IE probe ran 793749–928851 µs after
send with the command already cleared. Neither comparison proves
when completion became pending or a shared idle cause. Keep the
separate 0xd085 shutdown observations out of the startup sample.

**Measurement option.** In a private BusyBox replay, moving state-1
entry from 70 to 10 µs before send while keeping exit at +94 and
parent at +114 gave byte-identical v88 reports. A scratch exporter
saved the last CPU 0 transition time at send and distinguished
both cases. The full request spans were 164 and 104 µs in these
synthetic inputs. Neither is a measurement of v88. A future capture
could retain this age with the existing state, explicit unknown
when unavailable and zero for ties. Keep pre-send time out of the
wait totals. This needs no new probes. There is no evidence here
to change either timeout, IRQ routing or idle policy.

###### Offline v89 CPU 0 idle history at UFS send

Both collectors snapshot the existing CPU 0 idle stream at each
retained uic_sent, before startup history buffering or shutdown
batching. This covers both lane selectors, other retained startup
sends and shutdown 0x8118 and 0xd085. Probe selection is unchanged.
Use the mono send timestamp, which follows the command write.

- idle_state is the current request index, -1 outside a request or
  -2 without a preceding state event. State 0 is a valid request.
- Subtract state_age_us from send to locate the latest transition.
  Subtract entry_age_us to locate the most recent request entry.
  An age of -1 means unavailable. Zero denotes a preceding event at
  the same timestamp. Equal timestamps follow trace order.
- During a request the two ages agree. Outside a request the last
  entry may be older than the exit or absent from the capture.
  Keep all pre-send time out of the wait totals. A request does not
  prove hardware residency or establish the IRQ assertion time.

Use check-stock-ufs-startup.py with --require-history for v89.
The shutdown checker requires history for UFS89 and checks the
0xd085 state against the independent segment header. Older reports
remain readable. Missing or contradictory history fails validation.

Private packed BusyBox replay distinguished state 1 entries 70 and
10 µs before send while preserving the 94 µs requested and 20 µs
outside before parent in both cases. Four synthetic lane writes
passed the host checker in 11 batches. Replays exercised ties,
unknown history, an earlier exit and reversed timestamps. ARM64
shutdown replay preserved the v65 and v69 successes and the v66
expiry with unknown prehistory. The 30000-action burst with two
later actions used seven writes for 62 rows. These tests establish
format and accounting behavior only.

AVB, archive and saved Fastboot checks passed offline. Three of
48 entries changed from v88, the startup exporter, shutdown reader
and freshly tagged retention collector. The other four images,
500 ms UIC and 50 ms NOP waits, power settings, IRQ routing, NV
guard and 120-second return are unchanged. No device trial yet.
Require separate approval and a fresh independently verified
nine-partition backup before booting the fixture.

###### Attended v89 CPU 0 idle history result

The console and one fresh DropBox record agree on the retention
tag, 156 startup rows in 13 batches and 62 shutdown rows in five
batches despite earlier truncation. All 10119 startup events parsed,
129 selected, zero malformed or lost, 21 probes with no misses and
four closed IRQ 365 pairs. All seven retained sends have CPU 0
history. Ages are µs before uic_sent. Parent and result are µs
after send. Outside means the last transition was an exit.

| Command | State at send | State age | Last entry age | Parent | Result |
| --- | --- | ---: | ---: | ---: | ---: |
| 0x1580 first | 1 | 70 | 70 | 110 | 185 |
| 0x1560 first | Outside | 98 | 265 | 28 | 64 |
| 0x1571 | 1 | 16 | 16 | 552 | unavailable |
| 0x1580 second | Outside | 169 | 740 | 8 | 82 |
| 0x1560 second | 0 | 122 | 122 | 3 | 142 |
| 0x8118 shutdown | 1 | 186 | 186 | 340 | 425 |
| 0xd085 shutdown | 1 | 7 | 7 | 42 | 78 |

All six retained results were zero. The 0x1571 context includes
the next parent and matching IRQ status at +592 but no result.
Do not count it as a third lane selector or infer a timeout.

CPU 0 requested state 1 just 2 µs after the preceding 0x15a8 parent
exit. The request spanned 167 µs, including 97 after the first
0x1580 send. There was no re-entry. Parent followed exit by 13 µs.
The 110 µs pre-parent wait is within the earlier 101–163 µs range.
The first 0x1560 snapshot independently gives the same earlier entry
and exit. Another request ran from +2 to +23 during that wait.

An older request need not imply later delivery. Second 0x1560 began
122 µs into state 0 and exited at +1. Reply arrived at +19, parent
closed at +28 and CPU 6 reached the waiter lock probe at +136.
The 123 µs from reply to result is separate from interrupt arrival.
Request ages cannot determine residency or IRQ assertion time.

Shutdown 0xd085 exited state 1 at +39. Parent entered at +42,
IRQ 365 at +46 and reply at +66. IRQ 6 arrived at +77, after reply.
The clock warning recurred with transport zero and firmware -13.
Neither timeout reproduced. Restart was logged at 120.032372 s.

The rescue recovered one framing error. All nine fresh NV copies
passed phone and independent host checks. Both full vendor_boot_b
readbacks matched. The guard passed five parents and nine targets.
USB continuity was inconclusive. Fastboot recorded Volume Down and
one B attempt. Stock A booted with matching fingerprint and vbmeta
digest, verity and SELinux enforcing.

###### Offline v89 reply to result and rescue reconstruction

Across 30 successful startup writes in nine saved captures (v80,
v81, v84, both v85 runs and v86–v89), 27 reply-to-result intervals
were 10–20 µs. The median was 13 µs. Match each selector and zero
result before the next dispatch. All replies were on CPU 0 and
all results on the sending CPU 6. The eight earlier second 0x1560
writes took 11–14 µs from reply to result.

| Longer interval | Send to parent | Reply to waiter lock probe | Lock probe to result | Reply to result |
| --- | ---: | ---: | ---: | ---: |
| v86 second 0x1580 | 5 | 129 | 7 | 136 |
| v89 second 0x1580 | 8 | 44 | 5 | 49 |
| v89 second 0x1560 | 3 | 117 | 6 | 123 |

All columns are µs on the trace clock. On the last row, relative
to send, CPU 0 observed the reply at +19, left the UFS handler at
+25 and closed the parent at +28. Its next state-0 request at +29
followed interrupt servicing. CPU 6 reached the waiter probe at
+136, bracketed the active-pointer clear at +138 and +141 and
reported zero at +142. The 108 µs after parent exit and before
the waiter probe cannot be time spent acquiring that host lock.

D1 Image disassembly places the reply probe at the ARG3 store
(0xebb6b0), before the completion call at 0xebb6c4. The waiter
returns from its timed wait at 0xeb39dc, tests the return and loads
the result byte before the probe at 0xeb39e4. Lock acquisition
is called at 0xeb39ec. The gap includes completion signalling and
waiter progress. The trace cannot tell whether CPU 6 slept, ran
other work or was interrupted. In contrast, the three timed lane
failures had already cleared the command by the late IRQ probe.

To separate these costs, bracket the completion call and wait
return and correlate the sender TID with bounded scheduler wakeup
and switch events plus local IRQ and idle edges. Follow migration
and allow a wait that never sleeps. Keep the CPU 0 capture separate.
There is no evidence here for changing timeout, routing or power.

The private rescue was rebuilt from the earlier inventory sources
and retained D1 components. The reader and isolation DTBO matched
their pins. Zeroing only alignment padding in the offline merged
tree reproduced the board pin with identical decoded DTS. The
generic ramdisk prefix matched two retained builds. The new
test-signed init_boot has a different identity. No original image
pin was changed. The 3381112-byte inventory compressed to 1597549
bytes. Initrd and FDT upper bounds remained 0x8903a56a and
0x8a0b2e97. Archive, AVB, manifest, transport tests and saved
capacity and vendor_boot readback checks passed offline. This
does not establish a successful boot or a fresh backup.

###### Offline v90 UFS completion and CPU 6 waiter trace

The combined irq-timing-v5 startup script now brackets the D1
completion call and the sender's return from its timed wait. Both
0x1580 and 0x1560 use the existing selector filters. The new sites
sample registers and command RAM only.

| Probe | D1 site | Meaning |
| --- | --- | --- |
| uic_signal | ufshcd_intr+0x194 | Before preparing the completion argument |
| uic_signalled | ufshcd_intr+0x19c | After complete returns, require pending bit 10 |
| uic_resumed | ufshcd_wait_for_uic_cmd+0x38 | Remaining ticks in x0 before the zero test |

From each lane dispatch through its result, match the sender TID
from the trace prefix. Keep CPU 6 idle transitions, IRQ action
entries and exits, switches involving this TID and migration to or
from CPU 6. Capture waking and wakeup for target CPU 6 or emitters
on CPU 0, then select only this TID. CPU 0 phase accounting remains
separate. No task or unrelated IRQ names enter the summary.

Each waiter row reports the lane index, TID, send and result CPUs,
migration flag and edge counts. Offsets after @ are µs from
dispatch, including ties in trace order. Out value 1 denotes
runnable, 0 another switch-out state. In, wake, waking and move
give CPU numbers. IRQ and end give action numbers. Idle gives the
raw request or exit value. Retain the first four and last eight
edges. If omitted is nonzero, moved is set or the sender was off
CPU 6, do not claim continuous CPU 6 coverage. IRQ action records
cannot account for every exception or time with IRQs masked.

Run check-stock-ufs-startup.py with --require-waiter on the two
matching private copies. Require 24 startup probes with no misses,
closed parent pairs, no loss and valid waiter and CPU 0 summaries.
Compare reply to signal, wake to switch-in, and wait return to
lock probe independently. A waiter may resume before complete
returns or may never switch out. An expired wait can have no reply.
Do not infer wake latency from an absent scheduler event.

Offline replay covered both selectors twice, a late interrupt after
timeout, migration, unrelated wakeups, no switches, tied events,
bounded IRQ bursts and rejection of missing probes or a wrong TID.
The startup decoder also accepted the saved v89 stream in legacy
mode. Shutdown replay and the inventory and re-entry gates passed.
Only the startup helper and freshly tagged retention collector
changed among 48 archive entries. The signed image roundtrip, all
five hashes and saved slot checks passed. Initrd including allowance
ends at 0x891c039a, below 0x8a000000. Both timeouts, power settings,
IRQ routing, NV guard, shutdown collector and 120-second return are
unchanged. Live filter acceptance, ring capacity and timings remain
untested. No device operation was part of this build.

###### Attended v90 UFS completion and CPU 6 waiter result

The rebuilt rescue recovered four USB framing interruptions. All nine
read-only, unmounted NV copies passed phone and independent host checks.
Fastboot returned after one rescue attempt and A was selected. Both
full vendor_boot_b readbacks matched. The v90 guard passed five parents
and nine targets. No Composer payload was sent.

The console and one fresh DropBox record agree on the trial tag,
171 startup rows in 15 batches and 62 shutdown rows in five batches.
All 27742 startup events parsed with 140 selected, no loss or malformed
rows, 24 probes with zero misses and four closed IRQ 365 pairs. Each
waiter switched out non-runnable and back in on CPU 6. All eight edges
per write survived without recorded migration. Times below are µs.

| Write | CPU 6 idle request | Send to parent | Reply to result | Waking to idle exit | Wakeup to switch-in | Send to result |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 0x1580 first | 0 | 132 | 20 | 6 | 1 | 207 |
| 0x1560 first | 0 | 36 | 18 | 4 | 1 | 82 |
| 0x1580 second | 1 | 3 | 154 | 128 | 4 | 180 |
| 0x1560 second | 1 | 3 | 134 | 111 | 5 | 158 |

All four results were zero. For both second writes, CPU 0 bracketed
completion in 2 µs and the waking event fell inside that bracket.
CPU 6 recorded IRQ 2 entry 5 and 4 µs after idle exit respectively.
Each wakeup fell within the IRQ action at trace resolution. Switch-in
to wait return took 4 and 3 µs. Wait return to result took 7 and 8 µs.

The largest part of these two reply gaps precedes CPU 6 idle exit.
This provides a comparison for the v89 second 0x1560 gap. That boot
lacks the CPU 6 edges needed to assign the same cause. Idle requests
do not establish physical residency or the wake interrupt assertion
time. Neither delay reproduces the intermittent lane timeouts.

Shutdown 0xd085 returned zero at +221 µs. The separate
hsios_gpio_ref_clk warning recurred with transport zero and firmware
-13. Restart was logged at 120.029650 s. Neither retained copy shows
init service starts or storageproxyd. Earlier logs are truncated, so
service history is incomplete. USB continuity was inconclusive.
Fastboot recorded Volume Down and one B attempt. Stock A completed
boot with matching D1 fingerprint and vbmeta digest, verity and
SELinux enforcing.

###### Offline CPU 6 idle and completion latency after v90

**Where the extra time went.** Re-decoded the matching v90 console
and DropBox batches. Each row below follows the sender TID across
one switch out, idle request, sched_waking, idle exit, IRQ 2 entry,
sched_wakeup, IRQ 2 exit and switch back in. No edge was omitted.
All times are µs. The four middle intervals from reply through
result sum to the final column.

| Lane write | CPU 6 request | Entry to waking | Reply to waking | Waking to exit | Exit to switch-in | Switch-in to result | Reply to result |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 0x1580 first | 0 | 186 | 4 | 6 | 4 | 6 | 20 |
| 0x1560 first | 0 | 64 | 3 | 4 | 4 | 7 | 18 |
| 0x1580 second | 1 | 21 | 3 | 128 | 12 | 11 | 154 |
| 0x1560 second | 1 | 18 | 1 | 111 | 11 | 11 | 134 |

The two longer gaps spent about 83% between waking and idle exit.
On those writes CPU 0 finished signalling 1 and 2 µs after waking.
CPU 6 took only 4 and 5 µs from wakeup to switch-in. All four
waits returned 125 ticks left. IRQ 2 overlapped wakeup each time,
but v90 did not retain an IPI reason or timestamp the send.

**What state 1 means.** The D1 log identifies CPU 6 as 0x600 and
reports the menu governor and PSCI OSI topology. In the merged
entry 19 tree, cpu@600 references power-domain-cpu6 and its sole
cpu-big-c2 state. D1 psci_cpuidle_probe installs WFI at index 0
and calls dt_init_idle_driver with index 1 at Image 0xe8af5c.
Without wakeup-latency-us the parser adds the 80 µs entry and
400 µs exit estimates at 0xe8a624. The 1300 µs minimum residency
is a selection target. Both wakes began within the nominal entry
budget. The entire requested intervals were just 149 and 129 µs.

The idle events at 0x12d27ec and 0x12d2860 surround the driver
callback. The exit precedes normal local IRQ re-enable and the
rejection check. It cannot prove successful power-down, the
firmware state or physical wake latency. The second pass also
changed IE from 0x470 to 0x171ef5. Four writes on one boot cannot
separate pass order, request age and state. The earlier v86 and
v89 reply gaps lack these CPU 6 events.

**Why this does not explain the lane timeouts.** D1 complete stores
the completion count at 0x189294 before try_to_wake_up at 0x1892b4.
After schedule_timeout the waiter locks and checks that count at
0x12e0e0c–0x12e0e14. With a completion present it returns at least
one tick even if the remaining time was zero (0x12e0e40–0x12e0e44).
A delay solely in resuming this waiter after a recorded completion
cannot account for the missing replies on the timed failures.

In v79 the first 0x1560 returned -110 at +505658 µs from send.
The post-IS/IE probe followed 288091 µs later with the command
cleared. The two earlier timed failures in the retained comparison
had gaps of 374269 and 415447 µs in that same order, without a
matching reply. Across the nine lane failures (eight 0x1560 and
one 0x1580) the dumps showed pending enabled status after expiry.
Rechecking v79, its rescue retry and the 0x1580 rescue puts the
dumps 377, 378 and 357 µs after the respective printk messages.
None dates hardware assertion. The separate v90 shutdown 0xd085
succeeded in 221 µs without CPU 6 scheduler tracing.

**Next passive measurement.** Keep CPU 0 parent and handler timing.
For the waiter, D1 contains ipi_send_cpu (target CPU 6), ipi_entry
and ipi_exit (on CPU 6) and cpu_idle_miss. The queued wake path
can emit the send event before arch_send_call_function_single_ipi.
Keep only numeric timing and classified reasons, with no pointers
or symbol strings. Check for an early return from state 1 with
a shallower state available. Missing events can reflect coalesced
work or another path. Preserve the timeout and late-handler tail
even if optional events are unavailable. Leave power, routing and
both timeouts unchanged.

###### Offline v91 CPU 6 IPI delivery and idle exit

For each 0x1580 and 0x1560 dispatch through read_result, compare
the sender's waking edge with the IPI send, CPU 6 idle exit,
IRQ action, IPI handler and wakeup. Keep the v90 waiter row and
the CPU 0 delivery trace. The startup instance tries four extra
filters independently. Each successful enable sets its mask bit.

| Mask value | Tracepoint | Filter | Recorded value |
| --- | --- | --- | --- |
| 1 | ipi_send_cpu | cpu == 6 | Sending CPU |
| 2 | ipi_entry | CPU == 6 | Reason class |
| 4 | ipi_exit | CPU == 6 | Reason class |
| 8 | cpu_idle_miss | cpu_id == 6 | State index with above or below |

Reason 1 means function call, 2 rescheduling and 0 other. Omit
symbols, addresses and raw strings. In the ipi row, send:0@37/3
means CPU 0 targeted CPU 6 at dispatch +37 µs after three waiter
edges in merged trace order. Use the suffix to resolve timestamp
ties without assuming cross-CPU causality. Keep the first four and
last eight records independently of the waiter budget.

Run check-stock-ufs-startup.py --require-ipi on each matching
copy. Require mask 15, zero invalid or omitted records and complete
waiter coverage. An armed empty window supplies no latency sample.
For partial support use --require-waiter to recover UFS evidence.
Check sender CPU and migration before attributing a wake. Compare
the send to idle exit and handler entry separately. The send site
precedes the architecture call and handler entry follows IRQ
dispatch. Neither dates hardware assertion. Coalescing, unrelated
IPIs and window boundaries can prevent pairing. An above miss
supports an early idle return when a shallower state was available.
An absent miss cannot establish residency.

BusyBox replay covered ties, both lane pairs, malformed input, a
204-event burst and an expiry with a late handler and no optional
filters. Both saved v90 copies passed the legacy waiter check.
Only the startup helper and freshly tagged collector changed among
48 archive members. AVB, five image hashes, saved slot checks,
re-entry and inventory gates passed. The initrd allowance ends at
0x891c0640 below 0x8a000000. Both timeouts, power settings, IRQ
routing, NV guard, shutdown collection and the 120-second return
are unchanged. Live filter support and ring capacity remain open.
No phone operation was part of this build.

###### Attended v91 CPU 6 IPI delivery and idle exit result

The fresh rescue verified nine read-only, unmounted NV copies on the
phone and independently on the host. Fastboot recorded one rescue
attempt and A was selected. Both full vendor_boot_b readbacks matched.
The v91 NV guard passed five parents and nine targets.

Console and fresh DropBox traces agreed on the trial tag, 175 startup
rows in 15 batches and 62 shutdown rows in five batches. All 25444
events parsed with 140 selected, four closed IRQ 365 pairs, no loss
or malformed rows and zero misses across 24 probes. All four optional
filters armed. No IPI or waiter edges were invalid or omitted.

Each write returned zero. CPU 6 requested idle state 0 and the waiter
remained on CPU 6. Offsets below are differences in µs. IPI send is
the CPU 0 send tracepoint targeting CPU 6. Handler entry is the
function-call IPI entry within CPU 6 IRQ 2.

| Write | Waking to IPI send | IPI send to idle exit | Idle exit to handler entry | Handler entry to wakeup | Wakeup to switch-in | UIC send to result |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| First 0x1580 | 1 | 2 | 2 | 1 | 2 | 44 |
| First 0x1560 | 2 | 1 | 3 | 3 | 4 | 44 |
| Second 0x1580 | 1 | 2 | 1 | 3 | 3 | 52 |
| Second 0x1560 | 1 | 2 | 1 | 3 | 3 | 46 |

Every wakeup fell between function-call entry and exit. No idle miss
was recorded. Waking to idle exit took 3 µs throughout. The v90
state 1 windows of 128 and 111 µs remain unpartitioned. These edges
do not establish hardware assertion time or physical idle residency.
The intermittent startup and shutdown UFS timeouts did not recur.

Shutdown 0xd085 returned zero at +224 µs. The separate
hsios_gpio_ref_clk timeout recurred with transport zero and firmware
-13. Restart was logged at 120.029685 s. No Composer payload was
sent. Neither retained copy shows init service starts or storageproxyd.
Earlier service history is incomplete. USB continuity was inconclusive.
Fastboot recorded Volume Down and one B attempt. Stock A booted with
the same D1 fingerprint and vbmeta digest, verity and SELinux enforcing.

###### Attended v91 retry with CPU 6 state 1

The fresh rescue recovered three USB framing interruptions. All nine
read-only, unmounted copies passed phone and independent host checks.
Fastboot recorded one rescue attempt and A was selected. Both full
vendor_boot_b readbacks matched. The unchanged v91 fixture passed
the NV guard for five parents and nine targets.

Console and fresh DropBox records share the v91 tag and a boot ID
distinct from the first trial. The two copies agree on 175 startup
rows in 15 batches and 62 shutdown rows in five batches. All 25999
startup events parsed with 140 selected, no loss, no malformed rows,
24 probes with zero misses and four closed IRQ 365 pairs. All four
filters armed. Each window retained eight waiter and three IPI edges
without migration, omissions, invalid records or reported idle misses.

All four writes succeeded. Times are µs. Parent means the first
observed aggregator entry. The IPI send tracepoint ran on CPU 0
targeting CPU 6. Every wakeup fell within a function-call IPI on IRQ 2.

| Write | CPU 6 request | UIC send to parent | Reply to result | Waking to IPI send | IPI send to idle exit | Exit to IPI entry | UIC send to result |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| First 0x1580 | 0 | 308 | 26 | 7 | 2 | 2 | 395 |
| First 0x1560 | 0 | 54 | 18 | 3 | 1 | 2 | 100 |
| Second 0x1580 | 1 | 2 | 152 | 1 | 122 | 5 | 176 |
| Second 0x1560 | 0 | 4 | 26 | 2 | 3 | 1 | 47 |

On the second 0x1580 write, waking to idle exit took 123 µs,
comparable to v90. Only 1 µs preceded the IPI send tracepoint.
After idle exit, CPU 6 entered the function-call handler at +5 µs,
recorded wakeup at +7 and switched in at +13. Across both v91 boots
the seven state 0 sends preceded idle exit by 1 to 3 µs. The single
state 1 sample cannot separate hardware delivery from idle exit costs.

The first 0x1580 delay preceded the reply. CPU 0 had requested state 1
72 µs before UIC send, recorded idle exit 284 µs after send and entered
the parent 24 µs later. No competing IRQ action was recorded in that
window. Neither interval dates hardware assertion or explains a 500 ms
timeout. Shutdown 0xd085 returned zero at +239 µs. The separate
hsios_gpio_ref_clk timeout persisted with transport zero and firmware -13.

No Composer payload was sent. Neither retained copy shows init service
starts or storageproxyd. Earlier service history is incomplete. Restart
was logged at 120.032059 s. USB continuity was inconclusive. Fastboot
recorded Volume Down and one B attempt. Stock A booted with matching
D1 fingerprint and vbmeta digest, verity and SELinux enforcing.

###### Offline comparison of the two v91 retry delays

Re-decoded both copies from v89, v90 and both v91 boots. The two
longer intervals on the retry occurred on different 0x1580 writes
and on opposite sides of the matching UFS reply. All times are µs.

**Second write, CPU 6.** From dispatch the parent ran at +9, reply
at +31, waking at +34, CPU 0 IPI send at +35 and the probe after
complete at +37. CPU 6 logged idle exit at +157, function-call
entry at +162, wakeup at +164, switch-in at +170 and result at +183.
Thus 120 of the 122 µs from send to exit elapsed after the completion
call had already returned on CPU 0. Only 6 µs separated wakeup from
switch-in. All eight v91 waits returned with 125 ticks left.

The seven state 0 windows took 1–3 µs from IPI send to exit. Two
of those sends came 22 µs after idle entry, exactly the spacing of
the state 1 send. They took 1 and 3 µs. The state 1 request lasted
144 µs, with waking to exit at 123 µs versus 128 and 111 on the two
v90 state 1 requests. Only v91 timestamps the IPI send.

The saved D1 Image matches the disassembly input byte for byte.
On the queued wake path, try_to_wake_up calls __ttwu_queue_wakelist
at 0xab768. The queue helper traces the send at 0x1be3ac before
arch_send_call_function_single_ipi at 0x1be34c, which calls
__ipi_send_mask at 0x115e4c. These calls run inside the observed
signal bracket. This bounds sender work but cannot date receipt.
The domain idle path calls psci_cpu_suspend_enter at 0x12d5a70
and runs domain and CPU PM cleanup before the idle exit trace.
The request and exit markers surround the driver call at 0x12d282c.
Exit at 0x12d2860 precedes local IRQ enable at 0x12d287c. The miss
check follows that enable and skips negative driver returns at
0x12d2880. Absence of a miss cannot prove admission or residency.

**First write, CPU 0.** Compare the same first 0x1580=2 after
0x15a8 with IE 0x470. Prior gap starts at previous parent exit.
Age is time since the last idle request at send. The next two
columns partition send to parent. The last three cover the handler
and waiter through the result.

| Boot | Prior gap | State | Age | Requested | Outside | Parent to first IS | First IS to reply | Reply to result |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| v89 | 72 | 1 | 70 | 97 | 13 | 19 | 41 | 15 |
| v90 | 72 | 1 | 70 | 118 | 14 | 21 | 34 | 20 |
| v91 | 72 | 0 | 71 | 0 | 9 | 6 | 10 | 19 |
| v91 retry | 73 | 1 | 72 | 284 | 24 | 24 | 37 | 26 |

The retry spent 284 of 308 µs inside one existing request, with no
other recorded IRQ action before parent entry. Compared with v90,
166 of the extra 176 µs overlapped that request. CPU 0 exited at
+284, parent 410 entered at +308, IRQ 365 at +314 and the first
IS sample showed 0x400 at +332. Reply arrived at +369 and result
at +395. The initial v91 idle exit tied the send at trace resolution.
The retry's CPU 6 IPI send to exit took just 2 µs on this write.

Entry 19 maps CPU 0 state 1 to cpu-lit-c2 and CPU 6 state 1 to
cpu-big-c2. Entry, exit and minimum residency values are 120/300/1800
and 80/400/1300 respectively. These parameters cannot convert either
request interval into a measured physical exit latency. A controller
still working while the CPU sleeps gives the same ordering.

**Timeout comparison.** D1 stores completion before waking the task.
A slow switch back after that store cannot explain the missing reply
on the timed lane failures. On v79 the first 0x1560 returned -110 at
+505658 and the post-IS/IE probe found a cleared command at +793749.
Rechecking v79, the retry rescue and the 0x1580 return-check rescue
places pending and enabled dumps 377, 378 and 357 µs after the timeout
messages. The dumps give no earlier assertion timestamp. The 308 µs
pre-parent interval is in the phase worth measuring, but accounts
for under 0.062% of the 500 ms wait.

The retained v66 shutdown comparison has expiry at +530659 and
next parent at +531729 with the pointer already clear. In v84
the CPU 0 warning followed the timeout message by 103 µs on the
printk clock. Neither failure has the complete idle and IPI history.
The retry's 0xd085 succeeded at +239. Keep the nine startup failures
and 28 shutdown timeouts separate.

**Remaining measurement gap.** The driver return moves from w0 to
w20 at 0x12d2830. D1 passes that value to the Android CPU idle exit
hook at 0x12d2864–0x12d286c. The saved symbol map has event_cpu_idle
and event_cpu_idle_miss but no corresponding event descriptor for
the Android hook. Do not assume it is available through tracefs.
Before another trial, check whether existing runtime PM resume
events cover the domain resume on both CPUs and can distinguish
it from unrelated devices without adding probes in idle code.
Preserve the expiry and late-parent tail. These timings do not
justify changing power policy, IRQ routing or either timeout.

###### Offline runtime PM tracepoint assessment after v91

**Partial separation is possible.** A CPU-domain runtime resume
marks software progress after the PSCI call. It can expose a long
resume tail before the CPU idle exit event. It cannot date interrupt
assertion, determine physical residency or separate time in firmware
from time waiting for the controller. Neither v91 capture armed
these events. Re-decoding the matching copies confirms the outer
intervals only.

**Which device to follow.** Checked the saved D1 Image against the
disassembly input byte for byte and verified the merged entry 19 tree.
Both v91 boots logged OSI initialization. The sole power-domain name
on cpu@0 and cpu@600 is psci. With OSI support the probe calls
dt_idle_attach_cpu at Image 0xe8b074. Successful attachment installs
the ordinary domain idle callback at 0xe8b0bc–0xe8b0c0. Attachment
marks the device IRQ safe at 0xe8ad30. The name lookup returns
index zero and genpd_dev_pm_attach_by_id calls dev_set_name at
0xb27188 with genpd:%u:%s. Expect genpd:0:cpu0 and genpd:0:cpu6.
Verify both names in a live trace before claiming coverage.

**Ordering for an ordinary domain idle request.** Follow the same
CPU and virtual device throughout. The suspend-to-idle callback
takes a different path. State 0 WFI needs no matching PM pair.

| D1 Image site | Observation |
| --- | --- |
| 0x12d27ec | CPU idle request before the driver |
| 0x12d5a60 | Synchronous runtime put, suspend only on the zero-count path |
| 0x12d5a64–0x12d5a70 | Choose domain or per-CPU state and call psci_cpu_suspend_enter |
| 0x12d5a84 | Synchronous runtime get after that call returns, including an error return |
| 0x168294–0x1682a4 | Acquire the device lock before entering rpm_resume |
| 0x12d5a90–0x12d5a9c | Vendor exit hook, CPU PM exit and domain state reset |
| 0x12d2860 | CPU idle exit before normal local IRQ enable |

The rpm events therefore omit some work around the firmware call.
A resume entry can follow a failed or skipped transition. Both
v91 boots logged forced PSCI domain sync at 12.77 s, after lane
setup at 2.77–2.80 s. The sync callback sets psci_pd_allow_domain_state
at 0xe8b804. With state data present and this flag clear,
psci_pd_power_off returns -16 before setting a domain state.
genpd_runtime_suspend calls genpd_power_off at 0x237af8 and can
still return zero at 0x237b3c. The idle driver falls back to its
per-CPU parameter if no domain state was set. A successful runtime
suspend alone cannot prove domain power-off. Do not equate this
startup path with shutdown after synchronization.

**Bounded passive option.** The D1 event descriptors for
rpm/rpm_suspend and rpm/rpm_resume expose a dynamic name, flags,
usage_count and irq_safe. Both synchronous wrappers pass flags 4.
Use a private startup instance with exact CPU and name pairs.
Keep only numeric edge offsets, counts and flags. If available,
pair rpm/rpm_return_int by CPU, name and operation. Its ip field
identifies a kernel site, shared return events also cover rpm_idle,
and nested calls can intervene. Discard addresses and symbol text.
Reject ambiguous pairs. rpm/rpm_status reports logical transitions
only. A missing event, unmatched boundary or overrun cannot establish
a zero duration. Retain the preceding idle request and PM edges
across dispatch, especially for CPU 0. Keep the existing expiry
and late-handler evidence independent of optional event availability.

For CPU 0 on the first retry write, the request began 72 µs before
send, exit followed send by 284 µs and parent entry took another
24 µs. A resume marker at +10 or +274 would leave 274 or 10 µs
respectively to idle exit. For CPU 6 on the second write, the
request preceded IPI send by 22 µs. The same 122 µs interval could
split as 10+112 or 112+10. These are synthetic splits. If resume
precedes the send, record that order instead of clipping the delta.
The sender tracepoint precedes hardware delivery. Even a late
resume marker cannot assign the earlier time to one source.

**Controller limit.** The ufs/ufshcd_runtime_suspend and resume
events describe whole UFS PM callbacks, with elapsed time, error
and device/link states. They have no lane selector or interrupt
timestamp. Exclude ufs/ufshcd_uic_command from a passive test.
The completion path at 0xebb70c passes type 1 and the enabled
helper calls readl at 0x254704, 0x254714, 0x254724 and 0x254734
for offsets 0x90 through 0x9c. This adds reads after handler entry.

The useful next question is how much of each delay remains after
runtime resume starts. Neither PM stream can establish the cause
of the intermittent 500 ms waits. No device operation, new probes,
power changes, timeout adjustment or IRQ rerouting were needed.

###### Offline v92 CPU 0 and CPU 6 runtime PM trace

The combined v5 startup instance adds three optional stock rpm
events. Limit them to the idle task on CPU 0 with genpd:0:cpu0 or
CPU 6 with genpd:0:cpu6. Suspend and resume require flags 4.
Mask bits 1, 2 and 4 indicate successful suspend, resume and
return filter setup respectively. No ufshcd_uic_command event,
new probes or extra register reads are used.

Each lane has two rpm rows. Keep the start of an open request
across dispatch. Pre counts the edges from before dispatch, including
timestamp ties. Each CPU independently keeps the first four and
last eight edges, with an explicit omission count. Offsets after
@ are signed µs from dispatch. Preserve row order at ties.

| Edge | Numeric value |
| --- | --- |
| idle, exit | Requested index, then zero at the exit marker |
| put, get | Usage count at runtime suspend or resume entry |
| putret, getret | Signed operation return code |
| send | UIC sender CPU on the CPU 0 timeline |
| ipi | IPI source CPU on the CPU 6 timeline |

The parser classifies return sites locally and excludes rpm_idle.
Unknown sites or malformed PM events increase the invalid count.
No symbol text or addresses enter the summary. Run
check-stock-ufs-startup.py --require-rpm against both fresh copies.
Strict checks require mask 7, no omissions or invalid PM records,
matching send markers, CPU 0 history at send and CPU 6 waiter
transitions. For state 1 require one suspend and resume with counts
0 and 1 and both returns zero. An unanchored trailing request may
still be open at result. CPU 0 can re-enter idle while CPU 6 finishes.
Neither a trailing prefix nor a state 0 window supplies a PM sample.

For a complete state 1 request spanning a send, compare get minus
send and exit minus get. On CPU 6 use the matching ipi marker.
Keep negative deltas if resume began before send. Multiple candidate
IPIs, migration or missing requests prevent attribution. PM events
cannot date hardware assertion or prove physical residency. If PM
coverage fails, use --require-ipi for the earlier evidence and check
the shutdown stream separately.

BusyBox replay passed both selectors twice, negative offsets, resume
before send, tied IPI and resume, a wrong device, a 207-edge CPU 6
burst and a timeout with late IRQ and no PM filters. Host tests
checked missing, nested and failed operations, mismatched anchors
and the open trailing request. Both v91 boots still decode in IPI
mode and fail the v92 requirement as expected.

The signed roundtrip, five image hashes, saved slot checks, inventory,
re-entry and shutdown tests passed. Only the startup helper and
freshly tagged collector changed among 48 archive entries. The
initrd allowance ends at 0x891c0a50 below 0x8a000000. Both timeouts,
power settings, IRQ routing, NV guard, shutdown collector and
120-second return are unchanged. Live filters, device names, return
symbol formatting and ring capacity remain unverified. No device
operation was part of this build.

###### Attended v92 runtime PM result

The fresh rescue recovered three USB framing interruptions. All nine
read-only, unmounted NV copies passed phone and independent host checks.
Fastboot recorded one rescue attempt and A was selected. Both full
vendor_boot_b readbacks matched. The v92 guard passed five parents
and nine targets. No Composer payload was sent.

Console and fresh DropBox records matched the trial tag and agreed
on 183 startup rows in 17 batches and 62 shutdown rows in five batches.
All 32465 startup events parsed with 140 selected, no malformed or
lost events, 24 probes with zero misses and four closed IRQ 365 pairs.
Both copies passed --require-ipi. Strict --require-rpm rejected the
capture because the bounded CPU 0 summaries omitted five edges.
The PM mask was 7 with zero invalid records on both CPUs.

All four writes returned zero with 125 ticks left. Times in µs
from UIC send, except the CPU 6 interval measured from IPI send.

| Write | CPU 0 at send | First idle exit before parent | Parent | Result | CPU 6 IPI to exit |
| --- | --- | ---: | ---: | ---: | ---: |
| First 0x1580 | State 1 | 121 | 138 | 185 | 1 |
| First 0x1560 | State 1 | 120 | 136 | 181 | 2 |
| Second 0x1580 | Awake | None | 7 | 35 | No IPI |
| Second 0x1560 | State 0 | 1 | 4 | 57 | 1 |

CPU 0 recorded 14 and 15 edges on the first two writes. The first
four slots held idle entry, put, put return and send. Keeping the last
eight then dropped the initial resume boundaries on both writes and
the first exit on the second. Independent CPU 0 phase rows retained
both exits. Each later state 1 request lasted 11 µs. Its get occurred
5 µs before exit and get returned zero 3 µs before exit. These later
pairs cannot partition the earlier 121 and 120 µs waits. CPU 6
requested state 0 three times and recorded no idle or IPI edge on
the second 0x1580. No CPU 6 state 1 PM pair was observed.

Before repeating, reserve space for the request spanning send through
its first exit, independently of re-entry and trailing idle activity.
Replay both overflow patterns and preserve explicit omission counts.
No PM timing can be recovered for the missing boundaries from these
two copies.

Shutdown 0xd085 returned zero at +234 µs. The separate
hsios_gpio_ref_clk timeout persisted with transport zero and firmware
-13. Restart was logged at 120.030874 s. Neither retained copy shows
init service starts or storageproxyd. Earlier service history is
incomplete. USB continuity was inconclusive. Fastboot recorded Volume
Down and one B attempt. Stock A booted with matching D1 fingerprint
and vbmeta digest, verity and SELinux enforcing.

###### Offline v93 first resume and idle exit

The v92 context ring dropped the first resume pair on both initial
lane writes. Keep that ring and add a separate first row per CPU
and lane. At UIC send on the CPU 0 timeline or the first IPI to
CPU 6, copy the idle request already in progress, including any
resume before the send. Stop at its first idle exit. Later requests
cannot replace those edges. Carry idle history across dispatch but
never carry a send marker from a previous lane.

Start is the zero-based index in the full rpm sequence. Count includes
the marker. The snapshot holds eight edges per CPU. An overflow
retains the count alone. Open means the request was still pending at
result. An awake send records just its marker. No IPI gives an empty
CPU 6 row. Neither case nor state 0 yields a state 1 resume sample.

Use check-stock-ufs-startup.py --require-first on both fresh copies.
It checks the snapshot against overlapping context, send history,
available first CPU 0 exit and CPU 6 waiter order at the IPI, including
timestamp ties. Multiple sends on a timeline, overflow, open requests,
missing filters and failed or incomplete state 1 pairs disqualify the
sample. Use --require-rpm separately for complete rolling context.
A later gap can fail that check while the first request remains intact.

Synthetic BusyBox replays retained the same first resume and exit
with 14, 15 and 207 CPU 0 edges. Both selectors twice passed the new
check. A 207-edge CPU 6 request overflowed explicitly. Timeout and
late IRQ replay still decoded. Both saved v92 copies match in IPI
mode and lack the new rows. No missing v92 times were reconstructed.

The signed archive roundtrip, five image hashes, saved slot checks,
inventory, re-entry and shutdown tests passed. Only the startup helper
and freshly tagged collector changed among 48 entries. The initrd
allowance ends at 0x891c0bce below 0x8a000000. Both timeouts, power
settings, IRQ routing, NV guard and 120-second return are unchanged.
No new probes or register reads. Live coverage remains untested.

###### Offline rescue tracing after v92

**Keep the verified backup rescue unchanged.** It has no UFS probe
payload. A later fixture cannot observe the rescue that precedes it.
The [return check](#attended-fastboot-return-check-after-v80) stopped
at the first lane write and the [v82 rescue](#attended-v82-backup-rescue-stopped-at-ufs-nop-out)
stopped at NOP OUT. Both failed before USB backup. This makes the
rescue a useful observation point during required backups, but the
two failures have different command paths and no proven common cause.

**What was checked.** Inspected the saved rescue init, manifest and
archive contents. Replayed the relevant shell branches in isolation
with temporary marker files and a stub for the terminal wait. The
USB2 plus UFS trace guard rejected the reader. Independently, even
with the trace flags set and a successful guard, the trace completion
branch ended inventory before USB2 setup. The saved init loads
`ufs.ko async_probe=1` and allows 20 inventory sleeps. It predates
the timing profiles and four-sleep freeze in the current source.

The current [packer](bringup/pack-stock-inventory.py) ties IRQ timing
to the late USB Composer configuration. The [inventory init](bringup/stock-inventory-init)
also requires Composer for a nonempty timing marker. Its timing path
ends after the NV check, before reader startup. Copying a marker or
switching on the existing flags cannot produce a backup plus trace.

**Candidate for offline development.** Use a distinct, opt-in
reader profile with its own packaging and init checks. Leave ordinary
rescue images and their marker exclusions intact. Reject mixed modes,
symlinks, missing helpers and mismatched kernels. No Composer, new
USB commands, policy changes, extra MMIO or shutdown watcher.

1. Before module load, arm the [v81 dual-lane profile](#offline-d1-v81-dual-lane-delivery)
   on the exact D1 build. The [UIC helper](bringup/stock-ufs-uic-trace.sh)
   resolves input 26 dynamically. Compare both selectors, IRQ entry,
   completion and expiry. The [v83 NOP profile](#offline-v83-d1-nop-out-timing)
   replaces the lane probes and dump routine. It cannot cover both
   paths by stacking flags. Keep the 500 ms UIC and 50 ms NOP waits.
2. Bound the temporary trace instance to the existing 2 MiB per CPU.
   Freeze after four unsuccessful inventory sleeps while retaining
   all 20 scan attempts. On early module failure or incomplete discovery,
   preserve a bounded numeric failure record before the terminal wait.
   Distinguish an incomplete trace from a command that never started.
3. Dump and [remove probes and unmount tracefs](bringup/stock-ufs-power-trace.sh)
   before exposing USB. The current close helper combines export and
   cleanup status. Fail closed if cleanup cannot be verified. Keep
   the final inventory, NV guard and restricted reader mandatory.
   A trace never substitutes for nine independently verified copies.
4. Keep the reader's 180 s no-host return, extension to 1,200 s only
   after a host probe, and warm return on reader completion. The
   120 s fixture timer is separate. On failure return to stock A and
   match a unique attempt tag in the retained console. A successful
   rescue followed by a fixture can lose that console. Do not boot A
   just to fetch it and then reuse the stale backup.

Before any hardware proposal, replay successful discovery, both lane
timeouts, NOP failure, missing filters, full buffers, cleanup failure,
guard refusal and no host. Verify the default reader stays identical,
that no failure opens USB before the guard, and that bounded export
fits the discovery window. Test retention across a subsequent B boot
offline. The branch replay did not measure device overhead or prove
that a traced rescue can complete a backup. No rescue image was changed.

###### Attended v93 rescue stopped at lane setup

On 2026-12-22 the unchanged rescue passed image checks and the full
64 MiB vendor_boot_b readback. The USB reader never appeared during
the 100 s discovery window, including after reconnection. There was
no fresh backup. The host neither staged nor booted the v93 fixture.

Direct ramoops and the single new SYSTEM_LAST_KMSG agree on the UFS
failure and return request. Times are seconds on the rescue kernel clock.

| Time | Observation |
| ---: | --- |
| 2.084751 | UIC command 2 completion timed out |
| 2.084781 | Setting lane attribute 0x1580 to 2 failed with -110 |
| 2.085113 | IS/IE 0x400/0x470, followed by command words 2 / 0x15800000 / 0 / 0 |
| 2.085938 | Asynchronous scan failed with -110 |
| 2.496526 | CPU 0 logged an unhandled 0x400 interrupt |
| 2.496628 | IS/IE 0/0x470 |
| 21.599737 | Inventory incomplete |
| 180.877614 | No-host timer requested restart |

Like the [return-check rescue](#attended-fastboot-return-check-after-v80),
completion was pending and enabled in the first dump. The CPU 0 log
followed the timeout message by 411.775 ms. Neither message dates
hardware assertion. The rescue lacks the v93 CPU 0 and CPU 6 probes,
so no first resume or idle exit can be inferred from this interval.

Fastboot reported Volume Down and two B tries remaining from three.
Stock A was selected and verified before reboot. Android completed
boot with the preflight D1 fingerprint, vbmeta digest and verified
boot state, with verity and SELinux enforcing.

This used the last dedicated UFS session. No retry. Across 13 fixture
boots from v81 through v92 no trace caught a timeout. The v84 shutdown
error occurred after tracing closed. Resume offline display work with
the v79 retention checks.

###### Offline Composer retention recheck after v93

The [v79 fixture](#offline-d1-composer-v79-frame-retention) stopped
before Composer. Its signed image is a baseline only. The original
collector rebuilt byte for byte. All five image hashes, init_boot AVB,
the 46 archive entries against v78, the timer, NV guard and the
packed probe definitions on mock tracefs checked out.

**Two counterexamples.** Two output-0 interrupts on one CPU can have
the same printed entry time. In replay, a handled second exit completed
a signal from an unhandled first interrupt. Pair by IRQ occurrence.
With overlapping HAL workers, the later submission could return first
and displace the earlier successful submission. Rank qualifying calls
by submission order in the trace, including timestamp ties. Withhold
the match if an earlier qualifying call still lacks a result. The
corrections are in source only. No probe, policy or service changes.

**Re-entry.** Inserted five synthetic frame rows after the service
identities in 37 recovered v78 rows. The 42 rows used 6,687 of 7,680
budgeted bytes. The recovered source, row order and independently
calculated CRC survived a second relay. Packed BusyBox gate replay
allowed the verified rescue case only. Status 2 relayed earlier
evidence and suppressed startup. Missing, damaged or oversized
evidence also suppressed startup. This does not prevent B re-entry
or restore a console already lost before recovery.

**Read the five rows separately.** Verify the trial and source boot
identities, CRC, Composer PID, Binder profile, both complete Binder
counts and successful publication. Require a paired client path 1.
Compare its finish with mode submission on the mono clock. A commit
before the client cannot demonstrate a client-driven frame. Require
one mode blob and one output-0 fence matched by timeline, context and
sequence number. A blocking call can finish after the signal.

A joined fence can coexist with a client error or an earlier bit-0
sample. Compare the end row's first timestamp with the IRQ pending
timestamp. If the first sample precedes the matched one, report the
later fence separately. Equal rounded times alone cannot disambiguate
multiple samples in one microsecond. A successful relay proves neither
delivery to SurfaceFlinger nor visible pixels. Live client creation,
first scanout and matching CRTC fence remain open.

###### Offline v94 Composer frame retention

Use the verified [v79 Composer archive](#offline-d1-composer-v79-frame-retention)
and its collector build command with a fresh private tag and the
[corrected ordering logic](#offline-composer-retention-recheck-after-v93).
Replace only `grizzly-composer/trace-collector` in init_boot. The
46-entry archive comparison confirmed the other 45 entries, including
init, the prior-console gate, trace definitions, runtime and NV guard,
were unchanged. The payload digest and size matched. The signed
ramdisk round trip, AVB verification, five image hashes, saved slot
checks and handoff bounds passed. The initrd allowance ends at
0x891b6072 below 0x8a000000. No device operation was performed.

**Replay.** Run `python3 test-stock-composer-frame.py` and
`python3 test-stock-composer-retain.py` from bringup. The latter
now feeds the frame formatter into the retention parser. Native and
arm64 replay covered a successful client path and output-0 signal
on either side of the commit return. The matching timeline, context,
sequence number and bit-0 sample survived two simulated B re-entries.
A different sequence number stayed unmatched. The ordering cases
rejected a different IRQ exit at the same timestamp and a later
submission that returned first.

In a separate replay, combining 37 saved v78 rows with five synthetic
frame rows used 6,687 of 7,680 bytes. Both relays preserved the
original source and all 42 rows with an independently checked CRC.
The earlier IRQ, failed client and mode-before-client cases also
survived as distinct records. The packed BusyBox gate with simulated
collector statuses suppressed startup on recovery and on failure.
Probe setup on mock tracefs and offline NV transport and return tests
passed. This does not establish live probe availability or scanout.

**Attended use requires separate approval.** Verify a fresh guard-backed
nine-partition backup first. Use the Composer sender with the verified
payload, retain the independent 120 s return and follow the
[return precautions](BRINGUP-M1.md#return-risks). Never deliberately
re-enter B to test retention. On an unexpected re-entry, return to A
without sending another payload. Verify source identity and CRC before
reading the recovered rows. Check successful publication, client path
and timing separately from the fence match. If an earlier bit-0 event
exists, report it separately. If rounded timestamps leave the order
ambiguous, leave first scanout unconfirmed.

###### Attended v94 Composer frame-start and fence

Adrien Lacombe approved the fresh NV rescue, one attended v94
boot on B after verification and the return to stock A.

The rescue recovered from serial framing errors. All nine unmounted,
read-only NV partitions passed phone-side and independent host checks.
Fastboot returned to A selection without starting Android. The five B
images passed staging checks including the full 64 MiB vendor boot
readback. The fixture verified all 131,027,802 payload bytes. Six NV
guard passes reported five parents and nine targets through handoff.

**Service boundary.** The direct console starts at kernel time zero.
Its `init: starting service` lines name logd, servicemanager,
vndservicemanager, pixel.graphics.allocator-aidl, vendor.hwcomposer-3,
surfaceflinger and bootanim. Neither capture mentions storageproxyd.
The shorter DropBox tail omits startup and the boot marker. The direct
marker matched v94. Both logs agree on publication, all five frame rows,
the return request and the shutdown failure.

**First captured frame-start and its matching fence.** The Composer PID
from init matched the HAL publication thread and client record. Binder and BinderRetry reported
all 157 and 58 hits respectively. Times below are seconds since boot.

| Time | Stock D1 evidence |
| --- | --- |
| 50.170419 | HAL publication returned zero. |
| 55.525307–55.540624 | Client creation took the success path (`path=1`). |
| 55.633830–55.633841 | Mode selected and submitted with `0x400` (allow modeset, test-only clear). |
| 55.633916 | One mode blob and one output fence, `CRTC:32-Out_ctrl0`, context 1, sequence 1. |
| 55.899015–55.899106 | CPU 0 handled IRQ 387. The existing ISR read `0x06000001` at 55.899032 and signaled that fence at 55.899098. |
| 55.899200 | The blocking commit returned successfully after IRQ exit. |

The first bit-0 timestamp equals the matched pending timestamp. The
signal followed by 66 µs in that same handler (`joined=1`, 30 events,
one handler call, 11 pending reads). This pairs the first captured
frame-start with its output fence in the stock trace. It does not
identify the latched update, demonstrate visible pixels or prove
that SurfaceFlinger consumed the fence.

**Return.** The 120 s timer fired at 120.006173. A UIC completion
timeout at 120.545005 preceded the `0xd085=1` error at 120.545054.
Count it once. Restart followed at 120.559074. Fastboot recorded
Volume Down and two B tries remaining after one attempt. No B re-entry
occurred, so relay coverage remains offline. Stock A boot completed
with matching D1 fingerprint, vbmeta digest, verified boot state,
enforcing verity and enforcing SELinux.

###### Offline v94 frame-start and mainline scanout

**Panel enable timed out waiting for vblank before the successful flip.**
Both v94 copies show the submitting thread selecting CGYDA FHD at
55.672469 s, warning on CRTC 0 at 55.776935 and returning from the
commit at 55.899200. The matching fence signaled 122.163 ms after
the warning and 102 µs before return. The warning belongs to
`pkcgda_enable` → `gs_panel_wait_for_vsync_done` →
`drm_crtc_wait_one_vblank` during bridge enable. Rechecking the packed
D1 modules confirms the calls at panel enable +0x10c and panel wait
+0x68. The latter drops the vblank reference without testing the
wait result. These logs do not establish why the wait expired or
when either TE edge arrived. Avoid making panel enable depend on
an IRQ that can only start after enable completes.

**What matched.** The packed 4 KiB module matches the [D1 disassembly](TRIALS-M1-HARDWARE.md#exact-d1-crtc-fence-signal-path).
The [enable word](TRIALS-M1-HARDWARE.md#offline-stock-d1-frame-start-source-enable-on-modeset)
at `0x0f680004` is separate from pending at `0x0f680008`.
The probe at +0x98 captured the result of the read at 0x32750,
before the conditional snapshot write at 0x32768. The write and
dispatch order follow from disassembly, not independent timestamps.
The handler decodes the saved value after clearing status.
`0x06000001` includes frame-start (0) and both TE bits (25, 26).
Frame-done (1) is clear. One snapshot cannot order those sources.
The frame-start call at 0x423c0 leads to `drm_send_event_locked`
at 0x1ea8. The 66 µs interval measures sample to software signal,
not hardware interrupt latency. Replay accepts this mixed value
before commit return and rejects TE alone or TE plus frame-done.

**Implementation order for mainline.** This compares the recorded
[masked scaffold](TRIALS-M1-HARDWARE.md#offline-dc9x00-frame-start-irq-scaffold)
and [vote lifetime fix](TRIALS-M1-HARDWARE.md#offline-mainline-be-vote-lifetime-fix)
with the local Omamobile DRM core at `228a3870510e`.

1. **Qualify the interrupt bank with the leaf masked.** The successful
   mux read at `0x0f6d4004` leaves [isolation and reset](TRIALS-M1-HARDWARE.md#offline-qualification-of-be-frame-start-pending-status)
   unresolved. Establish the supplier, clock and power sequence first.
   Resolve inner SGIA input 4 by name. IRQ 387 was local to v94.
   Retain `IRQF_NO_AUTOEN` and the disabled default nodes.
   Once qualified, disable the source, clear and verify owned stale
   status and separate overflow, then enable with ordered readback.
   Stock owns sibling sources. Never replay its entire W1C value
   from a bit-0-only handler. Keep sibling sources masked or provide
   owners to service them before unmasking a level interrupt.
2. **Produce one controlled frame.** Implement an atomic primary plane,
   CRTC and encoder/bridge chain. Pin a known pattern in a supported
   format and validate stride, FE0 fetch, display SMMU mapping and
   supplier lifetime. Program BE timing and matching DSC, four-lane
   DSI0, PHY and panel reset, rails and commands. The v94 mode string
   is 1080×2410 at 120 Hz with 1390 Mbit/s per lane. The D1 single-scan
   candidate at panel .rodata+0x768 uses 358680 kHz and totals 1220×2450.
   Its relocation at +0x7e8 selects .data+0x200, two 540×241 slices
   at 8 compressed bpp. The doubled-clock vscan=2 row also gives 120 Hz.
   Verify the selected timing and PPS independently before programming.
   The [1280×2856 PPS](TRIALS-M1-HARDWARE.md#stock-cgyda-compression-and-mainline-dsi2-reuse)
   has different slice geometry.
3. **Own the flip before triggering.** In `drm_atomic_uapi.c`,
   `prepare_signaling` attaches the requested fence to the event.
   Atomic helpers also use that event for `flip_done`. Serialize one
   outstanding flip, move the event out of atomic state before trigger
   and exclude stale or already running handlers. Require a proven
   association with the new latch. In the handled frame-start IRQ,
   acknowledge the owned bit, take and clear the pending event under
   the DRM event lock and deliver it exactly once. Preserve flip
   metadata and signal time. TE-based vblank accounting can otherwise
   supply an older timestamp. Avoid a second fence or fake completion.
4. **Protect buffer lifetime.** The default helper tail waits for
   vblanks before plane cleanup. If TE counts as vblank, explicitly
   wait for the real flip before releasing the old buffer. On failure,
   quiesce fetch, mask and synchronize the IRQ, clear owned sources,
   drain outstanding events with an error and release resources last.
   Test stale, duplicate, overflow-only, timeout and disable races.
   Require a matched out-fence and a visible known pattern separately.

No mainline MMIO, IRQ unmask, DSI0 host or PHY TX read, device boot
or flash was performed for this comparison.

###### Offline single-frame interrupt and fence handling

[dc9x00-flip.h](bringup/dc9x00-flip.h) owns one pending output-0
event. It has no MMIO or IRQ enable operation. The
[test harness](bringup/test-dc9x00-flip.c) supplies the trigger,
acknowledgment and delivery callbacks. The masked scaffold and
the device images are unchanged.

- Start with a zeroed slot and valid callbacks. Serialize transitions
  under the DRM event lock. Require a fresh masked and drained IRQ,
  disabled source and cleared pending and overflow latches. Move the
  event from atomic state before trigger. A rejected submit leaves
  the event with its caller. Check for draining after trigger failure.
- For the v94 mixed snapshot, acknowledge only bit 0. Ignore TE and
  frame-done alone. A stale or unknown latch ID cannot complete a
  pending flip. Detach the event before sending it once. In DRM the
  delivery callback must populate event metadata, set any negative
  fence error before signaling, and send the full event for flip_done.
- Timeout, disable or failed trigger or acknowledgment blocks reuse.
  Serialize recovery against rearming. Outside the event lock, mask and
  synchronize the IRQ, stop fetch and clear owned status. Retain the
  event and buffer if any prerequisite fails. Recheck the generation
  under lock before error delivery. Old workers must never stop a new
  fetch. Cancel and drain workers before destroying the slot.

**Offline replay, low risk.** From this checkout run the following
in a subshell. Expect exit zero. Stop on any failure. The temporary
binary is removed on exit. No phone or rollback operation is needed.

```sh
(
    set -eu
    cd device/grizzly/bringup
    tmp=$(mktemp -d)
    trap 'rm -f "$tmp/replay" && rmdir "$tmp"' EXIT
    cc -std=c11 -O1 -Wall -Wextra -Werror -pedantic \
        -fsanitize=address,undefined -fno-sanitize-recover=all \
        test-dc9x00-flip.c -o "$tmp/replay"
    "$tmp/replay"
    python3 test-stock-composer-frame.py
    python3 test-stock-composer-retain.py
)
```

Native sanitizer and freestanding arm64 Linux runs passed all
8⁵ = 32,768 sequences of five serialized callbacks plus focused
tests for stale IDs, duplicates, failed checks, missing out-fence,
cookie exhaustion and resubmission after recovery. Strict checkpatch
and both stock replay suites passed. These tests model ordering,
not actual concurrent locking, register semantics or DMA completion.
The latch ID is synthetic. Reading the current software cookie in
the ISR would falsely accept stale interrupts. Before integration,
establish a hardware latch witness or prove an equivalent exclusive
trigger sequence. Until then leave the leaf masked.

###### Offline D1 trigger and shadow transfer

**v94 identifies the software event.** Its [first captured bit 0 and
matching fence](#attended-v94-composer-frame-start-and-fence) establish the stock
completion path. They cannot distinguish which shadow contents were
active at that edge. Keep an unknown latch ID at zero.

**Static evidence.** Rechecked the [exact 4 KiB D1 module](TRIALS-M1-HARDWARE.md#exact-d1-crtc-fence-signal-path)
from the v94 vendor kernel ramdisk against the recorded SHA-256.
Offsets below are module text offsets unless marked DC-relative.
Use `llvm-objdump -dr --no-show-raw-insn` with relocations. There are
two direct calls to `dc_hw_start_trigger` in .text.

| Path | Observed instructions and implications |
| --- | --- |
| Enable | `vs_dc_enable` passes 0 to `dc_hw_enable_shadow_register` at 0x3fd10, sets the mode at 0x3fd30, enables frame IRQs at 0x3fd4c and calls display commit at 0x3fdec. If bit 0 of state byte +0x1bc is clear, it passes 1 to shadow control at 0x3fe08, sets CRTC byte +0x12f0 and calls start at 0x3fe20. This site does not perform the event move below. |
| Commit | `vs_dc_commit` passes 0 at 0x41398. Both paths program planes, display and writeback, call `dc_wait_for_prev_commit_done` (0x41570 or 0x415f8), handle non-shadow plane state and secure bits, then pass 1 at 0x4159c or 0x41624. The helper can skip the wait. Its wait path checks a software count, not a returned update ID. |
| Event transfer | Under the BE lock (0x41790–0x4188c) the normal event path transfers state +0x138 to CRTC +0x8a8 and clears the state pointer at 0x417b8. It accounts outstanding work at +0x11b8, sets +0x12f0 and calls start at 0x41880. |
| IRQ | `dc_be_isr` takes the same lock (DC object +0x319cb0) at 0x43480 before the snapshot and releases it at 0x43530 after dispatch. The frame-start handler tests +0x12f0 at 0x42324. Both trigger sites set that flag. Runtime resume clears it. The handler calls `vs_crtc_handle_frm_start` at 0x423c0, which detaches the private event at 0x1e98 and sends it under the DRM event lock at 0x1ea8. Frame-done can decrement +0x11b8 and wake waiters. Neither field identifies a buffer. |

**Register ordering.** The shadow helper updates bit 0 by read-modify-write
on selected blocks (for example 0x33930–0x33944 and 0x33a34–0x33a60).
Those reads precede the writes. They supply no post-transfer confirmation.
On the enabled bank-0, route-0 loop path, 0x34bd8–0x34bf0 selects
DC-relative `0x80008` and sets bit 0 in the write operand. The write
at 0x34ab8 clears pending status before the online trigger path.
That is a different caller from the ISR acknowledgment at 0x32768.
The loop uses the same bank mask at hardware object +0x319aa4 as
the ISR. Other capability branches can bypass the loop.

For the single online route with selector zero, `online_trigger` can
write the output mux at DC-relative `0xd4004` (0x33f94) and a control
bit at `0xb6000` (0x33fe8). The command software-trigger branch checks
`is_display_cmd_sw_trigger` at 0x34c34 and can additionally write
`0xb6004` at 0x34c6c. These are conditional paths. The v94 frame
ring did not record their execution. A helper entry or return alone
does not establish which writes happened or when hardware applied them.

**Ordering counterexamples.** Run
`python3 device/grizzly/bringup/test-dc9x00-latch.py` offline.
The [model](bringup/test-dc9x00-latch.py) assumes a successful stale
clear and a serialized trigger before the pending read. It deliberately
leaves hardware ordering unspecified. These are possible histories
under those assumptions, not observed D1 failures.

- Clear → delayed prior start → trigger → apply → read. The lock
  delays ISR execution but cannot stop hardware asserting the level.
- Clear → trigger → start → apply → read. Even a current active-bank
  value at ISR time could be newer than the state at start.
- Clear → trigger → apply → start → read. This desired case has the
  same visible software order as both counterexamples.

**Acceptance rule.** Prefer an output-specific ID captured by hardware
at the edge and matched to the programmed update, with wrap, reset and
coalescing handled. An alternative for one frame requires proving both
that no prior or automatic source can start after quiescence (including
enable, TE and retries) and that the sole trigger transfers all selected
shadow blocks before or atomically with its first frame-start. Require
ordered programming, a drained IRQ and verified stale clear. Without
both guarantees, acknowledge only owned status and withhold success.
Use the existing timeout and quiesced error recovery. A DMA fence
sequence, current software cookie or later register read cannot
substitute for the missing association.

**Next passive evidence.** Distinguish the two call sites with separate
markers, record the shadow helper output selector and enable argument,
and filter existing `dc_write` calls by offset and caller. Separate
the pre-trigger clear from the ISR write. Correlate with the retained
v94 mode, pending and fence events on one monotonic timeline. Reject
lost events, ambiguous routes and overlapping updates. This can rule
out a competing software trigger in a capture. It still needs an
independent transfer guarantee. No probes were armed, MMIO added,
device booted or flashed. Mainline frame-start remains masked.

###### Offline v95 trigger and shadow trace

**Built offline, no device result.** The private v94 archive changed
only the combined trace setup script and the static arm64 collector
with a fresh trial tag. The other 44 members and four other images
matched, including the NV guard, prior-console gate, restricted init
and independent 120 s warm return. The payload remains 131,027,802
bytes. No new MMIO reads or writes. Mainline frame-start stays masked
and DSI0 host and PHY TX reads remain disabled.

**Probe map.** The [frame setup](bringup/stock-composer-frame.sh)
adds 15 register-only kprobes to the existing non-overwriting monotonic
ring. The two trigger callers sample the output argument only. H samples
the selector and enable flag before x1 is reused. Twelve call sites
sample register offsets and write arguments immediately before the
call to `dc_write`. These markers establish software intent only.
They do not measure write acceptance, shadow transfer or visible pixels.

| Code | D1 site or meaning |
| --- | --- |
| E, C | Enable and commit calls to `dc_hw_start_trigger` at 0x3fe20 and 0x41880. |
| H | Shadow helper +0x40 at 0x336ec. |
| L, D, B, S | Direct shadow writes at 0x3375c, 0x33944, 0x339fc and 0x33a60. |
| P, A | Trigger-side clear at 0x34ab8 and primary acknowledgment at 0x32768. Check offset 0x80008 and bit 0 for output 0. |
| M, N | Online mux writes at 0x33ec8 and 0x33f94. |
| O, R | Online control writes at 0x33f20 and 0x33fe8. |
| T, X | Conditional software start at 0x34c6c and alternate path at 0x34990. |
| Q | Existing pending sample in an observed frame IRQ. See the full word in the matched IRQ row. |

**Decode.** Read `frame ops0`, `ops1` and `ops2` in order between the
v94 fence/IRQ and end rows. Each 16-character token carries the site,
then `s` for the submitting thread, `i` for the matched IRQ invocation
or `x` for other activity. The next eight hex digits give monotonic
microseconds, followed by five hex digits for the DC-relative byte
offset (selector for E/C/H, zero for Q) and one digit for bit 0
(zero placeholder for E/C). For example `Ai030a32c9800081` denotes
an acknowledgment in the matched IRQ at 51.000009 s for offset
0x80008 with bit 0 set. Higher write bits are discarded.

The window starts at the selected submission and stops before its
matched fence signal. `prior` counts earlier captured E/C calls.
Without a match the diagnostic can extend to trace end. The first
1,024 samples are buffered. For more than 30 selected samples the
collector emits the first 20 and last 10 available. `cut=1` flags
clipping, an exhausted buffer before the signal or no matching signal.
Missing or duplicate probe profiles, missed hits or ring loss invalidate
the capture. Never infer absence of a caller from a clipped window.
`joined=1` retains its original fence meaning independently of clipping.

**Checks.** All 14 branch relocations and the shadow argument site
matched the pinned D1 module and packed BusyBox mock setup. Signed
init_boot verification, archive round trip, five hashes and saved
Fastboot layout checks passed. The initrd allowance ends at 0x891b6696
below 0x8a000000. The gate suppressed startup on recovery and failure.
From bringup run `python3 test-stock-composer-frame.py` and
`python3 test-stock-composer-retain.py`. Native and arm64 runs covered
both callers, IRQ attribution, malformed records, clipping, missed
probes and repeated B recovery. A saved v94 console with 30 synthetic
operations used 7,569 of 7,680 budgeted bytes for 45 rows with a
verified CRC across two relays. Longer evidence can exceed that limit
and fail recovery. The existing NV transport and return tests passed.

**Attended acceptance requires separate approval.** Follow the
[backup and return gates](BRINGUP-M1.md#before-every-trial).
Require one verified payload, intact profiles, `cut=0`, `joined=1`,
an unambiguous output route and a matching Q → A → fence sequence.
Compare both trigger paths with shadow changes and P. Report competing
or prior triggers separately. Do not assign a hardware latch ID from
software ordering. On a missing probe or ambiguous capture stop at
the timed return. Never resend on B re-entry. Select and verify stock
A and compare the console with the new DropBox entry.

###### Attended v95 trigger and fence result

Adrien Lacombe approved the fresh NV rescue, one attended v95
boot on B after verification and the return to stock A.

**Recovery and scope.** The rescue recovered serial framing and
verified all nine unmounted read-only NV partitions on the phone
and independently on the Mac. Fastboot returned to A selection
without booting Android. Five B images passed staging checks including
the full 64 MiB vendor boot readback. The fixture verified 131,027,802
payload bytes. Six NV guard passes each covered five parents and
nine targets. The direct console carried the v95 marker. The shorter
new DropBox entry omitted the marker but matched all eight frame
records, publication, the timer and the shutdown error.

The console's `init: starting service` records name logd,
servicemanager, vndservicemanager, pixel.graphics.allocator-aidl,
vendor.hwcomposer-3, surfaceflinger and bootanim. Neither retained
log mentions storageproxyd. The init Composer PID matched the
publication thread and client record. Binder and BinderRetry reported
all 157 and 58 hits. Publication returned zero at 50.140855 s and
client creation took path 1 at 55.536896–55.550050 s.

**Output 0.** The [probe map](#offline-v95-trigger-and-shadow-trace)
decodes 16 operations with `prior=0`, `cut=0` and `joined=1`.
All pre-IRQ operations below came from the submitting thread. Write
values below refer only to bit 0. Times are seconds since boot.

| Time | Observation |
| --- | --- |
| 55.596683–55.596768 | Mode selection, blocking submission at 55.596693 with flags 0x400, one blob and one fence on CRTC:32-Out_ctrl0, context 1, sequence 1. |
| 55.601881–55.601904 | H selector 0 disabled shadow, D at 0x8c000 and S at 0xb606c both passed zero. |
| 55.632505–55.736823 | Panel mode 1080×2410 at 120 Hz, then CRTC 0 vblank timeout. |
| 55.854383–55.854406 | H/D/S repeated zero, then all three passed one. |
| 55.854413–55.854436 | Commit C on selector 0, P clear at 0x80008 at 55.854417, N mux 0xd4004 low, R control 0xb6000 high and T software start 0xb6004 high. |
| 55.858798–55.858843 | CPU 0 IRQ 387 sampled 0x06000001 at 55.858807 (Q), acknowledged bit 0 at 0x80008 at 55.858810 (A) and signaled that fence at 55.858841. |
| 55.858893 | Blocking commit returned after IRQ exit. |

Of E and C, only C fired in the submission-to-signal window. No enable trigger E
or alternate X appeared. The first captured bit 0 came 4,371 µs after
T and 34 µs before signal (55 events, one call, nine reads). This
narrows the stock path. Pre-call operands cannot prove write acceptance,
which shadow update latched, or visible pixels. Keep mainline
frame-start masked and DSI0 host and PHY TX reads disabled.

**Return.** The timer requested restart at 120.005553 s. A UIC
completion timeout at 120.544818 preceded the failed `0x8118=0`
at 120.544835. Both logs describe the same shutdown failure. No
`0xd085` error was retained. Restart followed at 120.549003.
Both Fastboot returns recorded Volume Down with two B tries left
before selecting A. No B re-entry was observed. Android completed
boot on A with matching D1 fingerprint, vbmeta digest, verified boot
state, enforcing verity and enforcing SELinux.

###### Offline v95 latch evidence

**Which update?** The [v95 observation](#attended-v95-trigger-and-fence-result)
identifies the software request and the event it completed. It leaves
the active update at the edge unknown. Both retained copies match
the [replay](bringup/test-dc9x00-v95.py) on all 16 operation times,
sites and retained low bits, the full Q word and fence time and sequence.
The 19 µs from P to T and 4,371 µs from T to Q are probe intervals.
Neither measures when the clear took effect or when the edge occurred.

**D1 cross-check.** Follow the text offsets and relocations in the
[same module](#offline-d1-trigger-and-shadow-transfer).

- D and S replace bit 0 of existing values at 0x33930–0x33944 and
  0x33a34–0x33a60. They carry no observed generation. The normal
  `dc_write` path at 0x30ddc calls `writel`. At 0x36e54–0x36e74 a
  store barrier and store precede `log_post_write_mmio`. No transfer
  acknowledgment comes back there. Logging after that store would
  narrow CPU timing only.
- Q at 0x32754 saves the return from `dc_read` in w22. A copies it
  into w2 at 0x32764 before calling `dc_write` at 0x32768. Thus D1
  passes the mixed word, including both TE bits. The A token itself
  retains only bit 0. Never copy this mixed acknowledgment into the
  mainline single-bit handler. The snapshot gives no TE/edge order.
- The optional `disp_frame_start` trace at 0x42428–0x42440 passes
  an output index, a byte and a CRTC pointer. The byte at 0x4231c
  comes from object +0x27e80 with stride 0x27e40. Enable writes that
  field at 0x3fcc8 from the paths at 0x3fc98 or 0x3fcb8. It can
  therefore repeat across commits. The tracing mark field at CRTC
  +0x1258 also has a software source in atomic flush at 0x4024–0x4034.
  Neither supplies a per-edge hardware generation. The vblank getter
  at 0x31bbc loads a count from memory without linking it to a commit.
  `dc_hw_display_flip_done` at 0x36594 calls secure-bit and histogram
  helpers. It returns no matched generation to the frame-start handler.

**Counterexample.** Run `python3 device/grizzly/bringup/test-dc9x00-v95.py`.
Grant an effective clear, one request and an edge 100 µs after T.
Let all selected state become active either 1 µs before that edge
or 1 µs after it. Both cases already have the new state by Q, and
both produce the same pending sample, acknowledgment and fence.
Even an active-state sample at Q would be too late. The replay also
allows partial transfers, another edge after P, coalescing and a
delayed clear erasing the requested edge. An isolated edge cleared
before Q fails the replay. These are hypothetical orderings, not
claims that D1 exhibits each one. The two logical groups test the
assumption of atomic transfer without presuming independent banks.

**Acceptance gate.** Seek an output-0 tag programmed with the update
and captured at the edge for all participating blocks. Require a
unique outstanding generation across wrap and reset, and reject
overflow, ambiguous coalescing and stale snapshots. Alternatively
require a documented one-shot sequence that drains earlier work,
proves the clear effective, excludes automatic or TE-driven starts
and retries, orders all programming before T and guarantees atomic
transfer by its first edge. The absence of E in this window only
excludes that observed caller. More copies of the same trace cannot
supply either guarantee.

Until then keep `latched_id=0`. The offline flip model acknowledges
only owned status and waits for quiesced timeout recovery on unknown
identity. The sanitizer flip suite and frame and retention tests passed.
No device access, new MMIO or IRQ changes. Mainline frame-start stays
masked and DSI0 host and PHY TX reads stay disabled.

###### Offline DC9400 transfer contract

**Result.** The public [DC9x00 overview][dc95-family] lists shadow
registers. The matching driver documents permission to copy at frame
start per block. I found no update ID captured with the interrupt or
guarantee that all participating blocks transfer together before bit 0.
The [v95 replay](#offline-v95-latch-evidence) therefore still applies.
This is a limit of the evidence, not proof the silicon lacks a tag.

**Match.** The [stock sample](TRIALS-M1-HARDWARE.md#attended-stock-d1-dc-customer-id-result)
matches the [DC9400 entry][dc95-id] on chip 0x9400, revision 0x7002,
product 0x02094000 and CID 0x20000005. Compared the GrapheneOS Pixel
tree at cbc6305f with [17-muzel-base at 438693de][dc95-older].
The BE, FE0 and FE1 register headers matched byte for byte. Both
drivers clear pending before online start and conditional software SOF.
These related revisions corroborate the D1 path, not two independent
hardware specifications. Checked eight offsets and eight call
relocations against the register map and saved D1 disassembly.

| v95 evidence | What the source establishes |
| --- | --- |
| H/D/S | The [helper][dc95-shadow] gates configured blocks separately. D is [panel 0][dc95-panel] at 0x8c000 and S is [output 0][dc95-out] at 0xb606c. Bit 0 allows or inhibits copying at frame start. Bit 2 is a separate force operation, discarded by the compact trace. [FE0][dc95-fe0] and [FE1][dc95-fe1] also have layer switches. D/S alone cannot certify layer state. |
| C without E | [Enable][dc95-enable] starts video directly. [Commit][dc95-commit] re-enables shadow, moves the event under the IRQ lock, counts pending work and triggers. The [software predicate][dc95-cmd] selects command mode without auto, consistent with D1 at 0x274a0 and the observed T. This establishes software selection only. |
| P/N/R/T | [P][dc95-clear] targets output-0 start status. The [online path][dc95-online] programs the mux and R. [R and T][dc95-start] are distinct START (0xb6000) and software READY (0xb6004) writes 6 µs apart. The [caller][dc95-trigger] intends the next start to reflect the update. It does not specify when each block samples its switch relative to R, T, TE and IRQ assertion. |
| Q/A/fence | [Status][dc95-status] gives event bits. [Overflow][dc95-overflow] is separate. The [handler][dc95-handler] checks a software flag, then hands off the event. [Combined IRQ handling][dc95-gap] infers ordering. Neither the [timing generator counter][dc95-count] nor the [active/shadow dump selector][dc95-dump] identifies a programmed generation at that edge. |

**An uncovered START writer.** [Vblank enable][dc95-vblank] can set
command mode and [start output][dc95-extra] independently of E/C.
D1 calls the helper at 0x412dc. Under the enable and command checks
at 0x31864 and 0x31868, 0x31880 writes 2 to 0xb6008 and 0x31894
writes 1 to 0xb6000. Neither call site is in the
[v95 profile](bringup/stock-composer-frame.sh). This branch does
not issue T there. Its existence proves neither execution on v95
nor that START alone can generate an edge. A zero prior E/C count
cannot establish quiescence. The [older path][dc95-old-extra] also
contains this writer.

**Next discriminator.** Check vblank work and clock/TE enable ordering
against the first commit. A future passive collector could retain
0x31894 before submission as well as during the window, alongside R/T
and the existing [overflow return][dc95-isr] at 0x3280c (w0 after
0x32808, matched route 0 only). A set overflow bit disqualifies a
single-edge inference. A clear one still cannot certify transfer.
Do not add a read, switch banks, force a flip or infer a latch from
a later CRC or counter. Request the integration timing contract for
which edge samples eligible FE, panel and output state, how late
writes are handled and whether bit 0 is downstream of all transfers.
Keep unknown identity zero and mainline frame-start masked. The latch
replays and sanitizer flip harness passed offline. No hardware changes.

[dc95-family]: https://www.verisilicon.com/en/IPPortfolio/VivanteDC9x00
[dc95-id]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/info/vs_dc_info_9400_0x20000005.c#L1040-L1048
[dc95-older]: https://github.com/GrapheneOS/kernel_pixel/blob/438693dedf22259dd53ab127fb009b203832115e/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_hw.c#L2908-L2949
[dc95-shadow]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_hw.c#L2428-L2487
[dc95-panel]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_reg_be.h#L17682-L17704
[dc95-out]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_reg_be.h#L38514-L38536
[dc95-fe0]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_reg_fe0.h#L5015-L5030
[dc95-fe1]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_reg_fe1.h#L4988-L5003
[dc95-enable]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_post.c#L791-L800
[dc95-commit]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_post.c#L1800-L1830
[dc95-cmd]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc.c#L77-L81
[dc95-clear]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_hw.c#L1835-L1852
[dc95-online]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_hw.c#L2612-L2627
[dc95-start]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_reg_be.h#L38111-L38134
[dc95-trigger]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_hw.c#L2984-L2998
[dc95-status]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_reg_be.h#L145-L226
[dc95-overflow]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_reg_be.h#L440-L450
[dc95-handler]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_post.c#L2301-L2323
[dc95-gap]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_post.c#L2440-L2487
[dc95-count]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_reg_be.h#L42582-L42593
[dc95-dump]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_hw.c#L5678-L5699
[dc95-vblank]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_hw.c#L1636-L1685
[dc95-extra]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_hw.c#L4020-L4024
[dc95-old-extra]: https://github.com/GrapheneOS/kernel_pixel/blob/438693dedf22259dd53ab127fb009b203832115e/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_hw.c#L1633-L1664
[dc95-isr]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/9x00/vs_dc_hw.c#L2005-L2035

###### Offline D1 vblank START and overflow

**Finding.** Output 0 has a reachable START writer outside E/C. It
can run on a worker. Neither v95 log establishes whether it ran.
The [v95 panel warning](#attended-v95-trigger-and-fence-result) at
55.736823 s is in the panel vsync wait during bridge enable (return
from 0x70c0 in the commit tail), before C at 55.854413 s. A wait or
a vblank reference does not prove a new enable callback. The nine
pending samples include only one in the matched IRQ. No retained
overflow word means unknown, even when both copies agree.

**Callback chain.** Checked the saved 4 KiB D1 module with
`llvm-readelf -rW -sW` and `llvm-objdump -dr --no-show-raw-insn`.
Offsets below are text offsets unless qualified. The public
[vblank path][dc95-vblank] and [command test][dc95-cmd] agree.

- The relocation at 0xc4e0 in `vs_crtc_funcs` selects 0x3478.
  Atomic enable calls the display enable slot then vblank-on at
  0x44e0. Atomic flush can get a vblank reference at 0x401c before
  calling the commit slot at 0x40c8. These are possible inputs.
- After the already-enabled check, a positive BE power result at
  0x34ac leads to the indirect call at 0x34fc. The other branch
  marks work pending and queues at 0x351c. The worker takes power,
  checks the flag and calls at 0x1d40 if still pending. Disable can
  cancel the flag at 0x35e0. Both enable calls pass true using slot
  +0x38. Bind installs `dc_crtc_funcs` at CRTC +0x11b0 (0x43968).
  The table at 0x100f0 maps +0x38 to 0x412b8, which forwards at
  0x412dc. The separate bind/unbind calls 0x28bb8/0x28e60 pass false.
- The [IRQ helper][dc95-vblank] loops over enabled destinations.
  For output 0 the TE enable write at 0x31860 precedes the enable
  and software-command checks at 0x31864/0x31868. The latter uses
  the saved predicate from 0x31704. On success 0x31880 sets command
  mode, then 0x31894 writes 1 to 0xb6000. The loop can issue that
  write per destination. The clock enable and TE rising clear at
  0x31780/0x31790 are shared with the branch skipping START.
  None of these implies the software READY write at 0x34c6c.

**Passive capture design.** Use the [existing frame ring](bringup/stock-composer-frame.sh).
At `dc_hw_enable_vblank_irqs+0x208` (0x31894) check w1=0xb6000,
w2=1. Record across all threads from arm, including before submission.
Keep counts before submit and from submit to signal, the last prior
time and each in-window occurrence in order with P, R and T. Never
infer absence before arm or across loss. The v95 prior count covers
only E/C. A site at 0x31860 can distinguish a TE update without
START. Keep it separate from the trigger count.

For the selected output-0 IRQ resolved by the existing SGIA gate,
require the following order within one CPU, interrupted TID and
handler invocation. Use record order for equal timestamps.

1. Entry and `dc_be_isr+0x54` at 0x4349c under the BE lock. Other
   callers reach the same register helper at 0x32df0. Exclude samples
   outside the bracket and reject duplicate or incomplete brackets.
2. Q at 0x32754 with bit 0 set, then A at 0x32768 for 0x80008.
   Retain the full Q and check the full A operand before compacting.
3. At `dc_hw_get_be_interrupt+0x150` (0x3280c), take w0 before it
   moves to w24. This is the return of the stock read at 0x32808.
   Check w22 equals Q, w25=0x80014 and w26=w28=0. The initial mask
   is 1 at 0x2e254. Still validate the route because the return PC
   is shared. Routes 1 and 2 set w26 and w28 respectively, and route
   3 uses w25=0x83014. None qualifies. The conditional write at
   0x32830 skips zero, so probing that write alone loses evidence.
4. Require the exact output fence and handled exit as in v95. Store
   the complete overflow word and validity separately from the fence
   join. [Bit 0][dc95-overflow] flags start overflow. Other bits have
   different meanings. Q and overflow are sequential samples with a
   pending acknowledgment between them. Zero cannot prove an exclusive
   start or atomic shadow transfer. Overflow cannot signal another fence.

**Checks.** Four callback relocations, 17 call sites and eight operand
instructions matched D1. Run `python3 test-dc9x00-overflow.py` from
bringup. The [synthetic test](bringup/test-dc9x00-overflow.py) assumes
the existing fence match and tests 120 inner orderings, wrong routes,
cross-invocation samples, losses, duplicates, zero and mixed words.
The v95 replay, sanitizer flip harness and frame and retention suites
passed. Probe acceptance, timing impact and relay size still need
validation before use. No fixture or hardware changes. Keep mainline
frame-start masked and DSI0 host and PHY TX reads disabled.

###### Offline v96 vblank START and overflow

**Built offline.** The private signed D1 fixture changes only the
[frame setup](bringup/stock-composer-frame.sh) and collector in the
v95 archive. It has a fresh trial tag. Init, services, policy, the
131,027,802-byte payload, NV guard, recovery gate and 120-second
return are unchanged. No new MMIO access. Keep mainline frame-start
masked and DSI0 host and PHY TX reads disabled.

**START attribution.** The [collector](bringup/stock-composer-frame.c)
tracks the [two callback paths](#offline-d1-vblank-start-and-overflow)
by thread across CPUs from ring arm. Markers at 0x34e0 and 0x1d1c
open direct and worker scopes. 0x412e0 closes either scope. A disable
can reach the close site alone. Only an observed 0x31894 call with
offset 0xb6000 and value 1 counts as START. Within the [v95 operation
format](#offline-v95-trigger-and-shadow-trace) it appears as F (direct),
W (worker) or V (unattributed). A callback without the write adds
nothing. These events remain distinct from R and T.

The end row adds `vb=F,W,V/F,W,V` counts before submission and from
submission until the matched signal, respectively. `last` gives the
last prior path and eight hex digits of boot microseconds, or
`-00000000` if absent. The old `prior` still counts only E/C.
Treat clipped windows, unattributed paths and missing boundaries
as incomplete. Do not extrapolate to activity before ring arm.

**Overflow.** Marker I at 0x4349c and Z at 0x3280c use the stock
ISR call and already returned word. No pointer fetches. Require
entry, I, Q, matching full A operand at 0x80008, Z, matching fence
signal and handled exit in order in the same IRQ invocation, CPU
and interrupted thread. At Z require w22 equal to Q, w25 equal to
0x80014 and w26 and w28 zero. The IRQ row adds `ov=word@time`
with two eight-digit hex fields for w0 and boot microseconds.
`ov=unknown` cannot be interpreted as zero. The fence join is
independent. Bit 0 set disqualifies a single-edge inference. Even
zero describes a separate observation after the primary clear.

**Checks.** All 21 named sites matched the pinned D1 disassembly
and setup emitted by the packed BusyBox in a mock trace directory.
The five hashes, signed init_boot, archive round trip, saved layout
checks and recovery gate passed. The initrd allowance ends at
0x891b6bcb below 0x8a000000. No live probe acceptance is claimed.
Run `python3 test-stock-composer-frame.py` and
`python3 test-stock-composer-retain.py` from bringup. Native and
arm64 runs covered both paths, unknown callers, mixed pending bits,
missing, duplicate and foreign samples, route aliases and repeated
recovery. Frame sanitizer, NV transport and return tests passed.
A saved v95 console with synthetic v96 fields and 30 operations
used 7,603 of 7,680 budgeted bytes for 45 rows. CRC and second
relay matched. Longer records can still exhaust the budget.

**Attended acceptance requires separate approval.** Follow the
[backup and return gates](BRINGUP-M1.md#before-every-trial).
Require intact profiles, `cut=0`, `joined=1`, no unattributed START
and a valid overflow word. Check all START times against P/R/T and
the first pending read. Report overflow and fence separately. Never
resend on B re-entry. Verify stock A and compare both log copies.

###### Attended v96 UFS lane timeout

Adrien Lacombe approved the fresh NV rescue, one attended v96
boot on B after verification and the return to stock A.

The rescue recovered from a USB framing error. All nine unmounted,
read-only NV partitions passed phone-side and independent host checks.
Fastboot showed two B tries remaining. Stock A was selected and
verified without starting Android. The v96 vendor boot readback matched.

The direct console and fresh SYSTEM_LAST_KMSG agree on one failure.
The fixture sent `0x1560=2` at 2.778344 s and returned `-110` at
3.292024 s, 513.680 ms later. Link startup failed. The post-timeout
dump showed status `0x400` and enable `0x470`. The IRQ probe saw
`0x400` at 3.561292 s with no active command. Neither observation
dates the original assertion. Count this once as a startup failure.

All nine labels were missing at inventory. Inventory stopped the fixture
before it could call the NV guard or verify outer binds. No verified USB endpoint
appeared in 60 seconds and the host sent no payload. Neither retained
excerpt contains `init: starting service` or `storageproxyd`. The
excerpts are incomplete, so absence alone cannot establish service
state. Direct and worker START, overflow and the matching CRTC fence
were unobserved. Do not infer zero overflow.

The fixture requested warm return at 120.005 s with
`outer_binds_verified=0`. Fastboot returned about 163 seconds after
the host boot request. Two B tries remained before selecting A,
consistent with one attempt. USB monitoring alone was inconclusive
because the fixture never enumerated on the monitored endpoint.
Stock D1 A passed the same checks as before the rescue. Retry the
unchanged fixture only after separate approval and a fresh backup.

###### Attended v96 retry

Adrien Lacombe approved the fresh NV rescue, one attended retry of v96
unchanged on B after verification and the return to stock A.

The fresh rescue verified all nine read-only, unmounted NV partitions
on the phone and independently on the host. Fastboot returned with two
B tries left. Stock A was selected and verified without booting Android.
The same v96 images passed staging and the full vendor boot readback
matched the first attempt.

The console and fresh SYSTEM_LAST_KMSG agree on one new lane failure.
The trace recorded `0x1560=2` sent at 2.832162 s, result `-110` at
3.356025 s and IRQ status `0x400` with no active command at 3.612189 s.
The post-timeout dump again showed status `0x400` and enable `0x470`.

| v96 boot | Send to timeout | Timeout to IRQ probe |
| --- | ---: | ---: |
| First | 513.680 ms | 269.268 ms |
| Retry | 523.863 ms | 256.164 ms |

Neither trace establishes when the controller asserted completion.
All nine labels were missing and inventory stopped before verified
outer binds. Neither retained excerpt shows `init: starting service`
or `storageproxyd`. These incomplete logs cannot prove service absence.
The 60-second USB search found no verified endpoint. No payload was
sent. Neither vblank START path, overflow nor a matching fence was
measured.

The warm return request logged at 120.006 s with
`outer_binds_verified=0`. The host saw Fastboot at about 163 s.
USB observation alone was inconclusive without fixture enumeration.
Two B tries remained before reselection, consistent with one attempt.
Stock A was selected and verified. Android postflight matched preflight.

###### Offline v94 through v96 lane comparison

**The first transmit-lane write separates these boots.** Compare
the first `DME_SET 0x1560=2` at interrupt enable `0x470`. All times
below are µs relative to the same command's `uic_sent` probe on the
trace clock. IRQ means the status probe inside `ufshcd_intr`. It
does not timestamp the hardware signal or handler entry.

| Boot | Dispatch | IRQ | Reply | Wait result | Return |
| --- | ---: | ---: | ---: | ---: | ---: |
| v94 | −8 | 16 | 25 | 34 | 0 |
| v95 | −8 | 11 | 17 | 136 | 0 |
| v96 | −9 | 782948 | absent | 513680 | −110 |
| v96 retry | −9 | 780027 | absent | 523863 | −110 |

All four consoles report seven probes, zero misses and no lost,
malformed or omitted rows. The successes retained 25 rows each.
Their DropBox tails omit the early rows. Both failed consoles retained
four rows each, duplicated in their respective DropBox copies.
The filter excludes `0x1580`, so these captures cannot time that write.

On v95 the waiter took another 119 µs after reply. Neither failure
reached the reply probe. Keep the second write separate. It used
enable `0x171ef5` and completed on v94 and v95 in 8340 and 145 µs
respectively. Even the slower v94 second write reached the IRQ probe
at 8322 µs and returned success 18 µs later. Neither v96 run got that far.

**Pending after expiry.** On the separate printk clock the first
register dumps showed IS/IE `0x400/0x470` 359 and 374 µs after the
timeout message. CPU 0 reported an unhandled completion 268929 and
255813 µs after those samples. Both later dumps showed IS clear,
IE unchanged and command words `2 / 0x15600000 / 0 / 0` unchanged.
The trace showed command fields zero at the late IRQ probe, consistent
with [D1 waiter cleanup](#offline-d1-lane-completion-comparison-after-v62).
The long interval after pending was sampled warrants attention to
interrupt delivery and servicing. No sample establishes completion
before expiry, continuous assertion, or which component delayed
service. The [v79 failure](#offline-comparison-of-both-v79-ufs-stops)
also predates these display probes.

**Image and control flow checks.** All four saved vendor boot readbacks
match their images. The four images other than init_boot are identical
across builds. Comparing decompressed inventory members in init_boot
found only two changed bodies, the Composer trace script and collector.
The early script load defines functions and, on v95 and v96, assigns
the probe site list. It does not arm those probes. Boot timing can
still vary with archive size and layout.

In `stock-inventory-init`, the final inventory scan must succeed before
the NV guard can run. Both successful boots logged guard completion.
Both v96 runs lacked all nine labels and stopped at inventory, before
the guard, USB payload handling or display instrumentation. Each prior
backup rescue independently verified all nine partitions.

**What to change.** Classify this stop from the saved inventory and
UIC records. Keep USB discovery failure alone inconclusive. A longer
host wait cannot reach a skipped USB setup. Do not synthesize success
from pending status, retry a live command or extend the 500 ms wait.
A driver fix needs evidence of the active command and interrupt path
before expiry. If another Composer capture is approved, keep its NV
gate, return timer, power settings, routing and masked mainline
frame-start unchanged. Keep dedicated UFS trials closed.

###### Attended v96 second retry

Slot B boot requested on 2026-12-23 at 16:34:04 UTC (host clock).

Adrien Lacombe approved a fresh shared-store NV backup, one unchanged
v96 retry and the return to stock A.

**Rescue.** The fresh standalone and shared-store backups passed
phone and independent host checks for all nine read-only, unmounted
partitions. Both modem references verified. The reader recovered
serial framing twice. Fastboot returned after one rescue attempt.
Stock A was selected and verified before staging.

**Unchanged fixture.** The two captured 0x1560 writes returned zero.
The fixture verified all 131,027,802 payload bytes. The console
matched the v96 tag. The shorter Android DropBox copy omitted the tag.
Both recorded Composer publication at 50.164512 s, client success at
55.562554 s and a CRTC 0 vblank wait timeout at 55.748813 s.
Both reported `frame unavailable` at 62.011270 s. The collector
reports the same message for missing inputs and failed integrity
checks. Neither START path, overflow, first scanout nor the matching
fence can be inferred from this run.

**Return.** The 120-second timer requested restart at 120.005192 s.
A UIC timeout at 120.545025 s preceded the failed `0x8118=0` write
at 120.545081 s. Fastboot showed two B tries remaining after one
fixture boot. Stock A passed postflight with SELinux enforcing.

###### Offline v96 frame rejection

**Where the evidence ends.** Both retained copies show `frame unavailable`
at 62.011270 s, followed by `Binder profile intact` at 62.012284 s.
The [packed setup](bringup/stock-composer-frame.sh) matched the v96
probe definitions. The collector armed, so output-0 IRQ discovery and
ring setup succeeded. The [export path](bringup/stock-composer-exec-trace.c)
rejects a nonpositive IRQ before reaching frame collection. The later
Binder check reopens the profile and checks three context probes. It
does not validate the frame sites or the earlier open. Binder client
success does not establish that the separate frame ring saw HAL init.

The [collector](bringup/stock-composer-frame.c) emits one fallback
for failure to stop the ring, validate CPU statistics, open the inputs
or validate the trace and profile. Neither retained log includes the
raw ring, statistics, profile or first failed predicate. The vblank
warning also occurred in v94 and v95 with joined fences. The shutdown
timeout followed export. Neither identifies the rejection.

**Host replay.** Ran the [frame tests](bringup/test-stock-composer-frame.py)
and exercised the production collection path against synthetic files
with only the tracefs root redirected. These are independent inputs,
not a reconstruction of the lost ring. All 21 cases behaved as follows.

| Input change | Result |
| --- | --- |
| Valid bracket, or no vblank START sample | Eight rows, joined |
| No matching signal | Eight rows, unjoined |
| Missing Z, wrong route or wrong saved status | Eight rows, overflow unknown |
| Absent tracing control, CPU stats, trace or profile | Frame unavailable |
| Dropped event, missing profile site, missed probe or low hit count | Frame unavailable |
| Malformed Z, wrong V operand, nested callback or zero-TID G | Frame unavailable |
| Empty ring without HAL init, missing header or timestamp at 120 s | Frame unavailable |

A missing signal or unknown overflow alone cannot explain the fallback
on otherwise valid input. A malformed sample can. No single failing
check can be selected from this boot.

**Next diagnostic.** Retain one bounded reason on the existing failure
row. Distinguish stop, per-CPU stats, trace and profile I/O, header,
record parsing, time order, event validation, profile accounting and
missing HAL init. Preserve the first failure, including a fixed site
code where applicable. Never print raw trace fields or addresses.
Extend the [relay allowlist](bringup/stock-composer-retain.c) and test
the legacy fallback, every reason, malformed reasons and second relay.
Reject partial results as before. No new probes or MMIO are needed.

###### Offline v97 frame rejection relay

The [collector](bringup/stock-composer-frame.c) now emits
`frame unavailable reason=<token>` on its first failed check. The
token identifies a failed predicate or stage, not the underlying
hardware cause. For example, `event-Z` means the overflow event
failed validation. A valid sample with a mismatched route still
gives `ov=unknown`. Missing fence evidence alone still gives
`joined=0`. No raw input, address or arbitrary event name is copied.

The [recovery relay](bringup/stock-composer-retain.c) accepts one
legacy or reason-bearing fallback in place of the ordered eight rows.
Malformed reasons, duplicates, mixed results and CRC errors fail
closed. The timer precedes recovery. Only confirmed rescue evidence
permits fresh startup. Re-entry with recovered or incomplete evidence
suppresses startup.

**Offline checks.** The [frame](bringup/test-stock-composer-frame.py)
and [relay](bringup/test-stock-composer-retain.py) suites passed natively
and with address and undefined behavior sanitizers. All 57 allowed
reasons and the legacy fallback survived a second relay. In a separate
host harness with the tracefs root redirected, 15 rejected inputs
reported the expected reason. Six accepted summaries matched v96
byte for byte. Substituting each of the 15 reasons into the saved
v96 console with the new tag passed CRC and second relay checks
within 5,912 of 7,680 budgeted bytes. These synthetic cases do not
identify which check failed on v96.

**Build.** Only the arm64 collector changed among 46 archive entries.
The probe setup, init, NV guard, 120-second return, payload and other
four images matched v96. No MMIO reads added. The five hashes, signed
init_boot, ramdisk round trip and saved layout checks passed. The
initrd allowance ends at 0x891b6f8c below 0x8a000000. No live test.

**Attended acceptance.** Follow the [backup and return gates](BRINGUP-M1.md#before-every-trial).
Require a fresh verified backup and separate approval. Compare the
direct console and DropBox copy where available. If B re-enters,
verify source identity, order and CRC without resending the payload.
Do not infer a frame or fence from a rejection. On success apply the
[v96 checks](#offline-v96-vblank-start-and-overflow) unchanged.

###### Attended v97 frame rejection

Slot B boot requested on 2026-12-23 at 18:18:50 UTC (host clock).

Adrien Lacombe approved one fresh shared-store backup rescue, one v97
trial and the return to stock A. All nine read-only, unmounted
partitions passed phone and independent host verification. The compact
and standalone manifests matched. Fastboot returned after one rescue
attempt. Stock A was selected and verified before staging.

**Startup.** Both captured 0x1560 writes succeeded. A separate UIC
timeout preceded a failed 0x1569=1 write at 3.328765 s. Startup
continued and the fixture verified 131,027,802 payload bytes.
The console matched the trial tag. The shorter Android DropBox copy
omitted the tag. Both recorded Composer publication at 50.150176 s,
client success at 55.607599 s, a CRTC 0 vblank wait timeout at
55.828762 s and `frame unavailable reason=event-G` at 62.013030 s.

**First rejection.** G marks the return path at
`vs_dc_enable_vblank+0x28`. The [collector](bringup/stock-composer-frame.c)
rejects G only for a parsed TID of zero. A synthetic G with TID 0
reproduced the exact failure. Changing only that TID to 115 or 491
preserved the synthetic fence join. The marker alone does not identify
the caller or prove a disable. No START, overflow or matching fence
can be inferred. The older v96 fallback remains unattributed.

**Recovery.** The timer requested restart at 120.004978 s.
Neither the console nor DropBox showed a UFS error from that request
through context save at 120.027467 s. Fastboot
showed two B tries remaining after one fixture boot. No B re-entry
was observed. Stock A passed postflight with SELinux enforcing.

###### Offline v97 zero-TID close

**Evidence boundary.** G is the shared return at 0x412e0. The
[callback audit](#offline-d1-vblank-start-and-overflow) shows a
disable can reach it without F or W. The v97 fallback preserved
neither the original task prefix nor open scopes. A zero parsed TID
alone cannot establish an idle task, a disable or an inactive scope.

As a comparison, Linux tree 228a38705 prints the idle command for
PID zero in `kernel/trace/trace_sched_switch.c`. With TGID recording,
`kernel/trace/trace_output.c` prints seven dashes for a missing TGID.
The DRM disable timer can call the disable hook on last reference
release (`drivers/gpu/drm/drm_vblank.c`). This makes an idle-context
close plausible. The stock D1 output format and caller remain unproven.

**Conservative rule tested outside the fixture.** The current
[parser](bringup/stock-composer-record.h) defaults an unreadable TGID
to zero and accepts an integer prefix for TID. Check the entire idle
command, exact zero PID and missing-TGID placeholder before splitting
the line. Fail closed on any other zero-TID form. In the
[frame collector](bringup/stock-composer-frame.c), allow only G and
only with every callback slot empty across all CPUs. Keep the event
and profile hit in the counts. Return before slot lookup because zero
also denotes a free slot. Never allocate, clear, synthesize or inherit
ownership, sample a START or advance IRQ state on this path. Preserve
positive-TID migration, unmatched V attribution and all integrity gates.

**Host replay.** A sanitizer build of the isolated model passed the v97
frame suite. Interleaving the three direct and three worker events in
order gives 20 schedules. Inserting one idle G at seven positions on
two CPUs, with START migrated, gave 280 cases. The 84 outside both
scopes matched v97 byte for byte with an unrelated positive-TID close
at the same position. The other 196 rejected G, even where an unrelated
worker might have been active. Repeated idle closes across CPUs and
eight positions around the IRQ preserved the join. Malformed identities,
zero-TID F/W/V, nested opens, losses, profile failures and a malformed
overflow record still rejected. An unowned positive-TID V stayed
unattributed.

**Next diagnostic.** Report unknown idle format and open-scope conflict
separately. Count accepted idle closes in a bounded summary and check
the relay budget and CRC before use. Do not retain task names or raw
records. No probe, MMIO, fixture or device changes in this investigation.

###### Offline v98 isolated idle close

**Scope.** The [parser](bringup/stock-composer-record.h) compares the
entire task prefix before splitting its fields. For a parsed zero-TID G,
the [collector](bringup/stock-composer-frame.c) requires the exact
padded idle command, PID zero and seven-dash TGID from the
[offline comparison](#offline-v97-zero-tid-close). A mismatch yields
`idle-format`. With a matching prefix, any open callback on any CPU
yields `idle-active`. A malformed record can still fail earlier at
parse time. The actual D1 prefix remains unconfirmed.

Only an isolated matching G passes. It counts toward trace events and
profile hits and returns before callback lookup. It cannot change a
slot, attribute a START or advance the IRQ or fence state. Zero-TID
F, W and V remain invalid. A successful summary appends `idleG=N`
only for a nonzero count. The [relay](bringup/stock-composer-retain.c)
bounds that count by the line limit and event total. Both rejection
reasons use the existing single failure row.

**Offline results.** Native and sanitizer runs of the
[frame](bringup/test-stock-composer-frame.py) and
[relay](bringup/test-stock-composer-retain.py) suites passed. Across
280 synthetic callback orderings, 84 isolated closes preserved the
v97 control summary apart from the counter. All 196 conflicts
reported `idle-active`. Tests included migration, repeated closes
on different CPUs, eight IRQ positions, malformed prefixes and
profile loss. Substituting either rejection into a retagged v97
console used 5,908 budgeted bytes. A synthetic 30-operation window
with one idle close in a retagged v95 console used 7,611 of 7,680
bytes. CRC and second relay passed. Longer rows can still exceed
the budget. The mocked gate allowed only status zero.

**Bundle.** The signed arm64 fixture changes only the collector
among 46 archive entries. The init gate, 120-second return, NV guard,
payload, probe setup and four other images match v97. No MMIO reads
added. The five checksums, signed init_boot, ramdisk round trip and
saved layout passed. The initrd allowance ends at 0x891b70a9 below
0x8a000000. No live boot.

**Attended acceptance.** Follow the [backup and return gates](BRINGUP-M1.md#before-every-trial).
Require separate approval and a fresh verified NV backup. Compare
console and DropBox evidence. Apply the [v96 checks](#offline-v96-vblank-start-and-overflow)
to a complete summary. Retain the first rejection otherwise. Never
infer a fence from a close or resend on B re-entry.

###### Attended v98 idle closes and CRTC fence

Slot B boot requested on 2026-12-23 at 19:23:29 UTC (host clock).

Adrien Lacombe approved one fresh rescue and one v98 trial. Both
the shared-store and standalone backups verified all nine partitions
against the phone and independently on the Mac. The manifests matched.
Both captured 0x1560 writes succeeded. The fixture verified 131,027,802
payload bytes. Composer published at 50.102648 s and reported client
success at 55.346014 s.

**Attribution.** The console tag matched. The shorter fresh DropBox
entry omitted the tag but all eight frame rows matched exactly.
The [isolated close rule](#offline-v98-isolated-idle-close) counted
three closes across 85 events with one call and nine pending reads.
The aggregate gives no individual close times. The operation window
had prior=0 and cut=0. No START was recorded before submission from
ring arm. Two direct START writes at 55.420549 and 55.646497 s
bracketed the CRTC 0 vblank wait timeout at 55.528874 s. No worker
or unattributed START was counted. R and T followed at 55.646581
and 55.646587 s.

**Fence.** Submission at 55.390204 s had one blob and one fence,
CRTC:32-Out_ctrl0 context 1 sequence 1 initialized at 55.390275 s.
CPU 0 entered IRQ 387 at 55.650821 s. Pending was 0x06000001 at
55.650835 s, followed by the clear at 55.650838 s and a zero
overflow sample at 55.650847 s. The fence signaled at 55.650880 s,
before handled exit at 55.650883 s and return at 55.650925 s.
The collector reported joined=1. This confirms the stock fence
sequence. The later overflow sample cannot identify the latched
shadow update or prove visible scanout. Keep mainline frame-start
masked.

**Return.** Warm return was requested at 120.005120 s. Fastboot
reported Volume Down and one B attempt. No re-entry was observed.
Stock A passed the baseline postflight.

###### Offline v98 START ordering and panel wait

**The panel wait preceded the commit trigger.** The [v98 log](#attended-v98-idle-closes-and-crtc-fence)
and the three modules from the signed bundle's vendor kernel ramdisk
agree on the build IDs in the warning stack. Inspect their text with
`llvm-objdump -dr --no-show-raw-insn`. The bridge call at 0x70c0 in
vs_drm reaches pkcgda_enable. Its call at 0x110 in panel-gs-pkcgda
reaches gs_panel_wait_for_vsync_done in gs-panel. The successful
vblank-get branch at 0x8138–0x813c calls drm_crtc_wait_one_vblank at
0x816c, then puts the reference at 0x8174. The warning lies inside
that wait, before the later DSC configuration call at 0x160 in the
panel module. It cannot be a timeout waiting for the later READY
or its fence. It does not show whether TE was absent, masked or
unaccounted for by DRM.

| D1 trace | Submit to warning (µs) | Warning to fence signal (µs) |
| --- | ---: | ---: |
| v94 | 143094 | 122163 |
| v95 | 140130 | 122018 |
| v98 | 138670 | 122006 |

The similar second intervals include the rest of panel enable and
commit. They do not measure interrupt latency. Only v98 captured
the two direct writes. F1 preceded the panel enable message by
3,630 µs. F2 came 117,623 µs after the warning and 22 µs before
the commit shadow helper. The [vblank-on and flush sites](#offline-d1-vblank-start-and-overflow)
fit that order. F identifies the direct callback, without its caller.
Neither F proves a physical edge or a distinct shadow generation.

**Which state?** Both F writes fall after the initial D/S zeros
and before the repeated zeros and final ones. The commit is the
only observed D/S re-enable pair. Its last write precedes P by
9 µs. F2 precedes P by 72 µs. R follows P by 12 µs, READY by
18 µs and the pending sample follows READY by 4,248 µs. Under
ordered writes and normal gated transfer, an immediate start at
either F could not copy the later commit via those gates. A delayed
start could encounter re-enabled gates. The [register audit](#offline-v95-latch-evidence)
and compact low bits provide no force-bit history or layer-wide
transfer guarantee.

**Replay.** Run `python3 device/grizzly/bringup/test-dc9x00-v98.py`.
Both copies match all 18 sites and times. Grant an effective clear
between P and R and a single edge with zero overflow. An edge erased
by that clear cannot alone explain Q. If an earlier request survives,
an edge after the clear but before READY can still signal the armed
event. Even granting only a READY-driven edge, moving an atomic
transfer from just before to just after it preserves the same Q,
overflow and fence. These are counterexamples under unspecified
hardware ordering. They do not establish that D1 queues STARTs
or permits partial transfers.

**Next evidence.** To localize the panel wait, bracket vblank-on,
panel get/wait/put and flush get, then correlate callback thread,
existing TE enable and clear sites, IRQ dispatch and the return
from drm_crtc_handle_vblank. Check coverage before interpreting
absence. That could explain the timeout but cannot identify the
latched update. Keep the [latch gate](#offline-v95-latch-evidence)
closed and mainline frame-start masked. No new register access.

###### Offline D1 panel wait and TE delivery

**What already failed.** The saved v94, v95, v97 and v98 warnings
all reach `drm_wait_one_vblank+0x2d0` on CRTC 0 with x19=0, x25=1,
x23=0 and x21=0. The [panel get](#offline-v98-start-ordering-and-panel-wait)
succeeded. The inner DRM get also succeeded. Its error branch at
+0x50 leads to a different warning. The saved initial count is 1.
The exhausted wait took the equal-count path, so the final comparison
still saw 1. This says nothing about the count after that comparison.
Neither the warning nor the fence measures the electrical TE line.

**Missing evidence.** The [collector](bringup/stock-composer-frame.c)
increments calls at filtered IRQ entry and reads on every grc_pending.
It keeps Q only inside the IRQ bracket. The complete v94, v95 and v98
summaries have one call each and 11, 9 and 9 reads respectively.
In v98 that one IRQ began after the warning. Its 0x06000001 sample
cannot date either TE edge. The eight other reads have no retained
times or values. Do not assign them to the panel wait or assume
they came from polling. v97 rejected the frame.

**Passive site plan.** Checked saved 4 KiB D1 instructions with
llvm-objdump and module call relocations. Kernel offsets are relative
to the named function in the saved Image. Module addresses are text
offsets. Probe before execution, taking scalar register values only.
No pointer fetch, new device read, forced reference or IRQ change.

1. Bracket vs_drm vblank-on at 0x44e0/0x44e4 and flush get at
   0x401c/0x4020. Include the commit-tail get at 0x6a08/0x6a0c
   and put at 0x6a64. In gs_panel bracket get at 0x8138/0x813c,
   wait at 0x816c/0x8170 and put at 0x8174/0x8178. Save w0 only
   for get results. The wait returns void. Match by task across
   migration. Keep the existing direct and worker callback scopes.
2. In drm_wait_one_vblank (Image 0xbca42c) take w19 and w0 at
   +0x50, x25 and x8 at +0x98 and +0x10c, and x0 at +0x158.
   These are pipe and get result, initial and current counts on
   the fast and queued comparisons, then the queued wait result.
   Keep the first and last comparisons and total. Accept an immediate
   count change without a queued result. Track the inner put at
   +0x174. The timeout warning follows finish_wait and precedes put.
   Never probe the warning trap itself.
3. At dc_hw_enable_vblank_irqs+0x1d4 (0x31860) take w1, w2, w20,
   w25 and w28. Separate enable from disable, output and destination.
   Check 0x80004 and bits 25/26 for bank 0 output 0. Keep the
   0x31790 clear (0x80008, bit 25) separate from the [direct START](#offline-d1-vblank-start-and-overflow)
   at 0x31894. The clear follows START on that path. It can also
   occur without START. A clear operand gives no prior bit value.
   Record runtime suspend reset at 0x2a8c4 as a coverage boundary.
4. Retain the existing 0x32754 result (w0, offset w21) even outside
   IRQ 387, including zero. Match nonzero words to the full 0x32768
   acknowledgment. Separate dc_be_isr 0x4349c/0x43500 from
   dc_hw_get_interrupt 0x32df0 and vs_dc_handle_interrupts 0x279e8.
   The latter can follow dc_isr 0x2a49c or the locked check at
   0x27ea4 from flip wait or disable. Track these callers explicitly.
   Never feed an outside sample into the frame IRQ or fence join.
5. For command mode, 0x32ab4 and 0x32af4 set bit 0 of decoded
   bytes 5 and 6 for status bits 25 and 26 respectively. Capture
   w21 (display index), w19 (mask) and w8 (decoded byte) at
   0x3e2b4 and 0x3e394. The selection tests at 0x3e35c (w22)
   and 0x3e3bc (w8) can skip a call. Pair 0x3e368/0x3e36c and
   0x3e3d0/0x3e3d4 within that dispatch. The separate 0x3e328
   path tests byte 2. Require its call before interpreting w0 at
   0x3e32c, also a branch target. A true return alone cannot prove
   the count advanced.
6. In drm_handle_vblank, capture w22 at +0x74 (update) and
   +0x90 (wake). Inside that update, drm_update_vblank_count+0x1bc
   (0x327030) has w20 pipe and w23 increment after the atomic add.
   Both alternative add paths converge here. Avoid the exclusive
   loop. Correlate with the waiter's own samples. An IRQ before the
   baseline or after the last comparison cannot satisfy that wait.

**Decision rule.** First distinguish a clear or a non-IRQ consumer
from dispatch during the wait. Then distinguish a skipped TE selection,
a false DRM return, an accepted call without a counted increment,
and an increment with a waiter race. With no in-window status sample,
report delivery unobserved. Neither a missing electrical edge nor a
masked interrupt follows from silence. Prior stock Perfetto runs
could not find the generic DRM events, so do not depend on them.

**Capture limits.** Use a separate bounded summary on the same mono
clock. Keep first and last times, counts and one complete causal chain.
Scope nested IRQs by CPU and invocation, tasks by TID. Reject ambiguous
ordering, unmatched pairs, registration failures, missed probes,
truncation or loss. Keep the v98 frame checks independent. Its profile
bitmap and the 69-byte synthetic relay margin cannot accommodate an
unbounded extension. Budget and test the relay before a trial.
Leave frame-start masked.

###### Offline v99 panel wait and TE tracing

**Built offline.** The signed 4 KiB D1 fixture extends the
[passive site plan](#offline-d1-panel-wait-and-te-delivery).
The [probe list](bringup/stock-composer-frame.sh) adds 39 sites
and saves the existing pending read's bank offset. The packed script
emitted 62 unique frame kprobes in a mock directory. All added offsets
matched the saved instructions. Only the trace script and collector
changed among 46 archive entries. The arm64 collector is static.
The signed init_boot, five checksums, archive round trip and saved
layout passed. The initrd allowance ends at 0x891b8469 below 0x8a000000.
Init, NV guard, recovery gate, payload, 120-second return and other
four images match v98. No new MMIO reads. Keep mainline frame-start
masked. Registration and timing on hardware remain untested.

**Reading the result.** Run the following in bringup with the expected
private build tag file and one raw kernel console, including its boot marker.

```sh
python3 check-te-decision.py --require-tag "$TAG_FILE" --json "$CONSOLE"
```

The host replays the retention validator, including sequence and CRC for
a relayed record. A direct console has no stored CRC. Stop on failure,
incomplete Binder reports, an incomplete frame join or a clipped operation
window. The detail rows exist only on the direct console. A missing field
means no panel opener was recorded. Invalid or saturated fields are
unavailable. Ties across CPUs, warning flags and clipped detail take
precedence over a count change. An outside sample and clear operand cannot
establish consumption. A count change does not identify an electrical edge.

The [collector](bringup/stock-composer-te.h)
tracks a single panel wait by task. It distinguishes outer and inner
get failures, immediate change, queued change and timeout.
Only the low byte of the initial count is retained. The comparisons
use all 64 bits. Times are boot microseconds. The first TE read is
zero if neither TE bit was observed between comparisons.

- The 40 base64url characters carry three big-endian timestamps
  and 18 bytes in decoder order. Counts cover the first through
  last count comparison in record order. Late activity before
  finish_wait cannot add to those totals. IRQ reads require the
  selected BE entry and ISR marker. Outside reads do not identify
  a caller on their own. Masks OR the two TE bits shifted down
  from bits 25 and 26. A zero mask cannot exclude an electrical edge.
- Flags 1 and 2 give the last observed bank-0 enable or disable at
  baseline. Flag 4 records an earlier reset. Flags 8, 16, 32 and 64
  warn of a timing tie, reset, locked check or other ISR during
  tracking through finish. Flag 128 means clipped console detail.
  Up to 32 supplemental TE rows record times, CPU, TID, site and
  the first two scalar fields in hex. They are outside the relay.
  Check the raw sequence for the correct route and caller before
  interpreting totals. A dispatcher, a successful DRM return and
  a count addition are distinct observations. Do not infer a
  single causal chain from aggregates or resolve ties across CPUs.
- No TE field supplies a frame join or a shadow generation. Apply
  the [v98 limits](#offline-v98-start-ordering-and-panel-wait).
  The frame checks still require intact buffers and probe profiles.
  A summary exceeding any byte counter reports limit.

**Offline gates.** Run `./run-offline-gates.sh --all` in bringup.
Check skips separately. The two UFS shell replays need BusyBox.
The table audit covers 39 TE and 21 frame sites. The mock writer and arm
path check the count and names of all 62 frame kprobes, including pending
and mode, before enable. Registration on hardware remains untested.
The codec, mutation and retention suites use synthetic records.
Compare the two raw inventories with
`python3 check-initramfs-delta.py "$OLD_CPIO" "$NEW_CPIO"`.
Require identical order and metadata, allowing size and content changes
only for the packed trace script and collector.

**Budget.** Charge every retained line including service, property and
Binder evidence, the full message prefix and 80 bytes per row. Supplemental
TE detail is excluded. Synthetic repeated relay passed at 7,655 and 7,680
bytes and failed closed at 7,681. These fixtures give no worst-case guarantee.
All 280 idle-close orderings retained the v98 outcome. A synthetic
30-operation window with an idle close and TE field in a retagged
v95 console used 7,655 of 7,680 budgeted bytes. CRC and second
relay passed. Longer records can still exhaust the budget.
Require separate approval and a fresh verified nine-partition
backup before an attended trial.

###### Attended v99 panel wait and TE observations

Adrien Lacombe approved a fresh NV rescue and one rebuilt v99 boot.
The host recorded the slot B boot start at 2026-12-25 07:00:47 UTC.

All nine fresh NV images verified on the phone and independently on
the host. Shared-store and standalone manifests matched. Both vendor
boot readbacks matched. The NV guard covered five parents and nine
targets. The fixture verified 131,027,802 payload bytes. Composer
published at 50.098221 s and the client succeeded at 55.337237 s.

**Evidence.** The direct console matched the trial tag. The new
DropBox entry omitted the tag but matched all eight frame rows and
32 TE detail rows exactly. Binder profiles were intact. The frame
gate refused classification (joined=0, cut=1). The following are
individual console observations only.

**Panel.** The baseline was 55.383179 s. At 55.389140 s CPU 0
sampled bit 25 outside the selected frame-start IRQ. Rising selection
and a DRM call followed, with a count addition at 55.389184 s,
a wake at 55.389187 s and a positive return at 55.389195 s.
CPU 3 recorded a nonzero wait result at 55.389198 s, 6,019 us
after baseline. A CPU 0 falling check has the same timestamp.
Do not order the two. No CRTC vblank timeout warning was present.
The bounded detail clipped. Neither the interrupt source nor an
electrical edge is established.

**Fence.** One mode blob and CRTC:32-Out_ctrl0 context 1 sequence 1
were recorded. The selected frame-start IRQ 387 had zero entries
across 130 events and seven pending reads. No matching in-handler
signal and handled exit were captured. Missing signal attribution
alone sets cut=1 even with only 17 operation tokens. This cannot
establish an unsignaled fence, a latched generation or visible
scanout. Keep mainline frame-start masked.

**Return.** Warm return was requested at 120.005516 s. Fastboot
reported Volume Down and one B attempt. No re-entry was observed.
Stock A passed the D1 baseline postflight with SELinux enforcing.

###### Offline v99 panel wake outside the frame-start IRQ

**Scope.** The selected IRQ filter covers output-0 frame-start only.
In both packed D1 vendor kernel DTBs and the saved merged tree,
the BE has 22 interrupt resources. Output-0 frame-start uses GIA
input 4 at f46e020. Output-0 TE rising uses input 9 there, while
TE falling uses input 9 at f46e040. Parent identity matters.
These are hardware routes. Linux IRQ 387 was local to the v99 boot.

**Common handler.** In D1 `vs_drm.ko`, `dc_be_probe` passes
`dc_be_isr` to `dc_component_parse_irqs` at 0x42138. The loop
gets each platform IRQ and requests the same primary handler for
each (0x28ff8 and 0x29024). The handler reads common BE status
under the lock at 0x4349c and can dispatch at 0x43500 regardless
of which leaf brought it in. The separate general DC path calls
the BE helper at 0x32df0 and per-display dispatch at 0x279e8.
The v99 filter in [the writer](bringup/stock-composer-frame.sh)
omits other leaves' entry and exit events. The [collector](bringup/stock-composer-frame.c)
therefore labels a sample outside that bracket `other-Q`, even
inside another BE interrupt. TID zero does not identify a leaf.

**Wait evidence.** The direct console and fresh DropBox agree on
all 32 detail rows. At 55.389140 s on CPU 0 the bank-0 sample
was 0x02000000 (TE rising alone). An acknowledgment followed
5 µs later. The BE dispatch marker followed the sample by 23 µs,
the count addition by 44 µs, wake by 47 µs and positive DRM
return by 55 µs. The rising call site was observed. No general
dispatch or locked check marker intervened. This supports a BE
interrupt handling the vblank update, with the rising leaf the
leading candidate. Shared status cannot establish the triggering
leaf. Keep the CPU 0 falling check and CPU 3 wait finish unordered.
The detail cap was reached and the frame gate remains closed.

**Frame evidence.** v94, v95 and v98 each captured a vblank
timeout, then one selected IRQ with 0x06000001 and a joined fence.
v99 had no such timeout, zero selected entries, seven reads and
five retained bank-0 acknowledgments, all with bit 0 clear.
The compact acknowledgment tokens retain only bit 0. No selected
frame-start signal can be attributed. In the [host replay](bringup/test-stock-composer-frame.py),
a matching signal outside the selected IRQ and an unrelated signal
produce byte-identical summaries at equal event counts. Omitting
the signal also leaves the join closed. A later qualified IRQ
still joins independently. This gives no evidence that TE itself
completed the CRTC fence or latched a shadow update.

**Different panel sequence.** Both v99 copies show a boot mode
change, DSI0 peripheral timeout and protocol violation reports,
then a panel disable and enable. The v94, v95, v97 and v98 consoles
lack those boot mode change and error reports. DSI0 has a separate
interrupt at f46e060 input 20. The printk and trace clocks have
no measured alignment here. Do not infer cross-clock ordering,
a causal link or a fix for the earlier waits.

**Next passive test.** Resolve the BE IRQs by parent and input at
runtime. Capture the IRQ argument at `dc_be_isr` entry before reuse
and bracket the existing read, acknowledgment and dispatch per CPU
and invocation. Record the first matching fence signal independently
of its qualification, including whether it fell inside any BE handler.
Keep the original frame-start join strict. Reject unknown routes,
loss, overlapping brackets and ambiguous ordering. Reserve bounded
summary space and test repeated relay before staging. No new MMIO
reads, routing changes or unmasking mainline frame-start. No device
operation in this investigation.

###### Offline v100 BE interrupt and independent CRTC signal

**Built offline.** The [writer](bringup/stock-composer-frame.sh)
filters the existing IRQ entry and exit tracepoints to registered D1
BE actions. This captures the Linux IRQ around the stock vs_drm.ko
handler without adding instruction probes. The output-0 frame-start
and both TE leaves must resolve uniquely by parent and input. Other
registered BE leaves retain their Linux numbers. An unregistered leaf
is outside this observation. Action names and numbers must agree with
the arm-time map. The [collector](bringup/stock-composer-frame.c)
checks CPU, interrupted thread, invocation and handled exit. An overlap
on one CPU, unmatched boundary or duplicate matching signal rejects
the capture. Only the selected frame-start path can open the frame join.

**Reading the result.** Use the independent private tag and one direct
or relayed console. Run both checks separately from bringup.

```sh
python3 check-te-decision.py --require-tag "$TAG_FILE" --be-only "$CONSOLE"
python3 check-te-decision.py --require-tag "$TAG_FILE" --json "$CONSOLE"
```

The first command reports observations even with an unjoined or cut
operation list. It still requires the retention checks, intact Binder
profile, one mode blob and one CRTC fence. The second keeps the full
frame gate. The new IRQ row suffix holds two five-digit hex fields
followed by the signal time in microseconds (eight hex digits).
Each field holds a four-digit IRQ and one flag nibble. Low three bits
mean absent (0), outside a captured handler (1), frame-start (2),
rising (3), falling (4) or another BE leaf (5). The first field follows
the first TE-bearing pending read through the last comparison. Its high
bit records BE dispatch after acknowledgment in that invocation.
The second follows the exact driver, timeline, context and sequence
match after fence initialization, including a signal before ioctl
return. Its high bit records the same handler invocation as the read.
Check TE validity and flags before interpreting the sample. Tied
cross-CPU times do not establish order. Handler overlap alone cannot
prove an electrical edge, the cause of the signal, a latched update
or visible scanout.

**Checks.** Synthetic D1 routes exercised both filters with 22 leaves.
Direct and relayed rising-IRQ matches stayed unjoined. Replay separated
a repeated IRQ from the same invocation, and unrelated signals from
matching signals outside BE. A 45-row repeated relay used 7,676 of
7,680 budgeted bytes. Longer records can still fail closed. Native
and sanitizer replay, signed readback, five checksums and saved layout
passed. Only the collector and trace script changed among 46 archive
entries from v99. No new MMIO reads. Mainline frame-start remains
masked. The NV guard, recovery gate and 120-second return are unchanged.
No device operation. Live IRQ registration and signal attribution
remain untested.

###### Attended v100 UFS startup timeout before BE capture

Adrien Lacombe approved a fresh NV rescue and one signed v100 boot.
The host recorded the slot B boot start at 2026-12-25 12:35:01 UTC.

Both vendor boot readbacks matched. The fresh rescue verified all nine
read-only, unmounted partitions on the phone and independently on the
Mac. The shared-store and standalone checksum lists matched.

The direct console and one new SYSTEM_LAST_KMSG entry matched the
trial tag and all 18 UIC, inventory and timed return records. Count
one startup failure. The first captured `0x1560=2` was sent at
2.756371 s and returned `-110` at 3.260027 s (503.656 ms).
Link startup failed. The UIC IRQ probe recorded status `0x400`
with enable `0x470` and no active command at 3.635294 s, 375.267 ms
after the result. This does not establish when the interrupt was
asserted. All four trace entries were present with no probe misses.

All nine labels were missing. Inventory stopped before the fixture
could run the NV guard. No verified USB endpoint appeared in the
45-second sender window. No payload was sent. Neither BE interrupt
routing nor the matching CRTC signal was tested.

The warm return request was logged at 120.004997 s with outer binds
unverified. The host observer saw no fixture and reported an
inconclusive USB sequence. Fastboot recorded Volume Down and one B
attempt (three tries to two). Stock A was selected and verified.
Android completed boot with the original D1 fingerprint, VBMeta
digest, enforcing verity and enforcing SELinux.

###### Attended v100 retry with independent BE and fence observations

Adrien Lacombe approved a fresh NV rescue and one v100 retry with
unchanged images. The host recorded the slot B boot start at
2026-12-25 12:47:12 UTC.

All nine read-only, unmounted partitions verified on the phone and
independently on the host. Shared-store and standalone checksums
matched. Both vendor boot readbacks matched. The guard covered five
parents and nine targets. The fixture verified 131,027,802 payload
bytes.

The direct console matched the build tag with a different boot identity
from the failed attempt. The new DropBox entry omitted the tag but
matched all eight frame rows, 32 TE detail rows and both Binder profile
counts. Client creation succeeded. The operation list was uncut.

**Panel wait.** The first direct START at 55.689328 s preceded the
rising clear at 55.689336 s. The baseline at 55.689356 s and final
comparison at 55.792023 s span 102.667 ms. The wait timed out.
No BE pending read or TE dispatch was recorded inside that interval.
Supplementary detail clipped at 32 rows, so the TE verdict remains
ambiguous. No rising or falling handler can be attributed to the wait.
This does not prove the absence of an electrical edge.

**Frame.** A second direct START at 55.914384 s preceded the shadow
changes and trigger. CPU 0 entered frame-start IRQ 387 at 55.918774 s.
Pending status was 0x06000001 at 55.918782 s, followed by acknowledgment
and a zero overflow sample. The independent timeline, context and
sequence match signaled at 55.918850 s in that invocation. The strict
join also passed. Handled exit followed at 55.918852 s and the modeset
returned at 55.918911 s. The two TE bits sampled later cannot date
an earlier edge. Neither the fence nor the IRQ identifies which shadow
update latched or proves visible scanout.

Warm return was requested at 120.005805 s with outer binds verified.
The host observed one fixture attachment and one B attempt. Stock A
was selected and verified. Android completed boot with the original D1
fingerprint, VBMeta digest, enforcing verity and enforcing SELinux.

###### Offline v100 first START, TE clear and IRQ delivery

**Same setup interval, different outcomes.** Compared the direct
console and fresh DropBox rows from the [v99 wake](#attended-v99-panel-wait-and-te-observations)
and [v100 retry](#attended-v100-retry-with-independent-be-and-fence-observations).
Both copies agree within each boot. Times below are differences of
mono trace timestamps in microseconds, without mixing printk times.
The v99 operation list was cut, so use its observed sites only.

| First panel get | Enable to direct START | START to rising clear | Clear to baseline | Baseline to finish |
| --- | ---: | ---: | ---: | ---: |
| v99 | 7 | 6 | 22 | 6,019 |
| v100 retry | 7 | 8 | 20 | 102,672 |

Both runs reached count 1 exactly 28 µs after START. In v99 the
first rising sample followed baseline by 5,961 µs and the count
increment followed START by 6,033 µs. Its IRQ leaf remains unknown.
In v100 the last comparison still saw 1 after 102,667 µs. The warning
registers agree with the [earlier timeouts](#offline-d1-panel-wait-and-te-delivery).
The 32-row detail cap makes the overall verdict ambiguous. The compact
comparison snapshot still distinguishes zero pending reads from a
read that returned zero. It recorded no read, dispatch, count add,
wake, reset, enable or clear in that interval.

Rechecking the saved D1 vs_drm.ko shows that the read used to
prepare the enable write samples the enable bank. It cannot say
whether rising status was already pending at the subsequent clear.
On this direct path another write intervenes between START and the
clear. The probes timestamp calls, not completion at the peripheral.
A lost early edge remains possible. The same ordering in the wake
case rules out that ordering alone as a sufficient explanation.
There is no basis here to move the clear or extend the wait.

**Later delivery.** The retry disabled the TE bits after the wait,
then enabled them again during flush. The second direct START was
122,361 µs after the final comparison. Its rising clear followed
5 µs later. The commit's frame-start clear is a separate operation.
The only selected frame-start entry followed the final comparison
by 126,751 µs. Compare the joined paths with the same pending bits.

| Capture | READY to frame IRQ entry (µs) | Entry to pending read (µs) | Read to matching signal (µs) |
| --- | ---: | ---: | ---: |
| v95 | 4,362 | 9 | 34 |
| v98 | 4,234 | 14 | 45 |
| v100 retry | 4,320 | 8 | 68 |

The later IRQ and matching signal follow a similar sequence across
all three boots. These intervals include controller work. They do
not measure delivery from hardware assertion. The later combined
status cannot date TE during the earlier wait or identify a latch.

**What v100 misses.** In vs_drm.ko the BE handler takes a lock
before calling the status helper. A route check precedes the bank-0
read. The [collector](bringup/stock-composer-frame.c) brackets BE
actions but retains a non-frame leaf only with the first in-window
TE-bearing read or the matching fence. The selected call count is
frame-start only. Of 13 pending reads across the capture, none is
counted inside the wait. That does not exclude IRQ entry there.

The [replay](bringup/test-stock-composer-frame.py) moves an IRQ
entry on another CPU across the final comparison while keeping its
read after that comparison. All eight summary rows stay identical,
even when the late leaf changes from rising to falling. Moving the
read and dispatch inside the wait retains the rising leaf. A zero
sample increments reads without supplying a TE time. The later
frame join survives each control. These are synthetic alternatives,
not a reconstruction of the physical edge.

**Next passive test.** Use the existing IRQ entry, locked helper
call, read, ACK, dispatch and exit events. Track rising, falling and
other BE entries separately before the clear, through baseline,
through the last comparison and up to the second enable. Snapshot
open invocations at each boundary, including the stage reached.
Flag cross-CPU time ties, overlaps, loss and saturation. Preserve
the first matching signal and strict frame join. Repack the current
nine-byte observation before adding fields, since the repeated
relay had only four bytes spare. Test old and new formats and the
full relay before staging. Keep mainline frame-start masked. No new
MMIO read, change to IRQ routing or hardware operation.

###### Offline v101 BE entry and progress across the panel wait

**Question.** Could a BE action have started before the final
comparison and reached its pending read afterward? The
[v100 replay](#offline-v100-first-start-te-clear-and-irq-delivery)
could not separate that case from a late entry. The v101 collector
uses the same IRQ boundaries and stock helper, read, acknowledgment
and dispatch probes. Only the collector changed among the 46 packed
archive entries relative to v100. No new probe or MMIO read. Keep
mainline frame-start masked. The NV guard, recovery gate, payload,
120-second return and other four images are unchanged.

**When to stop tracing.** The v100 retry already places the matching
fence signal inside the frame-start handler. Only spend a B boot if
offline replay distinguishes an entry before the final comparison
with a pending read afterward from an entry after that comparison.
Require separate approval and a fresh verified nine-partition backup.

End this series when a complete, unambiguous timeout trace distinguishes
those cases. If a handler spans the deadline, check the last stage
reached and keep the mainline timeout path safe against an in-flight
handler. If entry comes later, check when the driver arms the TE route
and clears stale status relative to START. If the record is ambiguous
or the wait succeeds, stop and reassess offline before any retry.
Neither outcome identifies the latched update. Keep mainline frame-start
masked and require [independent latch evidence](#offline-v95-latch-evidence)
before using it to complete a frame.

Run both checks from bringup against a tagged console.

```sh
python3 check-te-decision.py --require-tag "$TAG_FILE" --be-only "$CONSOLE"
python3 check-te-decision.py --require-tag "$TAG_FILE" --json "$CONSOLE"
```

**Reading progress.** The first command is diagnostic only. It reports
route classes entering each interval and the open invocation's last
observed site at its end. Inspect the panel get to the waiter's rising
clear, clear to baseline, baseline to final comparison, and final
comparison to the next observed output-0 enable after the wait.
The final interval requires an enable, otherwise it is missing.
A missing clear leaves the first two intervals unavailable. Repeated
comparisons extend the wait and restart the provisional last interval.
A handler already active at a boundary may have entered earlier.
An entry without the locked helper site does not establish lock
contention. A read does not require nonzero status. Acknowledgment
and dispatch mark software sites only.

Treat tied cross-CPU timestamps, overlapping actions (including an
action open at panel get), repeated entries in one class and invalid
progress as ambiguous. Multiple simultaneous open handlers have no
single assigned route. Counts saturate to presence plus a repeat flag.
Do not infer delivery order from ambiguous samples or infer electrical
silence from an empty interval. The independent fence and the strict
frame decision remain separate. The second command retains the
existing comparison, clipping and frame checks.

**Retention.** The IRQ row's p field encodes 15 bytes in 20 base64url
characters. The first nine bytes preserve the v100 observation. Four
12-bit checkpoints follow in interval order, most significant first.
Each contains an entry mask in bits 0–3 (frame-start, rising, falling,
other), repeat, overlap and tie flags in bits 4–6 and an open stage
in bits 7–11. The [decoder](bringup/check-te-decision.py) also reads
the earlier b field without inventing progress. The 45-row repeated
relay consumed 7,678 of 7,680 budgeted bytes. Longer records can still
fail closed. The exact limit passed and one byte over was rejected.

**Offline checks.** Native and sanitizer replays covered the moving
comparison, zero status, every open stage, repeated routes, cross-CPU
ties, overlap and invalid order. Seven placements of the comparison
from before entry through after exit produced identical host and
arm64 summaries for each pair. The saved v100 console still decoded
its original frame-start match. Signed readback, image checksums and
the saved layout passed. No device operation or live v101 result.

###### Attended v101 UFS startup timeout before panel capture

Adrien Lacombe approved a fresh NV rescue and one v101 boot.
The host recorded the slot B boot start at 2026-12-25 20:17:28 UTC.
All nine read-only, unmounted partitions passed phone and independent
host verification. Shared-store and standalone manifests matched.
Both vendor boot readbacks matched.

The direct console and one fresh DropBox entry matched the trial tag
and 19 UIC, inventory and timed return records including probe arming.
The first captured `0x1560=2` write at 2.762231 s returned `-110` at
3.292026 s (529.795 ms). Link startup failed. At 3.548127 s, 256.101 ms
after the result, the IRQ probe saw status `0x400` with enable `0x470`
and no active command. All four trace entries were present with no
probe misses. As on the first v100 boot, the time of interrupt
assertion remains unknown.

All nine labels were unavailable. Inventory stopped before the
fixture NV guard. No verified USB endpoint appeared during the
45-second discovery window. No payload transferred. There was no
panel wait, BE handler observation or fence result. This counts as
one startup failure and leaves the panel question open.

The fixture requested warm return at 120.006230 s with outer binds
unverified. USB observation was inconclusive without an attachment.
Fastboot recorded Volume Down and one B attempt (three tries to two).
Stock A was selected and verified. Android completed boot with the
original D1 fingerprint, VBMeta digest, enforcing verity and enforcing
SELinux.

###### Offline v101 validation after the startup timeout

The [build comparison](bringup/README.md#offline-v101-comparison)
verified both sets of five images and the 46-entry inventories.
The signed v101 init boot image, collector, trace script, payload,
NV guard and 120-second return are unchanged from the attended attempt.
Only host validation and tests changed. No rebuild or device operation.

Seven host and arm64 replays agreed across the final comparison.
The tagged v100 retry console still reports the matching frame-start
signal at 55.918850 s and an ambiguous TE verdict. The shorter DropBox
copy matches eight frame and 32 detail rows but lacks the tag and is
rejected on its own.

The 45-row recovery example used 7,678 of 7,680 bytes and survived CRC
verification and a second relay. This is a fixture with two bytes spare,
not a worst-case bound. Separate tests accepted 232 bytes per row and
7,680 bytes overall, and refused one extra byte at either limit.
The panel timeout question remains open.

###### Attended v101 retry with no BE entry through re-enable

Adrien Lacombe approved a fresh NV rescue and one unchanged v101 retry.
The host recorded the slot B boot start at 2026-12-26 09:37:21 UTC.
All nine partitions verified on the phone and independently on the Mac.
The shared-store and standalone checksum lists matched. Both vendor boot
readbacks matched. The NV guard covered five parents and nine targets.
The fixture verified 131,027,802 payload bytes.

The direct console matched the trial tag. The new DropBox entry lacked
the tag but matched all eight frame rows, 32 TE detail rows, the Binder
profile and both Binder counts. Client creation succeeded. The operation
list was uncut.

**Panel wait.** Panel get at 55.702075 s preceded the first direct START
at 55.702100 s and rising clear at 55.702107 s. The baseline at
55.702128 s and last comparison at 55.804017 s span 101.889 ms.
The wait timed out. The compact record showed no tracked BE entries
in any of the four intervals through the next output-0 enable at
55.926371 s. No handler was open at any boundary. No repeat, overlap
or cross-CPU tie was flagged. There were no pending reads or dispatches
in the wait. Supplementary detail clipped, so the strict TE verdict
remains ambiguous.

**Frame.** A second direct START at 55.926375 s preceded the next
rising clear at 55.926380 s. CPU 0 entered IRQ 387 at 55.931113 s,
read 0x06000001 at 55.931126 s and acknowledged at 55.931131 s.
Overflow sampled zero. The matching CRTC fence signaled at 55.931211 s
in that invocation before exit at 55.931215 s. The strict join passed.

This capture gives no support for a tracked handler spanning the
deadline. The later frame-start interrupt cannot be assigned to the
earlier panel wait. Reassess TE arming and stale-status clearing around
START offline before any further trial. Keep mainline frame-start
masked. Electrical edge timing, latch identity and visible scanout
remain unproven.

Warm return was requested at 120.005056 s with outer binds verified.
The host saw one fixture attachment and one B attempt. Fastboot
recorded Volume Down and the B retry count fell from three to two.
Stock A was selected and verified. Android completed boot with the
original D1 fingerprint, VBMeta digest, enforcing verity and enforcing
SELinux.

###### Offline v101 TE arming and pending clears around START

**Decision.** Leave the rising clear in place and keep mainline
frame-start masked. The [v101 retry](#attended-v101-retry-with-no-be-entry-through-re-enable)
shows no tracked handler spanning the deadline. The first START has
the same software ordering in the wake and both timeouts. Nothing
samples rising status immediately before the clear. Moving it earlier
would change which stale or new transitions can contribute to the
next count without showing that a transition was lost.

**First arm.** The eight frame rows and 32 detail rows match between
the direct console and fresh DropBox copy for each run. Times below
are mono probe offsets in microseconds from the first observed direct
START. Keep printk ordering separate. Use only the observed sites in
the cut v99 list. All three detail lists clipped.

| Run | BE reset | Vblank on | TE enable | Rising clear | Baseline | Last comparison |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| v99 | unseen before arm | −2,284 | −7 | +6 | +28 | +6,045 |
| v100 retry | −41,255 | −24,723 | −7 | +8 | +28 | +102,695 |
| v101 retry | −42,035 | −24,814 | −7 | +7 | +28 | +101,917 |

In saved D1 `vs_drm.ko`, the runtime suspend site at 0x2a8c4 calls
the BE interrupt reset helper. It disables sources and requests a
bank-0 pending clear covering both TE bits. This is separate from
the later per-output arm. The [collector](bringup/stock-composer-te.h)
remembers earlier reset history across enable. Flags 0x85 on both
timeouts mean clipped detail, earlier reset and enable at baseline.
The in-wait reset warning (0x10) is absent. The wake has 0x81.

At the first arm all three enable operands set bits 25 and 26 and
preserve the same low bits. The stock read used to compose the write
is of enable state. The direct START is followed by a clock write
and a clear of rising alone. The helper can also clear without START.
These are call sites, not hardware completion times. The recorded
zero pending samples preceded START by 34,358, 74,798 and 76,492 µs
respectively. None covers the short START-to-clear interval.

**What a clear could hide.** Even assuming an effective write-one
clear, no early rise and one rise cleared before servicing can leave
the same empty wait. A single clear cannot by itself erase subsequent
rises throughout a 100 ms wait. The panel mode alone does not establish
a periodic signal. In v99 the rising sample came 5,989 µs after START,
well after the clear, and the count advanced. In both retries the
compact wait recorded zero reads, not a read returning zero.

**Re-arm.** In v101 the last comparison preceded the disable by
4,000 µs and the flush enable by 122,354 µs. The second START came
4 µs after that enable. The rising clear followed START by 5 µs in
both retries. In v101 the separate trigger-side frame clear followed
that rising clear by 47 µs. The frame record retains bit 0 of that
operand, not all sibling bits. The later combined pending sample
cannot date a TE edge in the first wait. The matching fence remains
independent of panel wake and shadow attribution.

**Panel state is a better comparison to pursue.** Checked the direct
consoles for v94, v95, v96 retry 2, v97, v98, v99 and the v100 and
v101 retries. All eight show the same DSI host handoff flags (both
zero). Only v99 reports an enabled panel at boot and a boot mode
change. The other seven show a CRTC 0 timeout with the same panel
wait stack. The fresh DropBox copies confirm the later mode change
or timeout but omit the early host handoff lines. These are selected
boots with one wake, not a failure rate or a controlled comparison.

The saved `gs-panel.ko` common init makes the panel decision after GPIO
and regulator checks, separately from host probe. The boot mode change
path in bridge enable changes panel state. In `panel-gs-pkcgda.ko`
the wait is conditional and precedes DSC configuration. The v99
mode change, DSI errors and disable before enable also distinguish
that run. Missing messages alone cannot identify rail state. Compare
the existing panel state transitions, first-enable path and runtime
resume ordering offline before considering another B boot. Keep the
[frame latch gate](#offline-v95-latch-evidence) closed.

**Replay.** Run `python3 test-stock-composer-frame.py` from bringup.
Cross prior reset present or absent with a synthetic rising handler
or silent wait while keeping both arm sequences and the later fence
fixed. Earlier reset changes the history flag independently of the
wait result. An injected in-wait reset sets the separate warning.
This tests collector semantics only. No new probes, MMIO reads,
device operations or changes to IRQ routing.

###### Offline v101 panel handoff, first enable and runtime resume

**Where the paths diverge.** Compared the same eight boots as the
[START comparison](#offline-v101-te-arming-and-pending-clears-around-start).
In each direct console and fresh DropBox copy, follow the first FHD
enable and the revision, mode and FFC messages on the same task.
Stop at the initial timeout or the enable following the boot mode
change. A later teardown disable does not count.

* On the v99 wake, the boot mode change preceded revision, mode and
  FFC setup. Disable and FHD enable followed in that order.
* On all seven timeout boots, FHD enable came first, followed by
  revision, mode, FFC setup and the CRTC 0 warning.

For the three boots with TE detail, match that task to the first
on, on_end, panel and enable probes in order. Both copies agree.
The vblank-on call took 12, 11 and 12 µs in v99, v100 retry and
v101 retry respectively. From its return to the panel wait site
took **2,249, 24,686 and 24,777 µs**. From there to TE enable took
16, 19 and 18 µs. These are differences within the mono trace.
The extra 22 ms falls before the wait and cannot consume its timeout.
The interval includes other work and is not a measured reset duration.

**Panel preparation.** In saved D1 `gs-panel.ko`, bridge pre-enable
requests preparation in states 0 and 3. The cgyda binding in
`panel-gs-pkcgda.ko` selects preparation with reset. This path
requests power then runs the pre-enable reset helper. The saved
descriptor and common reset path are consistent with a final 10 ms
sleep if reached, insufficient alone to explain the gap. This helper
is distinct from the reset variant that calls first-enable directly.
There is no captured GPIO level or confirmation that preparation ran.

**First enable.** In `gs-panel.ko`, a boot mode change can move state
1 to 2. Bridge enable checks state again under the lock. In state 2
a successful first-enable helper leads to state 6 and a disable
before panel enable. Failure bypasses that disable. In state 1
success can skip panel enable entirely. State 0 goes straight to
panel enable without the bridge helper.

In `panel-gs-pkcgda.ko`, the FHD enable message precedes another
call to the same helper. An already set initialization flag permits
a fast successful return. That explains how revision setup can
appear only once even with two calls. The v99 order fits the
mode-change path. The other order fits initialization inside panel
enable but cannot distinguish a direct call from a bridge fallback.
The wait has its own condition. DSC and the state-dependent command
group follow the wait, so those later writes cannot explain the
first missing wake. TE2 setup is separate from primary TE.

**Runtime power.** In saved D1 `vs_drm.ko`, component probe can take
a handoff vote based on a power domain's `google,boot-stay-on`
property. Handoff work can defer or release votes. Neither the DSI
host flags nor the panel boot message establish a live BE vote.
The suspend callback resets BE interrupts before isolation. The
normal resume path takes the lock, accesses the BE and removes
isolation before returning, with no direct per-output TE arm.

On the atomic enable path that acquires power, the synchronous BE
request precedes the FE request and both precede vblank-on. Another
branch bypasses the requests. Getting a reference need not run a
resume callback. Later, the vblank enable path can program directly
on a positive active reference or queue work otherwise. The observed
same-task arm fits the direct path. The earlier reset on each retry
was on another task, 16,532 and 17,221 µs before vblank-on. Neither
interval measures resume latency. No callback pair was captured.

**Next discriminator.** Before another trial, check passive sites
for prepare and reset entry/return, both bridge helper outcomes,
the panel helper fast path and the wait condition. Pair BE resume
entry/return with the atomic power-request branch, active-reference
result and deferred worker, retaining pre-on history separately
from in-wait events. Require complete coverage before interpreting
absence. A prepared panel and resumed BE can coexist. This single
wake cannot isolate either cause or establish a latch. Keep
frame-start masked and the existing clear sequence unchanged.
No new MMIO reads or device operations.

###### Offline v102 panel preparation and runtime resume

The [D1 probe list](bringup/stock-composer-frame.sh) adds 68 sites
to the original 23, including 29 new observations since v101.
The mock writer emitted 91 unique frame kprobes. The new sites
sample control flow and at most one existing 32-bit register.
No pointer fetch, new MMIO read, power vote or IRQ change.
Frame-start stays masked in the mainline driver.

**Read the PH rows alongside TE.** The first vblank-on separates
the last 16 earlier observations from the first 32 later ones.
The header gives delimiter presence, total counts on each side and
lost prefixes/suffixes. Indices start at zero before clipping.
Times are mono microseconds. The final field is hex, zero on sites
without an argument. Require a complete index sequence, no losses,
one relevant modeset and unambiguous task and timestamp pairing
before using absence. A missing header, missing on, ties across CPUs,
overlap or unmatched returns leave ordering open. Like TE detail,
PH is direct console only. B re-entry retains the existing compact
frame evidence but cannot recover these extra rows.

* In saved D1 `vs_drm.ko`, follow pm_vote (zero takes the get),
  pm_get and pm_got around the BE request. Pair pm_begin with
  pm_iso after the isolation helper and pm_end at the resume
  epilogue. A reference can succeed without a fresh callback.
  Compare pm_active with pm_queue and pm_worker to distinguish
  immediate access from a queued attempt. A queue site alone
  cannot establish that the worker ran.
* In `gs-panel.ko`, compare ph_pre and ph_bridge states. Check
  ph_prepare through ph_pre_end for the power call and return,
  ph_reset through ph_reset_end and ph_prepared. These mark software
  paths only. A return cannot confirm a rail or GPIO transition.
  Match ph_init, ph_fast if taken and ph_result to the state-1
  ph_keep or state-2 ph_change return. Look for ph_disabled before
  ph_enable on the mode-change path.
* In `panel-gs-pkcgda.ko`, ph_state is the incoming saved state.
  Pair ph_helper and ph_return around the second possible helper
  call. Compare ph_gate (1 or 3 takes the wait branch) with the
  actual TE panel row. Interpret return codes as signed low words.
  Keep panel wake, BE interrupt progress and the matching CRTC
  fence separate. None establishes a shadow latch or visible pixels.

**Offline verification.** The three saved module build IDs matched
the v101 retry console. Checked all 29 offsets against their enclosing
functions. Native and ASan/UBSan replay covered preparation, handoff,
resume during a silent wait, missing profiles, missed hits and a bad
register field. Overflow on both sides of the first on preserved
the expected indices across a second on. The eight frame rows matched
a control at equal event times. Recovery accepted 7,680 bytes and
rejected 7,681 with the extra detail excluded from the relay.

Compared both five-image manifests and all 46 inventory members
against v101. Only the probe script and static arm64 collector changed
inside init_boot. The 131,027,802-byte payload, NV guard, timer
and 120-second return are unchanged. AVB, signed ramdisk readback
and layout passed with saved slot observations. The initrd including
bootconfig allowance ends at 0x891b9365 below the FDT at 0x8a000000.
Registration on the running kernel and the actual sequence remain
untested. No device operation was part of this build.

###### Attended v102 panel handoff and resume with a rising TE wake

Adrien Lacombe approved one v102 trial with a fresh NV rescue.
The host recorded slot B boot start at 2026-12-26 10:14:22 UTC.
The host corrected the private socket path before connecting the
reader on the same rescue boot. All nine partitions verified on
the phone and independently on the Mac. The shared-store and
standalone checksum lists matched. Both vendor boot readbacks
matched. The NV guard covered five parents and nine targets.
The fixture verified 131,027,802 payload bytes.

The direct console matched the trial tag. The new DropBox entry
lacked the tag but matched all eight frame rows, 32 TE rows and
the PH header and 41 observations. PH held nine before vblank-on
and 32 after, with no reported loss. Client creation succeeded.
The strict frame check refused the cut operation list and absent
frame-start join. The following observations are diagnostic only.

**Runtime power.** Relative to vblank-on at 55.380814 s, a BE
interrupt reset on a different task preceded the call by 4,744 µs.
The modeset task requested BE power at −4,373 µs. Resume began
at −2,005 µs, passed the isolation helper at −1,944 µs and reached
the successful epilogue at −1,937 µs. The request returned zero
at −1,881 µs. Its 2,492 µs span includes only 68 µs between those
resume probes. A prior BE reset and a fresh resume are therefore
compatible with a successful panel wait.

**Panel handoff.** The panel reported enabled at boot and a mode
change. DSI errors were also present. Pre-enable saw state 1 and
skipped preparation. No panel power or reset helper was observed
in this path. Bridge enable saw state 2. First initialization
returned zero, followed by disable and enable in saved state 6.
The panel helper found initialization complete, took the fast
path and returned zero. The wait gate was 1. This confirms the
handoff ordering proposed after v101. The interval from vblank-on
return to panel get was 2,280 µs, close to v99's 2,249 µs.
The preparation and reset branch still needs a contrasting capture.

**Wake and fence.** The active reference returned 1 before the
first TE enable. From baseline to last comparison the count changed
in 7,756 µs. Rising IRQ 405 contained the pending sample at
55.390851 s with both TE bits set. Dispatch followed acknowledgement.
One count addition and wake preceded the last comparison. The
rising handler was still at dispatch at that boundary. The later
queued worker belongs to a different request. The compact TE flags
include clipped detail. The matching CRTC fence signaled at
55.392856 s outside the tracked BE handlers, 2,005 µs after the
pending sample. No IRQ 387 frame-start join or overflow result
was established. Keep frame-start masked. Neither the electrical
edge, shadow latch nor visible scanout is proven.

The timed warm return was requested at 120.005821 s with outer
binds verified. Fastboot recorded Volume Down and one B attempt
with retries falling from three to two. The host saw no B re-entry.
Stock A was selected and verified. Android completed boot with
the original D1 fingerprint, VBMeta digest, enforcing verity and
enforcing SELinux.

###### Offline v102 handoff and CRTC fence delivery

**Why there was no preparation.** In the saved D1 `gs-panel.ko`,
bridge pre-enable tests the panel state before bridge enable handles
the boot mode change. Only states 0 and 3 take the prepare call.
The v102 modeset task saw state 1, then the end of pre-enable 3 µs
later. The stock driver had recognized an enabled panel at boot.
This bypasses the prepare-with-reset callback selected by
`panel-gs-pkcgda.ko`. It does not show a failed reset or tell us
what happened to the rails before capture.

The subsequent mode change took the bridge to state 2. First
initialization ran for 1,062 µs between ph_init and ph_result.
The successful change path set state 6 and called disable then
enable directly. There is no second pre-enable in between. The
panel saw state 6 and the helper flag had changed from zero to one.
The second call took ph_fast. This explains the earlier revision
messages and short lead-in without attributing either to BE resume.
A cold start still needs its own evidence.

**Where the fence could have come from.** Compared matching direct
and DropBox frame and TE rows for v99, v100 retry, v101 retry and
v102. The flush probe covers the vblank-get call inside flush,
not entry to the whole function. Both wakes lack that call in the
retained lead-in and have a cut operation list. Both timeouts show
the call and a later frame-start join. v99 lacks the independent
signal probe, so its signaling route is unknown.

In v102 the count comparison at 55.390913 s preceded the matching
signal by 1,943 µs. The ioctl returned 77 µs after the signal.
The compact observation matches the fence identity outside any
tracked BE invocation on the signaling CPU. The frame IRQ line's zero
signal field belongs to the stricter join. Missing that join sets
cut even without filling the operation buffer. The zero cannot be
read as a missing fence, and outside cannot identify a task.

**Leading hypothesis to test.** In the saved D1 `vs_drm.ko`,
`vs_crtc_atomic_check` can set no_vblank on a skip-update path.
These are separate decisions. With an event present, the branch
at 0x3e90 also tests active change. In flush, no_vblank bypasses
the reference request and normal vblank arm. Skip-update bypasses
the display commit callback and can also bypass the flip wait.
On the normal commit path the driver can instead move the event
from atomic state to its private pending slot before triggering.

The commit tail calls `drm_atomic_helper_fake_vblank` at 0x7828
before the flip wait at 0x78a4 and hardware-done bookkeeping at
0x78e0. In the saved D1 kernel `Image` the helper checks no_vblank
and requires an event still present under the event lock. Its send
at helper +0x80 reaches vblank delivery and the timestamped event
wrapper. Both event wrappers reach `drm_send_event_helper`, which
can signal an attached fence. This software path fits the missing
flush get and late signal. Neither the flag nor this send was
observed. Calling the helper alone would prove neither.

Other sends matter. The private event can be consumed by frame-start
or by flip timeout recovery, which can mark the fence timed out
before sending. The disable and power-off sends require an inactive
CRTC, distinct from the panel disable above. A check of pending
interrupts can also run outside the tracked IRQ bracket. No fence
error field or sender call site was retained. A successful wait
does not establish which path delivered the fence.

**Replay and next discriminator.** Run
`python3 test-stock-composer-decision.py` from bringup. A synthetic
rising handler on another CPU spans the count comparison. Moving
the subsequent matching signal from the submitting task to another
task gives identical output, while omitting it yields absent. Both
outside cases fail the strict join.

For a future passive collector, distinguish actual event sends
from helper entry. Record the skip and no_vblank decisions, private
event transfer, normal arm, fake send, frame-start send, recovery
and inactive sends. Bracket delivery through the matched signal on
the same task, accounting for nested IRQs and migration. Withhold
attribution on overlap, missing boundaries or clipping. Keep the
frame-start join independent and mainline frame-start masked.
No new MMIO reads or device operations.

###### Offline v103 fence sends

The [D1 probe list](bringup/stock-composer-frame.sh) adds 88 sites
to the original 23, including 20 new sites since v102. The mock
writer emitted 111 unique frame kprobes. These follow branches
and existing calls in the saved D1 `vs_drm.ko` and kernel `Image`.
Three sites sample a scalar register. No pointer fetches, new MMIO
reads, power changes or interrupt changes. Mainline frame-start
remains masked.

**Read the direct FS rows.** The header gives the candidate send path,
one-based event order of the matching CRTC signal, CPU, TID, tracked
BE invocation (zero outside), total records and clipping flag.
Order zero means no signal selected. Multiple mode blobs or fences
and earlier unresolved modesets suppress selection even if a signal
was already observed. Each of the first 64 observations
gives event order, monotonic microseconds, CPU, TID, BE invocation,
site and hex argument. Signal rows include other vs-drm fences too.
Use the header order to select the full timeline, context and sequence
match from the frame report. Only the original eight frame rows
survive B re-entry. Missing FS detail leaves the sender unknown.

Read flags and test as no_vblank bit 6 normalized to zero or one
at flush and in the fake-vblank helper. Skip gives the skip-update
comparison operand. Arm, move and tail locate normal arming, private
event transfer and the call into the fake helper. Other site values
are zero. These markers provide context only. They cannot identify
the event object or establish delivery.

**Require both calls to enclose the signal.** Fake, disable and off
require timestamped signaling. Frame and timeout require the plain
signal call. Each pair ends at its call's fall-through. Require five
consecutive FS records with both returns, one CPU, task and tracked
invocation, no intervening BE entry and no conflicting open call.
Clipped FS detail withholds attribution. A probe miss invalidates
the capture. Check the original frame and IRQ rows independently.
A frame callback outside the frame-start IRQ cannot establish that
join. A fake send can explain software completion without that IRQ.
Neither proves a physical edge, shadow latch, error-free fence or
visible scanout. Untracked interrupts and activity between sites
remain outside the observation.

**Offline checks.** From bringup, run
`python3 test-stock-composer-decision.py` for the five paths, wrong
fence, missing returns, migration, overlap and profile rejection.
`python3 test-stock-composer-budget.py` fills the direct detail and
checks repeated recovery at 7,680 bytes and refusal at 7,681.
The 46-member archive differs from v102 only in collector and probe
script. The other four images and 131,027,802-byte payload match.
AVB, saved layout, NV guard and 120-second return checks passed.
Live registration and the actual sender remain untested.

###### Attended v103 frame-start send and later software delivery

Adrien Lacombe approved one v103 trial. The rescue reader disconnected
after backup. The reconnected reader matched the guarded partition
inventory before the return request. Rescue retries fell from three
to one. Only the read-only rescue was staged during those attempts.
Both fresh backups passed phone and independent host checks for all
nine partitions and matched again before staging. Both vendor boot
readbacks matched. The v103 B boot started at 2026-12-26 15:26:19 UTC.
The guard covered five parents and nine targets. The fixture verified
131,027,802 payload bytes.

The direct console matched the trial tag. The new DropBox entry
lacked the tag but matched all eight frame rows, 32 TE rows, 42 PH
rows and 46 FS rows. PH lost five trailing events. The CRTC 0 vblank
wait timed out at 55.732849 s. The TE detail clipped and the verdict
was ambiguous. No electrical conclusion follows from that wait.

**Selected fence.** Client creation succeeded. The first modeset
had one blob and one CRTC fence. Flush recorded no_vblank and
skip-update both clear. The private transfer site ran at 55.850460 s.
IRQ 387 entered at 55.854957 s. Pending status included frame-start
at 55.854971 s, followed by acknowledgement and zero overflow.
FS orders 109 through 113 bracketed the matching signal at 55.855062 s
inside the frame-start send and plain fence call on CPU 0 in BE
invocation two. IRQ exit followed at 55.855071 s and the ioctl
returned at 55.855111 s. The strict frame join passed without
operation or FS clipping. This identifies the sender for this boot.
It cannot establish the v102 sender, which update latched or visible
scanout. Keep mainline frame-start masked.

**Classifier limitation.** A later fake send enclosed a plain call
and a distinct signal at 56.112784 s outside tracked BE handlers.
The v103 classifier requires a timestamped call for fake delivery
and would withhold that attribution. Earlier disable delivery also
reached the plain return site after the timestamped return. Check
the shared continuation and replay both shapes before changing
classification. Neither later sequence overlaps the selected signal.

The timed return was requested at 120.006393 s with outer binds
verified. Fastboot reported Volume Down and one v103 attempt with
retries falling from three to two. The monitor saw no B re-entry.
Stock A was selected and restarted. After USB reconnection Android
matched the preflight and saved D1 baseline, including boot completion,
fingerprint, VBMeta digest, enforcing verity and enforcing SELinux.

###### Offline v103 software delivery and panel wait ordering

**The leaf does not identify the sender.** In the saved D1 kernel
`Image`, `drm_send_event_locked` supplies zero to the event helper.
The timestamped wrapper passes through its argument. With a fence
present, `drm_send_event_helper` selects plain signaling on zero and
timestamped signaling otherwise. A fake send uses the vblank event
path, which can pass a zero timestamp. In particular, vblank-on
configuration can reset the saved timestamp to zero when it lacks
a precise sample. The v103 trace does not identify who last set it.

Both leaves reach helper +0x80. The plain call returns there. The
timestamped call returns at +0xc8 and branches there. Thus the
[collector](bringup/stock-composer-frame.c) names a shared continuation
plain_end. Treating every such hit as a plain return creates two
distinct problems.

* Orders 139–144 show disable, stamp, signal, stamp_end, plain_end
  and disable_end. The five-record check misses the actual outer
  return. The prefix scan also treats the continuation as an unmatched
  close, which can suppress attribution of a later valid send.
* Orders 179–183 show fake, plain, signal, plain_end and fake_end.
  The wrapper restriction rejects this valid shape independently
  of the earlier prefix. A later fake pair with no signal further
  illustrates why helper entry alone is insufficient.

Replayed each shape separately with the selected synthetic fence
inside its bracket using FRAME_REPLAY and FRAME_DETAIL under ASan
and UBSan. Both software shapes returned unknown. The five-record
timestamped shape in [the test](bringup/test-stock-composer-decision.py)
passes only with the continuation omitted. Prepending the complete
disable shape with an unrelated fence to a valid IRQ frame changed
the sender from frame to unknown while joined stayed one. The actual
v103 selected signal preceded both sequences. Its frame attribution
stands. No retrospective attribution of v102 is possible.

**Correction to test.** Parse the shared continuation once in both
the prefix and selected bracket. Require plain, signal, continuation
or stamp, signal, stamp_end, continuation between matching outer
sites. Permit either leaf for fake, disable and off. Keep frame and
timeout plain only. Preserve the same task, CPU, BE invocation,
interrupt history, complete profile and fence identity checks.
Reject malformed, interrupted, nested or clipped sequences. Keep
the frame-start join independent.

**The panel wait precedes initialization on the reset path.** In
saved D1 `panel-gs-pkcgda.ko`, the gate uses a live field distinct
from the saved panel state. Values 1 and 3 both take the wait at
`pkcgda_enable` +0x10c. The later decision uses the saved state.
States 0 and 3 take the initialization command-set call at +0x1a0,
after the wait and DSC setup. State 6 skips it. The earlier panel
initialization callback references a different command set.
The normal initialization sequence requests tearing-effect output
and sleep exit. The latter carries a 120 ms delay. In `gs-panel.ko`
the command-set sender applies the delay after dispatch. The delay
can explain time **after** the timeout, never time inside it.

Compared matching direct and new DropBox rows. Times are monotonic
probe differences in microseconds. The last column starts at the
panel reference release call and ends at the flush reference request.

| Run | Vblank-on return to panel get | Baseline to last comparison | Panel put to flush get |
| --- | ---: | ---: | ---: |
| v99 | 2,249 | 6,017 | unseen |
| v100 retry | 24,686 | 102,667 | 121,275 |
| v101 retry | 24,777 | 101,889 | 121,269 |
| v102 | 2,280 | 7,756 | unseen |
| v103 | 25,456 | 101,392 | 121,292 |

In v103 pre-enable took 23,055 µs, including 12,870 µs around power
and 10,155 µs around reset. Saved state 0 and gate 3 preceded the
wait. In v102 pre-enable took 3 µs, with saved state 6 and gate 1.
Both reached panel get 4 µs after the gate. Both had a prior BE
reset, successful runtime resume and an active reference. In v103
no tracked BE handler entered during the wait and there was no
pending sample. The later combined pending value at frame-start
cannot date an earlier TE edge. Detail clipping leaves the TE verdict
ambiguous.

Across v94, v95, v96 retry 2, v97–99, the v100 and v101 retries,
v102 and v103, only v99 and v102 reported a panel enabled at boot in
the direct console. Both woke. The other eight logged the CRTC 0
timeout. Only v102 and v103 have the preparation probes. This is a
selected comparison, not proof of electrical state or a failure rate.

The leading explanation is a wait for a signal the reset panel has
yet to be asked to generate on its normal initialization path.
Test with passive call and return markers around the panel wait,
initialization command set and delay, retaining the existing TE and
fence evidence. Distinguish attempted dispatch from successful panel
receipt. Do not extend the wait or infer a latch from a later fence.
Mainline frame-start remains masked. No new MMIO reads or device work.

###### Offline v104 panel initialization

The D1 diagnostic adds 96 sites to the original 23 frame probes,
including pending and mode. The mock writer emitted 119 unique frame kprobes.
Eight are new since v103. Mainline frame-start remains masked.
The probes follow existing calls and read scalar registers only.
No pointers, command bytes, new MMIO reads or panel writes.

**Fence attribution.** This supersedes the five-record rule in the
v103 instructions. In the saved D1 kernel `Image`, both signaling
paths pass the site named plain_end. Require outer, plain, signal,
plain_end and matching outer return, or outer, stamp, signal,
stamp_end, plain_end and matching outer return. Fake, disable and off
may use either. Frame and timeout must use plain. Apply the same
grammar to earlier brackets, including their CPU, task, invocation
and IRQ history. A balanced outer pair alone cannot identify a send.
The selected signal must still match the CRTC fence. Malformed or
clipped evidence leaves the sender unknown. The independent
frame-start join is unchanged.

**Interpret the gate before the result.** In D1 `panel-gs-pkcgda.ko`,
ph_gate samples the live field before bit 1 is set for comparison.
Only incoming values 1 and 3 take the wait. Both outcomes have been
seen on that branch. A skipped wait is not a wake. The caller does
not branch on the wait return. Use the actual count comparisons.
The earlier ph_state sample supplies the separate saved state used
afterward to decide whether to issue normal initialization.

**Read the direct PH rows.** On D1, `panel-gs-pkcgda.ko` supplies
the panel wait (ph_wait to ph_wait_ret) and normal initialization
(ph_cmd to ph_cmd_end) brackets. The shared sender in `gs-panel.ko`
is also used by other paths. Count all hits for profile checks, but
only retain its write and delay observations inside the initialization
bracket. Keep competing tasks visible. Site values are hexadecimal.

1. Match the gate and wait task to the panel get, last comparison
   and put. Locate the wait return relative to normal initialization.
   A wait return alone does not distinguish timeout from wake.
2. Within one complete normal initialization bracket, look for the
   TE enable request followed by sleep exit. Require two ordered
   ph_write_ms and ph_write_ret pairs on the same task. The first request
   has no delay and the second has a 120 ms delay. ph_write_ms reports
   the configured milliseconds, ph_write_ret the low 32 bits of the
   write result. Check signed errors and short returns separately.
   Confirm the sleep interval with ph_sleep (requested microseconds)
   and ph_awake. Do not assign commands by delay alone.
3. Reject attribution if the bracket is missing, nested, competing,
   clipped or ambiguous. Later PH overflow cannot evict an already
   complete post-on bracket. A handoff can skip the command set. Check
   saved state and the complete window before interpreting absence.
   Compare existing BE, TE and fence observations independently.
   Dispatch and host return cannot prove panel receipt, an electrical
   edge, a shadow latch or visible scanout. PH and FS detail remain
   direct only. A compact relay cannot recover those rows.

**Offline validation.** Replayed the v103 frame, disable and fake
site sequences with synthetic fence matches under ASan and UBSan.
The first still joins. The other two classify without an IRQ join.
The decision tests cover incomplete and competing rows, profile
misses and handoff without dispatch. Recovery passed at 7,680 bytes
and refused 7,681. The 46-member archive differs from v103 only in
the collector and probe script. AVB and saved layout checks passed.
The other four images, 131,027,802-byte payload, NV guard and
120-second return are unchanged. Live registration and dispatch
ordering remain untested.

###### Offline v104 saved replay and stopping rule

The [v104 runbook](BRINGUP-M1.md#v104-runbook) collects the gates.
The synthetic replay tests every one-row loss, explicit clipping,
bad times, repeated headers and malformed returns without a private log.

The [v103 regression](bringup/test-v103-saved.c) consumes the frame
IRQ row, FS header and all 45 FS rows from one private console.
From bringup, with a new private output path and a single saved log:

```sh
cc -Wall -Wextra -Werror -fsanitize=address,undefined test-v103-saved.c -o "$REPLAY"
sed -nE 's/^.*grizzly-composer-exec: ((frame irq|FS) .*)$/\1/p' "$LOG" | "$REPLAY"
```

The direct console and fresh Android DropBox copy independently
passed. Each rejected removal of any one of the 47 lines, clipping,
a changed signal time and malformed returns. The selected frame
bracket contains the IRQ row's signal time. The later disable and
fake brackets both parse, followed by two empty outer pairs.
The compact reports omit global IRQ epochs and later fence identities.
The replay assumes no intervening epoch change and checks structure
only. It cannot redo the raw join or attribute either later signal
to the selected fence. Synthetic replay separately checks interrupt
overlap. Earlier captures have no FS stream to reclassify.

The ten pairs of saved frame and available TE, PH and FS records
still agree. In D1 `panel-gs-pkcgda.ko`, the earlier panel-init command
set contains neither the standard TE enable nor sleep exit request.
On the reset path the normal command set follows the wait and contains
both, in that order. In `gs-panel.ko` the configured delay follows
dispatch. This establishes software order for that path. It cannot
exclude an earlier signal from retained state or other panel setup.

**Stop after at most one separately approved v104 attempt.** The
remaining question is whether a reset actually takes this path with
a stalled count followed by both successful host returns and the
sleep interval. On confirmation, test a mainline reset sequence
that defers the first TE dependency until initialization and wake
are complete. Keep an already running panel on a separate handoff
path. An earlier count advance or failed transfer redirects review
to the wait or transport respectively. A skipped reset, missing
evidence or failed boot is inconclusive. End this series in all
cases. No automatic retry, timeout extension or IRQ unmasking.

###### Attended v104 reset wait and normal initialization

Adrien Lacombe approved one v104 trial. The fresh nine-partition
backup passed phone-side and independent host verification in both
standalone and shared-store forms. Both vendor boot readbacks matched.
The single v104 boot used fork revision `267df5f`. The NV guard covered
five parents and nine targets. The fixture verified all 131,027,802
payload bytes. The tagged direct console and fresh Android DropBox
entry agreed on all 128 frame, TE, PH and FS rows. Only the direct
console retained the trial tag.

**Reset path.** On one modeset task, preparation and reset completed
with saved state 0 and live gate 3. The wait lasted 102,146 µs.
Three comparisons spanned 100,560 µs without a count advance or
tracked BE entry. The wait timed out. Use probe order here because
the kernel warning printed later. The first dispatch followed the
wait return by 105 µs. Within the complete normal initialization
bracket, the two one-byte host writes each returned one. Their delay
arguments and order match TE enable and sleep exit in D1
`panel-gs-pkcgda.ko`. The 120,000 µs sleep request in `gs-panel.ko`
lasted 120,028 µs. The bracket closed before later PH clipping.
TE detail clipped, leaving the electrical verdict ambiguous.

**Driver implication.** Test deferring the first TE dependency on
the reset path until initialization and wake complete. Preserve
the already-enabled handoff path separately. IRQ 387 signaled
the matching output-0 fence at 55.947088 s inside the frame-start
bracket. Neither host success nor fence delivery proves panel receipt,
latch identity or visible scanout. Keep mainline frame-start masked.

The timed return was requested at 120.005017 s. Fastboot recorded
Volume Down and one B attempt, with retries falling from three to
two. No re-entry was observed. Stock A was selected and verified.
Android matched the saved D1 baseline with boot complete and SELinux
enforcing. This ends the dedicated panel-wait series.

###### Offline v105 suspend sweep

The [public wrapper review](bringup/README.md#public-dpu-gatekeeper-and-fabdisp-evidence)
leaves the issue freeze unqualified. One narrower stock question is
testable. Does D1 report idle after observing request and DMA completion
on each layer, or does it rely on the all-zero shortcut? The saved
v102–v104 console logs record software reset requests. The existing
TE reset marker identifies the BE interrupt cleanup call in
`vs_drm.ko`. Neither records the individual FE decisions.

The combined TE, panel, fence and suspend table adds 102 sites to the
frame capture. The mock writer emitted 125 unique frame kprobes including
the two auxiliary probes. Six new sites observe the FE sweep call and
return, the existing layer status and coordinate values after the second
read, isolation call, QoS clear call and its return. The layer probe
uses only scalar register values already produced by the driver.
No new MMIO reads, register writes or frame-start unmasking.

Direct-console SD rows cover up to six serialized suspend sweeps.
Require consecutive indices through the stated total. Each row gives
the task, start and end times, preceding fence-disable return count,
visited layer mask, all-zero pairs, nonzero idle/done matches, first
other sample and the stock boolean result. The disable count is
context only. A successful sweep must visit layers 0–5 and 8–13 in
order. A negative result must end at the first other sample. Mixed
tasks, clipping, gaps or inconsistent outcomes invalidate the summary.
Missing SD detail, including after B re-entry, leaves the question open.
The recovery allowlist is unchanged. No sweep establishes hardware
inhibition, response drain, buffer identity or safe shutdown.

Stop after one separately approved attempt. Preserve the NV guard,
120-second return, stock services and panel handoff. Follow the
[v104 safety sequence](BRINGUP-M1.md#v104-runbook) with the v105
bundle and fresh tag. Restore and verify A before interpreting the log.
Do not start a dedicated retry series to obtain an idle indication.

**Offline verification.** Checked the six new sites and the existing
interrupt cleanup marker against the 4 KiB module inside the packaged
vendor kernel ramdisk. Native and sanitized synthetic replays exercised
the all-zero and nonzero branches, early exit, lost or duplicated rows,
mixed tasks, malformed fields, missed probes and the six-sweep cap.
The signed init_boot readback matched. Only the collector and probe
script changed among 46 archive entries. The other four images and
131,027,802-byte Composer payload are unchanged. The initrd allowance
ends at 0x891b9c56 below the FDT at 0x8a000000. Registration and actual
layer values remain untested on the device.

###### Attended v105 suspend layer decisions

One approved attempt on fork revision `3f8c817` answered the
[stock suspend question](#offline-v105-suspend-sweep). In all five
sweeps, `vs_drm.ko` accepted all twelve layers via the all-zero
status and coordinate shortcut. No layer showed a positive nonzero
completion match. No sweep stopped early.

The first sweep preceded any recorded fence-disable return. The
only such return occurred at 55.995567 s. Sweep two began 250 µs
later at 55.995817 s and ended at 55.997220 s. The remaining three
also followed that return. Each sweep stayed on one task, with no
overlap. The ordering does not identify which buffer was fetched
or establish that the disable caused the zero samples.

The direct console matched the private trial tag. All 133 diagnostic
rows matched the new Android DropBox entry, including the eight
joined frame rows and five consecutive suspend rows. The CRTC fence
signal fell inside IRQ 387. The TE verdict remained ambiguous.
Neither the fence nor the zero pairs prove that new reads were
blocked, outstanding responses drained or power could be released.
Keep mappings and power pinned, the driver unbound and frame-start
masked. This closes the dedicated stock suspend check.

Both fresh nine-partition backups passed phone and independent host
checks. Both vendor boot readbacks matched. The NV guard covered five
parents and nine targets. The fixture verified all 131,027,802 payload
bytes. It requested warm return at 120.005372 s. Fastboot recorded
Volume Down and B retries fell from three to two. The observer saw
one attempt. Stock A was selected and verified. Android completed
boot with SELinux enforcing and matched the preflight D1 baseline.

###### Offline v106 reset and DSI shutdown

The [cold reset review](bringup/README.md#cold-reset-and-physical-link-stop)
found two reset sequences around the saved display test. Identify their
callers and check what stock software saw before requesting PHY power-off.
Use the unchanged stock Composer workload. No pattern, forced reset,
new register access, frame-start unmasking or driver binding.

The combined table adds 115 sites to the frame capture. The mock writer
emitted 138 unique frame kprobes including the two auxiliary sites.
Thirteen new sites use only control flow and five 32-bit scalar results
from the saved D1 modules. Require all registrations and the existing
loss, profile, tag and frame checks. The eight frame rows and the
recovery allowlist stay unchanged. Read DX only from a complete direct
console. Require one consecutive set of at most 32 rows, with matching
totals and strictly ordered times for each inference. A clipped set,
DX unavailable, missing rows or a second boot without direct evidence
leaves this question open. Every value is hexadecimal. A zero placeholder
on a control-flow marker has no status meaning.

* In `vs_drm.ko`, pair close (DRM postclose), ioctl (explicit reset)
  or pm (runtime suspend full reset) with begin and end on the same
  task. Begin is at the FE0 call, end follows backend cleanup. Do not
  infer individual reset success or exclude partial resets.
* In `mipi-dsi2h.ko`, require poll, optional limit (deadline branch),
  read (last read return), status (saved core value), off and return
  (PHY framework result). A failed read invalidates status even if
  zero. Preserve the deadline marker even if the last read yields zero.
* Inside off to return, look for first and second in `mipi-cdphy.ko`.
  These are the two field-update return codes. A framework return
  alone does not establish that the callback ran. Reject ambiguous
  nesting, mixed tasks within a sequence or concurrent indistinguishable
  instances. No row identifies a physical port or proves lane stop.

Use the [v104 runbook](BRINGUP-M1.md#v104-runbook) with the private
v106 bundle and tag only after separate approval. Require the 20 GB
minimum, a fresh nine-partition backup with both copies verified,
the NV guard and the 120-second return. One attempt, then stock A.

**Offline verification.** Checked the new sites against all three
modules in the unchanged vendor kernel ramdisk. The signed init_boot
readback, AVB and five-image checks passed. Only the probe script and
collector changed among 46 archive entries. The original 131,027,802
payload bytes, NV guard and 120-second return are unchanged. The initrd
allowance ends at 0x891b9ec7 below 0x8a000000 using the saved layout.
Native and sanitized synthetic replays checked the deadline path,
read errors, failed field updates, missing or overlapping rows, mixed
tasks and overflow. Actual registration and observed results require
the [attended check](BRINGUP-M1.md#v106-passive-reset-and-dsi-check).

###### Attended v106 reset and DSI shutdown

One approved attempt at fork revision `a05263e` answered the
[reset caller question](#offline-v106-reset-and-dsi-shutdown).
All 13 DX rows formed complete, ordered sequences. In `vs_drm.ko`
both observed full resets followed DRM postclose. The first ran
before the recorded modeset and the second after PHY power-off.
Neither came through the explicit reset ioctl or the full reset
branch of runtime suspend. This does not exclude partial resets.

The `mipi-dsi2h.ko` poll started at 56.434782 s. The last read
succeeded, core status was zero and the deadline branch did not
run. The power-off call at 56.434793 s enclosed both observed
`mipi-cdphy.ko` field updates. Both updates and the PHY framework
returned zero. The framework returned at 56.434827 s, 45 µs after
poll entry. On the same task the next postclose reset call followed
23.391 ms later and the FE0 call followed 29.113 ms after framework
return. The late reset cannot justify the earlier power release.

All five suspend sweeps accepted zero pairs on twelve layers. The
fourth started 170 µs after the PHY return. The matching CRTC fence
signal fell inside IRQ 387 on the frame path. The panel wait timed
out and TE attribution remained ambiguous. These software observations
do not establish lane stop, reader isolation, fetch retirement or
visible scanout. Keep frame-start masked and the driver unbound.

The direct console matched the private trial tag. The fresh Android
DropBox entry contained its exact final 65,536 bytes including all
152 diagnostic rows, but omitted the early tag. Both nine-partition
backups and both vendor boot readbacks verified. The guard covered
five parents and nine targets. The payload verified all 131,027,802
bytes. Warm return was requested at 120.005403 s. Fastboot recorded
Volume Down and one B attempt, with retries falling from three to
two. Android on stock A matched the enforcing D1 baseline. This
closes the attended check.

###### Offline v107 lane observations

The [PHY review](bringup/README.md#physical-stop-evidence-after-v106)
found a stop-state test during frequency change and two existing DSI2H
status reads during ultra-low-power state (ULPS) transitions. Determine
which path runs on stock suspend and which samples, if any, precede
the v106 power-off sequence. No test-generated requests, new MMIO
reads, altered power settings or frame-start unmasking.

The combined table adds 125 sites to the frame capture. The mock writer
emitted 148 unique frame kprobes including the two auxiliary sites.
Ten new markers observe the D1 host and PHY. The existing regmap
tracepoint is restricted to the DSI0 host and the PHY status offset.
Only the two five-bit lane fields reach LP output. Compare the direct
LP and DX sequences with the [v106 evidence](#attended-v106-reset-and-dsi-shutdown).
A skipped read, failed return, unmatched bracket or lost sample supplies
no lane evidence. An earlier sample cannot qualify physical shutdown.

Use the [v107 checklist](BRINGUP-M1.md#v107-passive-lane-check) for one
separately approved attempt, with a fresh verified nine-partition backup,
unchanged NV guard and 120-second return. Stop after recovery even if
the host went straight to disable without sampling the lanes.

**Offline verification.** Checked the ten new sites against the saved
`mipi-dsi2h.ko` and `mipi-cdphy.ko` in the matching vendor kernel
ramdisk. The signed inventory changed only the collector and probe
script among 46 entries. The rebuilt collector matched the packaged
binary. AVB, the saved layout and the 131,027,802-byte payload passed.
The initrd allowance ends at 0x891ba1e8 below the FDT at 0x8a000000.

The tagged v106 DX rows alone correctly yielded no lane verdict.
Pairing those rows with synthetic LP records exercised direct disable
and all 1,024 combinations of stop and active-low ULPS bits. Identical
software return codes were compatible with every synthetic combination.
Native and sanitized tests covered missing samples, failed reads,
transition ordering, mixed tasks, loss and overflow. Actual sampling
and branch selection remain unknown until an attended run.

###### Attended v107 lane observations

One approved attempt at fork revision `bc10723` answered the
[route question](#offline-v107-lane-observations). All 11 LP rows
and 13 DX rows agreed on a direct disable from high speed. The
two successful lane reads in `mipi-dsi2h.ko` belonged to earlier
ULPS transitions, outside the final suspend interval.

At 55.924805 s the entry sample had no stop bits and all five
active-low ULPS indications asserted. At 56.070056 s the exit
sample had all five stop bits and no ULPS indications asserted.
That sample preceded the override change and settling delay.
It was already 349.928 ms old at suspend entry and 350.752 ms old
at the PHY power-off call. No frequency-change marker appeared.

Suspend began at 56.419984 s. The host poll began at 56.419992 s
and the read succeeded with idle core status. The deadline branch
did not run. Power-off at 56.420808 s enclosed both successful
`mipi-cdphy.ko` updates. The framework returned zero at 56.420879 s.
As in v106, the next full reset followed DRM postclose in `vs_drm.ko`.
There was no lane sample during disable or after power-off. Neither
the earlier stop bits nor software success establish physical shutdown.
Keep frame-start masked, resources pinned and the driver unbound.

All five suspend sweeps accepted zero pairs across twelve layers.
The matching CRTC fence signal fell inside IRQ 387 on the frame
path. The panel wait timed out and TE attribution remained ambiguous.
Fetch retirement and visible scanout remain unproven.

The direct console matched the trial tag. The new Android DropBox
entry omitted the early tag but matched the final 65,536 bytes
including all 157 diagnostic rows. A fresh nine-partition backup
verified in both standalone and shared-store form. Both vendor boot
readbacks verified. The guard covered five parents
and nine targets. All 131,027,802 payload bytes verified. Warm return
was requested at 120.005067 s. Fastboot recorded Volume Down and
one B attempt with retries falling from three to two. Stock A matched
the enforcing D1 baseline. This closes the attended check.

###### Offline v108 platform vote ordering

The [platform audit](bringup/README.md#platform-isolation-after-v107)
found no independent physical stop witness. One narrower question
remains for stock D1. Does the AP send a DSI0 OFF vote before PHY
return, between return and the next reset, or elsewhere in the
captured interval? Compare the wrapper, BE and sibling votes alongside
it. A request can straddle a boundary. Record both endpoints.

The v108 fixture adds two filtered stock tracepoints to the existing
ring. It adds no register access, probes, power requests or interrupt
changes. Direct PV rows are bounded separately from LP and DX. The
compact relay remains unchanged. The saved v107 capture correctly
failed the missing PV check. Synthetic votes alongside those lane and
reset events reproduced the expected signed time differences.

Native and sanitized replay exercised mixed domains, missing replies,
duplicates, ties, error returns, malformed input, empty capture and
overflow. Only the collector and probe script changed among 46 archive
entries. The collector rebuilt identically. AVB, the saved layout and
the unchanged 131,027,802-byte payload verified. The initrd allowance
ends at 0x891ba57b below the FDT at 0x8a000000. No device run yet.
See the [v108 checklist](BRINGUP-M1.md#v108-passive-platform-votes).

###### Attended v108 rescue stopped at snapshot validation

One approved attempt at fork revision `e09a176` stopped before a
fresh backup. Only the rescue ran. Its vendor boot readback verified.
The NV guard protected five parents and nine targets. USB configured
at high speed. At 6.026376 s the reader reported snapshot validation
failure before the host probe. USB teardown followed. On the Mac the
initial socket path needed canonicalization before discovery. The
first serial connection then failed during drain and discovery timed
out after reconnect. The direct console and fresh Android DropBox
entry matched over the final 65,536 bytes.

UFS logical unit 0 appeared as `sdc` instead of the `sda` seen on
v107. The guarded labels and sector counts matched. In isolated
offline replay of `stock-nv-reader.c` with synthetic paths and
device numbers, all eight logical unit 0 rows failed the parent
allowlist. Changing only their disk designation to `sda` made
all eight pass. The separate `devinfo` row on `sdd1` passed as
captured. The [v52 fix](#aborted-v52-attempt-rescue-devinfo-scan-order) covered only devinfo.
A future fix should validate the UFS controller, logical unit and
partition identity independently of SCSI enumeration. Do not relax
the read-only, mount, uniqueness, size or path checks.

The no-host timer requested restart at 180.881732 s. Fastboot
reported Volume Down and one B attempt with retries falling from
three to two. Stock A returned to its enforcing D1 baseline. No
backup was created or rotated. The v108 images were never staged,
so platform vote ordering remains unknown.

###### Offline v108 rescue reader correction

The [aborted rescue](#attended-v108-rescue-stopped-at-snapshot-validation)
and v107 logs agree on every target's logical unit, partition number
and size. The main disk changed from `sda` to `sdc`. The updated
[reader](bringup/NV-STORE.md#d1-rescue-identity-after-disk-renumbering)
checks the controller, common SCSI host, five distinct logical units
and the exact D1 target assignments. The guard script is unchanged.

Offline replay accepted all 120 disk assignments. In an isolated
arm64 Linux test with synthetic sysfs, mount records and a pseudo-TTY,
the old binary accepted the v107 layout and refused the v108 layout.
The rebuilt binary completed PROBE and DONE for both and for the
earlier devinfo renumbering. A misplaced logical unit failed before
probe. A late mount or writable target failed the next probe. No real
partition data was transferred.

Two static builds matched. Only the reader payload changed among 15
archive entries. The stock ramdisk prefix, four other images and
sealed host tools matched the prior rescue. AVB and the saved slot
and board layout checks passed. The initrd allowance ends at
0x88fc4184 below the FDT at 0x8a000000. The 180-second rescue
no-host return and the separate v108 120-second return are unchanged.
Hardware acceptance and a fresh verified pair of backups remain open.

###### Attended v108 platform vote overflow

One approved retry at fork revision `d649c37` completed the
[LUN-aware rescue](#offline-v108-rescue-reader-correction). Eight
targets used sda and devinfo used sdd1. Live acceptance of the sdc
layout remains untested. The host recovered from one serial stall.
All nine fresh phone digests matched both the shared-store and
standalone backups. Both vendor boot readbacks passed. The NV guard
covered five parents and nine targets. The fixture verified all
131,027,802 payload bytes.

The [vote comparison](bringup/README.md#passive-platform-vote-comparison)
was inconclusive. The collector emitted `PV unavailable` only after
more than 64 matching send and reply events across the selected domains.
The decoder refused the capture. Neither the exact count nor the DSI0
OFF ordering can be recovered. The CRTC fence also lacked the required
frame join. The software path recorded fake, stamp and signal on the
same task at 55.400254, 55.400259 and 55.400266 s. The operation list
was clipped. Keep frame-start masked and the mainline driver unbound.

The 11 LP and 13 DX rows independently showed a direct disable.
Polling began at 55.993705 s, the PHY power-off call at 55.993716 s
returned zero at 55.993744 s and reset began at 56.022539 s, 28.795 ms
later. All five suspend sweeps accepted zero pairs across twelve layers.
Physical shutdown, fetch retirement and visible scanout remain unproven.

The direct console matched the trial tag. The new Android DropBox
entry omitted the early tag but matched the final 65,536 bytes including
all 164 diagnostic rows. Warm return was requested at 120.005052 s.
Fastboot recorded Volume Down and one B attempt, with retries falling
from three to two. Stock A matched the enforcing D1 baseline. Keep the
previous standalone backup. This closes the attended check.

###### Offline v109 bounded platform votes

The [v108 overflow](#attended-v108-platform-vote-overflow) lost all
detail, including which domain filled the buffer. Its logs cannot
recover that ordering. The [v109 collector](bringup/README.md#passive-platform-vote-comparison)
keeps the existing trace filters and 64-row ceiling. Under pressure
it preserves DSI0 detail and counts traffic for each domain. More than
64 DSI0 events still precludes a verdict. The compact relay is unchanged.

A 448-event synthetic replay retained all 64 DSI0 rows. A separate
request at row 64 kept its reply at row 65. A 66-row DSI0 stream
failed closed. Native and sanitized replay covered malformed events,
overlap, loss and later ON activity. Five synthetic OFF pairs against
the saved v108 LP/DX timestamps distinguished intervals before, across
and after PHY return and the next reset. The original vote capture
remained unavailable.

Two arm64 builds matched. Only the tagged collector changed among 46
archive entries. AVB, signed ramdisk readback, four unchanged images,
the pinned payload and saved layout passed. The initrd allowance ends
at 0x891ba692 below the FDT at 0x8a000000. No new register access,
power or interrupt changes. The [attended check](BRINGUP-M1.md#v109-bounded-platform-votes)
remains open. A firmware reply alone cannot prove physical isolation.

###### Attended v109 DSI0 vote ordering

One approved attempt at fork revision `99a1cdb` exercised the
[bounded collector](#offline-v109-bounded-platform-votes). Of 84
events, all 12 DSI0 events survived. The six request and reply pairs
alternated ON and OFF. All replies returned zero. The remaining
counts were wrapper 12, BE 12, FE0 and FE1 16 each, DSI1 16 and DP0
zero. Sibling timing is unavailable.

The direct disable polled at 56.444969 s. PHY power-off began at
56.444981 s and returned zero at 56.445036 s. The next reset began
at 56.472625 s and ended at 56.475765 s. The table gives signed
microseconds relative to PHY return and reset begin, respectively.

| Vote | Send vs PHY | Reply vs PHY | Send vs reset | Reply vs reset |
| --- | ---: | ---: | ---: | ---: |
| ON | -907151 | -906864 | -934740 | -934453 |
| OFF | -873385 | -873225 | -900974 | -900814 |
| ON | -867589 | -867134 | -895178 | -894723 |
| OFF | +1185 | +1447 | -26404 | -26142 |
| ON | +26270 | +26558 | -1319 | -1031 |
| OFF | +65373 | +65510 | +37784 | +37921 |

The first OFF after PHY return was acknowledged 1.447 ms later.
An ON reply followed 25.111 ms after that OFF reply, 1.031 ms
before reset began. The ON sender shared the poll and reset task.
The last OFF request came 34.644 ms after reset ended. This orders
AP votes within one capture. It does not identify a firmware
transaction owner or establish physical isolation. Do not use the
first OFF reply to release resources across reset.

The matching CRTC fence signaled inside IRQ 387 at 55.835136 s on
the frame path. All five suspend sweeps accepted zero pairs across
twelve layers. Neither proves fetch retirement or visible output.
Keep resources pinned, frame-start masked and the driver unbound.

The direct console matched the trial tag. The new Android DropBox
entry omitted the early tag but matched the last 65,536 bytes and
all 170 diagnostic rows. The fresh standalone and shared-store
backups verified all nine targets after one serial recovery. Both
vendor boot readbacks and all 131,027,802 payload bytes verified.
The NV guard covered five parents and nine targets. Warm return
was requested at 120.005101 s. Fastboot recorded Volume Down and
one B attempt, with retries falling from three to two. Stock A
matched its enforcing D1 baseline. This closes the attended check.

###### Offline v110 reset power requests

The [v109 result](#attended-v109-dsi0-vote-ordering) places DSI0 ON
inside both postclose reset calls. On the first task the ON reply
preceded parent DC resume entry by 850 µs. Resume returned 113 µs
before the first FE0 reset marker. On the later task, after PHY
shutdown, the send came 2,717 µs after postclose reached software
reset. Its reply preceded the FE0 marker by 1,031 µs. The panel log
omitted 15 later events. A missing late resume row proves nothing.

In the saved D1 `vs_drm.ko`, postclose calls DRM atomic shutdown
then software reset. The latter gets BE power synchronously, gets FE
power, runs the hardware reset sequence, reinitializes state and puts
FE then BE. The error paths can log a failed get and still reach reset.
The BE helper resumes its component device. Its parent DC links DSI0,
DSI1 and both FEs as runtime PM suppliers. The earlier stock parent
resume also voted for all four with the DSI host and PHY disabled.
See the [supplier observations](TRIALS-M1-HARDWARE.md#offline-mainline-mapping-of-the-stock-display-power-paths).

A parent resume during the BE get could therefore account for DSI0 ON
before the parent driver callback. Neither timing nor a shared sender
alone proves the dependency edge or an electrical reset requirement.
Keep power and mappings pinned, the driver unbound and frame-start masked.

The frame fixture now adds 131 sites alongside the existing 21 frame
sites and two fixed sites. Mock registration emitted 154 unique frame kprobes.
Six new passive sites bracket the BE and FE requests and the synchronous
runtime resume inside the BE helper. Existing parent callback markers
are mirrored separately on the same task. No extra register access,
power requests or interrupt changes. Use the [v110 checks](BRINGUP-M1.md#v110-reset-power-requests).

Native and sanitized replay distinguished all nine ON intervals,
including the callback boundaries. The decoder rejected lost rows,
crossing and tied votes, mixed senders, overlapping gets, failed
returns and excess records. The saved v109 trace failed without RP.
Synthetic RP timings with the same saved votes and LP/DX rows placed
ON in either synchronous BE resume or FE acquisition. The real
interval needs hardware evidence.

Two arm64 builds matched. Only the tagged collector and probe script
changed among 46 archive entries. The signed ramdisk, AVB, saved
slot checks and unchanged payload verified. The initrd allowance
ends at 0x891ba801 below the FDT at 0x8a000000. The recovery relay
accepted 7,680 bytes and refused 7,681. The NV guard and 120-second
return remain unchanged. No device run yet.

###### Attended v110 reset power requests

On 2026-12-28 one approved slot B attempt at fork revision `e550077`
ran the [bounded collector](#offline-v110-reset-power-requests) on
`6.12.81-android16-6-gf5369e7496cb-ab16467452-4k`. Both postclose
resets placed the DSI0 ON send and reply inside synchronous BE runtime
resume, before the parent DC callback. The replies led parent entry
by 879 and 869 µs respectively. All six power get and resume results
were zero. The decoder accepted 16 RP rows and all six DSI0 pairs
from 84 platform events.

After direct PHY shutdown, the OFF reply followed PHY return by
1,591 µs. The next postclose had this ordering in microseconds
relative to reset start. The ON sender and reset caller matched.

| Event | Begin | End |
| --- | ---: | ---: |
| BE acquisition | −4,834 | −27 |
| Synchronous resume inside BE | −4,829 | −33 |
| DSI0 ON request and reply | −2,152 | −1,862 |
| Parent DC resume callback | −993 | −125 |
| FE acquisition | −24 | −3 |

The last OFF request followed reset completion by 32,228 µs.
This supports supplier activation during BE resume. The FE request
came later. A vote cannot establish firmware ownership, electrical
necessity or isolation. Account for the parent supplier path before
enabling either driver. Keep resources pinned and frame-start masked.

The CRTC fence signaled inside IRQ 387. The tagged direct console and
new Android DropBox entry matched across the last 65,536 bytes and all
61 frame, RP, PV, LP and DX rows. The Android copy omitted the early
tag. Both fresh backups passed all nine checks. The NV guard covered
five parents and nine targets. Both vendor boot readbacks and the
131,027,802-byte payload verified. Warm return was requested at
120.005766 s. Fastboot recorded Volume Down and one B attempt, with
retries falling from three to two. Stock A matched its enforcing D1
baseline. This closes the attended check.

###### Offline v111 DSI0 ON call paths

The middle of the three [v110](#attended-v110-reset-power-requests)
DSI0 ON sends falls inside the backend power acquisition during
atomic enable in D1 `vs_drm.ko`. The saved panel and vote rows show
the same task crossing CPUs. The get on CPU 6 at 55.397906 s preceded
the send on CPU 4 by 1,637 µs. The reply at 55.399830 s preceded
parent resume by 1,623 µs. The get returned at 55.401567 s.
The pre-enable rows are complete. Fifteen later panel rows were
clipped. This brackets the request but leaves its call path open.

v111 captures bounded stack summaries at the existing DSI0 sends.
Compare both reset windows with the intervening enable window using
the [direct comparison](bringup/README.md#dsi0-on-call-paths).
The recovery relay retains the existing frame evidence only.
Unmodified v110 data lacked stacks and failed the new check as
expected. With synthetic stack rows added to the saved events,
both the unknown and named examples rejected every single-row
omission in the 98-row replay. No caller was measured in this test.

The signed offline build changed only the collector and probe script
among 46 archive entries. The kernel, NV guard, 120-second return
and 131,027,802-byte payload stayed unchanged. AVB and layout checks
passed using saved inputs. No new register reads. Keep frame-start
masked and resources pinned. Neither timing nor a stack establishes
firmware ownership or safe power release. The [v111 runbook](BRINGUP-M1.md#v111-dsi0-on-call-paths)
requires separate approval. No device trial yet.

###### Attended v111 DSI0 ON call paths

On 2026-12-28 one approved B attempt with the
[v111 collector](BRINGUP-M1.md#v111-dsi0-on-call-paths)
at `9258219` captured all three DSI0 ON requests. In D1 `vs_drm.ko`,
the first and last stacks included postclose and software reset.
The middle stack included atomic commit and CRTC enable. All three
included backend power acquisition, synchronous runtime resume,
three nested resume frames and generic power domain activation.
The same task sent all three, on CPUs 2, 3 and 0 respectively.

| ON request | Send to reply (µs) | Reply before parent resume entry (µs) |
| --- | ---: | ---: |
| First postclose | 411 | 1,221 |
| Atomic enable | 306 | 1,221 |
| Postclose after PHY shutdown | 283 | 882 |

All six alternating ON and OFF pairs succeeded. The middle send
followed the enable power get by 1,829 µs. Its prehistory was intact.
The panel log clipped 15 later rows. Both outer pairs fell inside
the synchronous backend resume intervals before reset.

A reset-only guard misses atomic enable. Gate both paths before
backend acquisition. The parent callback is already too late.
No distinct supplier-get frame was recognized. Filtered stacks
cannot establish the exact dependency edge, firmware ownership or
physical isolation. Keep resources pinned and frame-start masked.

The direct tag verified. The new Android DropBox entry omitted the
early tag but matched the final 64 KiB, all 98 diagnostic rows and
all eight frame rows. The CRTC fence signaled inside IRQ 387.
Both fresh backups passed all nine checks after one recovered transport
framing error. Both vendor boot readbacks and the 131,027,802-byte
payload verified. The NV guard covered five parents and nine targets.
Warm return was requested at 120.005932 s. USB showed one fixture.
Fastboot recorded Volume Down and one B attempt, with retries falling
from three to two. Stock A matched its enforcing D1 baseline.
This closes the attended check.

###### Offline shared backend acquisition after v111

Replayed the tagged [v110](#attended-v110-reset-power-requests) and
[v111](#attended-v111-dsi0-on-call-paths) records separately. In each
capture the first reset, enable and final reset replies preceded the
parent callback. The smallest measured lead was 869 µs. On both resets
only 5 µs in v110 and 6 µs in v111 separated backend get entry from
synchronous resume. These intervals are observations, never a deadline
for an observer to intervene. Only v111 supplied call stacks.

**Acquire ownership before the backend get.** In D1 `vs_drm.ko` both
postclose software reset and atomic enable reach backend acquisition.
Guarding reset alone misses enable. Waiting for the parent callback,
frontend get or PHY shutdown is too late. Reject an unowned operation
before it can request runtime PM. Propagate a failed get without
running reset or enable. Use the same admission decision for recovery
work, with a generation and an in-flight reference held across sleeping
PM calls. Do not hold a lock needed by resume callbacks while waiting.

**Close admission before draining.** The first OFF reply preceded the
next enable get by only 1,117 µs on v110 and 37,348 µs on v111.
After PHY shutdown the OFF reply still preceded another postclose get
by about 22 ms on both boots. Final OFF requests followed reset
completion by over 32 ms. An OFF reply, reset return or quiet timer
cannot authorize release. Fence out new consumers and rebind, drain
admitted calls and pending PM work, then require independent evidence
of fetch retirement, backend idle and safe power release. If shared
users or a failed transition leave ownership uncertain, keep resources
pinned and refuse further activation.

**Distinguish recursion from identity.** Linux
`drivers/base/power/runtime.c` can resume a parent and acquire linked
suppliers before the callback. In the saved D1 kernel `Image` two
recursive call sites in `rpm_resume` correspond to parent and supplier
processing. Supplier traversal can be inlined. The three nested names
in each v111 summary therefore fit a parent followed by a supplier,
but other chains give the same names. Only nine frames were recognized
in each stack of 21, 23 and 21. The collector discarded symbol offsets
and unrecognized frames. No retrospective edge assignment is possible.

A future passive comparison could classify return sites on the exact
kernel build. First validate tracefs stack formatting and return-PC
semantics against `kernel/trace/trace_output.c`. Require adjacent raw
frames, exact core symbols, spans and validated continuations. Emit
bounded classes only. Treat missing offsets, module aliases, gaps,
truncation or unfamiliar sites as unknown. Even an identified supplier
hop needs independent endpoint evidence before naming a device link.

**Mainline constraint.** The proposed Grizzly refusal in #403 protects
the driver body. In the reviewed Linux tree `drivers/base/dd.c` can
resume suppliers and a parent before probe. `drivers/base/platform.c`
can apply clock defaults and attach a power domain first. The reviewed
multi-domain path in `malibu-dc9x00.c` also uses explicit domain gets
without automatic links for that list. Do not transplant the stock
link graph. Keep the affected devices disabled until ownership covers
pre-probe activation as well as explicit gets. Keep frame-start masked.
No new hardware access or device trial.

###### Offline v112 runtime resume paths

The [v111 investigation](#offline-shared-backend-acquisition-after-v111)
left three nested resume names on each DSI0 ON stack. The saved D1
kernel `Image` and matching symbol map identify two recursive sites
and one indirect callback site in the reviewed resume function.
The parent and supplier paths have distinct saved continuations.
See Linux `drivers/base/power/runtime.c` for the mechanism and
`kernel/trace/trace_output.c` for stack rendering. Only a live trace
can confirm how this build presents those continuations.

The [v112 collector](bringup/README.md#v112-runtime-resume-paths)
requests offsets in its private instance and leaves addresses off.
It checks raw adjacency, function span and exact return locations
before emitting bounded classes. The old v111 rows lack this field.
They cannot be upgraded by interpreting the old names.

ARM64 detail replay exercised all four parent and supplier combinations
and an unknown site, with three ON sends per case. Additional native
tests covered interrupted stacks, wrong spans, module labels, missing
records and vote compaction. The relay accepted 7,680 bytes and refused
7,681. The 154 probe registrations were checked with mock tracefs.

The offline comparison pins the D1 boot image. Only the collector and
probe script changed among 46 archive entries. The signed init ramdisk
round trip, AVB and layout passed with saved inputs. Both static ARM64
collector builds matched byte for byte. The 131,027,802-byte payload,
NV guard and 120-second return are unchanged. No new register reads.
Keep frame-start masked. No device evidence yet. Follow the
[attended runbook](BRINGUP-M1.md#v112-runtime-resume-paths) only
after separate approval.

###### Attended v112 runtime resume paths

On 2026-12-28 one approved slot B attempt at fork revision `d50e32e`
ran the [v112 collector](bringup/README.md#v112-runtime-resume-paths).
All three DSI0 ON stacks had the same three adjacent return classes.
In unwind order these were callback, supplier, parent (`CSP`).
In request order the backend get entered runtime resume, took the
parent path, then the supplier path before the innermost callback.
This resolves the recursion order left open by [v111](#attended-v111-dsi0-on-call-paths).

| Request | Send to reply (µs) | Reply before parent callback (µs) |
| --- | ---: | ---: |
| First postclose | 281 | 1,690 |
| Atomic enable | 574 | 1,178 |
| Postclose after PHY shutdown | 273 | 1,119 |

Both reset pairs fell inside synchronous backend resume. D1
`vs_drm.ko` contributed the backend power helper on all three
stacks, with reset on the outer two and CRTC enable in the middle.
The first reset and enable shared a sender. The last reset used
a different task. The middle send followed the enable get by
2,720 µs. Its prehistory was intact. Twelve later panel rows were
clipped. All six alternating ON and OFF pairs succeeded.

Gate both paths before backend acquisition. Parent callback entry
was already too late on every request. Return classes do not identify
the device objects behind the link or establish firmware ownership,
physical isolation or safe release. Keep resources pinned and
mainline frame-start masked.

The direct tag verified. The new Android DropBox entry omitted the
early tag but matched the final 64 KiB, all 98 diagnostic rows and
all eight frame rows. The CRTC fence signaled inside IRQ 387.
Four rescue framing errors recovered. Both fresh backups passed
all nine phone and host checks. Both vendor boot readbacks and the
131,027,802-byte payload verified. The NV guard covered five parents
and nine targets. Warm return was requested at 120.005530 s.
USB showed one fixture. Fastboot recorded Volume Down and one B
attempt, with retries falling from three to two. Stock A matched
its enforcing D1 baseline. This closes the attended check.

###### Offline device identity after v112

**Candidate chain.** The [v112 console](#attended-v112-runtime-resume-paths)
records the display controller binding at 35.284856 s and backend binding
at 35.292273 s. The expected runtime resume chain is the backend
`f600000.dc9x00:dpu_be@80000`, its parent `f600000.dc9x00` and the
parent's virtual supplier `genpd:0:f600000.dc9x00`. None of the 28
retained trial consoles searched contained that last name. The binding
messages establish names, not which objects participated in each get.

In the saved merged D1 tree, the controller at
`/sswrp_dpu@f400000/dc9x00@200000` lists DSI0 first, then DSI1, FE0
and FE1. The first phandle resolves to the DSI0 domain, resource
`0x203`. The backend child uses BE, resource `0x200`, which is also
the parent **domain** of DSI0. That domain hierarchy is separate from
the runtime **device** parent and supplier edges. The host
`f7d8000.dsi2host` and PHY `f7c0000.dw_mipi_cdphy` also reference
DSI0. The resource number alone cannot select any one of these users.

The [D1 attachment analysis](TRIALS-M1-HARDWARE.md#offline-mainline-mapping-of-the-stock-display-power-paths)
and `vs_drm.ko` support four controller domain links. The saved kernel
`Image` and Linux `drivers/pmdomain/core.c` support virtual names built
from the domain index and consumer name. The index is local to the
consumer. It is not the firmware resource number.

**First passive check.** Use two independent sources on the same boot.

1. For topology, check that the backend platform device has the
   controller as its actual sysfs parent. For indices 0 through 3,
   inspect the controller's `supplier:genpd:genpd:<index>:f600000.dc9x00`
   link. Linux `drivers/base/core.c` points it at a devlink object.
   Check its `consumer` and `supplier` endpoints against the platform
   and genpd bus devices, plus `runtime_pm` equal to 1. Check both
   directions and compare endpoints before and after the capture.
   The D1 symbol map includes devlink creation and the runtime PM
   attribute handler. Actual exposure and access remain untested.
   Missing links, permission failures or changed endpoints leave
   topology unknown. Never change policy or power controls to obtain it.
2. For execution, use the existing `rpm_resume`, `rpm_status` and
   `rpm_return_int` events in a bounded private trace. Include the
   backend, controller, all four virtual suppliers, display SMMU
   `f190000.disp_smmu`, host and PHY. D1 exposes the device name.
   Match complete names including embedded colons. Do not copy the
   CPU idle filter. It excludes the parent recursion with flags zero.
   Treat flags as a cross-check, never as device identity.

For each of the three CSP stacks independently, require an ordered
same-task backend entry, parent entry and supplier entry. Within the
parent resume, require the supplier's RESUMING and ACTIVE transitions
to bracket the matching ON send and successful reply. Match a successful
supplier resume return before the parent callback, then the parent and
backend returns in reverse nesting order. Account for sibling resumes.
Linux `drivers/base/power/runtime.c` can resume the parent before the
child reports RESUMING. An entry alone can also return already active.
Distinguish resume returns from nested idle or suspend returns by site.
Preserve existing reset and enable brackets. Both v112 reset tasks
migrated from CPU 1 to CPU 0 during the get. A CPU-only join would
lose both. Reject ties, competing explanations, unsupported formats,
loss and incomplete nesting. Keep bounded per-request results separate
from the compacted vote stream.

**Limit.** Stable links plus named events support attribution by name.
They do not prove pointer identity across rebind. If exact object
equality is needed, a separate build-specific check could compare the
backend's parent argument with the next consumer, then that consumer's
supplier argument with the device entering domain resume. Compare only
within one live invocation, retaining equality flags and role codes
without publishing addresses. Registration and object lifetime would
need independent validation. No such probes were added. Keep both
admission gates, pinned resources and masked frame-start. No device
access, new register reads or power changes.

###### Offline v113 DSI0 supplier identity

The [v112 hypothesis](#offline-device-identity-after-v112) predicts
that the backend resumes its parent controller, which acquires
`genpd:0:f600000.dc9x00` before the parent callback. The
[v113 collector](bringup/README.md#v113-dsi0-supplier-identity)
checks the named runtime sequence against two sysfs observations.
See Linux `drivers/base/power/runtime.c`, `include/trace/events/rpm.h`,
`drivers/pmdomain/core.c` and `drivers/base/core.c` for the event,
virtual-device and link conventions.

Synthetic native and ARM64 replay matched all three requests. Tests
covered migration, missing events, sibling resumes, conflicting tasks,
ties, malformed records and capacity. Synthetic sysfs tests covered
missing and changed endpoints, reciprocal links and runtime flags.
The v112 rows with synthetic additions exercise compatibility only.
Actual name visibility, ordering and timestamp separation remain open.

Only the collector and probe script changed among 46 archive entries.
The pinned kernel and four images outside init_boot matched v112.
Two static ARM64 builds agreed byte for byte. The signed ramdisk,
AVB and layout passed offline against saved inputs. The 131,027,802-byte
payload, NV guard and 120-second return are unchanged. Frame-start
stays masked. No new register reads or device access. Follow the
[attended runbook](BRINGUP-M1.md#v113-dsi0-supplier-identity) only
after separate approval.

###### Attended v113 DSI0 supplier identity

On 2026-12-28 one approved slot B attempt at fork revision `54dbf40`
ran the [v113 collector](bringup/README.md#v113-dsi0-supplier-identity).
**Supplier identity remains unconfirmed.** The three DSI0 ON stacks
again had callback, supplier, parent in unwind order. Each send and
reply fell inside a same-sender resume of `genpd:0:f600000.dc9x00`.
These are descriptive intervals from the two matching log copies.
The strict decoder rejected the capture.

| Request | Resuming to send (µs) | Send to reply (µs) | Reply to active (µs) | Reply to resume return (µs) |
| --- | ---: | ---: | ---: | ---: |
| First postclose | 1,078 | 620 | 5 | 6 |
| Atomic enable | 733 | 706 | 0 | 2 |
| Last postclose | 380 | 641 | 1 | 2 |

The middle reply and active status share a microsecond. Their order
is unknown. Across 14 RM rows, 112 events describe four backend gets.
An extra get between enable and the last reset had no DSI0 ON send.
Its domain-three entry tied with resuming. In the last reset, domains
one and two each tied at active and return. Twelve later PH rows were
clipped, with the six required pre-enable notes intact. All six
alternating DSI0 transactions succeeded.

ST recorded 1 before, 1 after and 1 stable. Only the backend parent
was verified. The masks cannot identify which supplier check failed.
After recovery, stock A independently showed matching index-zero
reciprocal links and endpoints. Its shell could not read the link's
runtime_pm flag. That observation cannot establish slot B permissions
or replace a missing slot B check. Preserve both acquisition gates,
pinned resources and masked frame-start. No physical shutdown claim.

Both fresh nine-partition backups, vendor boot readbacks and the
131,027,802-byte payload verified. The guard covered five parents and
nine targets. One USB framing error recovered during backup. The
direct console had the unique trial tag. The new Android log omitted
the early tag but matched the final 64 KiB, all 113 diagnostic rows
and all eight frame rows. Binder profile was intact. The CRTC fence
signaled inside IRQ 387. Warm return was requested at 120.005349 s.
USB showed one fixture and Fastboot recorded Volume Down with B
retries falling from three to two. Stock A matched its enforcing D1
baseline. No second attempt. Keep the previous standalone backup.

For offline follow-up, distinguish each topology failure stage,
account for gets without votes separately and evaluate whether
higher-resolution timestamps can resolve ties. Keep the original
ordering and link requirements.

###### Offline supplier evidence after v113

Replayed the [attended v113 capture](#attended-v113-dsi0-supplier-identity)
without changing timestamps or relaxing the decoder. All 113 diagnostic
rows matched the Android copy. The first reset passes the individual
runtime window check. The enable and last reset each fail independently.
The extra get also falls outside the last reset bracket. Three separate
issues prevent confirmation.

**Link metadata.** The direct console contains eight enforcing SELinux
open denials for the collector in the init domain on the sysfs devlink
`runtime_pm` attribute. Both samples cover indices zero through three.
The shorter Android copy contains the second set. In
`bringup/stock-composer-topology.h`, reaching that open requires bus
aliases, reciprocal links, both endpoints and the regular leaf to have
passed their checks. The leaf inode numbers agree across samples.
The ST masks fold open failure into a missing supplier bit, so neither
link-directory stability nor the flag values can be recovered.

Linux `drivers/base/core.c` reports DL_FLAG_PM_RUNTIME there.
In `drivers/base/power/runtime.c`, the supplier loop tests that flag
before a synchronous get. A proven edge at execution time could support
an inference about that instant only. Preserve separate masks for
structure, stable directory identities, readable flags and enabled
flags, plus bounded failure stages. Keep SELinux enforcing. An
unreadable flag stays unknown and cannot pass the original check.

**Time resolution.** The private instance uses the monotonic clock.
Linux `kernel/trace/trace_output.c` and `kernel/trace/trace.c` round
nanoseconds to the nearest microsecond for normal trace text. Changing
the userspace parser cannot restore the lost precision. At 55.599942 s
the second ON reply and index-zero active status tie. Within the extra
get, index-three entry and resuming tie. Within the final reset, indices
one and two each tie at active and return. RM omits CPU and is emitted
separately from PV. Console row order cannot resolve these collisions.

A candidate is a second rendering of the same stopped private `trace`
buffer with raw formatting and context info. Validate option isolation
and readback, restore settings and preserve the original profile and
loss checks. Match every counted event by ordinal, event type ID, CPU,
task and rounded time including stack headers. Keep only bounded timing
detail for ambiguous boundaries. Reject mismatches, true nanosecond
ties and unsupported formats. Do not drain a trace pipe. The matching
D1 image contains the formatting strings, but access and output on
this fixture remain untested.

**Four gets, three ON votes.** The 112 RM events form four groups of
28. All four include the SMMU and all four virtual domain devices.
The index-zero resuming-to-active times in order were 1,703, 1,439,
2 and 1,022 µs. Get three ran from 56.107678 to 56.111703 s, after
the second ON reply and before the next OFF send at 56.463302 s.
It reached active and returned zero. An already-active device shortcut
would return one without that transition. Linux
`drivers/pmdomain/core.c` allows a resuming device to reuse an already-on
domain. This fits the observed interval without identifying the holder.

The second atomic-enable selector in D1 `vs_drm.ko` was zero on the
same task 18 µs before that get. The task reached lane low-power exit
1,518 µs after the get returned. Only enable or reset-scoped synchronous
gets arm RM, and both reset windows are elsewhere. A second enable is
the likely caller. Twelve clipped PH rows prevent direct bracket proof.
The v108 retry retained the second enable get and successful return
1,178 µs before exit but lacked usable vote rows. v112 retained the
selector 3,913 µs before exit. In v109 through v113, low-power entry
and exit both fell between the second ON reply and next OFF send.

Retain each get independently of PH, including kind, task, open and
close times, parent callback, result and exact RM range. Require full
nesting and account for every event. Separate a complete no-vote get
inside a successful ON-to-OFF interval from the three ON joins. Reject
intersecting votes, unmatched windows, loss or ambiguity. Never infer
ownership, safe power release or physical isolation from these timings.
Keep both admission gates, resources pinned and frame-start masked.
No device access, new register reads or policy changes.

###### Offline v114 DSI0 get windows

The [v113 investigation](#offline-supplier-evidence-after-v113) found
denied sysfs opens, lost timestamp precision and a fourth get outside
the three vote joins. The [v114 collector](bringup/README.md#v114-dsi0-get-windows)
keeps the original runtime flag requirement. It records link structure
and read failures separately, indexes each get outside the clipped
panel history and validates a second rendering of the same stopped
trace. See Linux `kernel/trace/trace.c`, `trace_output.c` and
`trace_events.c` for timestamp conversion, rendering and event IDs.

Synthetic three- and four-get replays covered clipped panel history,
compacted votes, migration, missing boundaries and conflicting flags.
A private ARM64 mock exercised the production clock reader with 240
counted entries. All three synthetic ON replies preceded their active
events by one nanosecond despite equal printed microseconds. The extra
get had no vote. Simulated denied flag reads kept strict confirmation
false. Tests rejected exact ties, swapped identities and incomplete
raw captures. A synthetic overlay on saved v113 rows tested decoder
compatibility only. It cannot resolve the original collisions.

The signed ramdisk, AVB, D1 image pin and layout passed with saved
inputs. Two static ARM64 collector builds matched byte for byte.
Only the collector and probe script changed among 46 archive entries.
The four other images, 131,027,802-byte payload, NV guard and
120-second return are unchanged. Frame-start remains masked.
No new register reads, policy changes or phone access. D1 access
to event formats and raw output remains untested. Follow the
[attended runbook](BRINGUP-M1.md#v114-dsi0-get-windows) only after
separate approval.

###### Attended v114 DSI0 get windows

On 2026-12-28 one approved slot B attempt at fork revision `52a13ca`
ran the [v114 collector](bringup/README.md#v114-dsi0-get-windows).
The second rendering worked on D1. All three DSI0 ON pairs matched
the named virtual supplier `genpd:0:f600000.dc9x00` within their
respective backend gets. **Strict identity remains unconfirmed.**
The backend parent and all four reciprocal supplier links matched
across both observations (SL 31/31/31). Enforcing SELinux denied
all eight opens of the runtime_pm flags (SF DDDD/DDDD, ST 1/1/1).
The flags remain unknown. No policy change was made.

| Get in execution order | Total get (ns) | Index zero resuming to active (ns) | ON send to reply (ns) | Reply to active (ns) |
| --- | ---: | ---: | ---: | ---: |
| Postclose reset | 5,992,917 | 1,343,489 | 665,313 | 963 |
| First enable | 3,304,089 | 863,463 | 420,312 | 1,432 |
| Second enable | 2,330,678 | 1,771 | None | — |
| Final postclose reset | 3,927,890 | 566,120 | 282,474 | 1,719 |

The stopped trace contained 1,199 counted events. The 112 runtime
events and 12 DSI0 vote endpoints had only 120 distinct rounded
microsecond values. All 124 timestamps were distinct at nanosecond
resolution. Each get had 28 runtime events and successful parent
and backend returns. The three ON stacks had callback, supplier,
parent in unwind order. All three replies preceded index-zero active
and return, and all three supplier returns preceded the controller
callback by more than 860 µs. All six ON and OFF pairs succeeded.

The extra get was third in time. Its independent enable bracket
survived the 12 clipped panel rows. It completed before lane exit
on the same task, after the second ON reply and before the next OFF
send. The complete index-zero resume returned zero with no new vote.
This establishes the additional enable window suspected after
[v113](#offline-supplier-evidence-after-v113). It does not identify
the domain holder, prove pointer continuity or authorize release.
Keep both admission gates, resources pinned and frame-start masked.

The direct console carried the unique tag. The new Android log lacked
that early tag but matched the final 64 KiB, all 123 diagnostic rows
and all eight frame rows. Binder profile was intact. The CRTC fence
signaled inside IRQ 387. Both fresh nine-partition backups and vendor
boot readbacks verified, as did the 131,027,802-byte payload. The NV
guard covered five parents and nine targets. The timed warm return
was requested at 120.006233 s. USB saw one fixture. Fastboot recorded
Volume Down and one B attempt, with retries falling from three to two.
Stock A matched its enforcing D1 baseline. The strict flag check is
unresolved, so the previous standalone is retained. No second attempt.

###### Offline supplier activation after v114

[The four gets](#attended-v114-dsi0-get-windows) establish **four
named software resumes and three observed supplier traversals**.
This distinction needs no additional SELinux permission. Keep
`named_chain_confirmed=false`. Both snapshots still lack all four
`runtime_pm` values.

The saved D1 boot kernel matched the pinned image. In its
`rpm_resume` supplier loop, a clear runtime-PM link bit skips the
recursive get. The supplier continuation requires the set branch.
Parent recursion uses a different call site. Compare Linux
`drivers/base/power/runtime.c` (`rpm_get_suppliers`) and
`drivers/base/core.c` (`runtime_pm_show`). Both test
`DL_FLAG_PM_RUNTIME`. The 4 in E4 is independently `RPM_GET_PUT`,
a call argument that alone says nothing about a link flag.

For gets 1, 2 and 4 the ON stack has adjacent callback, supplier
and parent continuations in unwind order. The same task sent the
vote and received success inside the named index-zero resume.
The controller's first power domain in the merged D1 tree is DSI0.
Together these identify an enabled supplier edge **at traversal**.
They cannot establish unchanged link objects or flags at either
snapshot. The other three links do not inherit that inference.

All four index-zero sequences had entry, resuming, active and
return zero (E4 R0 A0 X0). Require the supplier's own result.
An already-active shortcut or successful outer get alone is
insufficient. Supplier return preceded controller callback entry
by 1,627,292, 903,168, 882,890 and 862,213 ns respectively.
Get 3 completed inside an existing ON interval. Its 1,771 ns
resume is consistent with reuse of a powered domain. There was
no send to trigger a stack, so its recursive call site and the
holder of the vote remain open.

Both saved copies agreed on all 123 diagnostic rows. Replaying
the decoder reproduced the saved result. All 48 negative cases
were rejected, covering missing records, broken continuation
order, wrong get flags and unsuccessful index-zero returns.

**Next passive test.** On the private trace instance, try a
second stack trigger on the existing `rpm_resume` event filtered
to `genpd:0:f600000.dc9x00`. D1 emits this entry trace from
outlined code. Validate its own symbol and return site followed
by adjacent supplier and parent continuations. Keep the ON
callback classifier unchanged. Associate each stack with exactly
one triggering row on the same CPU and task before filtering.
Reject interposed same-CPU events, missing or duplicate stacks,
unknown sites, loss, clipping and mismatched renderings. Budget
both trigger streams, retain the ON and OFF controls and verify
trigger cleanup. Export only classifications. Trigger availability
and stack rendering on the target remain untested.

Keep execution evidence separate from the strict snapshot gate.
Neither proves electrical state, lasting ownership or safe release.
Guard acquisition before probe and before reset or enable requests.
Waiting for the controller callback is too late. Keep resources
pinned and frame-start masked. No policy or MMIO changes.

###### Offline v115 DSI0 resume entry paths

The [v114 analysis](#offline-supplier-activation-after-v114) left the
second enable without an independent supplier stack. The [v115
collector](bringup/README.md#v115-dsi0-resume-entry-paths) triggers
on the named index-zero resume independently of mailbox traffic.
The pinned D1 kernel's tracepoint branch and symbol metadata predict
an outlined entry continuation followed by supplier and parent
recursion. Keep the existing callback, vote, topology and clock
checks. A denied attribute read still leaves strict identity open.

A private ARM64 mock ran the production clock reader against two
synthetic renderings of 244 entries, including four resume stacks
and six send stacks. All four supplier joins passed with the third
get inside an existing ON interval. Simulated denied reads kept
strict confirmation false. Changing one raw stack event ID made
both timing and entry evidence unavailable and restored normal
rendering. Replays exercised interposition, missing and duplicate
headers, CPU and task mismatches, bad return sites, clipped panel
history, vote compaction and the depth limit. The saved v114 data
alone cannot qualify. Recovery relay tests passed through 7,680
bytes and refused 7,681.

Two static ARM64 collector builds matched byte for byte. Only
the collector and probe script changed among 46 archive members.
The signed ramdisk, AVB, five image hashes and layout passed with
saved inputs. The four images other than init_boot, D1 kernel,
131,027,802-byte payload, NV guard and 120-second return are
unchanged. Frame-start remains masked. No new MMIO reads, policy
changes or phone access. Live trigger acceptance, symbol rendering
and the four paths await a separately approved [attended
attempt](BRINGUP-M1.md#v115-dsi0-resume-entry-paths).

###### Attended v115 DSI0 resume entry paths

On 2026-12-28 one approved slot B attempt at fork revision `305d85a`
ran the [v115 collector](bringup/README.md#v115-dsi0-resume-entry-paths).
**All four gets traversed the DSI0 supplier path.** The private
resume trigger worked on D1. All four entry stacks matched the
outlined entry, supplier and parent continuations in unwind order.
Each matched its own index-zero event on the get task. All four
28-event windows completed successfully.

| Get | RM entry | Resuming to active (ns) | Return to parent callback (ns) | New ON |
| --- | ---: | ---: | ---: | --- |
| Postclose reset | 8 | 560,807 | 2,218,724 | Yes |
| First enable | 36 | 686,286 | 1,715,651 | Yes |
| Second enable | 64 | 2,203 | 849,375 | No |
| Final postclose reset | 92 | 567,735 | 868,360 | Yes |

Get 3 resolves the [missing v114 call site](#offline-supplier-activation-after-v114).
It traversed the enabled supplier edge inside the existing ON
interval without a new vote. The three ON stacks independently
matched callback, supplier and parent. A gate on mailbox sends
alone would miss one acquisition. Guard both reset and enable
before backend acquisition, including reuse of a powered domain.

The parent and four reciprocal links matched before and after.
All eight runtime flag opens remained denied under enforcing
SELinux. Strict snapshot confirmation stays false. Execution
establishes traversal at the check, not persistent identity,
firmware ownership, physical isolation or safe release. Keep
resources pinned and mainline frame-start masked.

The direct console matched the trial tag. The new Android DropBox
entry lacked that early tag but matched the final 64 KiB, all 127
diagnostic rows and eight frame rows. Binder profile was intact.
The matching CRTC fence signaled inside IRQ 387. Both fresh
nine-partition backups, both vendor boot readbacks and the
131,027,802-byte payload verified. The guard covered five parents
and nine read-only targets. Timed warm return was requested at
120.005091 s. USB observed one fixture. Fastboot recorded Volume
Down and one B attempt, with retries falling from three to two.
Stock A matched its enforcing D1 baseline. No second attempt.

###### Offline supplier ownership after v115

Replayed the [v115 acquisition sequence](#attended-v115-dsi0-resume-entry-paths)
through the [shared model](bringup/README.md#shared-scanout-ownership).
The two resets and two enables each need admission, a distinct
ticket and a matching put, including the second enable with no ON
vote. Replay uses the decoded sequence only. It does not reconstruct
stock releases or permit reset of an outstanding flip.

The reviewed #403 `malibu-dc9x00.c` uses explicit domain gets with
`PD_FLAG_NO_DEV_LINK` for its multi-domain list. Guard the caller
before each get. Do not rely on a stock link, a supplier callback or
a new vote. The independent power hold and authority over competing
users, pre-probe activation and rebind remain external requirements.
Keep the driver unbound, resources pinned and frame-start masked.

Native and sanitized display tests passed with the saved rows. A
static ARM64 Linux replay also passed. Tests covered twelve teardown
cuts across reset, enable and recovery, failed gets, ambiguous puts,
handoff, stale tickets and all 8,192 combinations of shutdown checks.
Seven deliberate guard regressions failed as expected. No hardware
access, new register reads or change to the live driver.

###### Offline DSI0 admission and rebind after v115

**Decision.** Keep the affected nodes unavailable. Neither a bridge
probe check nor a CPM power-on veto can enforce the [ownership
prerequisites](#offline-supplier-ownership-after-v115). The first
enforceable boundary is before exposing any activating route. Use
a platform owner independent of the lifetimes of the controller,
bridge, PHY and replaceable supplier. If that owner disappears,
start with unknown state and deny activation.

Reviewed Linux `354d0a8ac` and saved #397 clock source blob
`13978bd91b`, #402 `e9638b161` and #403 `4e2130aa7`. These are
source snapshots. The final mainline Grizzly graph remains unverified.

**Before publication.** In `clk-google-malibu-cpm.c` clock registration
precedes domain registration and child population. Linux
`drivers/clk/clk.c` can recalculate a rate during registration and
apply provider defaults at publication. Establish the closed display
policy before registering those clocks. Audit assigned clocks on
other nodes too. A failed provider rate change need not surface as a
caller error. Keep an independent fault record. Avoid disabling the
entire CPM, which also serves storage and USB.

Resolve the physical DSI0 path, wrapper and BE ancestors, clock and
reset aliases, peers and all explicit and inferred supplier edges
before allowing publication. Include later OF additions. Exclude
`dc9x00-binding.dtso` and `dsi0-phy-scaffold.dtso` until covered.
A disabled leaf alone does not exclude other users. In #403 the
multi-domain KMS path skips the first get on the assumption that
the bridge and PHY cover DSI0. List position cannot prove a hold.
Require a validated provider and specifier plus a live lease.

**Before matching.** In `drivers/base/dd.c` both normal and async
device attachment can get the parent before matching. The inner
probe path gets runtime suppliers and parent and runs a PM barrier
before `really_probe` can defer. Link creation itself can resume a
supplier (`drivers/base/core.c`, `device_link_add`). Platform defaults
and direct PM attachment precede the driver callback. Driver override,
deferred probe and bind notifications miss earlier effects. A provider
attach check can reinforce the boundary for new attachments only.

**Across detach.** Close new work while retaining authority and an
independent supplier hold. Teardown must still admit its own bounded
cleanup. Core detach gets PM before unbind notification and can drop
the device lock to unbind consumers. Revalidate the binding after
relocking. Driver removal cannot veto cleanup. A pending resume can
run inside `pm_runtime_barrier` or `pm_runtime_disable`. Successful
genpd detach can queue power-off work. An unbound notification or
a returned remove callback cannot certify quiet. Invalidate prior
shutdown evidence on any renewed activity. Fence outstanding calls,
pending PM and domain work before fresh stop evidence and release.
Never wait under a lock needed by those callbacks.

**Replacement contract.** Reserve the physical path atomically before
publication. Distinguish platform incarnation, binding, client and
operation. Pin the original record through callbacks and never route
a late put to a replacement. Shared clients need individually balanced
leases and compatible configuration. Block turnover until all clients
and cleanup obligations are resolved. Uncertain puts, missing consumers
and forced removal leave a persistent blocked record. A clean replacement
requires a new binding identity after a verified drain. A new owner
requires independent baseline evidence. Never infer that baseline from
empty driver data, PHY counts, inherited ON or an OFF reply.

**Offline checks.** Replayed the saved v115 sequence. Sanitized Linux
function replays with mocked dependencies confirmed supplier and parent
access before deferral and a PM get before removal in ordinary, busy
consumer and competing detach cases. An already-active mock supplier
gained a reference without its callback, even when BE subsequently
failed. This is a separate case from v115's successful virtual device
resume without a new domain vote.

A negative control deliberately granted two fresh scanout instances
authority over one path. Both issued generation 1 and ticket 1. Routing
the old completion to the new instance accepted it. Keeping one owner
through drain and reuse rejected the stale pair. This demonstrates
the caller's lifetime obligation, not a live kernel failure. The earlier
exclusive and shared ownership simulations passed but assumed a ready
detach included cleanup. Their replacement path accepted a new binding
without a separate cleanup acknowledgement. The next model should split
withdrawal from cleanup completion and test delayed PM work, duplicate
completion and owner replacement before permitting publication.

No live driver changes, new MMIO reads or device access. Keep
frame-start masked and the mainline driver unbound.

###### Offline persistent DSI0 ownership after v115

The [admission investigation](#offline-dsi0-admission-and-rebind-after-v115)
found that two replacement drivers could issue identical local tickets.
The [model](bringup/dc9x00-owner-model.h) now keeps the binding, client,
work and scanout sequences in one persistent owner. Withdrawal revokes
new gets and queued resumes. A sleeping get that succeeds still owes
one put. Cleanup reservations invalidate older drain evidence even if
the job finishes before release. Forced removal retains unresolved pins
and blocks replacement. Clean rebind requires producer fencing, balanced
clients, completed work and fresh final cleanup evidence.

The host suite replayed the four v115 get types including the vote-free
enable. Completion and shutdown evidence are synthetic. Two clients and
two cleanup jobs gave 1,260 causal orders, each run clean and with forced
removal at eight boundaries (11,340 serialized schedules). Separate tests
cover delayed resumes, a pending flip, stale get and cleanup callbacks,
failed work and rebind. Host sanitizer and ARM64 Linux runs passed.

A real implementation must still establish unique ownership before clock
registration, pin the original callback targets through core detach and
prove the last producer has stopped. The model cannot certify safe power
release or detect a second independently allocated authority. Keep the
driver unbound and frame-start masked. No new MMIO reads or device access.

###### Offline kernel ownership and PM fences after v115

**Decision.** Keep the display path closed. Implement the
[persistent owner](#offline-persistent-dsi0-ownership-after-v115) in
built-in platform storage keyed by the physical path, initialized closed
before clock registration. Never reset it from probe, devres or module
reload. Keep separate binding and job identities. Admission must cover
every backend get, including the vote-free v115 case. The reviewed
sources are Linux `354d0a8ac`, #397 `87477e271`, #402 `e9638b161` and
#403 `4e2130aa7`. This is a design for those snapshots.

**Containment before publication.** On a verified isolated Grizzly
graph, a static closed policy could omit #397 display gates 14–17
before clock registration and the entire wrapper, BE and DSI0 subtree
8–10 before domain initialization. Preserve indices, existing clock
error slots, null domain slots and unrelated users including I2C, USB
and UFS. Do not edit published arrays. Check every shared use first.
Exclude display nodes, diagnostics, assigned clocks, late additions,
alternate providers and aliases. In Linux `drivers/clk/clkdev.c` an OF
lookup error can lead to a system lookup. Optional clock getters can
accept absence, including those in #402 and #403. Missing resources
alone cannot stop those consumers. A later open policy would need
authority before exposing each route, including parent and link gets
before driver entry. Leave it closed if graph coverage is unknown.

**Keep callbacks alive.** A static record can survive CPM rebind but
does not retain the devres-backed domains or transport. In #397
`clk-google-malibu-cpm.c` the domain removal action warns on failure.
Linux `drivers/pmdomain/core.c` can return busy before canceling domain
work. Hiding bind attributes cannot prevent core removal. Either exclude
provider teardown for the whole lifetime, including failed publication
unwind, or separate callback storage and transport lifetime from devres
and retain them until unlink and drain succeed. A device reference
alone cannot preserve released driver resources. Forced loss must close
the path permanently and retain obligations. A blocked bit cannot make
a dangling callback safe.

**Withdrawal protocol.**

1. Under the owner lock revoke new admissions and invalidate old drain
   evidence. Count each producer from reservation through the enqueue
   result, including rearm and failure. Fence entrants before waiting
   for workers. Keep bounded teardown and owed puts tied to the old
   owner. Do not hold callback locks across waits.
2. In #403 `malibu-dc9x00.c` atomic flush rearms the flip timer under
   the display lock without checking `going_down`. Close rearm under
   that same lock on removal and shutdown. Drain commit and IRQ callers
   before freeing work storage. Outside the lock use synchronous disable
   for owned delayed work at final teardown. Resolve pending cancellation
   versus running completion once per ticket. Avoid using the return of
   `mod_delayed_work` as proof of publication. A racing producer still
   needs a lifetime pin even if its queue operation will fail.
3. Keep supplier authority through core detach, including possible
   synchronous resumes. #403 uses explicit gets with
   `PD_FLAG_NO_DEV_LINK` for its multi-domain list. Balance those
   separately. For actual links account for final reference release
   and completion of removal work before draining downstream PM.
   `device_link_wait_removal()` alone misses future final drops.
4. Require provider or core acknowledgment of detach success and
   closure of attach, sync, parent, peer and system PM producers.
   Drain resulting supplier and domain work in dependency order,
   including follow-on requests. Never disable foreign work from the
   leaf. A shared domain worker can coalesce requests. Track outstanding
   issuers and a monotonic activity generation, then recheck after
   drain under the admission lock. Restart the proof on activity.
   Without complete coverage keep the record unsealed. Only then can
   a sealed, empty owner accept fresh independent shutdown evidence
   before rebind. No hardware evidence is supplied by this protocol.

**Offline replay.** Extracted Linux functions with mocked dependencies
passed ASan and UBSan twice. In `drivers/base/power/runtime.c`,
`rpm_get_suppliers` accepted a supplier get returning `-EACCES` and
incremented the link reference. It rejected `-EIO`. Both a barrier and
first disable invoked pending resume, while nested disable skipped the
barrier. Link drop and later final release (`drivers/base/core.c`)
requested idle twice with a queue flush between them. The second
request does not prove idle ran. A failed virtual detach skipped
unregister and domain work. A successful one queued power-off without
waiting for completion. In `kernel/workqueue.c` a late modification
queued after synchronous cancellation and stayed blocked after
synchronous disable. Both returned false. These controlled schedules
test branch behavior, not a race observed on the phone.

Three negative controls deliberately violated the external seal
contract in `a1a4457`. Premature cancellation during enqueue, an
untracked final link reference and an untracked follow-on domain job
each allowed proof collection to begin. None released without proof.
The next model should explicitly track producer closure and completion
before accepting the seal.
No live kernel changes, new MMIO reads or device access. Keep
frame-start masked.

###### Offline PM producer tracking after v115

The [persistent owner](bringup/README.md#shared-scanout-ownership)
now tracks the three gaps from the [kernel investigation](#offline-kernel-ownership-and-pm-fences-after-v115).
A reserved job survives early worker completion until enqueue returns.
Cancellation cannot erase a reservation before publication. A deferred
link release holds a ticket through handoff to supplier idle. Two
requests sharing one domain worker still owe separate completions.

Withdrawal drains owned operations and outstanding backend puts first.
Each source then needs an ordered acknowledgment. Link closure precedes
supplier closure, which precedes domain closure. Same-source activity
during an outstanding fence invalidates the result even if the issuer
finishes before the acknowledgment. Forced loss or a reported error
prevents rebind. A clean seal still requires fresh shutdown evidence
before final cleanup. No hardware evidence is inferred from silence.

**Offline checks.** Host, ASan and UBSan, and ARM64 Linux replays
passed with the saved v115 get sequence. The existing 11,340 teardown
schedules now retry premature closure. Added 120 producer orderings,
15 fence races, nine publication cases and controls for cascaded work,
stale bindings, counter exhaustion and scanout drain invalidation.
Eight isolated guard mutations each failed an assertion as expected.

The model assumes serialized transitions, at most four external issuers
and two delayed jobs. Its acknowledgments are synthetic. The next
integration check is whether the kernel can account for each issuer
before publication and certify closure even across failed probe unwind.
Leave display consumers unpublished and frame-start masked. No new
MMIO reads, live kernel changes or device access.

###### Offline failed probe closure after v115

**Decision.** The [producer model](#offline-pm-producer-tracking-after-v115)
needs acknowledgments from the driver core, runtime PM and generic power
domains. The reviewed Linux `354d0a8ac` paths expose no single completion
that covers all three. Keep the affected routes closed. The following
are proposed instrumentation boundaries, not installed kernel hooks.
Reviewed #397 `87477e271`, #402 `e9638b161` and #403 `4e2130aa7`.

**Attempt lifetime.** Give each probe attempt a persistent ticket before
parent or supplier activation, including outer attach and asynchronous
paths. In `drivers/base/dd.c`, early deferral can skip unbind cleanup.
Pin failure can skip the not-bound notification. Callback failure skips
remove, while failure adding groups after callback success calls it.
The optional debug remove path can even re-enter probe within one outer
attempt. Give each inner binding its own identity and gate that retry.
Device resources unwind before direct domain detach and PM reinit.
The outer path still requests idle and drops parent and supplier
references. Keep the ticket through that tail and any deferred retry
handoff. Close retry ingress before waiting outside probe and device
locks. Neither a final devres action nor a probe queue flush suffices.

**Link closure.** Track creation attempts separately from physical
links in `drivers/base/core.c`. An add can reuse an existing object.
Failed link registration can return null after scheduling or enabling
later final release. Even #402's stateless PHY link can request supplier
idle on release, and `drivers/phy/phy-core.c` can return the PHY despite
a link failure. Classify no object, surviving gated object and final
release separately. Managed cleanup can retain links across probe
failure and ignores stateless ownership. Track each remaining user.
A retained link can drop preactivation in the outer supplier put.
A removed one can owe it in `device_link_release_fn`. Transfer downstream
idle and put obligations before acknowledging that worker's tail. Pin
the external record without holding the last link reference needed for
release. Never wait for surviving links to disappear as proof of gating.

**Supplier closure.** Account for explicit #403 gets independently of
links. Its multi-domain list disables automatic links and KMS can skip
the first get. Track successful gets separately from all attachments.
On late failure the managed device put precedes managed PM disable,
clock cleanup, reverse prefix puts and reverse list detach. Register
each obligation before the operation, including immediate action reset
on registration failure. Both put helpers discard the result. In
`drivers/base/power/runtime.c`, a put can consume usage even when
suspend fails. Never repeat it based on the suspend error alone.
Block new callers, balance each owed reference, retain independent
authority and drain pending resumes, timers, callbacks and parent work
under that gate. Account for reinit and final link release requests.
Require explicit disposition of shared holds and transfer downstream
domain obligations before reporting supplier closure.

**Domain closure.** Track provider, specifier and attempt before each
attach. Partial list unwind in `drivers/base/power/common.c` can discard
the list before the caller sees it. In `drivers/pmdomain/core.c`,
`__genpd_dev_pm_attach` ignores removal results on OPP and power errors.
Record never added, removed or unresolved at the core. Even a provider
detach callback precedes the tail that can queue power-off. Require
tail completion, with virtual unregister accounted for where applicable.
Include direct provider sync, late unused-domain work, synchronous
rollback and recursive parent activity. A transition notification can
reflect rollback. A returned worker can have skipped power-off.

#397 publishes domains before fallible IRQ setup and child population.
Withhold display publication through fallible setup. Withdrawing OF
lookup alone cannot drain prior users. On provider destruction check
child-first edge and domain removal through work cancellation, retaining
callback storage and transport on busy or uncertain outcomes. For a
surviving provider require an equivalent per-path gate and acknowledged
drain. On any untracked activity force withdrawal. Keep physical
shutdown evidence independent of these software acknowledgments.

**Offline checks.** Two matching ASan and UBSan replays extracted the
pinned Linux functions with mocked dependencies. Six probe paths
covered early deferral, pin failure, callback deferral with retained
and removed links, group failure and debug reprobe. Shared usage fell
from two to one with success and no suspend call. The last put reached
zero despite a simulated busy suspend. For both OPP and power failure,
changing the prepared count at removal from zero to one left membership
outstanding with the same respective caller error. This tests control
flow, without establishing that those conditions occurred on Grizzly.

Next model failed attempts and per-attachment dispositions, including
retry handoff and surviving links. No live driver changes, register
reads or device access. Keep frame-start masked.

###### Offline failed probe tracking after v115

Extended the [ownership model](bringup/dc9x00-probe-model.h) for the
[failed probe paths](#offline-failed-probe-closure-after-v115).
Attempt failure, outer cleanup and retry publication are distinct.
Unresolved calls, queued retries, link users and domain attachments
block the first closure fence. Dispatch requires a fresh attempt
identity and no residual work. A late successful get during withdrawal
still owes one put. Generic PM completion cannot retire resource tickets.

A surviving link needs separate evidence that every remaining user is
gated. Failed registration with a pending release cannot take that path.
Worker completion can precede the add result. Unlink alone does not
complete domain detach. Distinguish proven absence, internal rollback,
normal detach and unresolved membership even for identical probe errors.
The model transfers downstream obligations before clearing reservations.
Uncertain outcomes and failed transfers after side effects block reuse.

**Offline checks.** Host, ASan and UBSan, and ARM64 Linux tests passed.
The retry suite exercised 240 schedules plus seven controls. The 18
resource cases included shared and independent links, early release,
partial lists, skipped index zero, a balanced failed get, rollback and
producer slot exhaustion. Nine isolated guard mutations failed as
expected. Existing ownership tests and saved v115 acquisition replay
also passed. The v115 rows do not supply failed probe evidence.

One serialized attempt, two link calls, three virtual attachments and
four external producer slots bound this simulation. It assumes trusted
core reports, persistent external gates on surviving links and exclusion
of nested reprobe. Next compare those assumptions with actual core
unwind paths using injected failures and a mock owner adapter. Keep
frame-start masked. No driver binding, new MMIO reads or device access.

###### Offline kernel cleanup replay after v115

Replayed selected Linux `354d0a8ac` functions and the saved #403
`4e2130aa7` list-get block and cleanup helpers against the
[failed probe model](bringup/dc9x00-probe-model.h) at `4c067a8`.
Four host adapters passed 53 deterministic cases with Apple Clang
ASan and UBSan. Repeated outputs matched. Dependencies including
device objects, locks, registration, scheduling, PM effects and
closure acknowledgments were mocked. These are control-flow tests,
not a kernel boot or observations of concurrent execution.

**Probe and retry (27).** In `drivers/base/dd.c` the deferred worker
removes the entry and takes a device reference before dropping the
mutex and calling the bus. The final put follows the bus call.
Deleting the list entry cannot recall a worker already past dequeue.
Early deferral and callback deferral with a retained or removed link
each ran eight cuts. Other cases covered pin failure, group failure
and debug reprobe. The adapter detected the second debug bind and
blocked turnover. The kernel still needs admission before that entry.

In each deferral path a negative control deliberately supplied a false
cancellation acknowledgment inside the worker. The model allowed the
first link fence to begin while the worker held the device. Forced
withdrawal stopped the test before final cleanup. Keeping a separate
link producer ticket through worker return prevented premature entry.
This is a caller contract violation, not evidence that Linux reported
successful cancellation or that the model released hardware.

A generic producer ticket also prevents its own retry from starting.
The positive control simulated a serialized exchange under one owner
lock, retaining the retry until admission and reserving the worker tail
before leaving the lock. A real adapter needs a distinct dequeue claim
and atomic transition to a fresh attempt with continuous worker coverage.
Never drop the hold around an unlocked retry. Deny duplicate or stale
delivery, preserve the claim on exhaustion, and wait for the final put
even if bus dispatch is refused or produces another deferred attempt.

**Links (8).** Allocation failure and three registration failure cuts
distinguished no object, early or late release and a last reference
dropped after a flush. Four managed retention or autoremove cases
varied reuse by a stateless user. In `drivers/base/core.c` and
`drivers/base/power/runtime.c`, removing a link before the outer put
can leave preactivation for the release worker. Account separately
for idle at drop and release. A surviving link needed an external gate.

**Domains (9).** Five `drivers/pmdomain/core.c` scenarios reached proof
collection after synthetic acknowledgments. Prepared membership during
OPP or power rollback, exhausted detach retries and a lost unlink report
all blocked. Even zero remaining members did not replace the missing
report. Virtual attach and detach generated two power-off requests.
Separate accounting does not imply two worker executions.

**#403 (9).** KMS skipped index zero for gets and puts, balanced only
the successful prefix in reverse and detached every entry in reverse.
Four cases reached proof collection. Three injected busy puts blocked
the adapter even though the saved driver continued detaching. Two shared
references kept closure pending despite successful puts. The adapter
observed the results independently. The driver would need to retain
that evidence and callback storage before relying on this protocol.

No changes to live drivers, MMIO reads or device access. Keep frame-start
masked. Next model dequeue, cancellation and repeated deferral with a
worker ticket independent of the attempt and retry tickets.

###### Offline deferred worker ownership after v115

The [probe model](bringup/dc9x00-probe-model.h) now reserves a distinct
worker ticket before dequeue. The [false cancellation control](#offline-kernel-cleanup-replay-after-v115)
can no longer retire a claimed retry. A matching worker atomically
converts the retry into a fresh attempt while keeping its device hold.
This removes the simulated generic producer exchange. A queued successor
can be canceled separately. Neither that cancellation nor the old
attempt tail releases the worker. An unconfirmed final put blocks reuse.

**Offline checks.** Host, ASan and UBSan, and ARM64 Linux tests passed
with the saved v115 acquisition sequence. The new suite exercised 10,080
serialized schedules across orderly and forced withdrawal, two chains
of 32 repeated deferrals, exhaustion after dequeue claim, uncertain put
acknowledgments and downstream work surviving the worker. Eight isolated
guard mutations each failed an assertion.

Replayed 33 schedules using selected Linux `354d0a8ac` functions with
mock list, reference and bus hooks. Three deferral paths each covered
ten cuts, including false cancellation, dispatch before acknowledgment
of the previous tail and a second pass through the real probe wrapper.
Three additional controls covered pin failure, groups failure and debug
reprobe. The earlier 26 link, domain and #403 cleanup cases still matched.
These tests use synthetic acknowledgments. Skipping an early delivery
after a confirmed put provides no guarantee of another attempt.

**Integration boundary.** In `drivers/base/bus.c`, bus probing includes
interface callbacks. In `drivers/base/dd.c`, device attach can acquire
a separate device reference and schedule asynchronous probing after
unlock. A deferred worker's final put cannot certify those paths.
The model tests separate producer coverage with synthetic callbacks.
Next replay actual asynchronous scheduling, cancellation and callback
completion to locate the required handoff. No new MMIO reads, device
access or live driver changes. Keep frame-start masked.

###### Offline asynchronous probe replay after v115

**Scope.** Replayed selected Linux `354d0a8ac` functions with the
`97a7c53` ownership model under Clang ASan and UBSan. All 55 cases
passed twice, including controls that deliberately omit ownership.
Locks, scheduling cuts, PM, references and callback outcomes were
simulated. The four harnesses test separate boundaries. They neither
establish concurrent platform reachability nor confirm hardware state.

**Scheduling (10).** In `kernel/async.c`, allocation failure or
overload can run the callback inline outside the pending list. Queued
work can also finish before the scheduling caller returns. A wait for
cookie C can pass while C itself remains pending. Close admission
before draining. Reserve distinct caller and callback holds before
publication, release the caller after return and reclaim an unused
callback hold only on explicit refusal of a no-call submission.

**Device attach (22).** In `drivers/base/dd.c` and
`drivers/base/bus.c`, the first scan takes a device reference before
unlock and schedules after unlock. The second scan can outlive the
deferred worker. Dead and claimed devices skip the scan but still owe
the final put. A live device requests parent power before rechecking
matches, even when the match has disappeared. Model withdrawal alone
did not prevent this request in the unguarded helper. Omitting its
hold let the link fence start with the callback pending.

**Driver attach (13).** In `drivers/base/dd.c`, clearing the pending
driver pointer precedes probe and the final put. Single-device detach
left queued work outstanding. Driver-wide detach synchronized queued
work for the async driver. A synthetic drain before publication missed
the callback. This does not demonstrate an unregister race since bus
removal also excludes the driver from enumeration.

**Bus interfaces (8).** In `drivers/base/bus.c`, both probing and
independent interface registration ignored add errors. Registration
injected after the removal callbacks unlocked but before list deletion
saw one add without a matching remove. Gate each path independently,
account for child work before return and drain outside the bus mutex.

**Next model change.** A generic link hold blocks cleanup but also
blocks ordinary probe admission. A late match deferral cannot reserve
against the finished worker attempt. Give each callback a binding and
single-use identity. Atomically authorize an attempt before parent or
supplier PM, reject stale or withdrawn activation while allowing owed
puts, and transfer any retry or downstream work before callback release.
Keep the callback covered through its final put and return. Test both
completion orders, inline recursion, withdrawal and ticket exhaustion.
Keep frame-start masked. No new MMIO reads or device access.

###### Offline asynchronous ownership after v115

The offline model reserves distinct issuer and callback identities
before dispatch. Either can finish first. A callback can enter for
cleanup after withdrawal but cannot start a new attempt. Withdrawal
between parent and supplier gets denies the second while preserving
the first put. A failed get still requires balance. An uncertain final
put or scheduling result stays unresolved even after a later success.

**Verification.** Host and Apple Clang ASan/UBSan suites passed with
the saved v115 sequence. The new suite also passed on ARM64 Linux.
It covers 162 scheduler-return and withdrawal combinations plus
overlap, nested delivery, retry handoff, exhaustion and uncertain
acknowledgments. A separate Homebrew Clang sanitizer run timed out on
the existing panel test. Apple Clang passed both with and without
optimization.

Replayed 27 scheduler and 64 device attach cases using selected Linux
`354d0a8ac` functions in `kernel/async.c`, `drivers/base/dd.c` and
`drivers/base/bus.c`. A simulated pre-parent gate denied 40 callback
gets, skipped 18 dead or claimed devices and admitted six parent gets.
One of those six then denied supplier activation. PM, reference
disposition and timing were synthetic. No live kernel changes, new
MMIO reads or device access. Keep frame-start masked.

**Remaining gap.** Refusing overlapping inline delivery protects the
owner but does not reschedule the probe. Replay driver registration
and independent bus interface callbacks with typed admission before
effects, including unmatched adds and delayed child work. Establish a
safe retry path before binding.

###### Offline registration admission after v115

Added independent gates for driver registration, interface registration,
add and remove callbacks. Gate return does not retire child work. Match
code that touches power needs an admitted attempt before matching.
Removal conflicts with activation and invalidates a racing link fence.
No callback may enter after link closure. Admission error accounting
is separate from a callback's ignored error return.

A rejected overlapping callback may reserve a synchronous rescan before
its final put. Existing deferred work wins. The rescan cannot dequeue
before prior callback, issuer, registration and worker holds drain.
Its fresh worker checks current device state once and cannot dispatch
recursively. Dead or claimed refusal consumes the decision. Publish and
cancel under queue serialization. Unknown publication remains pinned.

**Checks.** Full host and Apple Clang ASan/UBSan suites passed with
the saved v115 sequence. New admission tests passed on ARM64 Linux.
Tests cover inline transfer, competing callbacks, ordinary retry
collision, publication uncertainty, cancellation, stale identities,
withdrawal, dead/claimed refusal, gate exhaustion and dirty fences.

Replayed selected Linux `354d0a8ac` functions with mock PM and locks.
All 24 driver registration, 38 bus and 21 synchronous rescan cases
passed. Fifteen actual synchronous attach paths ran and six devices
skipped as dead or claimed. Both driver registration rollback paths
could dispatch pending probes during cleanup. Explicit withdrawal
blocked the modeled activation.

**Integration limits.** Admission hooks, list interleavings, PM results
and final put evidence are simulated. The PM-free match assumption
must be checked for each real bus. Place state revalidation and the
rescan gate inside device serialization without taking the lock twice.
Next replay device-core removal and failed registration cleanup with
these gates to establish where withdrawal must precede callbacks.
Keep frame-start masked. No new MMIO reads or device access.

###### Offline withdrawal ordering after v115

**Registration rollback.** Replayed selected Linux `354d0a8ac`
functions in `drivers/base/driver.c`, `drivers/base/bus.c` and
`drivers/base/dd.c`. All 12 schedules passed under Apple Clang ASan
and UBSan. Withdrawal on the error decision or before callback drain
blocked pending probe PM in both paths. Waiting until list deletion
worked for group failure but missed module-link failure, which
detaches before deleting membership. Waiting until drain completed
was too late. Caller and registration holds still needed separate
acknowledgments after the callback drained.

**Source review.** In `drivers/base/core.c`, device deletion marks
the device dead under its lock before removal notifications. The real
probe wrapper rejects dead, unregistered or unready devices before
supplier and parent PM. This protects new driver probes. It does not
replace admission for independent notifier and interface effects.

Bound teardown in `drivers/base/dd.c` requests runtime PM before
unbind notification and the remove callback, then balances the usage
drop. The model's probe admission cannot authorize that request after
withdrawal. Closing admission must preserve explicitly owned teardown
PM and its child work. Dead state, callback drain and PM disable are
different boundaries.

**Separate rollback.** Device-add failure labels precede readiness
and direct initial probe in `drivers/base/core.c`. They omit the
dead-state transition used by deletion. A future replay must preserve
the real readiness checks. Do not infer failed-add power activation
from an isolated bus callback mock.

**Integration boundary.** Place withdrawal before cleanup notifications
or error rollback dispatch, outside callbacks that run too late.
Retain issuer and callback lifetimes through final puts. Next model
explicit teardown PM, including failed get usage balance, consumer
unbind and concurrent driver replacement. Keep frame-start masked.
No new MMIO reads or device access.

**Device removal replay.** All 23 cases passed twice under ASan and
UBSan using the actual `kill_device` and `device_del` bodies.
Twenty-two schedules varied withdrawal at nine callback/dependency
boundaries, before entry or after all callbacks, for a consumer honoring
the removed device's dead flag and a separate consumer sharing its
physical owner. The former skipped activation. The latter could
activate until explicit withdrawal. This is a hypothetical callback
obligation, with no established platform instance. The last case
retained a queued callback identity until its final put acknowledgment.
Class, bus, PM and references were mocked. Bound teardown PM was
source-reviewed separately and is not authorized by this replay.

###### Offline bound teardown ownership after v115

Added two teardown records independent of probe attempts. Admission
requires prior withdrawal, an open link stage and a pinned bound
incarnation. Teardown spans the get, consumer unbind interval, exact
usage balance, remove callback and helper return. Changed incarnation
permits only the old put. Child supplier work remains separately held.
Starting cleanup during a link fence invalidates that fence. Unknown
balance or helper return remains pinned despite later success.

**Verification.** Host and Apple Clang ASan/UBSan suites passed with
the saved v115 sequence. New tests passed on ARM64 Linux. They cover
nested callers, stale tokens, changed identity, dirty fences, duplicate
puts, premature completion and uncertain acknowledgments.

Replayed the actual Linux `354d0a8ac`
`drivers/base/dd.c::__device_release_driver` in 24 schedules under
ASan and UBSan. Negative, zero and positive get results each retained
the balancing put. Same-driver paths used put_sync before removal.
Changed or cleared driver paths used put without removing a replacement.
Consumer children and the put's supplier child survived helper return
and blocked their fence. Locks, device identities, runtime PM and
consumer outcomes were synthetic. Nested callers were tested in the
model, rather than a nested invocation of the extracted helper.

**Integration obligation.** The current kernel helper compares raw
driver pointers after reacquiring the lock. The adapter must supply a
non-reused binding incarnation before treating equality as fresh.
Neither usage balance nor put_sync proves hardware shutdown.
Model remove admission only authorizes callback entry. Preserve
independent fetch, backend, PHY, power and buffer obligations.
Next investigate generation tracking across driver rebind and
consumer unbind before integrating this into a live driver.
Keep frame-start masked. No new MMIO reads or device access.

###### Offline binding identity after v115

**Pinned source.** Linux `354d0a8ac` stores a driver pointer in
`drivers/base/base.h`, without a binding generation. The pointer
setter publishes with WRITE_ONCE. It cannot distinguish successive
bindings using the same driver object.

**Proposed identity.** Keep a non-wrapping generation in the persistent
physical-owner record. Allocate attempt authority before parent or
supplier PM in `drivers/base/dd.c::__driver_probe_device`. Publish
successful binding separately at `driver_bound`, before its list
publication and notifications. Cover direct `device_bind_driver`
before sysfs effects. Failed probes and debug reprobe also need their
own attempt and cleanup identities.

Invalidate the current identity with driver clearing in
`device_unbind_cleanup`. Retain the old generation through domain
detach, runtime-PM reinitialization and final cleanup acknowledgments.
Snapshot driver and generation before teardown PM and compare both
after consumer unbind reacquires the device lock. Mismatch permits
only the old balancing put. Never hold the owner lock across PM or
consumer unbind. Preserve parent and device lock ordering.

**Notifier limits.** BIND notification follows driver assignment and
some earlier failure sites. Successful BOUND publication misses those
failures. Failed cleanup does not always emit UNBOUND. A notifier-only
registry therefore cannot certify every incarnation. Driver-core
integration or audited wrappers must cover assignment, attempt
admission, success publication and invalidation.

**Lifetime limits.** Generations distinguish incarnations but do not
pin device or driver objects. Keep references independently. Do not
reconstruct the owner while tickets survive. Its serial already
survives cleanup and must never wrap. Exhaustion denies admission.
A model needs explicit attempting, bound, invalidated and retired
states, with old cleanup records surviving current-identity changes.

Managed consumer links in `drivers/base/core.c` already mark supplier
unbind, wait for consumer probes, pin consumers during release and
restart traversal. A hypothetical same-pointer rebind replay cannot
establish an actual DSI0 race without preserving those constraints.

**Next step.** Extend the offline model with explicit incarnation
allocation, binding commit and invalidation, including failed probe,
direct bind, debug reprobe, stale teardown and exhaustion. Keep
frame-start masked. No new MMIO reads or device access.

**Replay.** All 60 identity schedules passed under Apple Clang ASan
and UBSan, with 30 cases using the original pointer check and 30 using
a hypothetical generation comparison inserted into an in-memory copy
of `__device_release_driver`. Injected unbind/rebind during consumer
unbind reused the driver pointer with a new generation. The original
check continued to put_sync and remove; the generation comparison
balanced with put and skipped removal. Both recorded a simulated child obligation.
Negative, zero and positive get results still owed their usage drop.

This deterministic host injection demonstrates insufficient identity
evidence from pointer equality alone. It does not show that concurrent
rebind is eligible under the real consumer-link state, lock and
withdrawal rules. Generation allocation and object pins were supplied
by the harness. The proposed hook is not integrated into a kernel.
The existing model suite and saved v115 sequence also passed.

###### Offline generation lifecycle after v115

Added explicit attempt, bound and invalidated identity records with
tokens from the persistent non-wrapping owner serial. The object key
is separate from its generation. Allocate before publication or PM.
The typed PM helper refuses missing or invalidated identity. Commit
successful binding separately and settle its successful outer tail
without reporting failure.

Invalidation removes current authority but preserves committed
disposition and old cleanup records. This permits detach before the
successful outer tail returns. Typed teardown derives the generation
from model records. A stale record can balance old PM but cannot
authorize removal of a new incarnation. Retirement waits for attempt,
retry, asynchronous issuer, teardown, PM children and scanout holds.
Remaining records block cleanup fences. Bound records permit normal
scanout after attempt settlement.

**Checks.** Full host and Apple Clang ASan/UBSan suites passed with
the saved v115 sequence. New generation tests also passed on ARM64
Linux. Five lifecycle scenarios cover failed reprobe to a fresh
same-object generation, invalidated teardown with retained child work,
direct bind, serial exhaustion and invalidation before success-tail
return. Copied owners, stale attempts and duplicate transitions were
rejected. Four independently written scenarios passed under sanitizers.

**Scope.** These are model tests with synthetic binding publication,
runtime PM and object references. The earlier raw probe and teardown
helpers remain caller-trusting primitives. An adapter must compose
the typed helpers and audit allocation before every effect. This
change does not integrate generation tracking into Linux. Rebind
during owner withdrawal is refused. Generation equality does not
replace device, driver or module lifetime pins.

Next replay actual probe success, early failure and direct-bind
publication using the typed identity path, including invalidation
during consumer unbind and debug reprobe. Keep frame-start masked.
No new MMIO reads or device access.

###### Offline typed probe replay after v115

**Probe paths.** Replayed selected Linux `354d0a8ac` functions
`__driver_probe_device`, `really_probe` and
`device_unbind_cleanup` from `drivers/base/dd.c` with typed
generation helpers. All 24 schedules passed under Apple Clang ASan
and UBSan. They covered success, pinctrl, callback, group and sysfs
failure, residual devres, global deferral, missing supplier, dead,
unregistered and unready device states, with and without a parent.
Negative parent get_sync still received its balancing put.

The harness allocated provisional identity outside the wrapper.
Supplier and parent PM mocks used typed gets and balancing puts.
The bound-publication mock committed identity. Driver clear invalidated
it. Early failure before assignment still required the adapter to
invalidate the provisional record and settle the outer PM interval.
The successful path assumed no retained link or domain membership.
It does not establish full bound-resource ownership.

**Direct bind.** Five schedules passed under sanitizers using actual
`driver_sysfs_add`, `driver_bound` and `device_bind_driver`.
A simulated generation hook committed after the already-bound guard
and before publication. Three sysfs failure sites returned without
clearing the assigned driver pointer. The caller therefore cleared
and invalidated it before settling the failed attempt. Invalidation
during bound notification before outer return still allowed the old
success tail to settle. Typed admission rejected repeated binding
before sysfs effects. A raw repeated-helper control reached those
effects before the later already-bound guard.

**Confirmed model limits.** Two additional sanitizer controls showed
that retained successful domain membership blocks
`dc9_generation_tail`, and debug reprobe cannot allocate a fresh
inner identity while the old attempt and outer PM survive. Neither
control relaxed a guard. Resources need transfer from attempt to
bound-generation ownership. Debug reprobe needs separate outer-PM
and inner-incarnation lifetimes, rather than reusing an old identity.

**Evidence boundary.** Hooks, PM, references and effect outcomes were
simulated. The replays do not establish live driver readiness or
hardware behavior. The full existing model suite and saved v115
sequence passed. No device access or new MMIO reads.

Next extend and test transfer of settled links and domain membership
to the bound generation, then separate debug reprobe's inner identity
from outer PM debt. Keep frame-start masked.

###### Offline retained-resource transfer after v115

Added atomic validate-then-tag transfer from a successful probe attempt
to its committed generation. Eligible records are resolved live link
users and MEMBER or SETTLED domain memberships. Each retains its
original attempt, resource identity and physical alias relationships.
Outstanding PM, pending child work, unresolved links and other domain
phases refuse transfer without changing any ownership tags.

The success tail accepts transferred records instead of requiring
their destruction. Settled resources of a bound generation permit
normal live-use admission. Invalidation restores blocking. Raw resource
records continue to prevent retirement and closure until original
cleanup events and downstream children settle. Transfer also permits
a committed invalidated generation to settle an old success tail
without restoring current authority.

**Verification.** Host Apple Clang ASan/UBSan model suite passed with
the saved v115 sequence. New retained-resource tests passed on ARM64
Linux. The phase matrix covers all nine domain phases before and
after invalidation. Additional cases cover atomic mixed-link refusal,
shared-key alias cleanup, copied owner, stale tokens, outstanding PM
and cleanup beginning before the outer success tail returns.

Nine independent sanitizer cases passed. A replay of three selected
Linux `354d0a8ac` probe functions passed all 24 cases, including
four success transfers with live link and domain membership created
by the probe callback mock. Invalidation restored blocking and normal
cleanup events generated independently acknowledged supplier/domain
children before retirement.

**Limits.** Effects, locks, memberships and acknowledgments are
synthetic. This is not kernel integration or hardware proof.
The accounting handoff does not grant new domain gets after the
probe tail. Cleanup may start after transfer but before tail return
because its independent records remain pinned.

Next separate debug reprobe's inner incarnation from the surviving
outer PM interval and test transfer or cleanup of each incarnation's
resources. Keep frame-start masked. No new MMIO reads or device access.

###### Offline debug reprobe ownership after v115

Added a typed outer probe record retaining supplier and parent PM
debts across two distinct inner generations. The enabled debug-remove
path never commits its first inner. It invalidates during pointer
clear and drops the old record only after old links, domains and
independent children drain. The second inner may then start without
releasing or borrowing the outer PM tickets.

Only the second inner can commit successful binding. A third round
is refused. First or second failure still settles the outer puts and
failed-attempt tail. Withdrawal refuses new inner activation while
preserving owed usage balance. Counter exhaustion refuses publication.
Unknown outer completion remains permanently pinned. Outer completion
waits for its attempt tail, PM disposition and child acknowledgments.

**Checks.** Host Apple Clang ASan/UBSan model suite passed with
the saved v115 sequence. New debug tests passed on ARM64 Linux.
Six scenarios cover distinct same-object generations, delayed child
cleanup, second failure, withdrawal, serial exhaustion and unknown
completion. Five independently written sanitizer scenarios passed.

Replayed three selected Linux `354d0a8ac` probe functions through
the actual debug `re_probe` branch in 24 schedules under ASan and
UBSan. They cover final success, first-callback failure, second-callback
failure and second-pinctrl failure, with and without a parent and
negative, zero or positive parent get results. The exact outer PM
tokens survived the first inner invalidation and cleanup. Negative
get_sync still received its balancing put.

**Integration limits.** Pointer publication, generations, PM effects
and cleanup acknowledgments are supplied by hooks or mocks. The
kernel replay uses immediate synthetic child settlement and creates
no retained membership. Retained-resource blocking is tested in the
model suite. An enclosing async callback may span both rounds, while
each inner child's lifetime must have its own producer ticket.
Low-level helpers remain caller-trusting.

A real adapter cannot wait for arbitrary cleanup under the device
lock. Next investigate safe restart deferral or recovery when the
first inner's cleanup remains outstanding, preserving outer PM and
callback ownership until a confirmed disposition. Keep frame-start
masked. No new MMIO reads or device access.

###### Offline outstanding-cleanup restart after v115

**Kernel constraints.** In Linux `354d0a8ac`
`drivers/base/dd.c`, the debug `goto re_probe` retains the stack,
device lock and outer PM interval. It provides no suspended callback
continuation. Returning from `really_probe` executes outer idle and
puts. Returning EPROBE_DEFER then admits ordinary deferred work and
eventually finishes the callback's device put. A later probe creates
new outer ownership and initializes the debug-remove flag again.

Waiting for global probe completion inside that probe is invalid.
`wait_for_device_probe` waits for probe_count to reach zero, while
the enclosing `driver_probe_device` still contributes to that count.
Do not wait for arbitrary cleanup under the device lock or flush a
worker that depends on the active callback.

**Supplier disposition.** `drivers/base/power/runtime.c`
preactivates current supplier links with get_sync and records a flag
per link. The outer put visits current links. For a removed link,
`drivers/base/core.c::device_link_release_fn` can balance that
preactivation through put_noidle and request supplier idle before the
outer probe returns. The removed link is absent from the outer put
iteration. Never issue an extra outer put for it.

An aggregate outer supplier ticket therefore represents accounting
authority, not continuous supplier PM usage. A continuation needs a
per-link incarnation ledger, with exactly one put owner and independent
idle-child ownership. An additional hold would require its own explicit
admission, lifetime pin and balancing put.

**Model boundary.** The current callback cannot complete while its
attempt remains active. A new scheduled callback cannot enter the
same active attempt. Failed-probe retry requires settled outer PM and
its failure tail. These APIs can pin a suspended interval but cannot
transfer it to a future worker. A generic producer also blocks inner
cleanup, so it cannot impersonate a typed continuation ticket.

**Continuation obligations.** Reserve a persistent record identifying
owner binding, outer record, attempt, invalid inner generation,
original callback and unique continuation worker before publication.
Track publisher, queued state and claimed worker separately. Explicitly
transfer callback authority before the old helper returns. Only the
claimed worker may revalidate the pinned device under device
serialization, confirm old cleanup and resume the second inner.

Cancel only unclaimed queued work with positive removal evidence.
After claim, use cooperative unwind with exact old puts. Unknown
publication, transfer or put disposition stays pinned. Device, driver
and module references and probe-count ownership also need transfer.
No cleanup-wait location or eventual progress is established here.

**Next step.** Model per-link supplier preactivation and transfer of
its put to the release worker for surviving, removed and replaced
links before implementing a resumable probe. Preserve downstream idle
and callback records independently. Keep frame-start masked. No new
MMIO reads or device access.

**Offline replay.** Fifteen deterministic schedules passed under
Apple Clang ASan and UBSan. Six baseline debug scenarios were joined
by four delayed-cleanup runs retaining the original callback, four
unwind/fresh-retry or cancellation runs, and one generic-handoff
refusal control. Issuer return before and after the callback and
withdrawal before restart were separate cuts.

The retained path preserved exact model parent/supplier tickets until
old child completion. Callback completion remained refused while
its attempt was active. The unwind path balanced old PM, preserved
cleanup ownership and refused fresh worker dispatch until the old
debug record and callback settled. New PM received a fresh token.
A generic recovery ticket blocked inner cleanup and could not
authorize the active callback to return.

All puts and child acknowledgments were synthetic. These schedules
establish model admission rules, not a saved kernel continuation,
reliable retry scheduling or a continuous real supplier usage hold.
The existing model suite and saved v115 sequence also passed.

###### Offline per-link supplier ownership after v115

Added a two-entry preactivation ledger with non-reused acquisition
tickets and externally pinned link-incarnation keys. It tracks get
return, captured put reader, unlink, caller claim, release ownership,
worker claim, known usage balance and final worker acknowledgment.
A negative get_sync still creates a put debt.

A caller that captured the link before unlink can finish its put.
Release must wait for get return, reader exit and external proof of
removal synchronization. If the caller balanced the preactivation,
the worker cannot decrement it again. Otherwise it claims the debt.
Separate supplier children retain potential follow-on work, including
the worker's explicit idle request. Unknown disposition permanently
pins the record. A stale acquisition cannot settle a replacement.

Quiet surviving caller-owned preactivation can span debug inner
generations of the same outer attempt. Pending unlink, traversal, put
or uncertainty blocks restart. Full outer completion and cleanup
still require all ledger records and child obligations settled.

**Verification.** Host Apple Clang ASan/UBSan model suite passed with
the saved v115 sequence. New supplier tests passed on ARM64 Linux.
Twelve independent sanitizer schedules cover caller and worker claims,
unlink during get, captured-reader races, replacement, duplicate and
stale tokens, copied owner, uncertainty, capacity/serial exhaustion
and debug-inner retention.

Replayed actual Linux `354d0a8ac` supplier get/put and link-release
functions in 15 cases under ASan and UBSan. Surviving, removed and
replaced links each received exactly one preactivation decrement.
A caller-balanced link's release worker performed no second put.
Negative, zero and positive get results all retained exact balance.

**Limits.** Effects, locks, SRCU confirmation and object pins are
mocked. Additional rpm_active references are outside the preactivation
ledger. A retired acquisition does not certify physical link removal
or safe shutdown. An aggregate outer ticket must not also cause a
second real get for the same acquisition. The ledger records who
owes a put, not a continuous supplier-power hold.

Next investigate a typed suspended continuation using this per-link
ledger, preserving callback and object ownership through publication,
claim, cancellation and final outer unwind. Keep frame-start masked.
No new MMIO reads or device access.

###### Offline typed continuation after v115

**Transfer boundary.** Pinned Linux `354d0a8ac` has no suspended-probe
continuation. In `drivers/base/dd.c`, return from really_probe runs
outer idle and puts; the next wrapper handles deferred admission and
probe_count; the async helper unlocks, logs through the driver pointer
and puts the device. A suspend result needs explicit transfer across
each applicable epilogue before the old helper can return.

Record caller kind. Ordinary driver_probe_device increments probe_count,
while manual device_driver_attach invokes the inner wrapper without
that increment. A continuation cannot blindly inherit a decrement.
Preserve device, driver and module lifetimes independently of IDs.

**Candidate record.** Capture owner binding, outer ID, active attempt,
invalid inner generation, original callback, parent acquisition,
per-link supplier acquisition IDs and a fresh continuation serial.
Reserve before publication. Keep publisher, ownership-transfer,
helper-return and worker-claim acknowledgments separate. A worker
claimed inline cannot resume while its publisher could still perform
the old epilogue. It also cannot wait inline for that publisher to
return. An explicit later wake or requeue mechanism is necessary.

A claimed worker rechecks pinned device and binding state under device
serialization, confirms old inner cleanup and revalidates the required
supplier set. Only then may it resume or unwind. The existing generic
async start and callback completion helpers cannot express this
same-attempt transfer. Ordinary failed-probe retry creates fresh
outer PM ownership instead.

**Per-link authority.** A surviving quiet caller-owned OWED acquisition
can represent an outstanding reference. A removed acquisition may
already be worker-owned, balanced and retired. Retirement establishes
settlement, not a held reference. Missing slots must not be interpreted
as old authority, nor may a replacement link reuse it. Preserve
settlement receipts or explicit history for captured IDs, and acquire
fresh admitted holds where required before any resumed effect.
An empty cleanup predicate alone does not establish supplier power.

**Cancellation and unregister.** Before transfer, canceled unclaimed
work leaves the original caller responsible. After transfer, queued
cancellation must assign final unwind to a specific live actor.
After claim, cancellation is cooperative worker unwind. Unknown
publication, transfer or put disposition stays pinned. Never delete
the only actor able to perform owed puts.

In `drivers/base/dd.c`, driver_detach drains the kernel async domain
and then traverses already-bound devices. A continuation moved to
another queue before binding can escape both. Its registry therefore
needs admission closure, drain and cancellation integrated with driver
unregister before module bookkeeping and driver kobject release in
`drivers/base/bus.c`. An object reference alone is insufficient to
prevent stale activation.

**Next model step.** Add a typed continuation record with separate
publication, transfer and old-helper-return acknowledgments. Begin
with resume refusal and cooperative unwind, including per-link
surviving, removed and replaced acquisition receipts, caller-specific
probe-count accounting and unregister closure. Establish the later
wake protocol before claiming eventual restart. Keep frame-start
masked. No new MMIO reads or device access.

**Offline replay.** Eleven deterministic boundary schedules passed
under Apple Clang ASan and UBSan. Eight retained-callback runs varied
surviving or removed supplier acquisition, withdrawal and issuer-return
order during delayed cleanup. Two future-callback controls exercised
confirmed no-call and delivered work. A final uncertain-ledger case
kept the outer record pinned.

The original callback could not complete its active attempt, and a
future generic callback could not start that same attempt. Removed-link
settlement allowed debug-next admission without leaving a supplier
usage hold; the existing outer-get helper then refused new acquisition
after the first inner round. That admission is not evidence that
required hardware suppliers remain powered.

All completion, PM and link outcomes were synthetic. The replay tests
existing API boundaries, not an implemented continuation or kernel
suspend result. The full model suite and saved v115 sequence passed.

###### Offline continuation ownership after v115

Added a typed continuation record capturing outer attempt, invalid
first inner, original callback, parent and supplier acquisition IDs.
Scheduling publication, ownership transfer, old-helper return and
worker claim are separate transitions. Inline claim never authorizes
execution before the remaining acknowledgments. A valid worker can
resume the same outer attempt and allocate its second inner without
retiring or duplicating the original PM debts.

Resume validates the captured parent token and surviving quiet
supplier references. Removed, replaced or retired acquisitions refuse
resume. Settlement receipts must be captured before ledger retirement.
Actor-checked caller PM wrappers reject stale actors, while release
workers retain separate per-link put authority.

Cancellation before transfer preserves original caller unwind after
positive cancellation or early-worker return. After transfer it
requires an explicit worker or canceling actor. A resumed worker can
transition to cooperative unwind of its current inner, including
second-inner failure. Unknown dispatch, transfer or completion remains
pinned. Final completion requires settled PM and children, supplier
receipts and caller-specific probe-count disposition.

Registry close refuses new continuation/probe admission and marks
old work for cancellation. Drain includes outstanding original async
issuers after typed callback completion. Closure remains persistent
for this owner. An explicit new registration protocol would be needed
to reopen it.

**Verification.** Host Apple Clang ASan/UBSan model suite passed with
the saved v115 sequence. New continuation tests passed on ARM64
Linux. All 120 orders of publication, worker claim, transfer,
old-helper return and cancellation passed with explicit final recovery.
Twelve scenarios cover counted and uncounted disposition, publication
refusal/uncertainty, cancellation on either side of transfer, early
worker return, removed supplier receipts, closed unregister and
second-inner failure. Twelve independently written sanitizer scenarios
also passed. Wrong count acknowledgments and stale actor/binding IDs
were refused.

**Limits.** This is an offline model, not Linux continuation integration.
Object pins, callback-return and final-reference acknowledgments,
required supplier topology and probe-count receipts are synthetic
adapter evidence. The raw accounting helpers remain callable and
must not bypass the typed protocol. The registry covers one physical
owner; real unregister must close/drain every affected owner before
driver/module release. Manual attach still needs a caller adapter
rather than assuming an async callback exists.

The event tests explicitly perform final recovery calls. They do
not prove a missed or early notification is eventually delivered
again. Next investigate and model the later wake/requeue protocol
and driver-wide owner registry, then replay suspend-result propagation
through the real caller epilogues. Keep frame-start masked. No new
MMIO reads or device access.

###### Offline wake and driver registry after v115

**Delivery source.** Linux `354d0a8ac`
`kernel/workqueue.c::queue_work_on` can coalesce a request already
pending and can refuse disabled work. Its boolean result cannot alone
prove another callback will execute. `mod_delayed_work_on` reports
whether work was previously pending; false can describe idle work
newly queued. Neither result certifies completion or caller ownership.

Work processing clears pending before invoking the callback. A new
event during execution can arrange another delivery, but the
continuation needs a durable readiness record and queue-state
handshake. Record readiness under common serialization for transfer,
old-helper return, child completion, cancellation and unregister.
Worker inspection and its park/finish decision must use that same
serialization so an event cannot vanish between inspection and exit.
Do not rely on the memory-order guarantee of a successful queue call
for a coalesced request.

An early claimed worker cannot wait inline for its own publisher.
It must leave a durable demand for later wake or requeue. A false
queue result with disabled work cannot be treated as existing
coverage. Keep ownership pinned and assign explicit recovery/unwind
rather than deleting the sole executor. Queue cancellation, close
and disable must exclude new producers before drain. No arbitrary
wait or flush under device, parent or owner locks is justified here.

**Driver-wide coverage.** Initialize a non-reused driver registration
epoch before bus-list publication in `drivers/base/bus.c`.
Atomically enroll issuers and physical owners before match, probe or
continuation scheduling can publish work. Closing must race admission
under the same registry serialization. Already admitted issuers remain
visible through the unlock-to-publication interval and final handoff.
A continuation cannot first become visible and enroll afterwards.

Close admission before normal unregister and error rollback drain.
This includes module-link failure, which detaches before delisting,
driver-group failure, manual attach and direct bind. The existing
`driver_detach` async drain and bound-device enumeration miss an
unbound continuation moved to a separate queue. Registry closure must
not use that list as its membership source.

Pin enrolled owners under the registry lock, release it, then close
and unwind each owner. Drain outside registry, device and parent
locks. Check the same closed epoch, settled issuers and empty
continuation registry before final driver/module release. A new
registration uses a fresh epoch even if the driver pointer is reused.
Device-side PM before driver selection still needs the physical-owner
gate independently of this registry.

**Next step.** Model durable readiness, queued/running delivery and
publisher acknowledgments together with driver-epoch admission and
owner enrollment. Cover early delivery, coalescing, disable,
cancellation and close while issuers can still publish. Require a
concrete later executor before claiming eventual restart.
Keep frame-start masked. No new MMIO reads or device access.

**Offline replay.** Sixty admissible readiness event orders and three
wake/requeue controls passed under Apple Clang ASan and UBSan using
the extracted `queue_work_on` body with mocked pending, disabled and
dispatch state. A missing readiness kick left the callback and outer
attempt pinned. The private candidate recorded readiness changes and
requested delivery again, handling pending coalescing and events
arriving during an executing worker. Disabled work returned false
without a pending callback.

Six registry schedules passed under sanitizers across three modeled
owners. Bound-list-only close missed unbound continuations. A
publication-before-enrollment control falsely reported an empty drain.
The candidate handshake assumed serialized enrollment before
visibility, closed all enrolled owners and waited for publisher and
original async-issuer acknowledgments.

These candidates live only in private replay harnesses. Readiness
locking, actual worker delivery, object pins and registry coverage
are simulated. The finite event tests explicitly dispatch queued
work and do not establish scheduler fairness, a real recovery actor
or global progress. The production model has not gained wake/requeue
or a driver-wide registry in this investigation. Its full suite and
the saved v115 sequence also passed.

###### Offline wake and registry models after v115

Added durable wake ownership with readiness epochs, separate queue
publishers, queued delivery and running inspection tokens. Transfer,
old-helper return and cancellation wrappers notify atomically with
their state changes. Later child or prerequisite completion also
requires durable notification. Work arriving early cannot act before
continuation handoff, and final completion waits for wake release.

New, coalesced and no-delivery results require distinct evidence.
An old queued delivery and a new delivery may both execute before the
new queue publication ACK. Both are recorded without creating a
phantom future delivery. Events during execution retain later demand.
Disabled work needs confirmed queue quiescence and an explicit
recovery executor. Wake closure also cancels the continuation, so
checking the wake-ready predicate cannot be bypassed to resume.
Unknown queue outcomes remain pinned.

Added a driver-wide registry epoch with atomic issuer admission and
owner enrollment before publication. Typed continuation reservation
requires that enrollment. Closing rejects new admission. Snapshot
borrowing is exclusive and ends only after off-lock owner use.
The owner-close composition also notifies active wake delivery.
Registry drain includes original async issuers and delayed registry
publisher acknowledgments, retaining physical cleanup pins until
registry retirement.

**Checks.** Full host Apple Clang ASan/UBSan model suite passed with
the saved v115 sequence. New wake, registry and combined delivery
tests passed on ARM64 Linux. Ten wake schedules cover early callbacks,
coalescing, pending-to-running races, running requeue, disabled recovery,
uncertain outcomes and exhaustion. Six registry schedules cover
multiple unbound owners, delayed issuers, admission-close races,
copied/stale epochs, exclusive snapshots, uncertainty and capacity.
Three combined tests exercise successful per-link PM continuation,
publication ACK before or after delivery, and unregister while wake
delivery is pending. Late original issuer return blocks drain.

**Bounds and integration.** The registry permits four owners and eight
issuers, with one driver epoch per physical owner until retirement.
A quiescent failed owner cannot yet migrate to a competing open
driver registry. Registry closure does not automatically reopen old
physical-owner admission on re-registration.

Object pins, admission locks, queue disposition and actual future
execution are synthetic model evidence. The tests explicitly deliver
work and do not prove scheduler fairness or hardware behavior.
Real kernel adapters must enroll all manual, direct-bind, asynchronous
and rollback issuers, notify every readiness change and suppress old
epilogues after continuation transfer. Raw APIs remain caller-trusting.

Next replay real queue and unregister paths with these typed helpers
and investigate quiescent owner migration across driver epochs before
claiming general competing-driver coverage. Keep frame-start masked.
No new MMIO reads or device access.

###### Offline real queue and unregister after v115

**Queue replay.** Replayed the unchanged Linux `354d0a8ac`
`kernel/workqueue.c::queue_work_on` body with typed wake,
continuation and PM helpers. All 120 event orders and four additional
delivery controls passed twice under Apple Clang ASan and UBSan.
Controls cover disabled recovery, confirmed cancellation recovery,
old and new deliveries both executing before publisher ACK, and
requeue during an executing handler.

Typed classification uses mock evidence of pending and disabled
state beyond the raw return value. PM balance, supplier receipts and
wake drain precede continuation completion. IRQ state, pool queueing
and dispatch are mocks. Pending-clear before callback is modeled from
source, rather than executing the full process_one_work function.
Cancellation is positive injected evidence, not execution of
cancel_work_sync. These schedules do not prove actual dispatch or
eventual wake delivery.

**Unregister replay.** Replayed unchanged driver_unregister,
bus_remove_driver and driver_detach from `drivers/base/driver.c`,
`bus.c` and `dd.c` in 16 sanitizer schedules. A typed external
preflight closed, drained and retired the driver registry before
entering the void unregister path. It included unbound continuations,
pending wake delivery, delayed original issuers and a late admission
attempt. Registry closure refused the late issuer. Delayed ACKs kept
drain incomplete until explicitly supplied.

Without preflight, bound-device traversal missed two unbound
continuations, or three with injected late admission. The simulated
module release boundary observed those live records. The negative
control performed no real destruction and cleaned its records
afterward. The positive module-release stub only asserted that the
registry had already retired. It did not secretly pause or suppress
release inside the unchanged void function.

Bound driver release, async_synchronize_full, object puts and module
bookkeeping were mocked. This replay does not validate bound-teardown
PM or a real async drain. Actual adapters must either defer unregister
entry until preflight completes or explicitly modify its lifecycle
contract. They must not treat a closed registry as already drained.
Registration-error rollback still needs separate integration.

**Delayed-work controls.** Four additional sanitizer controls execute
the actual mod_delayed_work_on body with injected pending and disabled
helpers. Its return described prior pending state, not completion or
a guaranteed new executor. These controls do not establish that all
mock state combinations are concurrently reachable, and do not
compose delayed work with the typed wake model.

The full current model suite and saved v115 sequence passed.
Next integrate and replay the external unregister preflight across
normal and failed registration, preserving real lifetime pins, then
address quiescent owner migration between driver epochs. Keep
frame-start masked. No new MMIO reads or device access.

###### Offline failed registration controller after v115

Added a typed rollback controller spanning fatal error detection,
registry closure, spawned-issuer drain, one native cleanup invocation
and final registration-caller return. Optional explicit handoff of
the caller's own admission ticket avoids self-wait. Other publishers
remain independently visible. The registry cannot retire while its
rollback controller is active.

The module-link plan detaches before delist. The driver-group plan
delists before detach and has distinct module/reference drops.
Cleanup entry precedes the whole native invocation, including
attribute callbacks before the first listed group-error receipt.
Ordered receipts follow confirmed native operations. Return ACK
requires the complete plan, and finish retires the registry only
after that ACK. Unknown dispositions remain pinned.

**Model checks.** Full host Apple Clang ASan/UBSan suite passed with
the saved v115 sequence. New rollback tests passed on ARM64 Linux.
Eleven independent scenarios cover early none/bus/kobject cleanup,
attach traversal error, module/group pending callbacks, late issuers,
caller handoff, duplicate/incorrect cleanup receipts, stale/copied
records, uncertainty and counter exhaustion. Cleanup entry remained
refused until all required acknowledgments arrived.

**Source replay.** Thirty-two sanitizer schedules used selected Linux
`354d0a8ac` driver registration and detach functions, with in-memory
hooks at module-link and driver-group error boundaries plus native
operation receipts. Closure preceded native cleanup, refused late
admission and waited for delayed original async issuers. Caller
lifetime was either separate or explicitly handed off. The registry
remained closed through the real source return and retired afterward.

**Source distinctions.** Missing bus/allocation/kobject errors precede
publication and require different acquired-resource cleanup. An
attach traversal error skips native detach; ordinary match/probe
errors are generally ignored by __driver_attach rather than taking
that branch. Logged bus drv_groups or bind-attribute errors return
success and are not fatal rollback sites.

**Limits.** Effects, locks, object/module pins, async drain and cleanup
acknowledgments are mocked. Hooks synchronously perform model actions
and do not establish that production may wait at these error labels.
A real adapter needs a legal wait/deferral protocol and retained caller
state. It must reserve rollback capacity before effects or keep
explicit recovery ownership on refusal, not run untyped cleanup.
Bound-driver teardown PM and every native callback are outside the
ordered-action abstraction.

Next investigate a safe execution context for delayed rollback,
including caller lifetime and return propagation, then address
quiescent owner migration across driver epochs. Keep frame-start
masked. No new MMIO reads or device access.

###### Offline delayed rollback after v115

**Decision.** Delay the drain inside an audited synchronous registration
call. Keep native cleanup and error return on the original task. Reject
unsupported contexts before publication. A worker cannot return an error
to an already departed caller.

**Caller contract.** On Linux `354d0a8ac` the platform registration
wrapper (drivers/base/platform.c, 988–996) passes through driver_register.
The MIPI DSI wrapper (drivers/gpu/drm/drm_mipi_dsi.c, 2044–2058) also
passes registration status back. The reviewed Malibu PHY, DSI bridge,
DC9400 and panel use generated init wrappers. None supplies driver
groups, so driver-group failure is a generic control. Module-link
creation can fail after attach (drivers/base/module.c, 33–91).
The model's MODULEPUT receipt denotes module_remove_driver unlinking
sysfs links. It provides no module lifetime pin.

Negative module init can reach free_module even with an extra private
reference (kernel/module/main.c, 3117–3134 and 3206–3220). Preserve
the original errno at the registration boundary, including -EEXIST
which the loader separately maps to -EBUSY. A positive init result can
still take the live path. Built-in init memory reclamation after
async_synchronize_full (init/main.c) also requires private work to
have stopped using init storage.

**Proposed adapter protocol.**

1. Before effects, reserve durable state and an independent drain path.
   Check the caller can sleep and prove progress of every dependency.
   Hold driver, callback code, owner storage and acquired resources
   through their respective last uses. Keep init on the stack.
2. On fatal failure save the exact error, cleanup site and epoch.
   Transfer only the caller's own issuer, close admission and start
   cancellation/drain outside locks. No worker may use borrowed stack
   state beyond the join. Keep pending publishers independently counted.
3. Wait outside registry, parent and device locks. Check the matching
   attempt and actual drain predicate, including early delivery. Join
   the final worker use separately unless signaling is provably its last
   use. Never release on timeout, signal interruption or uncertain
   dispatch. Without independent progress this can hang registration,
   so an unproved context must be excluded up front.
4. Execute the native cleanup plan exactly once on the caller. Confirm
   reader exclusion before releasing private state. After the inner
   registration function returns, an outer live adapter acknowledges
   return and retires the epoch before handing the saved error back to
   the init caller. No callback into departed init code is required.

**Two independent hazards.** driver_detach may wait for all registered
async work (drivers/base/dd.c, 1420–1421). Such an async caller remains
pending until return (kernel/async.c, 129–139, 282–297). Sending detach
to a worker and waiting for it still cycles. Exclude dependent queues,
counted probe barriers and iterator self-waits as well.

The driver klist has no object get/put hooks (drivers/base/bus.c, 990).
A reader may already hold a node before match or admission, including
a caller later denied. Module-link and attach cleanup use klist_del,
which can return with readers outstanding. Group cleanup uses blocking
klist_remove (lib/klist.c, 224–257). Registry drain alone cannot prove
iterator exit. Require protection from before lookup through iterator
release and a post-delist reader join or equivalent lifetime proof
before private release. This is a separate adapter obligation.

**Offline evidence.** Apple Clang ASan/UBSan passed 64 threaded schedules
with selected registration and detach bodies, injected failure hooks
and typed rollback. Module-link -EIO and driver-group -ENOSPC survived
early completion or delayed delivery with a wrong-ticket wake. Each
schedule deliberately held the worker past its drain signal. The caller
observed a drained registry before worker last use, then joined before
native cleanup. Separate platform wrapper replays passed 20 joined
cases and 60 negative controls. Premature errno and -EINPROGRESS
triggered 48 predecessor unregister calls while failure was pending.
False success let registration report success. Bulk is a generic API
control. The full sanitized host suite passed with saved v115 input.

These are userspace replays with mocked kernel operations, reference
pins and scheduling dependencies. They do not prove kernel progress,
lock ordering or a live hardware path. Next model a distinct final-use
join and saved result at the outer boundary, then exercise outstanding
list readers. Keep frame-start masked. No new MMIO reads or device access.

###### Offline worker join and error return after v115

Extended the rollback controller with a saved failure result and an
optional worker ticket allocated before caller handoff. An inline
attempt has no worker. Delayed cleanup requires three ordered receipts
for the same attempt and worker. The worker signals after registry
drain, records its last use, then the original caller confirms join.
Cleanup still checks registry drain. The controller rejects an inner
return that differs from the original failure and keeps the registry
pinned on that mismatch. Successful retirement delivers the saved
errno to the outer caller exactly once.

The host suite passed under Apple Clang ASan/UBSan with saved v115
input. Both rollback tests also passed on ARM64 Linux. The 720 orders
of signal, last use, join, cleanup entry, return and finish used an
empty native plan. Separate cases covered pending issuers, caller
handoff, ordered native operations, stale and copied records, uncertain
outcomes, unchanged output on refusal and ticket exhaustion.

The private threaded replay passed 64 schedules with selected Linux
`354d0a8ac` registration and detach bodies. Hooks captured the
original module-link or driver-group error. Cleanup stayed blocked
through the drain signal and final worker use until the caller joined.
The outer result matched -EIO or -ENOSPC. Native effects and kernel
pins remain mocked. The serialized model trusts the adapter to supply
authentic receipts and a legal wait context.

Next check readers holding a driver-list node across admission closure
and delist before private storage release. Keep frame-start masked.
No new MMIO reads or device access.

###### Offline driver list reader lifetime after v115

**Decision.** Treat activation permission, driver-list lifetime and
private storage release as separate obligations. Prefer a publication
pin and an explicit terminal-use acknowledgment for the next offline
model. This requires driver-core cooperation. A DSI0 probe hook alone
cannot observe all readers.

**What escapes admission.** In Linux `354d0a8ac`, drivers/base/bus.c
455–465 and 486–504, next_driver reads the containing driver_private
before callback dispatch. Even after an error the loop evaluates the
next lookup before testing the previous result. A new node can remain
borrowed until iterator exit without any callback. Device attach
matches before probing (drivers/base/dd.c 989–1026). A denied match
still needs storage protection. Close activation before match and
account separately for already started callbacks and escaped work.

Head traversal skips dead nodes. A supplied start first dereferences
`start->p`, then klist_iter_init_node can acquire a dead node with
nonzero count (lib/klist.c 280–286, 375–405). This cursor positions
the walk. It does not imply a match. Require a live external reference
before accessing the start pointer, serialize start admission with
withdrawal and retain protection through advance or exit. Include
in-flight attempts that have not yet acquired a node.

**Where to interpose.** For attach traversal and module-link failures,
bus.c 797–805 uses nonwaiting klist_del before kobject_put. Module
failure detaches while still listed. Readers arriving after close but
before delist must remain protected even though activation is denied.
Group rollback and normal removal (827–842) use klist_remove before
detach. Preserve each native order. In both paths require a gate
*before dispatching* the potentially final kobject_put. The existing
rollback step is a receipt after the operation and cannot authorize
it safely. KOBJ records put return, not proof of destruction.

**Two approaches.** The current bus driver list has null lifetime
hooks (bus.c 990). With blocking removal, the final release wakes
the waiter before clearing the node under the list lock (lib/klist.c
183–221, 238–258). A subsequent acquire/release of that same live
list lock can join the final locked access with these null hooks.
It cannot turn a nonwaiting delete into a drain. Never delete twice.
Changing the nonwaiting paths to blocking removal would also require
proving no self-wait, lock cycle or outstanding explicit start.

Alternatively, model one private-storage hold before publication and
one terminal acknowledgment after the last node access. The klist
get hook runs at initialization and its put hook runs on the terminal
drop outside the lock (108–115, 209–221, 333–364, 375–405). They are
not per-callback counts. A separately pinned record can signal final
use after all accesses, or require an independent join if the hook
still uses the storage. The terminal path must never wait for the
remover. Keep the original private reference until the gate passes.
Real hooks affect the whole bus. No such hooks were installed.

A sleepable traversal guard would need to span lookup through iterator
exit, with new starts excluded and a grace period after delist. A
reader may itself register a driver. Waiting directly or indirectly
for its own grace period is forbidden (include/linux/srcu.h 278–293).
Exclude dependent callers before publication. Do not wait holding
device, parent, registry or list locks needed by readers.

**Other exposure.** Driver name lookup requires independent exclusion
through last use (bus.c 1398–1428). The kobject can join its kset
before directory creation fails and before list publication
(lib/kobject.c 227–244). Early kobject failure therefore needs its
own lookup check. Cover sysfs callbacks, retained driver pointers,
nested device walks and async publication separately. The kobject
release callback frees driver_private (bus.c 134–140) and cleanup can
be delayed (lib/kobject.c 663–721). Keep driver and module lifetime
proof separate from node lifetime.

**Private ASan/UBSan replays.** Six schedules ran the pinned bus walk
and next_driver with mocked cursors and the current rollback helpers.
Two error-stop cases reached the KOBJ boundary with a node held and
zero callbacks on that node. Both withheld the put until exit. The
other cases covered denied activation and explicit start, with closure
before or during acquisition.

Thirty-two klist schedules used null hooks, zero to three held cursors,
optional explicit start, advance or exit, and delete or blocking
removal. In twelve forced interleavings the waiter returned before the
final node clear. The lock rendezvous observed the clear. Another 32
schedules installed synthetic hooks. Each saw one publication and one
terminal put. In twelve cases the harness deliberately delayed the
terminal acknowledgment past the lock rendezvous. These are ordering
controls with mocked kernel primitives and live storage throughout.
They establish neither real scheduling reachability nor a kernel bug.

Next add a typed pre-put gate with separate start, delist and final-use
evidence. Retain the saved error and worker join across that pause.
Keep frame-start masked. No new MMIO reads or device access.

###### Offline driver list pre-release checks after v115

The failed-registration model now tracks publication and up to eight
independent reader tickets per registry. Explicit starts close with
admission. Head traversal remains possible until delist return or
terminal acknowledgment, whichever comes first. Reader lifetime is
independent of the worker join and can span native cleanup entry.

A one-shot check before dropping the private reference requires the
correct cleanup position, independent lookup closure and no remaining
readers. Published sites additionally require both delist return and
final node use. The terminal hook may complete inside delist. Early
kobject failure requires lookup confirmation without a list node.
Raw receipts cannot skip dispatch checks. The saved errno remains
pinned through the pause and is delivered once after retirement.

**Tests.** All 120 orders of delist return, terminal acknowledgment,
explicit-start exit, head exit and lookup closure ran with inline and
joined cleanup. The 240 schedules plus capacity and uncertain-drop
tests passed under Apple Clang ASan/UBSan and ARM64 Linux, as did
the 720 join permutations and 11 rollback schedules. The full host
suite passed with the saved v115 sequence.

Six private Linux `354d0a8ac` bus traversal replays held a ticket at
delist, including two callback-free advances after predecessor error.
All blocked premature release. The 64 threaded registration replays
preserved caller join, operation order and exact error delivery.

**Limits.** Cursor protection, final use and independent lookup closure
are adapter evidence. Kernel locks, scheduling and real pins remain
unverified. The publication protocol here covers failure rollback.
Normal unregister still needs integration. Next trace how to exclude
name lookups and drain retained users before accepting the independent
lookup receipt. Keep frame-start masked. No new MMIO reads or device access.

###### Offline driver name lookup closure after v115

**Decision.** Separate three questions. Can a new lookup reach this
particular object? Can an earlier lookup still return it or pass it to
another user? Can a second registration reuse its name? A single
negative search answers none of these reliably. Keep the existing
lookup acknowledgment external until the adapter can prove all three
conditions for the right bus and registration epoch.

**Source scope.** At Linux `354d0a8ac` a scan found 17 direct
driver_find calls across 12 C files. The generic duplicate check in
drivers/base/driver.c 167–176 can reach the reviewed names. No direct
retaining consumer was found for the reviewed Grizzly drivers. The
two explicit platform lookups in drivers/gpu/drm/panthor/panthor_hw.c
88–107 use a different name and pass the result into a device walk.
As a separate example, drivers/s390/net/smsgiucv_app.c 160–168 and
net/iucv/iucv.c 84–108 pass a driver into a device field. These are
coverage examples. An exported API also admits callers outside this
source inventory.

**Publication and withdrawal.** drivers/base/bus.c 753–761 assigns
the private pointer and adds the kobject before driver-list insertion.
In lib/kobject.c 174–195, 210–255 and 908–924, kset join, leave and
name selection serialize on the same list lock. Search tries a
temporary reference on the first matching entry and stops even if
the reference is already zero. A completed leave excludes a later
selection of that incarnation, assuming no rejoin. It cannot revoke a
selection already made. driver_find drops the temporary reference
before returning the driver and requires caller lifetime protection
(bus.c 1398–1428). A bus reference or a momentary reference count
does not measure retained users.

Distinguish these outcomes using the registration path itself.

- Before publication, require evidence that no join occurred. A failed
  directory creation can instead have joined and then left internally.
  Drain possible borrowers in that case. Never repeat deletion on a
  failed add. If the two failure cases cannot be distinguished, cover
  the whole add window and require lookup drain on either result.
- Following successful add, native rollback and removal normally drop
  the reference (bus.c 797–805 and 827–842). Waiting for automatic
  kset removal before that drop can wait for the very action being
  gated. Cleanup can also be delayed (lib/kobject.c 663–721).
  A candidate core change is one explicit kobject_del while retaining
  the original reference, after required native detach and link
  cleanup. It removes sysfs before kset leave and drops the parent
  reference (586–629). Audit callback and event ordering first. A
  driver-local alternative needs complete independent exclusion held
  through actual withdrawal, including any delayed cleanup.

**Proposed ownership checks.**

1. Reserve the stable bus incarnation and effective name before the
   duplicate check, with a non-reused attempt identity. Account for
   slash becoming exclamation mark (lib/kobject.c 278–294). Give the
   registering caller its own duplicate-check path. Competing attempts
   must see busy while the name is reserved. A fabricated miss lets
   driver_register proceed to bus_add_driver.
2. Before search, reserve an issuer under the same exclusion used to
   close lookup admission. Cover any search already pending at first
   publication, including one that began while the name was absent.
   Either serialize those searches against publication or track them
   in a persistent bus/name record. Keep the original storage and
   code live. Account for misses and aborts through their final use.
3. On a hit, keep the issuer through pointer return and last direct
   use. Transfer or split ownership into exact retained-user tickets
   before exposing pointers to children. A late hit after close can
   unwind under its existing ticket. Refuse new work. Never release
   the parent first. Require final-use receipts for every child,
   including cancellation or queued work. Pin unknown dispositions.
4. Close new admissions before teardown. Stop users of mutable state
   before dismantling that state. Require confirmed withdrawal or
   equivalent durable exclusion, no pending issuers and no retained
   users before accepting lookup closure. Keep the name busy through
   caller return, epoch retirement and confirmed withdrawal. Never
   wait under the kset spinlock or for the current callback itself.
   Preserve the separate driver-list, worker join and error checks.

Sysfs is a separate producer. Attribute handlers use the private
driver directly (bus.c 105–127). Kernfs deactivation drains active
callbacks (fs/kernfs/dir.c 508–547 and 1557–1579). Work they pass to
other tasks needs its own lifetime. A name gate alone cannot replace
this check or cover callers that never participate.

**Offline evidence.** Private Apple Clang ASan/UBSan replays exercised
the pinned kset_find_obj and driver_find bodies in 120 combinations
plus zero-reference and missing-bus controls. Some miss cases follow
equivalent paths. A hit survived withdrawal at list unlock. A fresh
raw search still found a published name when only the external gate
closed. Sixteen driver_register controls varied effective-name alias,
mock lookup presence and zero to three retained users. A miss reached
the mocked add, which deliberately failed before effects. The proposed
busy check blocked competing attempts through rollback and preserved
the original error. The harness supplied withdrawal and final-use
evidence. All storage stayed live. No real lock, drain, callback
coverage or kernel scheduling guarantee was tested.

Next replace the opaque lookup receipt in the offline model with
publication disposition, issuer and retained-user tracking, and a
same-name reuse guard. Keep frame-start masked. No new MMIO reads
or device access.

###### Offline driver name ownership after v115

The failed-registration model now checks three conditions. Closing
the registry or withdrawing the name stops new searches and pointer
transfers. An admitted search can report a late hit, but every
search and retained user must finish before the private reference
drop. The effective name remains reserved on that bus until the
original caller returns and the epoch retires. Raw retirement cannot
discard a reservation. The model checks storage release separately
from worker join and preserves the original error.

The shared table binds each reservation to the registry address,
epoch and a non-reused table identity. A never-exposed name and a
withdrawn name are distinct. A transiently published name needs a
withdrawal receipt even on early kobject failure. The table also
covers effective-name aliases and refuses overlong keys and exhausted
capacity.

Apple Clang ASan/UBSan passed the full host suite with saved v115
input. New tests covered 240 inline and delayed transient lookup
orders, both orders of child completion and withdrawal on a listed
driver, late hits, aliases, equal numeric epochs on different
registries, stale tickets, uncertain cleanup and capacity limits.
ARM64 Linux passed the lookup, reader, rollback and join suites.

A private sanitizer replay used the pinned Linux `354d0a8ac`
driver_find and kset_find_obj bodies in 120 combinations plus two
controls. Closure at eight boundaries exercised pending return,
transfer and last use. The harness kept storage live and simulated
locks and withdrawal. A raw lookup outside the model could still
find a published name. Real integration requires a common namespace
and complete caller coverage.

Next examine how to interpose before publication and duplicate
detection without blocking the registering caller itself. Normal
unregister and sysfs work still need separate coverage. Keep
frame-start masked. No new MMIO reads or device access.

###### Offline registration and duplicate detection after v115

**Decision.** Give the original registration invocation a one-use
presence check. It ignores only its own reservation. Any matching
native entry still counts as busy. The caller never needs an ordinary
lookup ticket for its own name or a wait on its own completion.

**Pinned Linux paths.** At `354d0a8ac`, drivers/base/driver.c 150–186
uses driver_find only to decide whether to return -EBUSY. The next
call is bus_add_driver. That function assigns the private pointer and
adds the kobject before list insertion, attach and module links
(drivers/base/bus.c 732–808). Driver groups can still fail after bus
add succeeds. The add event and deferred-probe timeout extension also
precede return. Registration must tolerate callbacks in this interval.

In lib/kobject.c 174–195 and 227–255, kset join precedes directory
creation. A failed create can leave the kset internally. A lookup
miss alone cannot certify absence. kset_find_obj (908–924) stops on
the first matching name even when it cannot acquire a reference.
bus_to_subsys can also fail. Its reference keeps the subsystem alive
while bus_unregister separately unregisters the driver kset (bus.c
60–85, 1028–1048). Require an active bus incarnation and stable kset
through check and add. Exclude teardown and name mutation. Generic
kobject_rename requires external coordination (lib/kobject.c 465–473,
510–525).

**Proposed adapter.**

1. Before duplicate detection reserve the effective bus/name, check
   and rollback capacity, and a distinct invocation identity. Bind it
   to the persistent registry, epoch, reservation, driver and pinned
   bus incarnation. An ordinary contender, even a nested callback on
   the same task with the same driver, gets busy. Name or task equality
   never grants caller authority. Refuse missing capacity separately.
2. Mark the check in flight under brief namespace exclusion. Pass the
   invocation only at the duplicate call site. Outside that exclusion,
   compare the stable effective name under the driver kset list lock.
   Return presence only, retaining no driver pointer. Count even a
   matching zero-reference entry as busy. Missing or changing state
   cannot authorize add. Preserve the native error where known.
3. Revalidate the exact attempt and name after dropping the list lock.
   Consume the result once. Only confirmed absence permits one add.
   Keep the reservation across this gap and require every writer to
   participate. Do not hold either lock over sysfs, probe, event
   dispatch, rollback or waits. A competing registration cannot be
   converted into a synthetic lookup miss.
4. Track possible kset exposure separately from public readiness.
   Before the add can expose storage, arm withdrawal accounting.
   Permit separately admitted attach work while ordinary lookups and
   new retained users remain closed. Publish readiness only on the
   successful outer path with no close pending. Check consumers that
   may expect lookup during probe or the add event before integration.
   On failure use the actual acquired-resource plan, including internal
   leave after transient exposure. Preserve downstream -EEXIST.
5. Latch a concurrent close request and stop fresh admission. Let only
   the owning invocation settle its check or dispatched add. Before
   dispatch a canceled attempt can unwind without add. After dispatch
   consume the real result and atomically transfer the caller to the
   matching failure plan or, on success, to normal unregister. Keep
   the name busy throughout. Unknown outcomes stay pinned.

**Model boundary.** Controls against `309182d` confirmed that a reserved
name cannot use ordinary lookup, but exposure currently enables lookup
before list publication. Raw registry close prevents rollback begin,
which requires OPEN, while the reservation blocks raw retirement.
Conversely an untracked duplicate check cannot prevent early rollback
finish. An adapter needs an explicit in-flight record and a close
request distinct from final registry closure.

**Private Apple Clang ASan/UBSan replays.** Thirty cases ran the
pinned driver_register and bus_add_driver bodies with a synthetic
presence check and current name table. The harness rejected copied
and repeated check attempts and tested competing reservations at
182 points, including aliased names. Native error controls preserved
-EINVAL, -EBUSY, -ENOMEM, -EEXIST and -EIO. Successful attempts kept
the reservation.

A separate 67-case replay injected cancellation around the check and
add. It produced 35 pre-dispatch aborts using a synthetic -ECANCELED,
28 native failures and four successes requiring normal unregister.
Some early outcomes repeat across parameters. These are serialized
harness decisions. Real namespace locking, consumer compatibility,
module pins and successful unregister were not exercised.

Next implement the invocation-bound check, provisional publication and
close handoff in the offline model. Keep frame-start masked. No new
MMIO reads or device access.

###### Offline registration ownership after v115

The [model](bringup/dc9x00-registration-model.h) implements the
[duplicate check protocol](#offline-registration-and-duplicate-detection-after-v115).
The registering caller reserves the effective name and owns one check
and one dispatch. Provisional list insertion permits attach work while
ordinary name lookup remains closed. A head walker that can still see
the list node must account for its borrow even during closure.

Cancellation before dispatch waits for any check result. A duplicate
keeps -EBUSY. A confirmed miss with cancellation unwinds with -ECANCELED.
After dispatch the caller reports the actual outcome. Failure transfers
to rollback with room reserved for its worker. A refused transfer pins
the failure for an identical retry. Success with cancellation keeps
the live registration closed to new admission and requires normal
unregister. The model deliberately retains that ownership.

All 25 host tests passed under Clang ASan and UBSan including replay of
the saved v115 acquisitions. The [registration test](bringup/test-dc9x00-registration.c)
checks 5,040 permutations of seven events, plus error, identity,
withdrawal, blocked handoff and exhaustion controls. Registration,
lookup, pre-release, rollback and join also passed as static ARM64
Linux binaries. A private replay of driver_register and bus_add_driver
at Linux 354d0a8ac399 passed 30 schedules with 182 nested conflicts
under both sanitizers. The duplicate oracle and resource callbacks
were simulated.

These serialized checks assume a shared namespace lock, stable object
pins and coverage of all writers. Next replay normal unregister and
audit registration-time lookup consumers before kernel integration.
Frame-start remains masked. No new MMIO reads or device access.

###### Offline normal unregister after v115

**Decision.** After cancellation races a successful add, keep the name
busy and transfer the live driver to one normal unregister owner. Never
repeat registration rollback. Keep the owner independent of driver
private storage. A void return alone cannot authorize reuse.

**Lookup audit.** At Linux 354d0a8ac399, 17 direct driver_find calls
appear in tracked C and header sources. Only drivers/base/driver.c:167
needs the synchronous duplicate check identified here. The other 16
serve control paths, trace callbacks, configfs, media and s390. Avoid a
global change to lookup semantics. For example, Panthor trace setup can
fail on a miss and the s390 IUCV path stores a driver pointer. The
temporary reference in drivers/base/bus.c:1409-1427 ends before return.
Protect each caller through final use, including any retained users.

No public self-lookup requirement was found in the Grizzly PHY, DSI
bridge or panel at c7dcb61aa, or the DC9400 scaffold at a4a5b5289.
Preserve admitted nested probe and OF discovery. The MIPI DSI core can
register children synchronously before publishing the host in its list.
Waiting for the registering caller inside those callbacks risks deadlock.

**Separate manual admission.** In bus.c:786-791 bind files can be
created before the outer groups and add event. Both store methods
already have the driver pointer and find a device by name. Block new
manual binds before matching until public success and after close.
Track admitted callbacks through return. Coordinate unbind with the
teardown owner so required detach work can still run.

**Normal removal.** Drain activation and name users outside shared
locks. In driver.c:195-203 and bus.c:818-843 the caller removes driver
groups, reacquires the bus, removes optional bind files, bus groups and
uevent, removes the list node synchronously, detaches devices, removes
module links, puts the kobject and drops two bus references. Missing
private storage or bus can short-circuit this sequence. Treat incomplete
evidence as pinned. Module link removal does not release a module pin.

End head selection at delist and require final cursor use before the
private put. In lib/klist.c the waiter can wake before the releasing
iterator finishes clearing the node. Never wait from that same reader.
Track actual name withdrawal, private release and outer return separately.
Delayed kobject cleanup can outlive the caller.

**Private replay.** Two byte-identical Clang ASan/UBSan runs exercised
the pinned registration, removal and manual store bodies. Five close
points from bus acquisition through outer receipt crossed two bind-file
settings, three cursor cases and four outcomes. Of 120 schedules, 60
completed the normal sequence with simulated inline or delayed release.
The other 60 injected missing private storage or missing bus. All kept
the reservation. A simulated pre-put guard waited for the outstanding
cursor in 20 normal schedules. With a matching mock device, all 60
exposed manual callback pairs reached attach and detach while public
lookup was closed, including 36 after a close request.

These are serialized controls with mocked sysfs, list, attachment and
release operations. They do not prove kernel synchronization or physical
shutdown. Next model manual callback ownership and single-use normal
unregister completion. Frame-start stayed masked. No new MMIO reads
or device access.

###### Offline manual callback ownership after v115

The [normal unregister model](bringup/dc9x00-unregister-model.h) closes
the manual entry gap identified by the [source replay](#offline-normal-unregister-after-v115).
Bind and unbind require separate tickets after successful publication.
A callback admitted before close still owes its final return. Removal
waits for those returns, issuer and continuation drain, pending searches
and retained name users. Late registration success enters the same
closed path without reopening manual admission.

One owner per epoch records removal. Delist ends head selection.
Outstanding list readers block the private put until final use.
Name withdrawal and private release can occur inside the put or after
outer return. Both are required alongside the ordered native receipts
before the model can retire the registry and release the name. An
uncertain outcome keeps ownership pinned.

All 27 host programs passed under Clang ASan and UBSan with the saved
v115 acquisition sequence. The new tests cover 1,440 manual callback
orders and 30 release schedules including reuse after cancellation.
Six focused ARM64 Linux programs passed. Three byte-identical private
runs exercised 144 schedules using Linux 354d0a8ac399 registration,
manual store and removal bodies. The adapter refused all 72 provisional
callback pairs, including 36 after cancellation. Twelve live pairs
ran with an unbind ticket held across close. All 72 complete removals
retired once. All 72 injected missing-bus or missing-private cases
stayed pinned. In 24 complete removals a lingering cursor delayed the put.

These serialized checks simulate device matching, sysfs exposure,
list completion and private release. Next check how to pin the owner
across delayed kobject cleanup and observe final release without
dereferencing freed storage. Frame-start remained masked. No new MMIO
reads, rebooting or flashing.

###### Offline delayed kobject cleanup after v115

**Decision.** Keep the name and owner reserved until both outer return
and confirmed cleanup of the same incarnation. Private free alone
does not establish that the saved name and parent reference are done.
This is a stronger retirement condition than the [current offline
model](bringup/dc9x00-unregister-model.h) enforces.

**Source order.** Linux 354d0a8ac399, lib/kobject.c:586-610 and
663-739. Another holder can perform the final put. With debug release
enabled the last put queues delayed work. The configured delay gives
no completion deadline. Automatic remove notification precedes sysfs
removal and kset leave. The driver type callback frees driver_private
(drivers/base/bus.c:134-145). Cleanup then frees the saved name and
puts the saved parent. Acknowledging this tail covers the child's
cleanup only. Parent destruction and worker return are separate.

**Proposed adapter.**

1. Allocate a core-owned, independently reference-counted record before
   kobject_init_and_add in bus.c. Bind it to the persistent registry,
   epoch and reservation. Reserve caller and cleanup references before
   exposure. Do not retain an extra kobject reference while waiting for
   zero. No initialized object means no release obligation.
2. Close admission and drain searches, users and callbacks before put.
   Preserve list and producer checks. Record never joined, transient
   join with internal leave, and successful publication separately.
   In the last case automatic leave may depend on the very put being
   authorized. Do not fabricate an earlier withdrawal.
3. Capture the record while the object is valid. Confirm actual leave
   where required and acknowledge private free using the saved record.
   A core hook after the saved parent put could then publish cleanup
   completion and drop the producer reference. Use the record alone
   after free. Never chase drv->p, poll the freed object or flush its
   embedded work. A driver release callback alone lacks this tail hook.
4. Serialize identity checks and one-shot consumption with namespace
   exclusion. Never hold it across the put or wait. Handle inline
   completion before caller return and delayed completion afterwards.
   Missing or mismatched evidence keeps ownership pinned. Avoid waiting
   from a callback or queue needed for progress. Keep delayed code and
   data in core or join module-dependent activity before returning from
   failed init or exit. A permanent self-reference can prevent exit.
   Module link cleanup is separate from module lifetime. See
   kernel/module/main.c:758-785, 935-949 and 3206-3218.

**Private controls against fba5218.** Two byte-identical Clang ASan
and UBSan runs extracted driver_release and the kobject delete, cleanup,
release and put bodies. With zero, one or two extra references and
debug delay off or on, acknowledging RELEASE at private free allowed
retirement before saved-name cleanup in five of six schedules. Only
the synchronous last put inside unregister was protected by outer
return. An external gate after cleanup returned prevented all six
early retirements. The replay used heap frees with simulated reference
counts, sysfs, list and workqueue operations. This tests ordering,
not actual concurrency or a kernel hook.

A bounded rollback control at both optimization levels O0 and O1
reached the kobject step for attach, module-link and driver-group
failures. All three refused pre-put permission despite drained users
because dc9_name_quiet requires withdrawal. Synthetic withdrawal
unblocked each positive control. The earlier rollback replays therefore
cannot establish progress with automatic deletion. Next model both
paths with independent caller and cleanup references. Frame-start
remained masked. No new MMIO reads or device access.

###### Offline independent cleanup ownership after v115

The [cleanup model](bringup/dc9x00-cleanup-model.h) tracks the caller
and the cleanup producer independently in the persistent registry.
Both use the same incarnation. After lookup admission closes, user
drain can authorize the ordered put without waiting for automatic
withdrawal. Every initialized object still owes private free and
cleanup through saved-name disposal and parent put, even if it never
joined the kset. Only actual exposure requires a leave receipt.
A late or inline tail cannot substitute for outer return. Unknown
outcomes pin storage. Failed registration retains its original errno.

The 28 host programs passed Clang ASan and UBSan including the saved
v115 acquisition sequence. Tests covered 70 normal schedules, 190
failure interleavings, two no-object controls, uncertainty, stale
cookies and premature raw withdrawal. Seven focused static ARM64
Linux tests passed.

The private Linux 354d0a8ac399 cleanup replay passed 36 schedules
under both sanitizers. Normal removal and five failure dispositions
crossed immediate or debug-delayed cleanup with zero to two extra
holders. Each retired once after both receipts. This replay used
actual heap frees and extracted cleanup bodies with synthetic reference
drops, sysfs, delayed work and tail reporting. A kernel implementation
still needs independently pinned core storage and a real tail hook.
No device access, MMIO changes or frame-start unmasking.

###### Offline v116 backend power releases

The D1 frame collector adds 140 sites through the supplemental table.
The offline registration mock emitted 163 unique frame kprobes including
the base probes. Nine new passive sites observe backend power release.

Review of the D1 `vs_drm.ko` backend helper identified a distinction
between the runtime PM result and the result returned to its caller.
The helper converts -EAGAIN to success. Observe both sides, the flags
and reset, disable and power-off call boundaries. Other callers exist.
The [decoder](bringup/README.md#v116-backend-power-releases) leaves
them unattributed and reports timing separately from ownership.

The signed offline bundle changed only the collector and probe script
among 46 archive members. Both five-image manifests, D1 boot pin,
AVB, signed ramdisk readback, saved vendor readback, initrd allowance
and layout checked out. Two static ARM64 collector builds matched.
The packed BusyBox and script rendered all 163 names against mock
tracefs. An ARM64 detail replay retained the frame join and separated
a reset put from an unbracketed one. A synthetic single-ring replay
preserved all four v115-style acquisition windows and their stacks.
No new MMIO reads, driver binding, policy changes or phone access.
The 131,027,802-byte payload, NV guard, 120-second return and mainline
frame-start mask are unchanged.

Live kprobe acceptance and the actual puts relative to the vote-free
third get and OFF transactions require an [attended v116 trial](BRINGUP-M1.md#v116-backend-power-releases).
This cannot prove hardware isolation or kobject cleanup.

###### Attended v116 backend power releases

On 2026-12-29 one approved B attempt at fork revision `cbca1a1`
ran the [v116 collector](bringup/README.md#v116-backend-power-releases).
**Backend release timing remains unresolved.** Both captures say
`PU unavailable`. The joint decoder rejected that marker. The collector
reports the same marker for an empty stream, overflow beyond 96 rows,
a nonpositive task ID, a timestamp outside the window or unexpected
put flags. The surviving records cannot distinguish those cases.
Do not infer that no puts occurred or pair a get with an OFF vote.

All four acquisition stacks again traversed the DSI0 supplier path.
The third get (enable) had no new ON vote. Its supplier entry to
return took 12,568 ns. The other three had ON votes. Strict sysfs
confirmation remains unavailable. The matching CRTC fence signaled
inside IRQ 387. None of this authorizes resource release. Keep
mainline frame-start masked.

The direct console matched the trial tag. The new Android DropBox
entry lacked that early tag but matched the final 64 KiB, all 128
diagnostic rows including the rejection and eight frame rows.
Binder profile was intact. The rescue transport recovered three
framing interruptions. Both fresh nine-partition backups, both
vendor boot readbacks and the 131,027,802-byte payload verified.
The guard covered five parents and nine read-only targets. Timed
warm return was requested at 120.007122 s. USB observed one fixture.
Fastboot recorded Volume Down and one B attempt, with retries
falling from three to two. Stock A matched its enforcing D1 baseline.
No retry or standalone rotation.

Next check the put flags and caller sites offline. Preserve a bounded
first rejection reason and hit counts without accepting rejected rows.

###### Offline backend release diagnostics after v116

The saved console and Android copy agree on 128 diagnostic rows,
including the undifferentiated marker. The four acquisition windows
still decode independently. D1 `vs_drm.ko` review confirmed all nine
sites and the expected put flags. Its vblank disable path can also
issue asynchronous backend puts outside the three caller brackets.
The trace includes vblank mask changes with task ID zero at 55.736018,
55.860025 and 56.144069 s. A put in that context would reject the
entire release stream. No saved row establishes that this happened.

The [diagnostic](bringup/README.md#backend-release-diagnostics-after-v116)
preserves the first rejection and counts later hits without publishing
partial releases. Offline replay distinguishes an empty ring with and
without profile activity, task zero, unexpected flags, rounding at the
deadline and overflow. A synthetic task-zero rejection left all four
acquisition windows intact and blocked the combined comparison.
The relay still accepted 7,680 bytes and refused 7,681. The ARM64
collector compiled with a test tag. A Linux ARM64 replay flagged
the sixth PU row with task zero and kept the frame join. The focused
host tests passed Apple Clang ASan and UBSan. No new probes, MMIO reads, device
access or frame-start unmasking. A new signed fixture and an attended
capture are needed to identify the live cause.

###### Offline v117 backend release diagnostics

The [v117 fixture](BRINGUP-M1.md#v117-backend-release-diagnostics)
uses the collector from `dba65ee` with a fresh trial tag. Relative
to v116 only init_boot changed. Only the collector changed among 46
archive entries. Both static ARM64 builds matched. The signed ramdisk
readbacks had the same prefix and matched their respective inventory
fragments. Both five-image manifests, D1 boot pin, AVB signature,
saved vendor boot readback, layout and initrd allowance passed.

The packed probe script rendered the same 163 names in mock tracefs.
The sanitized host and Linux ARM64 replays exercised all nine
release sites individually with task zero and checked each profile
bit, rejection and frame join. The 36 default offline gates passed,
including the 7,680-byte relay boundary and 7,681-byte refusal.
The signed fixture retains the 131,027,802-byte payload digest,
NV guard and 120-second return. No additional MMIO reads or probe
sites. Mainline frame-start stays masked.

Only an attended capture can show whether the ring is empty, the
collector rejects an event, or complete calls survive. The old v116
marker alone cannot distinguish these outcomes. No phone access.

###### Attended v117 backend release diagnostics

On 2026-12-29 one approved B attempt at fork revision `15ec21a`
ran the [v117 collector](bringup/README.md#backend-release-diagnostics-after-v116).
**The first rejection was a zero task ID at rp_put.** Row 6 was
on CPU 1 at 55.760030 s with flags 5 (asynchronous). A vblank
disable mask write with task ID zero on CPU 1 preceded it by 6 µs.
This supports the disable hypothesis but cannot identify the caller
or retroactively classify v116.

All nine profile bits were set. The ring had 11 hits at each helper
site, two per reset boundary and one per disable and power-off
boundary, 41 records in total. The decoder refused the joint timing
comparison. Counts cannot pair calls, returns or acquired references.
All four acquisition stacks independently traversed the DSI0 supplier
path. The third get again lacked a new ON vote. The matching CRTC
fence signaled inside IRQ 387. Keep resources pinned and mainline
frame-start masked.

The direct console matched the trial tag. The new Android DropBox
entry lacked that early tag but matched the final 64 KiB, 128
diagnostic rows and eight frame rows. Binder profile was intact.
The rescue transport recovered one framing interruption. Both fresh
nine-partition backups, both vendor boot readbacks and the
131,027,802-byte payload verified. The guard covered five parents and
nine read-only targets. Timed warm return was requested at 120.005084 s.
USB observed one fixture. Fastboot recorded Volume Down and one B
attempt with retries falling from three to two. Stock A matched
its enforcing D1 baseline. No retry.

Next evaluate a separate diagnostic stream for task-zero activity
offline. Do not assign releases to a task by CPU or proximity.

###### Offline zero-task release investigation after v117

**Keep mixed captures unavailable for release attribution.** The
[v117 result](#attended-v117-backend-release-diagnostics) identifies
one zero task ID. Both saved copies agree on all 128 diagnostic rows.
Replay recovered four independent acquisition paths and rejected the
release comparison. The first rejection freezes PU storage while
site counts continue. The 41 hits cannot tell us how many had task
zero, whether later flags were valid or which calls returned.

The [offline regression](bringup/test-stock-zero-release.py) exercised
the collector under Apple Clang ASan and UBSan and on Linux ARM64.
Synthetic histories with the same first failure and nine counts gave
identical diagnostics despite a different number of zero-task events,
a later invalid flag or a different task prefix. The inputs model the
shape of the capture. They do not reconstruct the missing rows.
With tied timestamps on one CPU, removing a zero-task sequence and
renumbering the surviving rows yielded a byte-identical clean reset.
Keeping original indices exposed the gap. A profile miss still rejected
the frame. The first failure stayed visible across overflow.

**Proposed next diagnostic, not implemented.** Keep the original PU
failure and both decoders' refusal. Add only a bounded direct-console
summary of zero-task helper observations. No additional probe or
register access is needed.

1. Account for all nine sites before the first-error early return.
   Preserve the global 96-event cap, original PU ordinal, ordering,
   timestamp and flags checks even after a zero task ID. Keep all
   existing ring, profile, frame, boot and relay checks. Loss or a
   malformed profile still invalidates the frame. Suppress the new
   summary on overflow, bad time or flags, or an unknown zero format
   or zero caller boundary. Report the first such obstacle separately.
2. Count only exact D1 idle-prefix observations at put, raw and norm.
   Keep the first ordinal, CPU, time, site and put flags when applicable.
   Check counts against the full ring totals. Never pair these events,
   infer a return or normalize an error from counts. The prefix only
   describes the interrupted task. The parser skips trace context flags
   and the BE IRQ filter does not cover every interrupt. Neither an
   idle G elsewhere nor a nearby mask write identifies this caller.
3. Require the matching unavailable marker and a single consistent
   summary in the same direct capture. Reject missing, duplicated,
   conflicting or clipped evidence. Keep this detail out of the relay
   and out of the independent acquisition decoder. Never convert a
   mixed capture to ordinary PU rows. Positive-only captures retain
   the existing same-task bracket and return checks.

No collector, probe, MMIO or hardware changes. Frame-start stays masked.

###### Offline v118 zero-task release diagnostics

The [v118 runbook](BRINGUP-M1.md#v118-zero-task-release-diagnostics)
keeps the original release rejection. The new
[direct summary](bringup/README.md#v118-zero-task-release-diagnostics)
counts exact idle-prefix observations at each helper site or reports
the first obstacle. It checks all release sites against one 96-event
budget. No filtered subset reaches the release comparison.

Two synthetic histories with the same v117 first rejection and 41
site hits produced different idle counts. A later invalid argument
instead blocked the summary. Tests covered task-zero caller boundaries,
unknown prefixes, clipping, profile misses, time bounds and overflow.
A mixed four-get replay preserved the independent acquisition evidence
while refusing release timing. The saved v117 capture still cannot
supply idle counts. The host sanitizer and Linux ARM64 replays passed.

The signed build changed only init_boot relative to v117. Only the
collector changed among 46 archive entries. The fresh tag, reproducible
static ARM64 binary, D1 boot pin, five-image manifests, AVB signature,
signed ramdisk prefix and inventory readbacks, saved vendor readback
and layout passed. The packed probe script rendered the same 163
names in mock tracefs. The 131,027,802-byte payload, NV guard,
120-second return and mainline frame-start mask remain unchanged.
No new MMIO reads or device access. Actual idle counts, task text
and the first blocking condition require an attended capture.

###### Attended v118 zero-task release diagnostics

On 2026-12-29 one approved B attempt at fork revision `08c14ba`
ran the [v118 collector](bringup/README.md#v118-zero-task-release-diagnostics).
**Six idle-prefix hits at each of put, raw and norm.** The separate
diagnostic passed. All nine profile bits were set and the 44 records
included 12 hits per helper, two per reset boundary and one per
disable and power-off boundary.

The original release comparison remained unavailable. Its first
zero task ID was row 6 at rp_put on CPU 0 at 55.740028 s with flags 5.
As in v117, a task-zero vblank disable mask write on the same CPU
preceded it by 6 µs. Neither proximity nor equal totals pair events,
identify a caller or interrupt context, or prove a reference drop.

All four acquisition paths traversed the supplier helper. The third
again had no new ON vote. The named topology check remained
unconfirmed. The matching CRTC fence signaled inside IRQ 387.
Keep resources pinned and mainline frame-start masked.

The direct console matched the trial tag. The new Android DropBox
entry lacked that early tag but matched the final 64 KiB and all
137 selected rows, including eight frame rows and both diagnostic
markers in order. Binder profile was intact. The rescue recovered
one framing interruption. Both fresh nine-partition backups, both
vendor boot readbacks and the 131,027,802-byte payload verified.
The guard covered five parents and nine read-only targets. Timed
warm return was requested at 120.005813 s. USB observed one fixture.
Fastboot recorded Volume Down and one B attempt with retries falling
from three to two. Stock A matched its enforcing D1 baseline. No retry.

Next check offline whether a passive caller-site marker can distinguish
the disable path independently of task identity and timing.

###### Offline caller-site investigation after v118

The pinned D1 `vs_drm.ko` has 18 direct calls to `dc_be_power_put`
in its ARM64 call relocations. Eight select the asynchronous form
(flags 5 at the runtime helper), ten the synchronous form (4).
Only the first rejected put in v118 carries flags. The six idle hits
need not share a caller or even a selector.

**The disable callback can issue two asynchronous puts.** In
`vs_crtc_disable_vblank` a positive get-if-active result leads through
the disable callback to the first call at +0x9c and then the second
at +0xa8. A nonpositive result skips the callback and first call but
can still reach the second. The instruction at +0xa0 is a join and
cannot prove the first call returned. Cancellation can skip both.
Other asynchronous sites include the enable worker, writeback IRQ
disable, unbind and diagnostic paths. The two retained idle mask
writes in v118 cannot account for individual puts. The repeated
6 µs separation in v117 and v118 remains a clue only.

**Next passive test.** Observe execution at the call instructions
themselves, before the branch. Sample only the selector in w1.
The live link register at the existing runtime put probe has already
been changed by an internal call. Avoid address, stack and pointer
capture. Cover both selectors, reusing the three existing reset,
atomic-disable and power-off call sites without changing their PU
semantics. Check selectors against the pinned module. Keep an
independent bounded count per site split by exact idle prefix and
positive task, with separate profile coverage and the first obstacle.
Distinguish a registered site with zero ring hits from missing
coverage. Fail closed on unknown prefixes, selector mismatch, loss,
misses, duplicate or absent profile rows, undercounts and overflow.
Keep the summary direct-only and outside PU/PZ ordinals and relay.

A local LLVM relocation audit and mock tracefs rendering with the
v118 writer gave 171 unique targets for eight extra asynchronous sites
and 178 for full coverage with 15 additions. This checks table wiring
only. Live registration, ring pressure and exact task text remain
untested. A site hit identifies the immediate branch reached, never
the interrupted task as initiator, the enclosing IRQ, a particular
helper return or a reference drop. Preserve the mixed timing refusal
even if all counts agree. No collector changes, new MMIO reads or
device access. Keep resources pinned and frame-start masked.

###### Offline v119 backend release callers

The [v119 runbook](BRINGUP-M1.md#v119-backend-release-callers)
covers all 18 direct calls identified in the pinned D1 `vs_drm.ko`.
The TE table adds 155 sites to the base frame probes. The mock writer
emitted 178 unique frame kprobes including the two special probes.
Fifteen sites are new. Three existing caller boundaries also record
the selector, leaving their original release records unchanged.

The separate direct PC diagnostic counts idle and positive-task
observations by site across at most 96 branch hits. Synthetic traces
with identical helper summaries distinguished the first and second
vblank-disable sites and writeback. A registered zero-hit site was
distinct from missing coverage. Selector mismatches, unknown idle
text and overflow withheld counts. Neither stream borrowed the
other's capacity. The four-get replay retained the original mixed
release rejection.

The host sanitizer replay and isolated Linux ARM64 replays passed.
The packed writer matched all expected targets and fetch expressions
in mock tracefs. Compared with v118, only init_boot changed. Its
46-member inventory changed only the collector and probe script.
The new tag, rebuilt collector, AVB, saved vendor readback, layout,
131,027,802-byte payload, NV guard and 120-second return verified
offline. No new MMIO reads or device access. Mainline frame-start
remains masked. Actual registration, ring pressure and branch counts
remain unknown. A branch hit cannot establish a reference drop.

The offline suite passed, including relay acceptance at 7,680 bytes
and refusal at 7,681. The two BusyBox UFS cases skipped on the host
passed separately in the isolated ARM64 container. Five additional
scratch mutations broke selector validation, idle accounting, the cap,
shared-site indexing and profile checks. Replay caught all five.

###### Attended v119 backend release callers

On 2026-12-29 one approved B attempt at fork revision `8b53f7b`
ran the [v119 collector](bringup/README.md#v119-backend-release-callers).
**Only the two vblank-disable branches recorded idle-prefix hits.**
All 18 sites had valid profiles. Of 11 direct branch hits, each
disable site had one idle and two positive-task observations.
The other five positive-task hits were the enable worker once,
software reset twice, atomic disable once and power-off once.
The remaining twelve sites, including writeback, had zero hits.

The original release comparison rejected row 6 at rp_put for a zero
task ID on CPU 1 at 55.696028 s with flags 5. The task-zero vblank
disable mask write on that CPU preceded it by 11 µs. All nine release
profile bits were set. The 41 release records included two idle hits
at each of put, raw and norm. This identifies the immediate call
sites observed with an idle prefix. It cannot pair a branch with
a helper row, assign an interrupt, prove both sites ran in one
invocation, establish a reference drop or reclassify v118.

All four acquisition paths traversed the supplier helper. The third
again had no new ON vote and the named topology remained unconfirmed.
The matching CRTC fence signaled inside IRQ 387. Keep resources
pinned and mainline frame-start masked.

The direct console matched the trial tag. The new Android DropBox
entry lacked that early tag but matched the final 64 KiB and all
138 selected rows including eight frame rows and the caller summary.
Binder profile was intact. Both fresh nine-partition backups, both
vendor boot readbacks and the 131,027,802-byte payload verified.
The guard covered five parents and nine read-only targets. Timed
warm return was requested at 120.006332 s. USB observed one fixture.
Fastboot recorded Volume Down and one B attempt with retries falling
from three to two. Stock A matched its enforcing D1 baseline. No retry.

Next check offline how the disable path balances the temporary
get-if-active reference separately from the retained vblank reference.

###### Offline vblank reference balance after v119

**Two puts are expected on the ordinary active path.** In the pinned
D1 `vs_drm.ko`, a positive enable get-if-active leaves a backend
reference held for vblank. When disable finds no pending enable,
it clears the enabled state and tries another get-if-active. A
positive result allows the disable callback. The first call
(`pc_b`) balances this temporary get. The second (`pc_c`) assumes
a retained enable reference. With a zero or negative temporary
result the callback and first put are skipped, but the second
still runs. These are intended obligations, not per-reference IDs.
The saved [public CRTC implementation][v119-crtc] corroborates
the branch structure.

**Cancellation changes who owes the put.** A nonpositive enable
result sets pending and attempts to queue work. The worker takes
a synchronous get before locking. If still pending under the lock,
it enables and retains the reference. If disable cleared pending
first, disable issues neither put and the worker takes its own
release branch (`pc_a`). This works for cancellation on either
side of a successful worker get before its locked decision. A
false queue return leaves pending set and does not establish a
fresh work item. The worker does not check get success before
its decision. Repeated enable can reuse the pending bit. Never
treat this bit as a generation or assume each queue has a worker.

**The warning is not an ownership guard.** If execution continues
after the already-disabled warning, ordinary disable can still
reach the second put. A local arithmetic replay checked positive,
zero and negative temporary results with zero through three other
users, plus worker completion and cancellation. With one retained
reference the active path goes 1 → 2 → 1 → 0. With only an unrelated
reference and no retained one the same calls can produce the same
counts without underflow. This is a counterexample to inferring
ownership, not an observed over-release.

The pinned D1 `Image` allows get-if-active on an active device
even with zero usage. The asynchronous put can decrement before
idle processing reports an error. Underflow restores the count.
The module normalizes -EAGAIN to zero, discards the first disable
put result and checks the second for -EINPROGRESS. Do not retry
a put based solely on a negative return. Mainline should track
each acquired obligation, serialize cancellation with the worker
and refuse a retained put without matching ownership.

**Saved evidence.** The direct and Android PH copies agreed within
each of v117, v118 and v119. All three showed two positive enable
results, then zero, a queue site and a worker get site. The latter
two probes precede their calls. PH omitted 12, 15 and 15 trailing
events respectively. In [v119](#attended-v119-backend-release-callers)
each disable branch ran three times and the worker release ran
once. Assuming complete normal cycles would require three retained
gets, three temporary gets and one canceled worker get. The PH
prefix cannot establish that history. The four independent GT
gets cover reset and atomic enable, not this vblank ledger.

**Next passive test.** Keep a bounded direct record independent of
PH clipping. Mirror the existing enable result and three caller
sites. Capture the enable duplicate check, queue return, worker
get return and locked pending decision, disable pending and enabled
checks, temporary get result and unambiguous worker and final put
returns. Use only scalar registers at verified D1 instruction sites.
The join after the first put is reachable without that call.
Reject partial profiles, overflow and ambiguous pairing. Preserve
idle observations without matching by time or CPU. Keep the
original mixed release rejection, resources pinned and frame-start
masked. No collector changes, new MMIO reads or device access.

[v119-crtc]: https://github.com/GrapheneOS/kernel_pixel/blob/cbc6305f4ca4f4a63c4e6f476fd0d0aa09fa2122/private/google-modules/display/vsi-drm/verisilicon/vs_crtc.c#L911-L1007

###### Offline v120 vblank ownership

The [v120 runbook](BRINGUP-M1.md#v120-vblank-ownership) uses nine
new register-only probes in the pinned D1 `vs_drm.ko` and mirrors
six existing sites. The TE table adds 164 sites to the base frame
probes. The mock writer emitted 187 unique frame kprobes including
the two special probes.

The separate VO log preserves up to 64 decisions in ring order
even when later panel events clip PH. It distinguishes a queue
attempt from the returned bit, a worker get from the locked pending
check, and cancellation from disable with an already-clear enabled
bit. It records the temporary get and the worker and second disable
put returns. The first disable put has no dedicated return probe
because its successor is also a join. An obstacle withholds the
history and reports the first offending ordinal.

Isolated Linux ARM64 replay matched all 178 existing targets and
arguments plus the nine new sites. Host sanitizer replay covered
both cancellation orders, a tied cross-CPU history, a failed
temporary get and independent overflow. The caller comparison
rejected swapped branch or idle counts at equal totals. Six scratch
mutations of capacity, idle detection, queue masking, shared sites,
flag validation and worker identity were caught.

The signed bundle changed only init_boot from v119. Of 46 inventory
members only the collector and probe script changed. A fresh tag,
reproducible collector, AVB, layout, saved vendor readback, pinned
D1 kernel and 131,027,802-byte payload verified offline. The NV
guard, 120-second return and mainline frame-start mask remain
unchanged. No new MMIO reads or device access. Actual registration
and decision coverage require an attended run. A complete log
cannot prove a reference drop or identify a work generation.

Offline regression and mutation checks passed. The recovery relay
accepted 7,680 bytes and rejected 7,681 with the new direct detail
excluded. The two BusyBox UFS cases skipped on macOS passed in the
isolated ARM64 container.

###### Attended v120 vblank ownership

On 2026-12-29 one approved B attempt at fork revision `a3c318e`
ran the [v120 collector](bringup/README.md#v120-vblank-ownership).
**One enable queued work. No disable observed a pending cancellation.**
All four enable checks saw the prior enabled flag clear. The active
gets returned 1, 1, 0 and 1. The queue site fired once and the
queue returned true. The worker's synchronous get helper returned
zero and the locked pending bit was set. The worker release branch
and its return site had no hits.

All four disable checks saw pending clear, enabled set and a positive
temporary get. Each disable put site recorded four idle-prefix hits
and no positive-task hits. The final helper returned zero four times.
The first put has no separate return measurement here. The 37 events
had all 15 profile bits, 24 idle rows and no microsecond ties.
The three shared site counts agreed with the 18-site caller summary.
These observations fit the temporary and retained reference paths.
They cannot pair individual calls, identify a work generation, prove
a reference drop or validate the unobserved cancellation branch.

Mixed timing remained unavailable at row 6, rp_put on CPU 1 at
55.712041 s with task zero and flags 5. All nine release profiles
were present. The 44 records included eight idle hits each at put,
raw and norm. The third of four supplier paths again lacked a new
ON vote. The matching CRTC fence signaled inside IRQ 387. Keep
resources pinned and mainline frame-start masked.

The direct console matched the trial tag. The new Android DropBox
entry lacked that early tag but matched the final 64 KiB and all
176 selected rows in order. Binder profile was intact. The rescue
transport recovered framing after 42 bytes. Both fresh nine-partition
backups, both vendor boot readbacks and the 131,027,802-byte payload
verified. The guard covered five parents and nine read-only targets.
Timed warm return was requested at 120.006978 s. USB observed one
fixture. Fastboot recorded Volume Down and one B attempt with retries
falling from three to two. Stock A matched its enforcing D1 baseline.

Next replay cancellation before the worker takes the lock and compare
the worker release case from v119 without joining events across boots.

###### Offline cancellation replay after v120

**The deciding point is the worker's locked pending check.** The
[reference audit](#offline-vblank-reference-balance-after-v119) of
D1 `vs_drm.ko` places the synchronous get before this check. The
[offline test](bringup/test-vblank-cancellation.py) inserts disable
before the get, during it, after it but before the check, or after
the worker decides. In the first three schedules disable clears
pending and skips both puts. The worker sees clear and reaches
its own put. In the fourth it sees pending and retains the enable
on a successful get. Ordinary disable reaches both puts with a
positive temporary get and only the second otherwise.

Both saved PH prefixes show active results 1, 1, 0 followed by
queue and worker sites. The missing tails contain 15 and 12 events
respectively. The replay assumes a fourth positive enable and
three ordinary positive temporary gets outside the race. It tries
all eight idle versus task assignments for those three disables.
These are examples under fixed assumptions, never reconstructed
invocations. Each boot was checked against its own two log copies.

* [v119](#attended-v119-backend-release-callers) has one task worker
  put and one idle plus two task hits at each disable put. Each
  cancellation schedule fits with three possible assignments.
  Even a failed synchronous get can lead to the same branches.
  The two pre-call markers cannot time the cancellation.
* [v120](#attended-v120-vblank-ownership) fits the worker-first
  example with all four disables in idle context. It reproduces
  all 37 site, value and idle versus task observations in order.
  No worker put was seen. This does not identify a work generation.

Re-enabling after cancellation can set pending again before an old
worker checks it. Even a clear observation by a later invocation
cannot identify which request was canceled. Keep mixed timing
unavailable and resources pinned. Keep frame-start masked. Next
check how the mainline model can track separate worker and retained
obligations across re-enable without using a pending bit as identity.

###### Offline runtime PM drop evidence after v120

**Keep the accounting result separate from the idle or suspend
result.** The #402 and #403 snapshots use Linux `228a3870510e`.
The same runtime PM sources are present at `354d0a8ac`. In
`drivers/base/power/runtime.c:1079–1096,1111–1133,1149–1171`,
both synchronous put paths decrement first. If users remain, the
call returns zero without an idle or suspend decision. If the count
reaches zero, policy runs and can fail after consuming the reference.
Underflow restores the count and returns `-EINVAL`. An existing runtime
error after a real decrement can produce the same errno through
`rpm_check_suspend_allowed` (lines 271–295, 488–518 and 590–595).

The [host replay](bringup/test-dc9x00-pm-drop.py) compiled the pinned
accounting functions and wrappers with simulated atomics, locks and
downstream callbacks. Both paths produced these counterexamples.

* Starting at zero, underflow restored zero. Starting at one with a
  runtime error, the decrement reached zero. Both returned `-EINVAL`.
* A peer get after the decrement restored the observed count to one.
  The check returned `-EAGAIN`. A deliberately incorrect second put
  consumed the peer's reference.
* A retained worker get and an unrelated peer get gave the same
  1 → 2 → 1 → 0 history around a temporary get and two puts. Only
  the first history authorized both puts for the disable caller.

The PM-disabled stubs also normalized resume-and-get to zero without
taking a usage reference. Require CONFIG_PM. With PM enabled, distinguish
a successful normalized resume-and-get from a strictly positive
get-if-active. A failed get_sync still needs separate balancing.
See `include/linux/pm_runtime.h:261–284,502–552,677–708` and
`drivers/base/power/runtime.c:1185–1201,1228–1264`.

**Integration contract.** Pin the exact device and owner through
completion. Under the owner lock reserve one put for an outstanding
get, keyed by binding, power generation, enable or operation ticket
and reference kind. Reserve coverage for downstream work before
calling out. Release the lock for PM. Never use a matching name,
aggregate counter, PM vote or fence to identify the obligation.

1. For the two pinned synchronous wrappers with PM enabled, a valid
   nonoverflowing count and an exact unmodified return, every result
   except `-EINVAL` implies the decrement occurred. This identifies
   a counter operation only. Attribution still requires the matched
   get and exclusion of unmatched releases by other users.
2. Where that invariant also proves underflow impossible, a call
   that completed consumes one owned reference even on policy error.
   Otherwise leave `-EINVAL` unresolved unless the same invocation
   reports the decrement outcome directly. A proposed core helper
   could return consumed or restored from the existing decrement
   branch, separately from the downstream status. No extra count
   sample or driver-side counter modification is needed. This helper
   does not exist in the reviewed tree.
3. Record confirmed consumption once. Preserve policy errors and block
   unsafe progress independently. Restored underflow, missing evidence
   or conflicting identity requires quarantine and reconciliation,
   never a speculative retry. An unresolved temporary release keeps
   the retained one pinned. Drain callbacks, suppliers and hardware
   independently before allowing power release.

At the time of this investigation, the two model completion
helpers lacked a separate PM status. The [subsequent model](#offline-put-disposition-after-v120)
separates it from drop evidence. The bridge and PHY sync puts and controller domain sync-suspend
puts need that distinction at their call sites before error handling
can be used as evidence. Do not change atomic paths to sleeping calls
just to obtain a return value.

**Stock limit.** The pinned D1 `vs_drm.ko` helper normalizes errors
and the first disable put lacks an independent return in v120.
Linux `include/trace/events/rpm.h:18–45,77–100` has no owner ticket.
A usage sample may follow a competing get. The idle return trace
can also precede a further suspend decision (`runtime.c:557–559`).
Neither saved boot proves an individual drop. Keep frame-start
masked, the driver unbound and the independent scanout hold pinned.


###### Offline put disposition after v120

**A matching report can settle a reference and still stop the domain.**
The [model](bringup/README.md#shared-scanout-ownership) accepts explicit
drop evidence independently of PM status. A confirmed decrement
followed by an idle error no longer masquerades as an outstanding
put. An ambiguous temporary drop still pins the retained reference.
The first accounting or policy fault survives callback retirement.
A later negative PM return on another ticket retains its own identity.

The [matrix](bringup/test-dc9x00-disposition.c) exercises four types of
release, four evidence values, five statuses and two teardown paths.
Two sibling cases and one late report bring the total to 163. Seven
deliberate changes to the guards or state transitions failed the tests.
The [pinned-source replay](bringup/test-dc9x00-pm-drop.py) feeds both
synchronous paths to the model. Its single-threaded host shim checks
the specific atomic target, decrement result and restoration within
one call. Missing, foreign and duplicate observations leave the drop
unknown. Both put variants also exercised the temporary then retained
sequence with a policy error on the second drop. The shim supplies
evidence that a stock helper return cannot provide.

**Saved coverage.** For v116 through v120 the direct boot tag matched
and both copies agreed within each boot on the available PU, PZ, PC
and VO records. All five withheld PU. None preserved an individual
raw put return. The four v120 final helper zeroes in D1 `vs_drm.ko`
remain observations only. Do not join task-zero events to references
or authorize another put from a normalized result.

A live comparison needs a capture that preserves the raw PM outcomes
when mixed timing is refused. Even that can diagnose hidden errors
only. Actual attribution requires a pinned device, an owned get and
an invocation-specific disposition or an independently proved balance
invariant. Keep the driver unbound and frame-start masked.

###### Attended v121 PM return counts

On 2026-12-29 one approved B attempt at fork revision `4cda2b8`
ran the [PM outcome collector](bringup/README.md#pm-outcomes-after-an-idle-rejection).
**All 11 raw and all 11 normalized returns were zero.** Neither site
recorded an error. Six hits at each of put, raw and normalized were
in idle context. The first task rejection was row 6 at 55.740040 s
on CPU 0 with flags 5. All nine release profiles were present across
41 observations. These counts do not pair calls or prove a decrement.

The 34 vblank observations agree with all 18 caller site counters.
Three disables saw pending clear, enabled set and a positive temporary
get. Each disable put site had three idle hits. One disable saw pending
set after worker entry and before the worker observed pending clear.
The worker put site fired once and its return was zero. This ordering
fits cancellation during the worker get in D1 `vs_drm.ko`, without
identifying the canceled generation. The third of four supplier paths
again lacked a new ON vote. Keep resources pinned and frame-start masked.

The direct console matched the trial tag. The one new Android DropBox
entry lacked that early tag but matched the final 64 KiB and all 174
selected rows in order. Binder profile was intact. The rescue recovered
framing after 42 bytes. Both fresh nine-partition backups, both vendor
boot readbacks and the 131,027,802-byte payload verified. The read-only
NV guard covered five parents and nine targets. The timed warm return
was requested at 120.005353 s. USB observed one fixture. Fastboot
recorded Volume Down and one B attempt with retries falling from
three to two. Stock A returned to its enforcing D1 baseline.

Next replay this cancellation order against the independent worker and
retained obligations. Keep mixed timing unavailable.

###### Offline cancellation replay after v121

**The disable observed pending during the worker get.** In the
[attended capture](#attended-v121-pm-return-counts), the worker call
site preceded the disable check by 37 µs. The successful return
followed the check by 3,551 µs. The worker saw pending clear 3 µs
later and reached its release site after another 4 µs. This describes
the order of recorded markers in D1 `vs_drm.ko`. It cannot date lock
acquisition or identify a canceled generation.

The [branch replay](bringup/test-vblank-cancellation.py) varies four
disable positions, the contexts of all four disables and two worker
results. Twelve of 128 histories match the three shared caller counts.
Only one reproduces the 34 ordered site, value and idle-context
observations. The disable inside the get ran in task context. The
other three ran in idle context. This is unique only within that
bounded family. The v119 and v120 comparisons remain independent.

The [ownership replay](bringup/test-dc9x00-active.c) reserves three
immediate gets and one queued worker. Under injected success, each
immediate enable owes one retained release and each positive temporary
get owes another. The canceled worker owes its own release. Replacing
any one of those seven receipts with unknown evidence blocks drain
even at status zero. The 11 raw and 11 normalized zeroes cannot supply
the receipts. The [overlap replay](bringup/test-dc9x00-cancel-overlap.c)
tests 176 schedules with a hypothetical queued replacement and late
errors. Keep the independent scanout hold and frame-start mask.

The worker get spans 3,588 µs. The clipped panel history retained
a resume marker on its task. All four complete runtime PM windows
belong to another task. The next measurement needs a separate worker
window to check the index-zero supplier path without assigning a
power vote, a drop or a work generation to the worker.

###### Attended v122 worker resume

**The worker get succeeded in 25 µs. Its DSI0 path remains unknown.**
On 2026-12-29 one approved B attempt at fork revision `6bdbb46` ran
the [worker collector](bringup/README.md#v122-worker-resume).
The direct console matched the trial tag. One new Android DropBox
entry lacked the early tag but matched the last 64 KiB and all 202
selected rows. Both copies reported WR, GT and RS unavailable.

The worker call site appeared at 55.755303 s and the return at
55.755328 s. The worker saw pending set 4 µs later. Disable saw
pending clear 691 µs after that check. No disable appeared inside
the get. No worker put site fired. All 29 vblank observations passed
the caller comparison. Each disable put site had three idle hits.
All ten raw and ten normalized PM returns were zero. Keep mixed
timing unavailable and individual reference drops unproven.

The reset and enable stream contained 90 runtime PM observations.
Inside the earlier 117 µs enable, the parent returned 1 without a
resume callback or index-zero entry. The backend resumed successfully.
This skips the two callback boundaries required by the get collector.
Only two successful DSI0 ON/OFF cycles appeared. Both ON requests fell
inside reset gets. The usual three-cycle decoder correctly refused
the capture. The worker fell inside the first ON interval. Its own
events are outside the reset and enable stream. The single WR refusal
cannot distinguish an active parent from other missing or rejected
evidence. Do not assign the earlier enable sequence to the worker.

Both fresh nine-partition backups verified after three transport
framing recoveries. Both vendor boot readbacks and the 131,027,802-byte
payload verified. The guard covered five parents and nine read-only
targets. Binder profile was intact. Timed warm return was requested
at 120.005943 s. Fastboot recorded Volume Down and one B attempt
with retries falling from three to two. Stock A returned to its
enforcing D1 baseline. Keep frame-start masked and resources pinned.

Next replay the six-event active-parent branch separately and preserve
the first worker rejection reason before another attended attempt.

###### Offline active-parent replay after v122

Both saved copies place runtime PM samples 29–34 inside the first
117 µs enable. The backend entered, its parent returned 1 without a
callback, and the backend resumed and returned zero. The enable ended
358,719 µs before the vblank worker began. The worker markers from D1
`vs_drm.ko` bracket 25 µs. The reset and enable stream does not cover
that worker. Two successful DSI0 vote cycles still fail the three-cycle
join. See the [replay and diagnostics](bringup/README.md#v123-worker-rejection-diagnostics).

The missing callback leaves the get tracker invalid. Subsequent gets
can open, but their boundary count stays at zero. The next index-zero
entry expects one boundary and sets the shared stack veto. Samples 42
and 70 are index-zero entries after the worker. They provide a route
to rejection even if the worker itself completed a valid path.

In synthetic replay with the v122 collector, both a resuming and an
already-active supplier produced a valid worker summary up to the next
index-zero entry. Adding that entry with a correct stack made both
summaries unavailable. v123 retains the veto and reports it. The saved
v122 refusal cannot establish the worker's own sequence or exclude
an earlier independent error.

Across 147 synthetic inputs, v122 and v123 produced identical output
after replacing each new rejection line with the old bare refusal.
Twelve worker summaries remained accepted, 134 stayed unavailable and
one absent worker produced no summary. The check compares collector
output only. It cannot recover an omitted event from the attended run.

###### Attended v123 worker rejection diagnostics

**A task mismatch rejected the worker trace.** On 2026-12-29 one
approved B attempt at fork revision `32f6b35` captured the
[diagnostic](bringup/README.md#v123-worker-rejection-diagnostics).
The direct console matched the trial tag. One new Android DropBox
entry lacked the early tag but matched the last 64 KiB and all 531
collector lines it retained. Both copies reported `rpm-task` with
28 selected samples, three matched stack frames and no shared veto.
A runtime PM record carried a different task ID inside the worker get.
The refusal does not retain its device, operation or exact time.
The strict worker decoder rejected the summary as expected.

The CPU 0 worker began at 56.007619 s and returned zero 4,149 µs
later. CPU 1 recorded cancellation in idle context 403 µs into the
get. The worker saw pending clear 4 µs after return, reached its put
site 3 µs later and returned zero. All 34 vblank observations passed
the caller check without ties. Proximity does not identify the
mismatched PM event as cancellation. All 11 raw and 11 normalized
returns were zero. Keep individual reference drops unproven.

The four separate reset and enable gets passed the supplier decoder.
The first reset, first enable and last reset had DSI0 ON votes.
The worker fell inside the second ON interval. Its own supplier path
remains unavailable. Keep frame-start masked and resources pinned.

Fresh shared-store and standalone backups each passed phone-side and
independent host verification of all nine partitions. Both vendor boot
readbacks and the 131,027,802-byte payload verified. The guard covered
five parents and nine read-only targets. Binder profile was intact.
Timed warm return was requested at 120.006216 s. Fastboot recorded
Volume Down and one B attempt with retries falling from three to two.
Stock A returned to its enforcing D1 baseline.

Next replay cross-task interference and bound the first conflicting
event by role, operation and time without admitting it to the worker.

###### Offline cross-task replay after v123

Both saved copies place cancellation 403 µs into the 4,149 µs worker
get. The stock parent resume marker from D1 `vs_drm.ko` is on the
worker's task and CPU at +4,015 µs. It is the last retained panel
history row. Fifteen later rows were clipped, so this history cannot
establish callback completion. The reset and enable decoder still
accepts all four independent supplier paths.

The second display suspend sweep on another task started 106 µs
before the worker and ended 1,388 µs into the get. The task that
queued the worker also reached a lane check at +179 µs and the
commit tail at +211 µs on CPU 5. Neither overlap identifies the
conflicting record. Replaying a concurrent suspend sweep with the
cancellation marker preserved worker acceptance. Adding a parent
suspend return from the sweep task triggered rejection.

In the v123 collector a different task ID rejects a runtime PM record
before its operation is parsed. Even an idle return ignored on the
worker task is sufficient on another task. A cancellation marker alone
did not reject the synthetic get. With cancellation removed, inserting
a foreign PM record still rejected it. Events outside the bracket did
not cause that rejection.

Twenty-four synthetic histories produced identical VO and WR lines.
They cover two possible supplier outcomes, four different foreign
records and placement before, after or on both sides of cancellation.
The same final count of 28 is possible with different sibling paths.
The count and three matched stack frames cannot recover the supplier
outcome or establish that cancellation caused the mismatch.

The [v124 diagnostic](bringup/README.md#v124-first-worker-conflict)
keeps the first foreign observation separate. In 361 replay cases,
removing only the extra WC line left the output byte-identical to
v123. All 26 successful summaries, 334 refusals and one absent worker
kept their original classification.

###### Attended v124 first worker conflict

**The first conflicting record was a parent suspended status.**
On 2026-12-29 one approved B attempt at fork revision `c4893b8`
ran the [conflict diagnostic](bringup/README.md#v124-first-worker-conflict).
The direct console matched the trial tag. One new Android DropBox
entry lacked the early tag but matched the last 64 KiB and all 526
collector lines it retained. Both copies independently decoded the
same first conflict. The worker decoder correctly refused attribution.

The second display suspend sweep began 235 µs before the worker get.
Relative to the worker start at 55.987691 s, both logs show these events.

| Offset | Observation |
| ---: | --- |
| +353 µs | Cancellation saw pending set in idle context on CPU 0. |
| +634 µs | The second suspend sweep reached its last marker. |
| +644 µs | A different nonzero task on CPU 0 reported the display parent as RPM_SUSPENDED after two selected worker samples. |
| +2,289 µs | The worker reached the parent resume marker in D1 `vs_drm.ko`. |
| +2,373 µs | The get returned zero on CPU 0 after starting on CPU 1. |
| +2,377 µs | The worker saw pending clear and reached its put site 3 µs later. |

The ten-microsecond gap is consistent with the end of a concurrent
suspend. The conflict record has no task ID to compare with the sweep.
It proves neither a causal link to cancellation nor physical power loss.
The worker refusal was `rpm-task` with 28 selected samples, three matched
stack frames and no shared veto. The four independent supplier paths
passed. The worker ran inside the second DSI0 ON interval without a new
ON vote. All 34 vblank observations passed caller checks without ties.
All 11 raw and 11 normalized PM returns were zero. Keep worker supplier
attribution unavailable and individual reference drops unproven.

Both fresh nine-partition backups passed phone-side and independent host
verification. Both vendor boot readbacks and the 131,027,802-byte payload
verified. The NV guard covered five parents and nine read-only targets.
Binder profile was intact. Timed warm return was requested at 120.005774 s.
Fastboot recorded Volume Down and one B attempt with retries falling from
three to two. Stock A returned to its enforcing D1 baseline. Keep
frame-start masked and resources pinned.

Next replay parent suspend completion during worker resume. Check which
task comparisons could distinguish competing operations without relaxing
the mismatch veto.

###### Offline parent suspend replay after v124

Both saved copies place the worker start inside the second display
suspend sweep. The first foreign parent suspended status followed the
last sweep marker by 10 µs. D1 `vs_drm.ko` provides the sweep boundaries.
The runtime PM status is a separate kernel event. The v124 record
retains a task class for that event, which cannot identify the task.

We replayed the same offsets with the status on either the sweep task
or a third task. Each case covered a resuming or already-active supplier,
with and without cancellation. Within each cancellation case, all four
histories produced identical v124 worker, conflict, vblank and suspend
records. All eight worker paths stayed rejected. Removing the foreign
status allowed all four controls to pass. The synthetic placements of
the other PM events are possibilities, not recovered timestamps.

The [v125 comparison](bringup/README.md#v125-parent-suspend-comparison)
distinguished the two task cases while preserving the rejection.
In 409 replay cases the output matched the original v124 collector
byte for byte after excluding only the new WS line. The 34 accepted
summaries, 374 refusals and one absent worker kept their classifications.
The ten-microsecond gap alone cannot establish a common task, a
specific runtime PM transaction or a physical shutdown.

###### Attended v125 parent suspend comparison

**The parent was already active. No conflicting task was available
for comparison.** On 2026-12-29 one approved B attempt at fork revision
`9e1ddac` ran the [sweep comparison](bringup/README.md#v125-parent-suspend-comparison).
The direct console matched the trial tag. One new Android DropBox
entry omitted the early tag but matched the last 64 KiB and all 527
collector rows it retained. Both copies decoded independently to
`parent-active` with six samples, no stack frames and no shared veto.
Both contained four suspend sweeps and neither contained WC or WS.

The worker started on CPU 0 at 55.971768 s. The get returned zero
26 µs later and the worker saw pending set after another 3 µs.
Cancellation on CPU 1 saw pending clear at +257 µs. The second sweep
began at +292 µs, 266 µs after the get returned. In contrast, the
[v124 sweep](#attended-v124-first-worker-conflict) overlapped the get.
There is no task equality or mismatch result for either trial.

All four independent supplier paths passed in both copies. The first,
second and fourth had an ON vote. All 37 vblank events passed caller
checks without timestamp ties. All 12 raw and 12 normalized PM returns
were zero. Worker supplier attribution and individual drops remain
unproven. Keep the independent hold pinned and frame-start masked.

Both fresh nine-partition backups passed phone-side and independent
host verification. Both vendor boot readbacks and the 131,027,802-byte
payload verified. The NV guard covered five parents and nine read-only
targets. Binder profile was intact. Timed warm return was requested
at 120.006264 s. Fastboot recorded Volume Down and one B attempt with
retries falling from three to two. Stock A returned to its enforcing
D1 baseline. Retain the previous standalone backup pending a comparison.

###### Attended v125 retry parent suspend comparison

**No overlap on the unchanged retry.** On 2026-12-29 one approved
B attempt at fork revision `4d95529` reused the verified v125 images.
The direct console had the same collector tag and a different boot ID.
One new Android DropBox entry omitted the early tag but matched the
last 64 KiB and all 518 collector lines it retained. Both copies
decoded independently to `parent-active` with six samples, no stack
frames and no shared veto. Four sweeps were present. Neither WC nor
WS was emitted, so no task ID comparison is possible.

The worker started on CPU 4 at 55.975394 s. The get returned zero
after 42 µs and the worker saw pending set 3 µs later. Cancellation
on CPU 0 saw pending clear at +638 µs. The second sweep began at
+699 µs, 657 µs after the get returned. The corresponding gap in the
[first attempt](#attended-v125-parent-suspend-comparison) was 266 µs.
All 45 vblank events passed caller checks without ties. All 14 raw and
14 normalized PM returns were zero. RM, GT and RS were unavailable
in both copies. The independent decoder rejected the runtime PM
sequence. No supplier attribution or individual drop is established.
Keep frame-start masked and the independent hold pinned.

Both fresh nine-partition backups passed phone-side and independent
host verification. Both vendor boot readbacks and the 131,027,802-byte
payload verified. The read-only NV guard covered five parents and nine
targets. Binder profile was intact. Timed warm return was requested at
120.005840 s. The USB monitor marked one ambiguous sample at 23.083 s
before fixture enumeration at 23.706 s, so its coverage is inconclusive.
Fastboot recorded Volume Down and one B attempt with retries falling
from three to two. Stock A returned to its enforcing D1 baseline.
Retain both standalone backups. Review the RM rejection offline
before another trial.

###### Offline runtime PM investigation after v125

Both copies of the [retry](#attended-v125-retry-parent-suspend-comparison)
contained `RM unavailable`. The collector saw runtime PM activity.
It suppressed the sequence before host decoding. A rejected record,
an unclosed get or an empty selection can produce that line. A bad
or open bracket also suppresses GT and RS. Their absence does not
establish three independent failures. The worker's separate six
samples cannot fill the missing sequence.

On the retry, the first enable get began 317 µs after the first DSI0
OFF reply and 542 µs after the first suspend sweep ended. The first
v125 attempt had gaps of 8,375 and 8,683 µs. Across ten original
captures with four validated paths (v115–121 and v123–125), the
OFF-to-get gap ranged from 935 to 40,444 µs. Exclude v122 because
it lacked three complete vote cycles. These are software timestamps.
A late return from another task could veto a get even when that
return would be ignored from the owning task. The shorter interval
does not identify the failing get or establish that a late return
occurred. Neither saved copy contains the rejected input.

The [v126 diagnostic](bringup/README.md#v126-runtime-pm-rejection)
reports the first refusal without admitting any rejected sample.
In 509 differential replays against `412cdcf`, 478 outputs were
unchanged and 31 added only one RD line. All ten reasons occurred.
A worker-only conflict left the independent sequence intact.
The 512th contiguous sample fit and the 513th was rejected.
The tagged collector rebuilt identically. AVB, layout, archived
vendor boot readback and the five-image comparison passed.
No device access was needed.

###### Attended v126 UFS timeouts before runtime PM capture

One approved slot B attempt at fork revision `a91f916` started at
2026-12-30 12:31:24 UTC. The fresh rescue verified all nine read-only,
unmounted partitions. Both shared-store and standalone copies passed
independent host verification. Both vendor boot readbacks matched.

The direct console and one new Android DropBox entry matched the trial
tag, last 64 KiB and UFS UIC records. All 27 trace entries were present
with no reported loss or missed probes. Both `0x1560` writes succeeded.
The first `0x1571` power change (mode `0x44`) succeeded. From the
retained send markers to the recorded results:

| Operation | Elapsed | Result |
| --- | ---: | ---: |
| Read `0x1587` | 510.449 ms | -110 |
| Read `0x1586` | 346.731 ms | 0 |
| Change `0x1571` to mode `0x21` | 513.022 ms | -110 |

The IRQ probe recorded status `0x400` with no active command 252 µs
after the last timeout. That observation cannot identify the command
or establish when hardware asserted the interrupt. The driver reported
a power mode failure and the UFS scan failed. All nine labels were
missing. Inventory stopped before fixture guard completion. No verified
USB endpoint appeared, no payload transferred and Composer never ran.
Neither a runtime rejection nor any supplier path was measured.

Timed warm return was requested at 120.006918 s. USB coverage was
inconclusive because the fixture never enumerated. Fastboot recorded
Volume Down and one B attempt with retries falling from three to two.
Stock A returned to its enforcing D1 baseline. Keep the previous
standalone backup, independent hold and frame-start mask. No retry.

###### Attended v126 retry UFS lane timeout

One approved unchanged slot B retry at fork revision `748ea38`
started at 2026-12-30 12:44:46 UTC. The fresh shared-store and standalone
backups passed phone-side and independent host verification for all
nine read-only, unmounted partitions. Both vendor boot readbacks matched.

The direct console and one new Android DropBox entry matched the trial
tag, boot ID, last 64 KiB and UFS UIC records. The boot ID differed
from the [first attempt](#attended-v126-ufs-timeouts-before-runtime-pm-capture).
All four UIC entries were present with no reported loss or missed probes.
The first `0x1560=2` write was sent at 2.818095 s and returned `-110`
at 3.324027 s (505.932 ms). Link startup and the scan failed. At
3.677952 s, 353.925 ms after the result, the IRQ probe saw status
`0x400` with no active command. This does not date hardware assertion
or identify the source of the delay. Both such lane writes had
succeeded on the first attempt.

All nine labels were missing. Inventory stopped before fixture guard
completion. The USB monitor saw no fixture and marked coverage
inconclusive. No payload transferred. Composer never ran, so neither
RD nor the four supplier paths were available. Timed warm return was
requested at 120.006132 s. Fastboot recorded Volume Down and one B
attempt with retries falling from three to two. Stock A returned to
its enforcing D1 baseline. Keep the previous standalone backup,
independent hold and frame-start mask. No further attempt.

###### Offline v126 UFS startup comparison

**The two boots stopped at different waits.** The
[first attempt](#attended-v126-ufs-timeouts-before-runtime-pm-capture)
completed both captured lane writes. The
[retry](#attended-v126-retry-ufs-lane-timeout) stopped on the first.
Neither reached Composer. A missing USB endpoint alone cannot identify
either failure.

Count one direct console per saved v94–126 fixture boot, including
retries. Exclude the initial [v108 rescue](#attended-v108-rescue-stopped-at-snapshot-validation).
All 39 reports had seven probes, zero misses and no reported lost,
malformed or omitted rows. The six failed reports matched their
Android copies. Successful Android tails can omit early UFS rows.
The command filter omits `0x1580`. These counts describe the saved
fixtures and are unsuitable for estimating general failure rates.

**Controls.** 33 boots reached the NV guard and Binder profile marker.
32 had the full five-command sequence. v121 only had the first two
selected commands. Times below are µs from the sent marker to the
wait result on the trace clock, excluding dispatch. A dash means
the boot stopped before the operation.

| Operation | Controls, median (range) | v125 retry | v126 | v126 retry |
| --- | ---: | ---: | ---: | ---: |
| First `0x1560=2` | 59 (22–9,348) | 50 | 28 | 505,932 timeout |
| Mode `0x44` | 399 (127–1,846) | 546 | 138 | — |
| Read `0x1587` | 27 (21–225,116) | 23 | 510,449 timeout | — |
| Second `0x1560=2` | 33.5 (20–12,072) | 131 | 138 | — |
| Final mode | 2,014.5 (1,994–2,785) | 2,271 | 513,022 timeout | — |

Five controls logged other UIC completion timeouts before ten seconds
of kernel uptime. These involved `0x1569` on v97 and v111, `0xd042`
on v119, `0x1561` on v121 and `0x156a` on the first v125 boot.
Counting timeout messages alone would misclassify these boots.

**First attempt.** All 32 full controls read HS gear 5 and ended
with mode `0x11` and the `0x10` power event. Even v112, with the
slowest successful gear read, reached its IRQ status probe 224,000 µs
after send. On v126 the PWM fallback read `0x1586` was sent 25 µs
after the HS timeout. At 3.574772 s the IRQ probe saw the fallback
as the active command, 346,715 µs after its send. The returned value
was 1. This is a software association. The probe reads the active
command pointer and cannot exclude a late completion of the HS read.
The timeout does not establish that the device lacks HS support.

The driver reported capability negotiation failure (`-524`) before
the mixed slow RX / fast TX request `0x21`. This repeats the
[earlier stock Image and ufs.ko analysis](TRIALS-M1-HARDWARE.md#offline-comparison-of-the-stock-ufs-timeout).
The first timeout dump for that request showed IS/IE
`0x400/0x171af5`. Generic completion was masked and the enabled
power bit `0x10` was absent. The command snapshot for `0x1571`
had ARG2 result 2 (invalid attribute value). The subsequent
`0x400` IRQ 252 µs after the wait result cannot confirm a power
transition. The saved evidence is consistent with a rejected mode.

**Retry.** The other four first-write failures were both initial
[v96 attempts](#offline-v94-through-v96-lane-comparison), v100 and
v101. All five timed out after 503,656–529,795 µs without a reply
probe. The IRQ status probe later saw `0x400` without an active
command 256,101–375,267 µs after expiry. In contrast the 33 controls
reached the IRQ probe in 7–9,327 µs with the first command active.

On the separate printk clock, all five first dumps showed IS/IE
`0x400/0x470` 358–378 µs after the timeout message. The command
words identified `0x1560` with ARG2 zero. CPU 0 logged an unhandled
completion 255,766–374,913 µs after those status samples. The next
dumps showed IS clear. On the retry those intervals were 367 µs and
353,584 µs respectively. This establishes pending enabled completion
by the dump and a long delay before the unhandled report. It cannot
date assertion relative to expiry. The snapshots are non-atomic.

**Implications.** The five late lane IRQ probes cluster at
3.548127–3.677952 s on the trace clock. The fallback IRQ lies inside
that interval. Timing alone cannot distinguish a common delivery
delay from unrelated slow commands. Keep timeouts, IRQ routing,
power policy, frame-start mask and NV protections unchanged.

For mainline review, Linux tree `82e3cf0b7f74`,
`include/ufs/ufshci.h` distinguishes the two completion bits and
the invalid-value result. In `drivers/ufs/core/ufshcd.c` a failed
gear read can leave zero and take the same fallback as a successful
zero. Returning early from `ufshcd_get_max_pwr_mode` alone leaves
its caller logging and continuing. Propagating the error further can
abort device initialization. Before changing either path, replay
failed versus valid zero reads and confirm cleanup, recovery and
handling of late completions. Never infer ownership from a pending
bit or synthesize success. No additional device sampling was used.

###### Offline UFS gear replay after v126

Run `python3 replay-ufs-gear.py /path/to/linux` from `bringup/` with
a local Git copy of Linux `82e3cf0b7f744d2aeafa7cad3ad7a3c1c825d213`.
The host replay compiles selected functions from
`drivers/ufs/core/ufshcd.c`, the synchronous tail of `ufshcd_init`,
the inline getters from `include/ufs/ufshcd.h` and the generic
negotiator from `drivers/ufs/host/ufshcd-pltfrm.c`. ASan and UBSan
passed. Dispatch, IRQ result accumulation, mode responses, link
startup, scheduling and resource operations are simulated. The
test counts calls to the scan and PM boundaries. It does not run
a kernel, reproduce interrupt timing or exercise a G301 variant.

**Discovery.** With two lanes, HS gear 5 and PWM gear 1 as controls,
the normal request was `0x11`. A successful local HS read of zero,
a terminal timeout and positive UIC result 2 each produced zero
through the getter. Only the return status distinguished them.
Discovery ignored it and accepted PWM 1 in all three cases. This
reproduces a route to the first v126 mode byte given that input.
It cannot identify which command supplied the apparent PWM value.
The earlier lane write failure on the retry is outside this replay.

| HS input with PWM 1 available | Cached RX/TX | No negotiator | Generic HS host |
| --- | --- | --- | --- |
| Local zero or error | `0x21` | `0x21` | `0x21` |
| Peer zero or exhausted error | `0x12` | `0x12` | `0x11` at gear 1 |
| Both successful zero | `0x22` | `0x22` | untested |

The generic helper tests RX for HS support. When it declines
local PWM, the core uses the original parameters. On peer-only
fallback it instead selects symmetric HS at the lower gear.
These are requests, not evidence that hardware accepted a mode.

**Retries and attribution.** Local GET ran once. Peer GET stopped
after one successful zero, recovered on attempt two after a timeout,
or exhausted three attempts. Simulating the IRQ's result-bit OR on
the reused command preserved a positive error across two otherwise
successful replies. A wait expiring with an already completed command
returned its result. A failed peer auto-mode pre-switch left the
output untouched. Check status before consuming any value. A timeout
message alone cannot identify a terminal failure or a late reply.

**Recovery.** With PWM also zero or failed, discovery returned
`-EINVAL`. Parameter initialization logged the failure and returned
success. The scan reached LU addition at the initial slow-auto mode
without a gear change. Ordinary host restore and error-handler resets
used `init_dev_params=false`. Neither refreshed invalid capabilities
nor replaced a valid cached fallback, even after HS became available.
Explicit rediscovery recovered an invalid cache. Async reinitialization
with the max-gear quirk also retried an invalid cache, but reused a
valid one. A failed async mode change skipped LU addition and reached
the PM put.

A cold mode-change timeout exited through host teardown before async
scan, with IRQ enabled state cleared and no automatic reset. Positive
failure normalized to `-EIO`. The synchronous slice had already taken
its PM hold and did not reach the async put. This does not establish
a leak across the entire caller stack. Separately, after successful
scan, injected reset-time mode failure recovered on attempt two or
exhausted five attempts, restored both saved error masks and left
the host in error. Neither outcome retried gear discovery.

**Patch boundary.** Preserve successful zero fallback. Reject failed
reads before selecting or caching PWM and account for the caller's
log-and-continue behavior. Before propagating errors out of probe,
test PM and SCSI host unwind and establish how outstanding commands
are retired before rediscovery. A reset loop alone cannot correct
cached capability data. No kernel behavior or timeouts changed.

###### Offline UFS discovery fix after v126

On the separate Linux branch `grizzly-ufs-gear` based on
`82e3cf0b7f74`, the first patch unwinds synchronous probe failures
after host registration. The second checks both lane reads and
each local and peer gear read. Only a successful zero HS result
selects PWM. Invalid PWM zero returns `-EINVAL`, positive UIC
errors become `-EIO` and negative errors propagate. Neither a
partial capability record nor a fabricated PWM fallback is cached.

From `bringup/`, replay both the original and the patched kernel
using a trusted local Linux repository containing both revisions.
The harness compiles and executes code from the selected commit.

```sh
python3 replay-ufs-gear.py "$KERNEL"
python3 replay-ufs-gear.py "$KERNEL" --fixed "$(git -C "$KERNEL" rev-parse grizzly-ufs-gear)"
```

The original replay reproduced the previous output. The patched
ASan/UBSan replay rejected 18 terminal failures across the two
connected lane reads and four local/peer gear reads. Eight controls
covered HS, either direction falling back to PWM and dual PWM, each
with and without generic HS negotiation. Reset still reused valid
capabilities. A real zero followed by PWM gear 1 supported both
recovery on attempt two and saved-error restoration after five
failed attempts. Five isolated mutations of read status checking,
fallback, cache publication, error propagation and PM balance
each failed an assertion.

Cold failures after the host add reached the error state and
withdrew work, hwmon, the primary IRQ and host resources before
returning the PM hold without scheduling a scan. A failed host add
did not repeat cleanup. Synthetic invalidation before async reinit
exercised failed rediscovery. That path skipped LU addition, kept
the registered host and released the scan hold once.

The third patch drains variant completion IRQs before host release.
With four simulated IRQs per variant, the replay ran the Qualcomm
and MediaTek registration helpers through successful setup and
failure at each request. All ten cold failures released the handlers
they owned. The Qualcomm path released MSI vectors after handlers.
The arm64 UFS core, Qualcomm and MediaTek objects built with LLVM,
W=1 and -Werror.

These tests model resource calls. They do not prove physical
controller quiescence, physical interrupt delivery or late
completion attribution. Existing peer retry behavior is unchanged.
The series prevents a terminal read failure from masquerading as
a capability. It does not repair the underlying D1 interrupt delay
or the separate lane write timeout. No phone was used.

###### Offline review of the UFS discovery series

The original three patches remain on `grizzly-ufs-gear`. The
review branch `review/grizzly-ufs-gear` uses locally available
Omamobile kernel base `7ac3b99b3`. That base already includes
`d01d88a2a`, which clears stale peer UIC results. A transient
positive result followed by a good reply now succeeds. Exhausted
errors still stop discovery. No duplicate retry fix is needed.

The revised series separates five changes so that the new fatal
gear error path comes after its cleanup dependencies.

1. Scope the firmware-managed initial reset to the Qualcomm host
   and skip the variant exit put during failed platform probe.
2. Keep the Qualcomm IRQ registration count. Unwind partial
   MediaTek registration immediately and limit clock transitions
   to acquired IRQs. Preserve the described IRQ inventory.
3. Clear partial SCSI registration state. Before releasing shared
   handlers, issue interrupt mask writes for configured non-poll
   queues and the host. Drain error work and balance only the PM
   hold acquired after successful host registration.
4. Guard user PM access while the device WLUN is missing or an
   error pointer. Avoid duplicate hwmon publication on reinit.
5. Check lane and gear read status before consuming values, cache
   only complete capabilities and preserve valid PWM fallback.

Run from `bringup/` against the trusted local Linux repository.

```sh
python3 replay-ufs-gear.py "$KERNEL" --review "$(git -C "$KERNEL" rev-parse review/grizzly-ufs-gear)"
```

The reviewed replay includes the actual host-add error labels and
variant cleanup functions with simulated resource operations. It
covers partial task-management allocation, missing and error WLUNs,
duplicate hwmon registration, two cold firmware instances, clock
toggles after failed IRQ setup, polling queues and failure before
MCQ configuration. Ten separate mutations failed their assertions.
The original baseline and three-patch replays remain reproducible.

The simulated register writes establish call order only. They
cannot prove posted-write delivery, DMA quiescence, hardware PM
balance or late-reply attribution. No MMIO reads were added. The
review used a local Omamobile snapshot with squashed Linux history.
Verify current base, original Linux Fixes references and hardware
behavior before submission. No sign-offs or submissions were made.

###### Offline SCSI queue port after v126

The local Linux branch `review/grizzly-ufs-scsi` at
`688d3986d27e5f6ac263160858fbefae682530fd` is based on
`mkp/scsi.git` queue `f9fa2918348b315b033921e1eb0662b7918986ff`.
The original five-patch Omamobile branch remains separate.

The port splits the middle three patches by failure and origin.
MediaTek rolls back partial IRQ requests, keeps resume retryable
and limits clock toggles and affinity to owned handlers. A separate
variant cleanup hook preserves Qualcomm MSI message restore across
re-enable. The WLUN access guard and duplicate hwmon registration
fix are separate. Host cleanup distinguishes partial registration,
the scan PM hold and synchronous teardown. Ten fixes cite their
original Linux changes. The new variant hook is preparatory.

Run from `bringup/` against the local queue port.

```sh
python3 replay-ufs-gear.py "$KERNEL" --queue "$(git -C "$KERNEL" rev-parse review/grizzly-ufs-scsi)"
```

All eleven arm64 UFS builds passed with LLVM, W=1 and warnings
treated as errors. The final tree also built without UFS hwmon
and debugfs. Reapplying the exported patches reproduced each
built tree. Strict checkpatch passed with human sign-off pending.
The sanitizer replay covered IRQ request and controller enable
errors, one clock release per path, repeated ESI configuration,
affinity and retries after partial setup. Six negative controls
caught clock, MSI and MediaTek regressions. All previous replay
modes retained their results.

The replay uses simulated resource operations. Hardware interrupt
delivery, PM balance and DMA quiescence remain unverified. No new
MMIO reads or display changes. No device access or submission.

###### Offline v127 early UIC wait diagnostics

The first v126 attempt timed out during gear discovery and the subsequent
power change. Its retry stopped at the first 0x1560 lane write. Both
failed before Composer. The [v127 window](bringup/README.md#v127-uic-wait-window)
retains the independent runtime PM rejection diagnostic and extends
the early UIC capture from seven to fourteen probes. Both lane attributes
and both capability reads are included. No kernel changes, new MMIO
reads, timeout changes or relaxed NV checks.

The private build passed AVB verification, five-image checks, layout
checks and signed ramdisk readback. The collector differs only by its
trial tag. Nine negative archive tests were rejected. The packaged
BusyBox replay accepted the original rows from 39 saved traces under
a synthetic profile and exercised partial registration cleanup. New
probe behavior and log survival require an attended trial. No device
access or hardware result is recorded here.

###### Attended v127 UIC wait window

One stock D1 slot B trial at `3bb7aef` started at 2026-12-30 15:42:08
UTC. Both fresh backups passed phone and independent host checks for
all nine partitions. Both vendor boot readbacks matched. The fixture
verified all 131,027,802 payload bytes.

Two reads of the same retained console matched byte for byte including
the trial and boot markers. The new DropBox tail omitted early UFS, so
there is no independent second source for those events. All 14 probes
registered with zero reported misses. All 60 events decoded with no
reported loss. Seven commands returned success. No expiry or absent
command was observed. The 0x1587 capability read returned gear 5.
No 0x1586 read was observed.

| Attribute in capture order | Send to IRQ handler (µs) | Signalled to resumed (µs) | Dispatch to result (µs) |
| --- | ---: | ---: | ---: |
| 0x1580 | 12 | 4 | 41 |
| 0x1560 | 9 | 5 | 37 |
| 0x1571 | 104 | separate path | 139 |
| 0x1587 | 9 | 4 | 36 |
| 0x1580 | 9 | 130 | 165 |
| 0x1560 | 6 | 4 | 36 |
| 0x1571 | 1987 | separate path | 2019 |

The second 0x1580 delay followed interrupt-side completion. The second
power change spent most of its time before handler entry. These are
software timestamps. They cannot date hardware assertion or explain
the intermittent v126 failure. Keep the existing timeouts.

The direct and DropBox Composer records agreed on all four supplier
paths (R, E, E, R), with ON votes on the first, second and fourth.
The worker diagnostic rejected attribution with `parent-active`.
Keep the independent hold and frame-start mask. Timed warm return
was requested at 120.005829 s. Fastboot recorded Volume Down and
one B attempt. Stock A returned to its enforcing D1 baseline.
