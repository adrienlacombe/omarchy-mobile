<!-- SPDX-License-Identifier: MIT -->
# Grizzly M1 bring-up plan

[Stock Composer and UFS trial log](TRIALS-M1.md) · [Hardware and recovery log](TRIALS-M1-HARDWARE.md)

## Where it stands

The [v129 retry](TRIALS-M1.md#attended-v129-retry-with-multiple-foreign-runtime-pm-records)
captured twelve runtime PM records with task IDs different from the
vblank worker's. The [offline replay](TRIALS-M1.md#offline-v129-foreign-event-replay)
shows why the count leaves the worker's DSI0 path unresolved. Keep
frame-start masked and retain the independent scanout hold.

Both [v126 attempts](#v126-runtime-pm-rejection) stopped during UFS
startup. The first timed out on a `0x1587` read and a `0x1571` power
change. The unchanged retry timed out earlier on the first `0x1560`
lane write. Composer never ran, so the new diagnostic remains
untested on D1.
The [startup comparison](TRIALS-M1.md#offline-v126-ufs-startup-comparison)
found different completion requirements. The retry had command
completion pending and enabled after timeout. The first boot needed
a separate power event and showed an invalid attribute value.
Neither capture establishes when the controller signaled completion.
The [mainline gear replay](TRIALS-M1.md#offline-ufs-gear-replay-after-v126)
reproduced the same PWM fallback after a failed HS read and a
successful zero. Ordinary reset reused the cached mode. The origin
of the stock PWM reply remains unresolved.

The [v125 runtime PM investigation](TRIALS-M1.md#offline-runtime-pm-investigation-after-v125)
found that one runtime rejection can suppress all three reports.
The triggering event remains unknown.

The [v125 worker](#v125-parent-suspend-comparison) found the parent
already active on both attempts. The second suspend sweep began
266 µs after the first get returned and 657 µs after the retry get
returned. Neither run yielded a conflicting task ID. The retry also
lacked independent supplier paths. The [v124 trial](#v124-first-worker-conflict) recorded
a parent suspended status 10 µs after the sweep ended during the get.
The [offline replay](TRIALS-M1.md#offline-parent-suspend-replay-after-v124)
reproduced that timing with different tasks. Keep worker attribution
unavailable in both cases.

The [PM outcome diagnostic](bringup/README.md#pm-outcomes-after-an-idle-rejection)
recorded 11 raw and 11 normalized returns in the [v121 trial](#v121-pm-return-counts).
All were zero. One disable saw pending set before the worker saw it
clear and took the release path. The [cancellation replay](TRIALS-M1.md#offline-cancellation-replay-after-v121)
places the disable inside the worker get. Individual drops remain unproven.

The [v117 replay](TRIALS-M1.md#offline-zero-task-release-investigation-after-v117)
shows why filtering zero-task releases can hide interruptions. Keep
mixed release timing unavailable. The [v118 trial](#v118-zero-task-release-diagnostics)
counted six idle hits per helper without assigning a caller.
The [caller audit](TRIALS-M1.md#offline-caller-site-investigation-after-v118)
found two distinct vblank-disable calls. The [v119 trial](#v119-backend-release-callers)
recorded idle activity at both and nowhere else among 18 direct
call sites. The [reference audit](TRIALS-M1.md#offline-vblank-reference-balance-after-v119)
explains the temporary and retained puts. The [v120 trial](#v120-vblank-ownership)
recorded one queued enable and four disables with positive temporary
gets. None took the pending cancellation branch.
The [offline replay](TRIALS-M1.md#offline-cancellation-replay-after-v120)
found three cancellation timings compatible with v119's caller counts.
The [mainline model](bringup/dc9x00-vblank-model.h) tracks worker and
retained references by enable ticket across cancellation and re-enable.
A positive temporary disable get adds a separate obligation that must
settle before the retained put. See the [model limits](bringup/README.md#shared-scanout-ownership).
The [PM replay](TRIALS-M1.md#offline-runtime-pm-drop-evidence-after-v120)
shows why a put error alone cannot authorize a retry.
The [outcome model](TRIALS-M1.md#offline-put-disposition-after-v120)
settles confirmed drops even on PM error and quarantines unknown ones.
Individual reference drops on stock remain unproven.
Keep resources pinned and frame-start masked.

The offline [registration model](TRIALS-M1.md#offline-registration-ownership-after-v115)
now reserves the driver name through duplicate detection and provisional
publication. Cancellation after dispatch leaves the caller responsible
for the actual result. The [unregister replay](TRIALS-M1.md#offline-normal-unregister-after-v115)
found that manual bind and unbind can bypass the lookup gate. The
[ownership model](TRIALS-M1.md#offline-manual-callback-ownership-after-v115)
now drains these callbacks and requires confirmed private release before
reuse. The [cleanup replay](TRIALS-M1.md#offline-delayed-kobject-cleanup-after-v115)
shows that private free can precede the end of kobject cleanup. The
[cleanup model](TRIALS-M1.md#offline-independent-cleanup-ownership-after-v115)
now separates user drain from automatic withdrawal and retains both
paths through caller return and the cleanup tail. Kernel hooks remain
unproven. Keep frame-start masked.

[Driver-name lookup closure](TRIALS-M1.md#offline-driver-name-lookup-closure-after-v115)
requires independent evidence of withdrawal and final caller use.
Keep the bus and effective name reserved through rollback. The [lookup model](TRIALS-M1.md#offline-driver-name-ownership-after-v115)
now checks withdrawal, pending lookups and retained users. Real
publication hooks and consumer coverage remain open.
Keep frame-start masked.

[Failed registration pre-release checks](TRIALS-M1.md#offline-driver-list-pre-release-checks-after-v115)
now hold the private reference until delist returns, all cursor tickets
settle and the adapter confirms final node use and lookup exclusion.
[Driver-list reader lifetime](TRIALS-M1.md#offline-driver-list-reader-lifetime-after-v115)
still needs real kernel evidence. Keep frame-start masked.

[Delayed rollback model](TRIALS-M1.md#offline-worker-join-and-error-return-after-v115)
now requires a worker join before cleanup and delivers the saved
registration error once after retirement. The [caller analysis](TRIALS-M1.md#offline-delayed-rollback-after-v115)
still requires proof of wait safety and driver-list reader lifetime.
Keep frame-start masked.

[Failed registration rollback](TRIALS-M1.md#offline-failed-registration-controller-after-v115)
now closes and drains before native cleanup while retaining the
registration caller through its final return. Source-hook replays
cover module-link and driver-group errors. Keep frame-start masked.

[Real queue and unregister replay](TRIALS-M1.md#offline-real-queue-and-unregister-after-v115)
confirmed typed delivery accounting and a registry preflight before
unregister. Actual scheduling, cancellation and adapter lifetime
integration remain unverified. Keep frame-start masked.

[Wake and driver registry models](TRIALS-M1.md#offline-wake-and-registry-models-after-v115)
now track readiness, queue publishers, delivery runs and all enrolled
owners in a bounded driver epoch. Completion waits for delivery and
late issuers. Real dispatch and kernel integration remain open.
Keep frame-start masked.

[Wake and registry investigation](TRIALS-M1.md#offline-wake-and-driver-registry-after-v115)
requires durable readiness and driver-epoch enrollment before
publication. Bound-device lists and queue return values alone do
not establish delivery or complete unregister coverage.
Keep frame-start masked.

[Continuation ownership](TRIALS-M1.md#offline-continuation-ownership-after-v115)
now has typed publication, transfer, helper return, claim and unwind
in the offline model. Initial resume requires surviving captured PM
holds. Unregister closes and drains each modeled owner.
Keep frame-start masked.

[Typed continuation investigation](TRIALS-M1.md#offline-typed-continuation-after-v115)
requires explicit callback-transfer and helper-return acknowledgments,
per-link hold revalidation and unregister enrollment. Settled supplier
debt alone cannot authorize resumed hardware access.
Keep frame-start masked.

[Supplier put ownership](TRIALS-M1.md#offline-per-link-supplier-ownership-after-v115)
now distinguishes the caller's put from release-worker cleanup for
each preactivation. Continuous power and resumable callback transfer
remain separate obligations. Keep frame-start masked.

[Restart investigation](TRIALS-M1.md#offline-outstanding-cleanup-restart-after-v115)
found that a suspended probe needs an explicit callback continuation.
Supplier-link release may balance an outer PM reference before outer
return. Model per-link put ownership next. Keep frame-start masked.

[Debug reprobe ownership](TRIALS-M1.md#offline-debug-reprobe-ownership-after-v115)
now separates the outer PM interval from two inner generations.
The first stays uncommitted and must drain before the second starts.
Real restart recovery still needs integration. Keep frame-start masked.

[Retained-resource transfer](TRIALS-M1.md#offline-retained-resource-transfer-after-v115)
now lets settled link and domain memberships survive the probe tail
under bound-generation ownership. Cleanup records and downstream
work still block retirement. Keep frame-start masked.

[Typed probe replay](TRIALS-M1.md#offline-typed-probe-replay-after-v115)
covered success, early failure and direct bind. Successful retained
resources need transfer to bound ownership before the probe tail can
finish. Debug reprobe also needs a fresh inner identity under outer PM.
Keep frame-start masked.

[Generation lifecycle](TRIALS-M1.md#offline-generation-lifecycle-after-v115)
now has tested allocation, commit, invalidation and retirement in the
offline model. Typed PM and teardown derive authority from generation
records. Kernel integration must cover every publication path.
Keep frame-start masked.

[Binding identity investigation](TRIALS-M1.md#offline-binding-identity-after-v115)
found that notifier events cannot cover every probe and cleanup path.
Allocate an attempt generation before PM, commit successful binding
separately and retain invalidated generations through cleanup.
Keep frame-start masked.

[Bound teardown ownership](TRIALS-M1.md#offline-bound-teardown-ownership-after-v115)
now covers cleanup gets, balancing puts and callback return in the
offline model. Real integration still needs a non-reused binding
identity across consumer unbind. Keep frame-start masked.

[Withdrawal ordering](TRIALS-M1.md#offline-withdrawal-ordering-after-v115)
requires closing admission before removal notifications or registration
rollback drains callbacks. Bound-driver removal can itself request
runtime power. The model still needs separate teardown ownership.
Keep frame-start masked.

[Registration admission and inline retry](TRIALS-M1.md#offline-registration-admission-after-v115)
now have tested model gates. Registration rollback can dispatch pending
probes, so withdrawal must precede cleanup. A rejected inline delivery
can transfer to a synchronous rescan after all prior owners drain.
Keep frame-start masked.

[Asynchronous ownership](TRIALS-M1.md#offline-asynchronous-ownership-after-v115)
now separates scheduler return from callback completion and checks each
parent and supplier activation in the model. The real driver and bus
interface paths still need admission hooks. Keep frame-start masked.

[Asynchronous probe replay](TRIALS-M1.md#offline-asynchronous-probe-replay-after-v115)
found that the parent power request can precede a second match even
after the deferred worker finishes. Track the scheduling caller and
callback independently and check admission before parent activation.
Keep display consumers unpublished and frame-start masked.

[Deferred worker ownership](TRIALS-M1.md#offline-deferred-worker-ownership-after-v115)
now spans dequeue through the final device put in the offline model.
Real asynchronous probe and interface callbacks still need independent
coverage. Keep the driver unbound and frame-start masked.

[Kernel cleanup replay](TRIALS-M1.md#offline-kernel-cleanup-replay-after-v115)
found that deferred list deletion cannot certify worker cancellation.
Retain ownership from dequeue through final device put. The retry
needs an atomic handoff that preserves that hold. Keep display
consumers unpublished and frame-start masked.

[Failed probe tracking](TRIALS-M1.md#offline-failed-probe-tracking-after-v115)
now blocks premature retry and cleanup in the offline model. Real
attempt admission, surviving link gates and domain rollback evidence
still require core integration. Keep display consumers unpublished.

[Failed probe closure](TRIALS-M1.md#offline-failed-probe-closure-after-v115)
requires accounting outside the driver callback. A failed attach can
hide unresolved cleanup, and a successful put can leave a supplier
active. Keep display consumers unpublished and frame-start masked.

[PM producer tracking](TRIALS-M1.md#offline-pm-producer-tracking-after-v115)
now gates cleanup on ordered link, supplier and domain closure in the
offline model. The real kernel still needs to supply these acknowledgments
and retain callback storage. Keep frame-start masked.

[Kernel admission and PM cleanup](TRIALS-M1.md#offline-kernel-ownership-and-pm-fences-after-v115)
need a boot-lifetime owner and a separate guarantee that its callback
targets survive detach. Keep display consumers unpublished. A supplier
PM disable or a flushed link queue cannot authorize replacement.

[Persistent DSI0 ownership](TRIALS-M1.md#offline-persistent-dsi0-ownership-after-v115)
now covers forced removal, delayed PM jobs and stale completions across
rebind in the offline model. Platform ownership before publication and
a fence against late PM producers remain integration requirements.

[DSI0 admission and rebind](TRIALS-M1.md#offline-dsi0-admission-and-rebind-after-v115)
requires ownership before display clock registration and device
publication. Hold it across core detach and deferred PM cleanup.
Fresh driver instances can reuse local ticket values. Keep the
affected nodes disabled and frame-start masked.

[v115](TRIALS-M1.md#attended-v115-dsi0-resume-entry-paths) confirmed
DSI0 supplier traversal during all four backend gets. The second
enable took the supplier reference without a new ON vote. Guard
backend acquisition even when power is already available. Runtime
flag snapshots remain denied and safe release remains unproven.

[v114](TRIALS-M1.md#attended-v114-dsi0-get-windows) resolved all four
backend gets at nanosecond precision. Three ON pairs matched the
index-zero supplier. The second enable completed without another
vote. Link structure was stable, but SELinux denied the runtime flag
reads. [Execution evidence](TRIALS-M1.md#offline-supplier-activation-after-v114)
shows four successful named resumes. Gets 1, 2 and 4 traversed a
runtime-enabled supplier link. Get 3 lacks a stack at resume entry.
Strict snapshot identity remains open. Guard reset and enable before
backend acquisition and keep frame-start masked.

[v113](TRIALS-M1.md#attended-v113-dsi0-supplier-identity) put all
three ON pairs inside index-zero resume intervals. The
[offline investigation](TRIALS-M1.md#offline-supplier-evidence-after-v113)
found denied link flag reads, four timestamp ties and a likely second
enable inside an existing ON interval. Identity remains open.
Keep frame-start masked and guard both acquisitions.

[v112](TRIALS-M1.md#attended-v112-runtime-resume-paths) confirmed
parent then supplier recursion for all three DSI0 ON requests.
The [candidate supplier](TRIALS-M1.md#offline-device-identity-after-v112)
is the controller's virtual DSI0 device at domain index zero. Live
endpoint attribution remains open. Gate reset and atomic enable
before backend acquisition. Keep frame-start masked.

[v111](TRIALS-M1.md#attended-v111-dsi0-on-call-paths) traced all three
DSI0 ON requests through backend power acquisition. Cover atomic enable
as well as postclose reset before that acquisition. The
[ownership check](TRIALS-M1.md#offline-shared-backend-acquisition-after-v111)
must also cover pre-probe activation. The exact supplier edge remains open. Keep frame-start masked.

[v110](TRIALS-M1.md#attended-v110-reset-power-requests) placed DSI0
ON inside synchronous backend resume before both parent callback
entries. The later reply preceded reset by 1.862 ms. This supports
supplier activation. Ownership and safe isolation remain open.

[v109](TRIALS-M1.md#attended-v109-dsi0-vote-ordering) captured all
six DSI0 vote pairs. An OFF reply followed PHY return by 1.447 ms.
An ON reply preceded the next reset by 1.031 ms. Keep resources
pinned across reset. Physical isolation remains unproven. Stock A
recovered.

[v108](TRIALS-M1.md#attended-v108-platform-vote-overflow) exceeded
the 64-event platform vote limit and signaled the CRTC fence in
software. The corrected rescue verified both backups on the usual
disk layout. Stock A recovered. That capture lost vote timing.
The [platform audit](bringup/README.md#platform-isolation-after-v107)
found no independent proof of physical isolation.

[v107](TRIALS-M1.md#attended-v107-lane-observations) took the direct
high-speed disable path. All five stop bits were set on ULPS exit
350.752 ms before power-off. No fresh lane sample covered shutdown.
The [PHY audit](bringup/README.md#physical-stop-evidence-after-v106)
still applies. Keep output off and frame-start masked.

[v106](TRIALS-M1.md#attended-v106-reset-and-dsi-shutdown) traced both
full resets to DRM postclose. The last DSI read succeeded with idle
status and both PHY updates returned zero. The final reset came after
power-off. Physical lane stop and safe rollback remain unproven.

[v105](TRIALS-M1.md#attended-v105-suspend-layer-decisions) confirmed
that stock accepted all-zero samples across all twelve layers before
and after fence disable. Fetch retirement remains unproven. Stock A
recovered. Keep frame-start masked and the driver unbound.

[v104](TRIALS-M1.md#attended-v104-reset-wait-and-normal-initialization)
confirmed that the stock reset path timed out before normal TE enable
and sleep exit. Stock A recovered. The dedicated panel-wait series is
closed. The [mainline sequence](bringup/README.md#deferred-panel-wait)
has passed offline tests. Hardware integration remains open.

**Keep holding Volume Down through a black screen until Fastboot
is visible. If only one B try remains, select and verify stock A
immediately.** See [return risks](#return-risks) before staging.

## Next steps

1. **Qualify stop and fetch retirement before binding D1.** The
   [DC9400 retirement audit](bringup/README.md#dc9400-fetch-retirement-and-shutdown)
   found no qualified issue stop, read drain or backend idle proof.
   The [reserved image review](bringup/README.md#one-immutable-reserved-image)
   rules out relying on a reservation alone through timed restart.
   The [blender replay](bringup/README.md#first-light-with-a-blender-pattern)
   isolated pattern programming from mask addresses. The
   [layerless path review](bringup/README.md#layerless-blender-to-dsi0)
   found a separate blender size gate and reproduced PHY power-off on
   a simulated busy timeout. Require a proven zero-layer stream, inactive
   readers and safe shutdown. Keep the output off.
   The [layer completion review](bringup/README.md#independent-layer-completion-after-v105)
   found a separate front-end signal but no generation or guarantee of
   final response ordering. Keep it diagnostic only.
   The [fetch-stop review](bringup/README.md#dc9400-fetch-stop-acknowledgement)
   requires a fresh acknowledgement that holds off queued and future
   requests while accepted transactions drain. The
   [interconnect review](bringup/README.md#can-the-display-interconnect-stop-new-reads)
   and [public wrapper review](bringup/README.md#public-dpu-gatekeeper-and-fabdisp-evidence)
   identified gatekeeper activity inputs but no qualified stop.
   Require response progress and cancellation of parked requests before
   mapping reuse.
   Keep the driver unbound and frame-start masked. The
   [shared owner](bringup/README.md#shared-scanout-ownership) keeps
   power and mappings pinned through recovery until separate bus drain,
   backend idle and power safety checks pass in offline tests.
   The [first-transfer review](bringup/README.md#first-scanout-with-diagnostic-te)
   identifies the hardware evidence still needed. Block live
   submission until transfer timing, completion and fetch retirement
   are independently qualified. The [freshness audit](bringup/README.md#te-freshness-before-binding-d1)
   found no edge timestamp or proven propagation bound in the six
   waits. The [DC9400 timing fields](bringup/README.md#dc9400-te-timing-evidence)
   need an independent time reference and a bound on capture uncertainty.
   The [SOF audit](bringup/README.md#can-start-of-frame-date-a-te-rise)
   found no matching hardware capture. Keep TE delivery diagnostic only.
   Leave the [offline model](bringup/README.md#offline-deferred-te-integration-model)
   unbound.
   On reset, complete initialization and the 120 ms wake delay before
   sampling a fresh TE baseline on an active CRTC. Preserve the existing
   already-enabled handoff. Verify a TE-backed source and balanced
   runtime power and vblank references before binding the helper.
   Keep the [flip model](TRIALS-M1.md#offline-single-frame-interrupt-and-fence-handling)
   fail-closed on unknown latch identity. Qualify the BE interrupt bank
   separately before access. Keep mainline frame-start masked and DSI0
   host and PHY TX reads disabled.
2. **Observe startup failures during necessary backups if feasible.**
   The return-check and v93 rescues stopped at lane setup and the v82
   rescue at NOP OUT. None reached the fixture. The [rescue tracing study](TRIALS-M1.md#offline-rescue-tracing-after-v92)
   describes a possible opt-in path. Keep the verified rescue unchanged
   pending separate implementation and validation.

## v126 runtime PM rejection

**Both attempts stopped before payload transfer.** See the
[first attempt](TRIALS-M1.md#attended-v126-ufs-timeouts-before-runtime-pm-capture)
and [unchanged retry](TRIALS-M1.md#attended-v126-retry-ufs-lane-timeout).

The [first rejection diagnostic](bringup/README.md#v126-runtime-pm-rejection)
uses existing records. Only the tagged collector changed in the
46-entry inventory. The probe scripts, kernel and payload are unchanged.

1. Offline, run `python3 check-v101-build.py --v126 V125_DIR V126_DIR`
   in bringup. Check the manifest, tag, image signatures, layout and
   payload digest. Stop on any mismatch.
2. Slot B staging carries boot and recovery risk. Require separate
   attended approval and [all preconditions](#before-every-trial).
   Follow steps 2–4 of the [v104 runbook](#v104-runbook) with the
   corrected rescue and v126. Stop below 20 GB free or if either
   fresh nine-partition backup fails verification. Preserve the NV
   guard, 120-second return, independent hold and frame-start mask.
3. Return to verified stock A even if the transfer fails. Compare the
   two copies. Expect four validated paths or a matching rejection
   pair. Report missing evidence explicitly. Assess the worker and
   sweep separately without relaxing attribution or retrying.

## v125 parent suspend comparison

**Closed after two attempts.** See the [first result](TRIALS-M1.md#attended-v125-parent-suspend-comparison)
and [unchanged retry](TRIALS-M1.md#attended-v125-retry-parent-suspend-comparison).

The [sweep comparison](bringup/README.md#v125-parent-suspend-comparison)
uses existing suspend and PM records. Only the tagged collector changed
in the 46-entry inventory. The repeat build, AVB, layout and archived
vendor boot comparison passed. Probe scripts and register access are unchanged.

1. In bringup, run `python3 check-v101-build.py --v125 V124_DIR V125_DIR`.
   Confirm the tag, manifest, D1 kernel and 131,027,802-byte payload.
2. With separate approval for one attended attempt, apply
   [all preconditions](#before-every-trial) and steps 2–4 of the
   [v104 runbook](#v104-runbook) with the corrected rescue and v125.
   Recheck 20 GB free. Verify all nine partitions independently in
   both fresh backups. Preserve the NV guard, 120-second return
   and mainline frame-start mask.
3. Return to verified stock A. Compare the copies and check all four
   independent paths. For a qualifying parent suspended conflict,
   report the sweep index, gap and task comparison. Record missing
   evidence explicitly. Keep the independent hold pinned.

## v124 first worker conflict

**Closed after one attempt.** See the [attended result](TRIALS-M1.md#attended-v124-first-worker-conflict).
The checklist below is historical.

**Built offline.** The [first conflict record](bringup/README.md#v124-first-worker-conflict)
uses existing runtime PM events. Only the tagged collector changed
in the 46-entry inventory. The repeat build, AVB, layout and archived
vendor boot comparison passed. No probe or register access changed.

1. In bringup, run `python3 check-v101-build.py --v124 V123_DIR V124_DIR`.
   Confirm the tag, manifest, D1 kernel and 131,027,802-byte payload.
2. With separate approval for one attended attempt, apply
   [all preconditions](#before-every-trial) and steps 2–4 of the
   [v104 runbook](#v104-runbook) with the corrected rescue and v124.
   Recheck 20 GB free. Verify all nine partitions independently in
   both fresh backups. Preserve the NV guard, 120-second return
   and mainline frame-start mask.
3. Return to verified stock A. Compare copies and check all four
   independent paths. For a task rejection, compare the first conflict
   with the worker bracket and any cancellation. Report missing detail
   or ambiguous ordering explicitly. Keep the independent hold pinned.

## v123 worker rejection diagnostics

**Closed after one attempt.** See the [attended result](TRIALS-M1.md#attended-v123-worker-rejection-diagnostics).
The checklist below is historical.

**Built offline.** The [rejection diagnostic](bringup/README.md#v123-worker-rejection-diagnostics)
changes only the tagged collector in the 46-entry inventory. The repeat
build, AVB, layout and archived vendor boot comparison passed. The
probe scripts and register access are unchanged.

1. In bringup, run `python3 check-v101-build.py --v123 V122_DIR V123_DIR`.
   Confirm the tag, manifest, D1 kernel and 131,027,802-byte payload.
2. With separate approval for one attended attempt, apply
   [all preconditions](#before-every-trial) and steps 2–4 of the
   [v104 runbook](#v104-runbook) using the corrected rescue and v123.
   Recheck 20 GB free and independently verify all nine partitions
   in both fresh backups. Keep the NV guard, 120-second return and
   mainline frame-start mask.
3. Return to verified stock A. Compare matching copies. Record either
   the complete worker result or its rejection reason, sample count,
   stack count and shared veto. Record missing evidence explicitly.
   Keep the independent hold pinned.

## v122 worker resume

**Closed after one attempt.** See the [attended result](TRIALS-M1.md#attended-v122-worker-resume).
The checklist below is historical.

**Built offline.** The [v121 replay](TRIALS-M1.md#offline-cancellation-replay-after-v121)
left the worker get outside the four saved supplier windows.
The [new diagnostic](bringup/README.md#v122-worker-resume) reuses the
existing runtime PM events and entry stack. No additional probe or
register access is needed. The tagged collector alone changed in the
46-entry inventory. The signed ramdisk, AVB, layout, archived vendor
boot readback and repeat collector build passed offline.

1. In bringup, run `python3 check-v101-build.py --v122 V121_DIR V122_DIR`.
   Confirm the tag, private manifest, unchanged D1 kernel and payload.
2. With separate approval for one attended attempt, apply
   [all preconditions](#before-every-trial) and steps 2–4 of the
   [v104 runbook](#v104-runbook) using the corrected rescue and v122
   bundle. Recheck 20 GB free. Require fresh independent checks of all
   nine partitions in both backups. Preserve the NV guard, 120-second
   return and mainline frame-start mask.
3. Return to verified stock A. Compare worker and disable observations
   only within that boot. Report any missing or rejected path. Keep
   mixed release timing unavailable and the independent hold pinned.

## v121 PM return counts

**Closed after one attempt.** See the [attended result](TRIALS-M1.md#attended-v121-pm-return-counts).
The checklist below is historical.

The private build changed the tagged collector alone
among 46 archive entries. The v120 probe script, kernel, runtime, NV
guard, 120-second return and other four images are unchanged. The
rebuilt collector matched byte for byte. AVB, signed ramdisk readback
and layout checks used saved inputs. No device acceptance is implied.

1. Run `python3 check-v101-build.py --v121 V120_DIR V121_DIR` in
   bringup. Check the fresh tag and signed image against the private
   manifest. Keep frame-start masked.
2. Require separate approval, [all preconditions](#before-every-trial)
   and steps 2–4 of the [v104 runbook](#v104-runbook) with the corrected
   rescue and v121 bundle. Recheck 20 GB free and independently verify
   both fresh nine-partition backups before the trial.
3. Return to stock A after one attempt and verify Android. Apply the
   [PM outcome checks](bringup/README.md#pm-outcomes-after-an-idle-rejection).
   Report the two histograms separately if present. Leave attribution
   unavailable on mixed traces and keep unresolved references pinned.

## v120 vblank ownership

**Closed after one attempt.** See the [attended result](TRIALS-M1.md#attended-v120-vblank-ownership)
and [offline verification](TRIALS-M1.md#offline-v120-vblank-ownership).
The checklist below is historical.

1. Run `python3 check-v101-build.py --v120 V119_DIR V120_DIR` in
   bringup. Check the fresh tag, signed ramdisk, AVB, layout and pinned
   D1 boot image. Only the collector and probe script may change in
   the inventory.
2. Follow [all preconditions](#before-every-trial) and steps 2–4 of
   the [v104 runbook](#v104-runbook) with the corrected rescue and
   v120 bundle. Require at least 20 GB free and both fresh verified
   shared-store and standalone backups of all nine partitions.
   Preserve the NV guard, 120-second return and mainline frame-start mask.
3. Return to stock A and verify Android before interpreting results.
   Apply the [decision checks](bringup/README.md#v120-vblank-ownership).
   Report the enable result, worker and cancellation decisions,
   disable state and temporary get separately. Preserve all unavailable
   markers and keep resources pinned. Stop after one attempt.

## v119 backend release callers

**Closed after one attempt.** The [result](TRIALS-M1.md#attended-v119-backend-release-callers)
shows one idle hit per disable branch. The checklist below is historical.

[Offline verification](TRIALS-M1.md#offline-v119-backend-release-callers).

1. Run `python3 check-v101-build.py --v119 V118_DIR V119_DIR` in
   bringup. Verify the fresh tag, signed ramdisk, AVB, layout and
   pinned D1 boot image. Require changes to exactly the collector
   and probe script in the archive.
2. Follow [all preconditions](#before-every-trial) and steps 2–4 of
   the [v104 runbook](#v104-runbook) with the corrected rescue and
   v119 bundle. Require at least 20 GB free and both fresh verified
   shared-store and standalone backups of all nine partitions.
   Preserve the NV guard, 120-second return and mainline frame-start mask.
3. Return to stock A and verify Android before interpreting results.
   Apply the [caller checks](bringup/README.md#v119-backend-release-callers).
   Report the two vblank-disable branches separately, including zero
   counts or the first obstacle. Keep resources pinned. Stop after
   one attempt even if the capture is incomplete.

## v118 zero-task release diagnostics

**Closed after one attempt.** The [result](TRIALS-M1.md#attended-v118-zero-task-release-diagnostics)
preserves the first zero-task rejection alongside separate counts.
The checklist below is historical.

[Offline verification](TRIALS-M1.md#offline-v118-zero-task-release-diagnostics).

1. Run `python3 check-v101-build.py --v118 V117_DIR V118_DIR` in
   bringup. Check the fresh tag, signed ramdisk, AVB, layout and payload.
   Require a collector-only archive change and the pinned D1 boot image.
2. Follow [all preconditions](#before-every-trial) and steps 2–4 of
   the [v104 runbook](#v104-runbook) with the corrected rescue and
   v118 bundle. Require at least 20 GB free and both fresh verified
   shared-store and standalone backups of all nine partitions.
   Preserve the NV guard, 120-second return and mainline frame-start mask.
3. Return to stock A and verify Android before interpreting results.
   Apply the [zero-task checks](bringup/README.md#v118-zero-task-release-diagnostics).
   Record the separate counts or first obstacle if task zero occurs.
   Keep mixed release timing unavailable and resources pinned. Stop
   after one attempt even if the capture is incomplete.

## v117 backend release diagnostics

**Closed after one attempt.** The [result](TRIALS-M1.md#attended-v117-backend-release-diagnostics)
identifies a zero task ID at the sixth release record. Release
ownership remains unresolved. The checklist below is historical.

[Offline build](TRIALS-M1.md#offline-v117-backend-release-diagnostics).
One attended trial requires separate approval. The goal is to explain
an unavailable release stream or record complete release calls.

1. Run `python3 check-v101-build.py --v117 V116_DIR V117_DIR` in
   bringup. Check the fresh tag, signed ramdisk, AVB, layout and payload.
   Only the collector may change inside the archive.
2. Follow [all preconditions](#before-every-trial) and steps 2–4 of
   the [v104 runbook](#v104-runbook) with the corrected rescue and
   v117 bundle. Require 20 GB free and fresh verified shared-store
   and standalone copies of all nine partitions before staging.
   Preserve the NV guard, 120-second return and mainline frame-start mask.
3. Return to stock A and verify Android. Check direct console identity,
   profile, frame join and the Android copy. Apply the
   [release checks](bringup/README.md#v116-backend-power-releases).
   If a [diagnostic](bringup/README.md#backend-release-diagnostics-after-v116)
   appears, record it separately. A zero task ID cannot identify a
   caller. Never recover a partial release sequence or infer physical
   shutdown. Stop after one attempt even if evidence is incomplete.

## v116 backend power releases

**Closed after one attempt.** The [result](TRIALS-M1.md#attended-v116-backend-power-releases)
confirms all four acquisitions but leaves the releases unresolved.
Keep resources pinned. The checklist below is historical.

[Offline verification](TRIALS-M1.md#offline-v116-backend-power-releases).
One attended trial needs separate approval. This stock fixture can
observe release calls. It cannot run the offline ownership model.

1. In bringup run `python3 check-v101-build.py --v116 V115_DIR V116_DIR`.
   Confirm the tag, D1 pin, AVB, layout, signed ramdisk and payload.
2. Follow [all preconditions](#before-every-trial) and steps 2–4 of
   the [v104 runbook](#v104-runbook) with the corrected rescue and
   v116 bundle. Require 20 GB free and both fresh verified copies of
   all nine partitions before staging. Keep the NV guard, 120-second
   return and mainline frame-start mask unchanged.
3. Return to stock A and verify Android before interpreting results.
   Follow the [release checks](bringup/README.md#v116-backend-power-releases).
   Record failed calls and unattributed puts separately. Stop after one
   attempt even if probe setup fails or evidence is incomplete.

## v115 DSI0 resume entry paths

**Closed after one attempt.** See the [result](TRIALS-M1.md#attended-v115-dsi0-resume-entry-paths).

[Offline verification](TRIALS-M1.md#offline-v115-dsi0-resume-entry-paths).
One attended attempt requires separate approval. Keep the mainline
driver unbound, resources pinned and frame-start masked.

1. In bringup run `python3 check-v101-build.py --v115 V114_DIR V115_DIR`.
   Verify the D1 boot pin, fresh tag, AVB, signed ramdisk, layout and
   unchanged payload. Stop on any mismatch.
2. Follow [all preconditions](#before-every-trial) and steps 2–4 of
   the [v104 runbook](#v104-runbook) with the corrected rescue and
   v115 images. Require 20 GB free and both fresh verified copies of
   all nine partitions. Keep the NV guard and 120-second return.
3. Recover and verify stock A first. Follow the [entry checks](bringup/README.md#v115-dsi0-resume-entry-paths).
   Report the four stacks, three ON joins and strict snapshot status
   separately. Stop after one attempt even if trace evidence is missing.

## v114 DSI0 get windows

**Closed after one attempt.** See the [result](TRIALS-M1.md#attended-v114-dsi0-get-windows).

[Offline verification](TRIALS-M1.md#offline-v114-dsi0-get-windows).
One separately approved attended attempt only. Keep the mainline
driver unbound, resources pinned and frame-start masked.

1. In bringup run `python3 check-v101-build.py --v114 V113_DIR V114_DIR`.
   Verify the D1 boot pin, unique tag, AVB, signed ramdisk, layout and
   unchanged payload. Stop on any mismatch.
2. Apply [all preconditions](#before-every-trial) and steps 2–4 of
   the [v104 runbook](#v104-runbook) with the corrected rescue and
   v114 images. Require 20 GB free and both fresh verified copies of
   all nine partitions. Keep the NV guard and 120-second return.
3. Recover and verify stock A first. Follow the [get checks](bringup/README.md#v114-dsi0-get-windows).
   Report the three ON joins, any extra get, structural stability and
   flag visibility separately. Stop after one attempt even if the
   second rendering or a link flag is unavailable.

## v113 DSI0 supplier identity

**Closed after one attempt.** See the [result](TRIALS-M1.md#attended-v113-dsi0-supplier-identity).

[Offline verification](TRIALS-M1.md#offline-v113-dsi0-supplier-identity).
One separately approved attended attempt only. Keep the mainline
driver unbound, resources pinned and frame-start masked.

1. In bringup run `python3 check-v101-build.py --v113 V112_DIR V113_DIR`.
   Verify the D1 boot pin, unique tag, AVB, signed ramdisk, layout and
   unchanged payload. Stop on any mismatch.
2. Follow [all preconditions](#before-every-trial) and steps 2–4 of
   the [v104 runbook](#v104-runbook) with the corrected rescue and
   v113 images. Require 20 GB free and both fresh verified copies of
   all nine partitions. Keep the NV guard and 120-second return.
3. Recover and verify stock A first. Follow the [supplier checks](bringup/README.md#v113-dsi0-supplier-identity)
   for both postclose gets and the intervening enable. Report topology
   and execution separately. Stop after one attempt even if incomplete.

## v112 runtime resume paths

**Closed after one attempt.** See the [result](TRIALS-M1.md#attended-v112-runtime-resume-paths).

[Offline verification](TRIALS-M1.md#offline-v112-runtime-resume-paths).
One separately approved attended attempt only. Keep the mainline
driver unbound, resources pinned and frame-start masked.

1. Run `python3 check-v101-build.py --v112 V111_DIR V112_DIR` in
   bringup. Check the unique tag, AVB, signed ramdisk, layout and
   unchanged payload. Stop on any mismatch, including the D1 boot pin.
2. Follow [all preconditions](#before-every-trial) and steps 2–4 of
   the [v104 runbook](#v104-runbook) with the corrected rescue and
   v112 images. Require 20 GB free and both fresh verified copies of
   all nine partitions. Keep the NV guard and 120-second return.
3. Recover and verify stock A first. Follow the [resume checks](bringup/README.md#v112-runtime-resume-paths)
   for both postclose requests and the intervening enable request.
   Record unknowns individually. Stop after one attempt.

## v111 DSI0 ON call paths

**Closed after one attempt.** See the [result](TRIALS-M1.md#attended-v111-dsi0-on-call-paths).

[Offline evidence](TRIALS-M1.md#offline-v111-dsi0-on-call-paths).
One separately approved attended attempt only. The driver stays unbound,
resources pinned and frame-start masked. No new register reads.

1. From bringup run
   `python3 check-v101-build.py --v111 V110_DIR V111_DIR`.
   Confirm the tag, signed ramdisk, AVB, layout, original payload
   and exact two-member archive change before using the images.
2. Follow [all preconditions](#before-every-trial) and steps 2–4 of
   the [v104 runbook](#v104-runbook) with the corrected rescue and
   v111 images. Preserve the 20 GB floor, fresh shared-store and
   standalone backups, NV guard and 120-second return. Recover A first.
3. Apply the [call path checks](bringup/README.md#dsi0-on-call-paths).
   Compare all three sends against the reset and enable brackets.
   Report missing or conflicting paths as inconclusive. Stop after
   one attempt even if the trace is incomplete.

## v110 reset power requests

**Closed after one attempt.** See the [result](TRIALS-M1.md#attended-v110-reset-power-requests).

[Offline evidence](TRIALS-M1.md#offline-v110-reset-power-requests).
One separately approved attempt only. Keep the driver unbound,
resources pinned and frame-start masked.

1. Run `python3 check-v101-build.py --v110 V109_DIR V110_DIR` from
   bringup. Check the pinned D1 module, six reviewed sites, unique
   tag, signed contents, layout and original payload.
2. Follow [all preconditions](#before-every-trial) and steps 2–4 of
   the [v104 runbook](#v104-runbook) with the corrected rescue and
   v110 images. Allow space for both fresh backups above the 20 GB
   floor. Keep the NV guard and 120-second return. Recover A first.
3. Apply the [postclose comparison](bringup/README.md#postclose-reset-power-comparison).
   Compare the DSI0 ON send and reply with BE and FE acquisition,
   synchronous runtime resume and the parent callback. Stop after
   one attempt even if attribution fails.

## v109 bounded platform votes

**Closed after one attempt.** See the [result](TRIALS-M1.md#attended-v109-dsi0-vote-ordering).

[Offline evidence and limits](TRIALS-M1.md#offline-v109-bounded-platform-votes).
One separately approved attempt only. Keep the driver unbound and
frame-start masked.

1. Run `python3 check-v101-build.py V108_DIR V109_DIR` from bringup.
   Require a collector-only change inside the archive, a new tag,
   matching signed contents, pinned modules, layout and payload checks.
2. Follow [all preconditions](#before-every-trial) and steps 2–4 of
   the [v104 runbook](#v104-runbook) with the corrected rescue and
   v109 images. Require 20 GB free and both fresh verified backups.
   Keep the NV guard and 120-second return. Return to stock A first.
3. Require the tagged direct console, joined frame, matching available
   Android rows and complete LP/DX comparison. Apply the
   [vote checks](bringup/README.md#passive-platform-vote-comparison).
   Compare every DSI0 OFF send and reply against the poll, PHY off,
   PHY return and next reset. Report any intervening or later ON.
   An absent reset precludes ordering against reset. Stop even if the
   comparison is inconclusive.

## v108 passive platform votes

**Closed after one fixture boot.** See the [result](TRIALS-M1.md#attended-v108-platform-vote-overflow).

Use the [LUN-aware rescue](bringup/NV-STORE.md#d1-rescue-identity-after-disk-renumbering).
Verify the rebuilt bundle and retain the current v108 fixture unchanged.

1. Check the [scope](TRIALS-M1.md#offline-v108-platform-vote-ordering)
   and run `python3 check-v101-build.py --v108 V107_DIR V108_DIR` from
   bringup. Repeat the pinned module, tag, image and layout checks.
2. With separate approval follow [all preconditions](#before-every-trial)
   and steps 2–4 of the [v104 runbook](#v104-runbook) for one v108 boot.
   Require fresh verified backups, the NV guard and 120-second return.
3. Recover stock A first. Check the tagged direct frame and Android copy.
   Apply the [vote comparison](bringup/README.md#passive-platform-vote-comparison).
   Stop after one attempt even if no vote was captured. Keep frame-start
   masked and the mainline driver unbound.

## v107 passive lane check

**Closed after one attempt.** See the [result](TRIALS-M1.md#attended-v107-lane-observations).

[Scope and stopping rule](TRIALS-M1.md#offline-v107-lane-observations).
Keep all power, guard, reset, trigger and interrupt settings unchanged.

1. Run `python3 check-v101-build.py --v107 V106_DIR V107_DIR` from
   bringup. Repeat the [offline checks](bringup/README.md#offline-v104-comparison)
   for the pinned D1 modules, unique tag, signed contents and layout.
2. Follow [all preconditions](#before-every-trial) and steps 2–4 of
   the [v104 runbook](#v104-runbook) with the v107 bundle. One separately
   approved attempt, then return to stock A.
3. Require a tagged direct console, valid frame and complete LP and DX
   rows. Compare available Android copies. Follow the
   [lane decoder instructions](bringup/README.md#physical-stop-evidence-after-v106).
   Report the route, read and exit results, available lane fields and
   their timing relative to disable. Never substitute a previous sample
   for a missing read. A direct disable without lane observations is
   informative only about the software path. End the check here.

## v106 passive reset and DSI check

**Closed after one attempt.** See the [result](TRIALS-M1.md#attended-v106-reset-and-dsi-shutdown).

[Question and evidence limits](TRIALS-M1.md#offline-v106-reset-and-dsi-shutdown).
Keep the mainline driver unbound and frame-start masked. No new MMIO
reads, synthetic shutdown, pattern programming or reset requests.

1. Run `python3 check-v101-build.py --v106 V105_DIR V106_DIR` from
   bringup and the [offline checks](bringup/README.md#offline-v104-comparison).
   Check all sites, actual signed contents, tag, layout and payload.
2. Follow [all preconditions](#before-every-trial) and steps 2–4 of the
   [v104 runbook](#v104-runbook) with the v106 bundle. Stop after one
   separately approved attempt. Return to verified stock A.
3. Require the exact direct trial tag and valid frame record first.
   Feed only the complete ordered DX lines starting with `DX ` to
   `python3 decode-stock-stop.py`. Compare with SD timing and the
   second copy where available. Treat absence, ambiguity, conflicts,
   or a read failure as unknown for the affected observation. A missing
   pair of update results leaves PHY callback execution unconfirmed.
   Preserve the earlier handoff and all release restrictions.

## v105 passive suspend check

[Question and stopping rule](TRIALS-M1.md#offline-v105-suspend-sweep).
**Closed after one attempt.** See the
[observed layer decisions](TRIALS-M1.md#attended-v105-suspend-layer-decisions).
This cannot qualify the gatekeeper, prove scanout or authorize binding.

1. Compare the private v104 and v105 bundles with
   `python3 check-v101-build.py --v105 V104_DIR V105_DIR` from bringup.
   Verify the signed contents, tag, sites and placement as in the
   [comparison procedure](bringup/README.md#offline-v104-comparison).
2. Follow [all preconditions](#before-every-trial), including the disk
   floor, fresh shared-store and standalone checks and attended return.
   Follow steps 2–4 of the [v104 runbook](#v104-runbook) for v105.
3. After recovery require the exact fresh boot tag on the direct console,
   intact frame record and complete SD sequence. Check the first sweep
   after a recorded fence-disable return separately from earlier sweeps.
   Compare available second-copy rows. Treat missing detail, conflicting
   copies or a sweep without the required context as inconclusive.
   Keep pins and power requirements unchanged regardless of the result.

## v104 runbook

**Closed after one attempt.** Historical checklist for the [v104 question](TRIALS-M1.md#offline-v104-saved-replay-and-stopping-rule).
The offline build grants no device approval. Keep the mainline interrupt
mask, guard and 120-second return unchanged.

1. **Verify offline.** Use the [v104 comparison](bringup/README.md#offline-v104-comparison).
   Check all five image hashes, AVB and the unpacked inventory, signed
   ramdisk readback and boot layout. Check the original payload digest
   and 131,027,802-byte length. Reject a stale tag or a mismatch.
2. **Before staging.** Apply [every precondition](#before-every-trial),
   including explicit approval and 20 GB free. Verify the fresh nine
   partitions on the rescue and independently on the host in both
   the shared-store and standalone backups. Catch Fastboot and verify
   A before staging. Stop on any failure.
3. **Observe one attempt.** Use the approved B-only staging procedure.
   Verify readbacks with A selected. Save the checked slot dump,
   select and verify B, then arm `observe-stock-return.py` against the
   saved A dump. Require `armed` before reboot. If arming fails,
   reselect and verify A without booting B. Send the unchanged
   payload once with `send-stock-composer.py` only to the verified
   endpoint after the NV guard. Never resend on B re-entry.
4. **Recover first.** Follow [return risks](#return-risks). Hold Volume
   Down through black screens to Fastboot. Record counters before
   selecting and verifying A, then restore Android and check its health
   against the baseline. Do not spend a last B try collecting evidence.
5. **Read the evidence.** Match the direct console with the fresh
   Android DropBox copy by trial identity. A prior-boot relay, if present,
   carries only compact evidence. Require the complete [PH sequence](TRIALS-M1.md#offline-v104-panel-initialization)
   on one reset task. Report any short or negative return, skipped
   wait or missing observation. Assess the frame IRQ and fence separately.
   End the series regardless of outcome. A later boot requires a new
   decision and fresh backup.

## Before every trial

- Stop before reboot or staging if the backup volume has less than
  20 GB free. Follow the [shared modem backup procedure](bringup/NV-STORE.md)
  when using a private store. Take a fresh standalone backup alongside
  each compact one. Keep an independently verified modem copy on
  another disk before relying on compact backups alone. Obtain approval
  before copying to another disk. Recheck all nine images before staging.
- Obtain approval for the specific operations. Check healthy stock A,
  matching D1 bootloaders, signed images, readback and the return route.
  Keep private backups, captures and device identifiers out of Git.
- After every Android boot, including fallback, require a fresh guarded
  backup of all nine read-only, unmounted NV partitions. Independently
  verify each copy against its phone-side digest. Stop on any failure.
  Keep Android off between rescue and trial. See the [backup decision](https://github.com/omamobile/omamobile/pull/1002#issuecomment-7171826035).
- Keep both returns attended. Record B counters before selecting A,
  verify A before rebooting and check Android after recovery. Record
  recovery and driver implications briefly upstream with a link to
  the reviewed fork commit. Keep detailed tests and probes here.

## Return risks

- **The timed return can leave the phone on a black screen.** Five
  December sessions through v71 needed Power + Volume Down to reach
  Fastboot. Two logs confirm a warm restart request. The [v27 fixture](TRIALS-M1.md#attended-v27-outer-label-trial-and-offline-v28-block-size-repair)
  logged a UFS UIC timeout during restart, and a [v29 rescue](TRIALS-M1.md#attended-v29-retry-stopped-at-nv-reader-startup)
  requested a return at 180.896 s after the reader exited. Neither log
  establishes why the phone stayed black. The [v25 rescue](TRIALS-M1.md#attended-v25-backup-rescue-failure),
  [another v29 rescue](TRIALS-M1.md#attended-resynchronizing-host-rescue-stopped-before-v29)
  and [December 17 v67 retry](TRIALS-M1.md#attended-unchanged-v67-retry) lack a fresh
  console proving the timer fired. Keep every boot attended. Confirm
  Fastboot on screen, check the selected slot and verify stock A after
  recovery. See the [return comparison](TRIALS-M1.md#offline-d1-timed-return-comparison)
  for the last confirmed step in each case.
- **Missing Fastboot can exhaust slot B retries.** During the first
  [v73 Composer rescue](TRIALS-M1.md#attended-d1-composer-v73-startup-trace), the
  rescue ran again without a host and the bootloader fell back to A.
  Stock A recovered intact on this Grizzly. A similar fallback on a
  Pixel 9a cost the data partition. Do not rely on automatic fallback
  to preserve user data. An [extra v76 boot](TRIALS-M1.md#attended-d1-composer-v76-property-directory-trial)
  also left only the second boot's console available after recovery.
  [v78](TRIALS-M1.md#attended-d1-composer-v78-property-handoff-trial) consumed a
  second B try too. Its recovery gate preserved Composer publication
  evidence and suppressed another startup. It cannot prevent re-entry.
  **If the observer reports one B try left, select stock A immediately
  and verify it before rebooting.** Never spend the last try on another
  capture. Hold Volume Down through the black screen until Fastboot
  appears. The [return check](TRIALS-M1.md#attended-fastboot-return-check-after-v80)
  recorded 19.22 s of DRAM training before Fastboot on the cold boot.
  See the [return investigation](TRIALS-M1.md#offline-fastboot-return-comparison-through-v80).

## Verified milestones

- **Boot and recovery.** The Grizzly test phone is back on November D1 stock A.
  Slot B reached [Omarchy systemd and authenticated USB SSH from a read-only
  RAM root](TRIALS-M1-HARDWARE.md#attended-usb-ssh-handoff-trial). Stock A is the recovery path.
- **Storage.** The [v72 UFS trial](TRIALS-M1-HARDWARE.md#attended-v72-slot-b-trial) verified
  read-only GPT discovery and a 4 KiB read through `boot_b`. The
  [v73 trial](TRIALS-M1-HARDWARE.md#attended-v73-slot-b-trial) verified the guarded partition
  range. The [stock D1 RAM rescue](TRIALS-M1-HARDWARE.md#stock-d1-read-only-ram-rescue) can
  back up all nine NV partitions. Persistent installation is pending.
- **Display.** Stock D1 identified the CGYDA panel. The
  [mainline PHY scaffold](TRIALS-M1-HARDWARE.md#slot-b-mainline-dsi0-phy-vote-fixture) acquired
  wrapper → BE → DSI0 and released it in reverse. First native output
  still needs verified APB and external reset readiness and a working
  compressed display pipeline. PHY TX and DSI0 host reads stay disabled.
- **Stock trace.** [Perfetto on A](TRIALS-M1-HARDWARE.md#attended-stock-d1-perfetto-result)
  captured live SurfaceFlinger frames while scrolling. The two vendor
  events remain unavailable. A [resolution switch](TRIALS-M1-HARDWARE.md#attended-stock-d1-resolution-switch)
  captured the Composer configuration call and a matching present
  fence. Take a fresh verified nine-partition backup after the stock
  session before the next Linux trial.

## Failure counts

- **UFS startup through v126.** Fifteen recorded lane writes timed
  out across fifteen boots. Thirteen failed setting `0x1560=2`.
  Twelve were diagnostic fixtures (frame-start
  IRQ guard, first v17, both v21 attempts, first v51, v62 retry,
  [v79](TRIALS-M1.md#attended-d1-composer-v79-stopped-at-ufs-lane-setup),
  [v96](TRIALS-M1.md#attended-v96-ufs-lane-timeout) and its
  [retry](TRIALS-M1.md#attended-v96-retry), the first
  [v100](TRIALS-M1.md#attended-v100-ufs-startup-timeout-before-be-capture)
  and [v101](TRIALS-M1.md#attended-v101-ufs-startup-timeout-before-panel-capture)
  attempts and the [v126 retry](TRIALS-M1.md#attended-v126-retry-ufs-lane-timeout)).
  The thirteenth
  was the [v79 retry rescue](TRIALS-M1.md#attended-v79-retry-stopped-in-backup-rescue).
  The [return-check rescue](TRIALS-M1.md#attended-fastboot-return-check-after-v80)
  and [v93 rescue](TRIALS-M1.md#attended-v93-rescue-stopped-at-lane-setup)
  both failed at the earlier write of `0x1580=2`. See the [two-selector
  comparison](TRIALS-M1.md#offline-comparison-of-both-d1-lane-attributes-after-v80).
  The [first six dumps](TRIALS-M1.md#offline-d1-lane-completion-comparison-after-v62)
  and [both v79 dumps](TRIALS-M1.md#offline-comparison-of-both-v79-ufs-stops) showed
  completion pending and enabled after timeout. The assertion time is
  unknown. Separately, the [PHY-reset boot](TRIALS-M1-HARDWARE.md#attended-stock-d1-phy-reset-trace)
  and [first v126 boot](TRIALS-M1.md#attended-v126-ufs-timeouts-before-runtime-pm-capture)
  timed out reading `0x1587` and then requesting mode `0x21`.
  The v62 rescue failed at power mode
  `0x44`. [v80](TRIALS-M1.md#attended-v80-ufs-delivery-result) completed both lane
  writes in 40 and 43 µs. [v81](TRIALS-M1.md#attended-v81-dual-lane-delivery-result)
  captured both selectors twice with all four results successful.
  [v97](TRIALS-M1.md#attended-v97-frame-rejection) continued past a
  separate `0x1569=1` timeout. Exclude it from the lane counts.
- **UFS shutdown through v98.** The 29 distinct retained `0xd085=1`
  timeouts include [23 through the first v64 boot](TRIALS-M1.md#offline-d1-shutdown-and-lane-timeout-comparison),
  then the v64 retry, v66, the v73 retry, v80,
  [v84](TRIALS-M1.md#attended-v84-cpu-0-idle-and-irq-result) and
  [v94](TRIALS-M1.md#attended-v94-composer-frame-start-and-fence). Count each attribute
  error timestamp once across overlapping console and DropBox copies.
  [v95](TRIALS-M1.md#attended-v95-trigger-and-fence-result) and the
  [second v96 retry](TRIALS-M1.md#attended-v96-second-retry) timed out
  on `0x8118=0` during shutdown. Exclude these from the `0xd085`
  and startup counts.
- **Backup failures through v98.** Sixteen rescue attempts
  ended without a verified backup. Eleven failed at the USB reader or
  transport. Five never yielded a verified reader (shader, v16, v17 retry,
  v25 and one v29 attempt), three readers exited with status 15 (two v29
  attempts and v43), v52 rejected the `devinfo` scan order, and two v29
  transfers timed out mid-copy. The [first v62 rescue](TRIALS-M1.md#attended-v62-backup-rescue-stopped-before-the-binder-trial)
  failed earlier at UFS power mode `0x44`. The v79 retry, return-check and v93
  rescues stopped at lane setup and count in both lists. The
  [v82 rescue](TRIALS-M1.md#attended-v82-backup-rescue-stopped-at-ufs-nop-out)
  stopped at UFS NOP OUT. [v83](TRIALS-M1.md#attended-v83-d1-nop-out-result)
  completed NOP OUT on its first attempt. Each failure stopped the trial
  before the fixture boot. Recovered errors within a verified backup are
  excluded.

See the [D1 recovery and trial record](NOTES.md#november-d1-recovery-and-first-light-checks)
and the [kernel provenance and fixtures](bringup/README.md). Coordinate with
the October-build Grizzly in [#26](https://github.com/omamobile/omamobile/issues/26).
