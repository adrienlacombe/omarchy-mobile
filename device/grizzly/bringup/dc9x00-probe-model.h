/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef GRIZZLY_DC9X00_PROBE_MODEL_H
#define GRIZZLY_DC9X00_PROBE_MODEL_H

#include "dc9x00-owner-model.h"

/* One serialized failed-probe path per physical owner. Reserve before
 * parent/supplier activation. Never infer cleanup from a probe errno.
 */
static inline int dc9_probe_ready(const struct dc9_owner *o, unsigned long long b)
{
	return dc9_bound(o, b) && !o->withdrawing && !o->blocked &&
	       !o->continuation.id && !o->continuation_closed && !dc9_suppliers_pending(o) && !o->debug.id && !dc9_identity_present(o) && !dc9_tearing_down(o) && !dc9_gate_conflict(o, 0) &&
	       !o->scan.pipe.scanout_hold && !o->probe.attempt &&
	       !dc9_resources_pending(&o->probe) && !o->work[0].id && !o->work[1].id &&
	       !dc9_producing(o, DC9_SOURCE_COUNT) && o->serial != ~0ULL;
}

static inline int dc9_probe_open(const struct dc9_owner *o, unsigned long long b)
{
	return !dc9_gate_pending(o) && !dc9_async_pending(o) && dc9_probe_ready(o, b);
}

static inline unsigned long long dc9_probe_begin(struct dc9_owner *o, unsigned long long b)
{
	if (!dc9_probe_open(o, b) || o->probe.retry || o->probe.worker.id)
		return 0;
	return o->probe.attempt = ++o->serial;
}

static inline int dc9_attempt(const struct dc9_owner *o, unsigned long long b,
			      unsigned long long a)
{
	return dc9_bound(o, b) && a && o->probe.attempt == a && !o->probe.failed;
}

static inline int dc9_probe_failed(struct dc9_owner *o, unsigned long long b,
				   unsigned long long a)
{
	if (!dc9_attempt(o, b, a) || dc9_generation_committed(o, a))
		return 0;
	o->probe.failed = 1;
	return 1;
}

static inline unsigned long long
dc9_retry_reserve(struct dc9_owner *o, unsigned long long b, unsigned long long a)
{
	struct dc9_probe *p = &o->probe;

	if (!dc9_bound(o, b) || o->withdrawing || o->blocked || !a || a != p->attempt ||
	    !p->failed || p->retry || p->reserved || o->serial == ~0ULL)
		return 0;
	p->reserved = 1;
	return p->retry = ++o->serial;
}

static inline int dc9_retry_publish(struct dc9_owner *o, unsigned long long b,
				    unsigned long long r, int queued)
{
	struct dc9_probe *p = &o->probe;

	if (!dc9_bound(o, b) || !r || p->retry != r || p->published || p->retry_uncertain)
		return 0;
	if (queued == 1)
		p->published = 1;
	else if (!queued) {
		if (p->rescan == r)
			p->rescan = 0;
		p->retry = 0;
	} else {
		p->retry_uncertain = 1;
		dc9_withdraw(o, b, 1);
		return 0;
	}
	return 1;
}

/* Serialize publication, cancellation and claim with list membership.
 * Claim before dequeue and get_device. A refused claim forbids dequeue.
 * The previous attempt can still be returning, so do not dispatch yet.
 */
static inline unsigned long long
dc9_retry_claim(struct dc9_owner *o, unsigned long long b, unsigned long long r)
{
	struct dc9_probe *p = &o->probe;

	if (!dc9_bound(o, b) || o->withdrawing || o->blocked || p->worker.id ||
	    !r || r != p->retry || !p->published || o->serial == ~0ULL)
		return 0;
	if (p->rescan == r && !dc9_probe_open(o, b))
		return 0;
	p->worker.retry = r;
	return p->worker.id = ++o->serial;
}

/* Requires confirmed removal of this queued entry. An empty list cannot
 * cancel a claim. A distinct queued successor remains cancellable.
 */
static inline int dc9_retry_cancel(struct dc9_owner *o, unsigned long long b,
				   unsigned long long r)
{
	struct dc9_probe *p = &o->probe;

	if (!dc9_bound(o, b) || !r || p->retry != r || !p->published || p->worker.retry == r)
		return 0;
	if (p->rescan == r)
		p->rescan = 0;
	p->retry = 0;
	p->published = 0;
	return 1;
}

/* One locked transition before any bus activity. Only this worker's
 * own hold is exempt from admission. Never drop it to pass a PM gate.
 */
static inline unsigned long long
dc9_retry_start(struct dc9_owner *o, unsigned long long b, unsigned long long r,
		unsigned long long w)
{
	struct dc9_probe *p = &o->probe;

	if (p->rescan == r || !dc9_probe_open(o, b) || !r || r != p->retry || !p->published ||
	    !w || w != p->worker.id || r != p->worker.retry || p->worker.attempt)
		return 0;
	p->retry = 0;
	p->published = 0;
	p->worker.attempt = ++o->serial;
	return p->attempt = p->worker.attempt;
}

/* Acknowledge only after the final device put and downstream handoff.
 * Before dispatch this certifies a skipped retry. Synchronous dispatch
 * requires its attempt tail first. Pin any async continuation separately.
 */
static inline int dc9_worker_done(struct dc9_owner *o, unsigned long long b,
				  unsigned long long w, int error)
{
	struct dc9_probe *p = &o->probe;

	if (!dc9_bound(o, b) || !w || w != p->worker.id || p->worker.uncertain)
		return 0;
	if (error) {
		p->worker.uncertain = 1;
		dc9_withdraw(o, b, 1);
		return 1;
	}
	if (p->worker.attempt) {
		if (p->attempt)
			return 0;
	} else {
		if (p->retry != p->worker.retry || !p->published)
			return 0;
		p->retry = 0;
		p->published = 0;
	}
	if (p->rescan == p->worker.retry)
		p->rescan = 0;
	p->worker = (struct dc9_retry_worker){0};
	return 1;
}

/* After outer idle, puts and deferred scheduling. Outstanding resource
 * tails retain independent tickets and continue to block admission.
 */
static inline int dc9_probe_tail(struct dc9_owner *o, unsigned long long b,
				 unsigned long long a)
{
	struct dc9_probe *p = &o->probe;

	if (!dc9_bound(o, b) || !a || p->attempt != a || !p->failed ||
	    dc9_suppliers_pending(o) || p->pm[0] || p->pm[1] || (p->retry && !p->published))
		return 0;
	p->reserved = 0;
	p->attempt = 0;
	p->failed = 0;
	return 1;
}

/* Transfer before retiring the old obligation under the same lock.
 * Failure after side effects is terminal, including capacity exhaustion.
 */
static inline unsigned long long
dc9_handoff_pm(struct dc9_owner *o, unsigned long long b, enum dc9_source src)
{
	unsigned long long id = dc9_produce(o, b, src);

	if (!id)
		dc9_withdraw(o, b, 1);
	return id;
}

/* Each add has its own ticket. The key identifies a single physical
 * link incarnation, including a failed registration awaiting release.
 */
static inline unsigned long long
dc9_link_begin(struct dc9_owner *o, unsigned long long b, unsigned long long a,
	       unsigned long long key)
{
	if (!dc9_attempt(o, b, a) || dc9_gate_conflict(o, a) ||
	    o->withdrawing || o->blocked || !key ||
	    o->serial == ~0ULL)
		return 0;
	for (int i = 0; i < 2; i++)
		if (o->probe.links[i].key == key &&
		    (o->probe.links[i].early || o->probe.links[i].release_pending))
			return 0;
	for (int i = 0; i < 2; i++) {
		struct dc9_link_use *u = &o->probe.links[i];

		if (!u->id) {
			u->key = key;
			u->attempt = a;
			return u->id = ++o->serial;
		}
	}
	return 0;
}

enum dc9_link_event {
	DC9_NO_OBJECT, DC9_LINK_USER, DC9_RELEASE_PENDING, DC9_DROP_USER,
	DC9_SURVIVOR_GATED, DC9_WORKER_DONE, DC9_EARLY_WORKER, DC9_LINK_UNKNOWN
};

/* A NULL add result alone cannot certify NO_OBJECT. Gating covers all
 * surviving users. Final release hands idle to the supplier atomically.
 * The worker event returns the new supplier ticket, zero on failure.
 */
static inline unsigned long long
dc9_link_event(struct dc9_owner *o, unsigned long long b, unsigned long long id,
	       enum dc9_link_event event)
{
	struct dc9_link_use *u = 0;
	unsigned long long key, result = 1;

	if (!dc9_bound(o, b) || !id)
		return 0;
	for (int i = 0; i < 2; i++)
		if (o->probe.links[i].id == id)
			u = &o->probe.links[i];
	if (!u)
		return 0;
	key = u->key;
	switch (event) {
	case DC9_EARLY_WORKER:
		/* Failed registration can release its unique object before
		 * add returns. Retain the call until that result arrives.
		 */
		if (u->resolved || u->early)
			return 0;
		for (int i = 0; i < 2; i++)
			if (&o->probe.links[i] != u && o->probe.links[i].key == key)
				return 0;
		result = dc9_handoff_pm(o, b, DC9_SUPPLIER);
		if (result)
			u->early = 1;
		return result;
	case DC9_NO_OBJECT:
	case DC9_LINK_USER:
	case DC9_RELEASE_PENDING:
		if (u->resolved)
			return 0;
		if (u->early && event != DC9_RELEASE_PENDING) {
			dc9_withdraw(o, b, 1);
			return 0;
		}
		if (event == DC9_NO_OBJECT || u->early)
			*u = (struct dc9_link_use){0};
		else {
			u->resolved = 1;
			u->release_pending = event == DC9_RELEASE_PENDING;
			u->dropped = u->release_pending;
		}
		return 1;
	case DC9_DROP_USER:
		if (!u->resolved || u->dropped)
			return 0;
		u->dropped = 1;
		return 1;
	case DC9_WORKER_DONE:
	case DC9_SURVIVOR_GATED:
		for (int i = 0; i < 2; i++)
			if (o->probe.links[i].key == key &&
			    (!o->probe.links[i].dropped ||
			     (event == DC9_SURVIVOR_GATED && o->probe.links[i].release_pending)))
				return 0;
		if (event == DC9_WORKER_DONE) {
			result = dc9_handoff_pm(o, b, DC9_SUPPLIER);
			if (!result)
				return 0;
		}
		for (int i = 0; i < 2; i++)
			if (o->probe.links[i].key == key)
				o->probe.links[i] = (struct dc9_link_use){0};
		return result;
	case DC9_LINK_UNKNOWN:
		dc9_withdraw(o, b, 1);
		return 0;
	default:
		return 0;
	}
}

static inline unsigned long long
dc9_attach_begin(struct dc9_owner *o, unsigned long long b, unsigned long long a,
		 unsigned long long provider, unsigned int spec)
{
	struct dc9_attachment *slot = 0;

	if (!dc9_attempt(o, b, a) || dc9_gate_conflict(o, a) ||
	    o->withdrawing || o->blocked || !provider ||
	    o->serial == ~0ULL)
		return 0;
	for (int i = 0; i < 3; i++) {
		struct dc9_attachment *d = &o->probe.domains[i];

		if (d->id && d->provider == provider && d->spec == spec)
			return 0;
		if (!d->id)
			slot = d;
	}
	if (!slot)
		return 0;
	slot->attempt = a;
	slot->provider = provider;
	slot->spec = spec;
	return slot->id = ++o->serial;
}

enum dc9_domain_event {
	DC9_NEVER_ADDED, DC9_ADDED, DC9_GET, DC9_GET_OK, DC9_GET_BALANCED,
	DC9_PUT, DC9_PUT_BALANCED, DC9_UNLINKED, DC9_DETACH_TAIL,
	DC9_ROLLBACK_TAIL, DC9_DOMAIN_UNKNOWN
};

/* One explicit get per list entry. A balanced put confirms usage
 * disposition only. ADDED and DETACH_TAIL return domain tickets.
 * PUT_BALANCED returns a supplier ticket, even without a suspend.
 * Internal rollback can unlink before the attach call returns.
 */
static inline unsigned long long
dc9_domain_event(struct dc9_owner *o, unsigned long long b, unsigned long long id,
		 enum dc9_domain_event event)
{
	struct dc9_attachment *d = 0;
	unsigned long long result = 1;

	if (!dc9_bound(o, b) || !id)
		return 0;
	for (int i = 0; i < 3; i++)
		if (o->probe.domains[i].id == id)
			d = &o->probe.domains[i];
	if (!d)
		return 0;
	switch (event) {
	case DC9_NEVER_ADDED:
	case DC9_ADDED:
		if (d->phase != DC9_ATTACHING)
			return 0;
		if (event == DC9_NEVER_ADDED)
			*d = (struct dc9_attachment){0};
		else {
			result = dc9_handoff_pm(o, b, DC9_DOMAIN);
			if (result)
				d->phase = DC9_MEMBER;
		}
		return result;
	case DC9_GET:
		if (d->phase != DC9_MEMBER || !o->probe.attempt || o->probe.failed ||
		    dc9_gate_conflict(o, o->probe.attempt) ||
		    o->withdrawing || o->blocked)
			return 0;
		d->phase = DC9_GETTING;
		return 1;
	case DC9_GET_OK:
	case DC9_GET_BALANCED:
		if (d->phase != DC9_GETTING)
			return 0;
		d->phase = event == DC9_GET_OK ? DC9_HELD : DC9_SETTLED;
		return 1;
	case DC9_PUT:
		if (d->phase != DC9_HELD)
			return 0;
		d->phase = DC9_PUTTING;
		return 1;
	case DC9_PUT_BALANCED:
		if (d->phase != DC9_PUTTING)
			return 0;
		result = dc9_handoff_pm(o, b, DC9_SUPPLIER);
		if (result)
			d->phase = DC9_SETTLED;
		return result;
	case DC9_UNLINKED:
		if (d->phase != DC9_MEMBER && d->phase != DC9_SETTLED &&
		    d->phase != DC9_ATTACHING)
			return 0;
		d->phase = d->phase == DC9_ATTACHING ? DC9_ROLLBACK : DC9_REMOVED;
		return 1;
	case DC9_ROLLBACK_TAIL:
	case DC9_DETACH_TAIL:
		if (d->phase != (event == DC9_ROLLBACK_TAIL ? DC9_ROLLBACK : DC9_REMOVED))
			return 0;
		if (event == DC9_DETACH_TAIL) {
			result = dc9_handoff_pm(o, b, DC9_DOMAIN);
			if (!result)
				return 0;
		}
		*d = (struct dc9_attachment){0};
		return result;
	case DC9_DOMAIN_UNKNOWN:
		dc9_withdraw(o, b, 1);
		return 0;
	default:
		return 0;
	}
}
#endif
