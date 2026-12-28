/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef GRIZZLY_DC9X00_OWNER_MODEL_H
#define GRIZZLY_DC9X00_OWNER_MODEL_H

#include "dc9x00-scanout-model.h"

/*
 * Serialized under the same lock as scanout. Never hold it over a PM
 * call. Tokens are scoped to this pinned owner, never looked up by name.
 * Zero initialization grants nothing. Baseline is fresh external evidence
 * of authority and safe initial state, never a successful PM operation.
 */
static inline int dc9_bound(const struct dc9_owner *o, unsigned long long binding)
{
	return o->scan.domain == o && binding && binding == o->binding;
}

static inline unsigned long long dc9_bind(struct dc9_owner *o, int baseline, int shared)
{
	if (o->binding || o->blocked || baseline != 1 || (shared != 0 && shared != 1) ||
	    (o->scan.domain && o->scan.domain != o) || o->serial == ~0ULL)
		return 0;
	o->scan.domain = o;
	o->shared = shared;
	o->binding = ++o->serial;
	return o->binding;
}

/* Configuration is an opaque nonzero identity for the whole binding.
 * A compatible peer gets its own lease, never programming authority
 * over an active scanout. Membership cannot change the hardware mode.
 */
static inline unsigned long long
dc9_join(struct dc9_owner *o, unsigned long long binding, unsigned int config)
{
	if (!dc9_bound(o, binding) || o->blocked || o->withdrawing ||
	    o->scan.pipe.stopping || !config || (o->config && config != o->config) ||
	    o->serial == ~0ULL || (!o->shared && (o->clients[0] || o->clients[1])))
		return 0;
	for (int i = 0; i < 2; i++) {
		if (!o->clients[i]) {
			o->config = config;
			return o->clients[i] = ++o->serial;
		}
	}
	return 0;
}

static inline int dc9_leave(struct dc9_owner *o, unsigned long long binding,
			    unsigned long long lease)
{
	if (!dc9_bound(o, binding) || !lease || o->scan.lease == lease ||
	    o->work[0].lease == lease || o->work[1].lease == lease)
		return 0;
	for (int i = 0; i < 2; i++) {
		if (o->clients[i] == lease) {
			o->clients[i] = 0;
			return 1;
		}
	}
	return 0;
}

/* Withdrawal closes admission before detach. Forced loss can escalate
 * even after seal. Outstanding obligations stay with this owner.
 */
static inline int dc9_withdraw(struct dc9_owner *o, unsigned long long binding, int forced)
{
	if (!dc9_bound(o, binding) || (forced != 0 && forced != 1) ||
	    (o->withdrawing && (!forced || o->blocked)))
		return 0;
	o->withdrawing = 1;
	o->blocked |= forced;
	o->scan.draining = 0;
	o->cleanup = 0;
	dc9_stop(&o->scan, o->scan.pipe.generation, DC9_DISABLED);
	return 1;
}

/* Reserve before queueing. After withdrawal only already-authorized
 * cleanup may create work. A refused reservation forbids dispatch.
 */
static inline unsigned long long
dc9_reserve_work(struct dc9_owner *o, unsigned long long binding, unsigned long long lease)
{
	if (!dc9_bound(o, binding) || o->blocked || o->sealed || o->serial == ~0ULL)
		return 0;
	if (lease) {
		if (!dc9_live(&o->scan, lease) || o->scan.pipe.scanout_hold)
			return 0;
	} else if (o->scan.pipe.scanout_hold && !o->scan.pipe.stopping) {
		return 0;
	}
	for (int i = 0; i < 2; i++) {
		if (!o->work[i].id) {
			o->scan.draining = 0;
			o->work[i].lease = lease;
			return o->work[i].id = ++o->serial;
		}
	}
	return 0;
}

/* Only the persistent owner can reserve cleanup with no client. */
static inline unsigned long long
dc9_queue_cleanup(struct dc9_owner *o, unsigned long long binding)
{
	return dc9_reserve_work(o, binding, 0);
}

/* Resume cannot overlap scanout or outlive client authority. */
static inline unsigned long long
dc9_queue_resume(struct dc9_owner *o, unsigned long long binding, unsigned long long lease)
{
	if (!lease)
		return 0;
	return dc9_reserve_work(o, binding, lease);
}

static inline struct dc9_delayed *
dc9_pending(struct dc9_owner *o, unsigned long long binding, unsigned long long id)
{
	if (dc9_bound(o, binding) && id)
		for (int i = 0; i < 2; i++)
			if (o->work[i].id == id)
				return &o->work[i];
	return 0;
}

static inline int dc9_dispatch_work(struct dc9_owner *o, unsigned long long binding,
			       unsigned long long id)
{
	struct dc9_delayed *work = dc9_pending(o, binding, id);

	if (!work || work->running || o->blocked ||
	    (work->lease && (!dc9_live(&o->scan, work->lease) || o->scan.pipe.scanout_hold)))
		return 0;
	work->running = 1;
	return 1;
}

/* Only after confirmed cancellation before dispatch. */
static inline int dc9_cancel_work(struct dc9_owner *o, unsigned long long binding,
				  unsigned long long id)
{
	struct dc9_delayed *work = dc9_pending(o, binding, id);

	if (!work || work->running)
		return 0;
	*work = (struct dc9_delayed){0};
	return 1;
}

static inline int dc9_complete(struct dc9_owner *o, unsigned long long binding,
			       unsigned long long id, int error)
{
	struct dc9_delayed *work = dc9_pending(o, binding, id);

	if (!work || !work->running)
		return 0;
	*work = (struct dc9_delayed){0};
	if (error)
		dc9_withdraw(o, binding, 1);
	return 1;
}

/* External producer fence after core detach, including deferred probes
 * and PM cleanup. Reserved work can still finish. No more can queue.
 */
static inline int dc9_seal(struct dc9_owner *o, unsigned long long binding)
{
	if (!dc9_bound(o, binding) || !o->withdrawing || o->sealed)
		return 0;
	o->sealed = 1;
	return 1;
}

static inline int dc9_cleanup_ready(const struct dc9_owner *o, unsigned long long binding)
{
	return dc9_bound(o, binding) && o->withdrawing && o->sealed && dc9_pm_quiet(o) &&
	       !o->clients[0] && !o->clients[1] && !o->scan.pipe.scanout_hold &&
	       o->scan.be.phase == DC9_PM_IDLE;
}

/* Share the non-wrapping drain sequence so scanout evidence cannot
 * substitute for later binding cleanup, even after a failed probe.
 */
static inline unsigned long long
dc9_cleanup_begin(struct dc9_owner *o, unsigned long long binding)
{
	if (!dc9_cleanup_ready(o, binding) || o->cleanup || o->scan.drain_id == ~0ULL)
		return 0;
	o->cleanup = ++o->scan.drain_id;
	return o->cleanup;
}

static inline int dc9_cleanup_done(struct dc9_owner *o, unsigned long long binding,
				   unsigned long long ticket, const struct dc9_shutdown *proof)
{
	if (!dc9_cleanup_ready(o, binding) || !ticket || ticket != o->cleanup)
		return 0;
	o->cleanup = 0;
	if (!dc9_shutdown_ready(proof, ticket))
		return 0;
	o->scan.flip.ops = 0;
	o->scan.flip.data = 0;
	o->scan.pipe.panel.ctx = 0;
	o->binding = 0;
	o->config = 0;
	o->withdrawing = 0;
	o->sealed = 0;
	return 1;
}
#endif
