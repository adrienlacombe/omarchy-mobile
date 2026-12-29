/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef GRIZZLY_DC9X00_SCANOUT_MODEL_H
#define GRIZZLY_DC9X00_SCANOUT_MODEL_H

#include "dc9x00-flip.h"
#include "dc9x00-te-model.h"

/*
 * Offline output 0, one submission per power generation. Serialize state
 * transitions under one lock. Do panel work, wait, drain and stop outside
 * it. No hardware provider, IRQ operations or implicit completion on TE.
 * The caller uses the shared transitions for submission and teardown.
 */
struct dc9_mapping {
	int mapped;
	int pinned;
};

struct dc9_prereqs {
	int timing;
	int completion;
	int fetch_retirement;
	int backend_idle;
	int power_release;
	/* Covers pre-probe, competing consumers and rebind through release. */
	int supplier_authority;
	/* Independent of temporary backend refs, including pending DMA. */
	int supplier_hold;
};

/* Live retirement concerns only the prior mapping. No global stop. */
struct dc9_retirement {
	unsigned long long cookie;
	const struct dc9_mapping *prior;
	int unreachable;
	int reads_drained;
};

/* One scanout instance, non-repeating drain tickets. Sequence numbers
 * represent externally established order within a ticket, not IRQ times.
 * All guarantees must remain valid through the locked release decision.
 */
struct dc9_sample_id {
	unsigned long long ticket;
	unsigned long long order;
};

struct dc9_shutdown {
	struct dc9_sample_id freeze;
	struct dc9_sample_id bus;
	struct dc9_sample_id backend;
	struct dc9_sample_id power;
	int issue_frozen;
	int all_reads_drained;
	int writes_drained;
	int backend_idle;
	int link_idle;
	int panel_safe;
	int work_drained;
	int suppliers_exclusive;
	struct dc9_quiet quiet;
};

/* Serialize backend operations even within one power generation. */
enum dc9_operation {
	DC9_BE_RESET = 1,
	DC9_BE_ENABLE,
	DC9_BE_RECOVERY,
};

enum dc9_pm_phase {
	DC9_PM_IDLE,
	DC9_PM_GETTING,
	DC9_PM_HELD,
	DC9_PM_WORK,
	DC9_PM_PUTTING,
	DC9_PM_UNCERTAIN,
};

/* Neither zero initialization nor the PM return proves consumption. */
enum dc9_drop { DC9_DROP_UNKNOWN, DC9_DROP_CONSUMED, DC9_DROP_RESTORED };

struct dc9_put_result {
	enum dc9_drop drop;
	int status;
};

struct dc9_backend {
	unsigned long long ticket;
	enum dc9_operation op;
	enum dc9_pm_phase phase;
	int error;
};

/* One current request and space for an older callback or release.
 * The record itself moves from worker to retained ownership.
 */
enum dc9_vb_phase {
	DC9_VB_RESERVED, DC9_VB_GETTING, DC9_VB_WORKER, DC9_VB_RETAINED,
	DC9_VB_RELEASED, DC9_VB_UNCERTAIN, DC9_VB_ACTIVE_GETTING, DC9_VB_INLINE,
	DC9_VB_TEMP /* put selector only, never the primary phase */
};

enum dc9_vb_publication {
	DC9_VB_PUBLISHING, DC9_VB_PUBLISHED, DC9_VB_UNKNOWN
};

/* Separately owed while the primary phase stays RETAINED. */
enum dc9_vb_temp_state {
	DC9_TEMP_NONE, DC9_TEMP_GETTING, DC9_TEMP_HELD, DC9_TEMP_CALLBACK,
	DC9_TEMP_RETURNED, DC9_TEMP_PUTTING, DC9_TEMP_UNCERTAIN
};

struct dc9_vblank {
	unsigned long long id;
	enum dc9_vb_phase phase;
	enum dc9_vb_publication publication;
	enum dc9_vb_temp_state temp;
	unsigned char disabled, exited, putting, superseded;
};

/* First fault persists even if a consumed ticket is reaped. Exactly
 * one of backend and vblank identifies the operation (zero is unused).
 */
struct dc9_put_fault {
	unsigned long long ticket;
	enum dc9_operation backend;
	enum dc9_vb_phase vblank;
	struct dc9_put_result result;
};

struct dc9_scanout {
	struct dc9_put_fault put_fault, pm_error;
	struct dc9_vblank vb[2];
	struct dc9_owner *domain;
	unsigned long long lease;
	struct dc9_backend be;
	struct dc9_pipeline pipe;
	struct dc9_flip flip;
	struct dc9_mapping *old;
	struct dc9_mapping *next;
	enum dc9_update path;
	unsigned long long cookie;
	unsigned long long drain_id;
	int draining;
};

/* One non-copyable record per physical path, allocated before publication.
 * Its address and counters survive all driver and supplier replacements.
 * Two clients, two delayed jobs and four external issuers bound this model.
 */
struct dc9_delayed {
	unsigned long long id, lease;
	int published, running, finished;
};

enum dc9_source { DC9_LINK, DC9_SUPPLIER, DC9_DOMAIN, DC9_SOURCE_COUNT };

struct dc9_producer {
	unsigned long long id;
	enum dc9_source source;
};

/* Typed reservations cannot be retired through generic PM completion. */
struct dc9_link_use {
	unsigned long long id, key, attempt, generation;
	int resolved, dropped, release_pending, early;
};

enum dc9_attachment_phase {
	DC9_ATTACHING, DC9_MEMBER, DC9_GETTING, DC9_HELD, DC9_PUTTING,
	DC9_SETTLED, DC9_REMOVED, DC9_ROLLBACK
};

struct dc9_attachment {
	unsigned long long id, provider, attempt, generation;
	unsigned int spec;
	enum dc9_attachment_phase phase;
};

/* A worker owns the device from dequeue through final put. Its retry
 * identity stays fixed even if the attempt publishes a successor.
 */
struct dc9_retry_worker {
	unsigned long long id, retry, attempt;
	int uncertain, checked;
};

enum dc9_gate_kind {
	DC9_DRIVER_REGISTER, DC9_INTERFACE_REGISTER, DC9_BUS_ADD, DC9_BUS_REMOVE
};

struct dc9_gate {
	unsigned long long id, attempt;
	enum dc9_gate_kind kind;
	int decided, uncertain;
};

struct dc9_async {
	unsigned long long issuer, callback, attempt;
	unsigned long long rescan;
	int entered, decided, overlap, issuer_uncertain, callback_uncertain;
};

struct dc9_probe {
	struct dc9_async async_jobs[2];
	struct dc9_gate gates[4];
	unsigned long long rescan;
	int retry_uncertain;
	unsigned long long pm[2];
	int pm_uncertain[2];
	struct dc9_retry_worker worker;
	unsigned long long attempt, retry;
	int failed, published, reserved;
	struct dc9_link_use links[2];
	struct dc9_attachment domains[3];
};

struct dc9_teardown {
	unsigned long long id, driver, get;
	int phase, checked, same, removed, uncertain;
};

enum dc9_generation_phase { DC9_GEN_EMPTY, DC9_GEN_ATTEMPT, DC9_GEN_BOUND, DC9_GEN_INVALID };
struct dc9_generation {
	unsigned long long id, object, attempt;
	enum dc9_generation_phase phase;
	int committed;
};

struct dc9_debug_outer {
	unsigned long long id, attempt, inner;
	int rounds, uncertain;
};

enum dc9_supplier_phase { DC9_SUP_GETTING, DC9_SUP_OWED, DC9_SUP_PUTTING, DC9_SUP_BALANCED };
struct dc9_supplier {
	unsigned long long id, key, attempt, reader;
	enum dc9_supplier_phase phase;
	int removed, release, worker, released, uncertain;
};

struct dc9_continuation {
	unsigned long long id, outer, attempt, inner, callback, parent, suppliers[2], worker;
	int receipt[2], counted, publication, transferred, returned, removed;
	int cancel, worker_done, decision, uncertain, executing;
};

struct dc9_owner {
	unsigned long long wake_hold, wake_run, registry_hold;
	struct dc9_continuation continuation;
	int continuation_closed;
	struct dc9_supplier suppliers[2];
	struct dc9_debug_outer debug;
	struct dc9_generation generations[2];
	struct dc9_teardown teardown[2];
	struct dc9_probe probe;
	struct dc9_producer producers[4];
	enum dc9_source stage;
	unsigned long long fence;
	int dirty;
	struct dc9_scanout scan;
	unsigned long long serial, binding, clients[2], cleanup;
	struct dc9_delayed work[2];
	unsigned int config;
	int shared, withdrawing, sealed, blocked;
};

static inline int dc9_resources_pending(const struct dc9_probe *p)
{
	return p->links[0].id || p->links[1].id || p->domains[0].id ||
	       p->domains[1].id || p->domains[2].id;
}

static inline int dc9_async_pending(const struct dc9_owner *o)
{
	const struct dc9_async *jobs = o->probe.async_jobs;

	return jobs[0].issuer || jobs[0].callback || jobs[1].issuer || jobs[1].callback;
}

static inline int dc9_gate_pending(const struct dc9_owner *o)
{
	for (int i = 0; i < 4; i++)
		if (o->probe.gates[i].id)
			return 1;
	return 0;
}

/* Registration may wrap an add or inline callback. Removal and
 * the tail of a different synchronous attempt are exclusive.
 */
static inline int dc9_gate_conflict(const struct dc9_owner *o, unsigned long long a)
{
	for (int i = 0; i < 4; i++) {
		const struct dc9_gate *g = &o->probe.gates[i];

		if (g->id && (g->kind == DC9_BUS_REMOVE || (g->attempt && g->attempt != a)))
			return 1;
	}
	return 0;
}

static inline int dc9_tearing_down(const struct dc9_owner *o)
{
	return o->teardown[0].id || o->teardown[1].id;
}

static inline int dc9_generation_committed(const struct dc9_owner *o, unsigned long long a)
{
	for (int i = 0; i < 2; i++)
		if (o->generations[i].committed && o->generations[i].attempt == a)
			return 1;
	return 0;
}

static inline int dc9_identity_pending(const struct dc9_owner *o)
{
	for (int i = 0; i < 2; i++)
		if (o->generations[i].id && o->generations[i].phase != DC9_GEN_BOUND)
			return 1;
	return 0;
}

static inline int dc9_identity_present(const struct dc9_owner *o)
{
	return o->generations[0].id || o->generations[1].id;
}

static inline int dc9_retained_live(const struct dc9_owner *o, unsigned long long g)
{
	for (int i = 0; i < 2; i++)
		if (g && o->generations[i].id == g && o->generations[i].phase == DC9_GEN_BOUND)
			return 1;
	return 0;
}

/* Transferred live memberships permit normal use, while their original
 * records still retain all closure and cleanup obligations.
 */
static inline int dc9_probe_resources_pending(const struct dc9_owner *o)
{
	for (int i = 0; i < 2; i++) {
		const struct dc9_link_use *u = &o->probe.links[i];

		if (u->id && !(dc9_retained_live(o, u->generation) &&
		    u->resolved && !u->dropped && !u->release_pending && !u->early))
			return 1;
	}
	for (int i = 0; i < 3; i++) {
		const struct dc9_attachment *d = &o->probe.domains[i];

		if (d->id && !(dc9_retained_live(o, d->generation) &&
		    (d->phase == DC9_MEMBER || d->phase == DC9_SETTLED)))
			return 1;
	}
	return 0;
}

static inline int dc9_suppliers_pending(const struct dc9_owner *o)
{
	return o->suppliers[0].id || o->suppliers[1].id;
}

/* A surviving caller-owned preactivation may span debug inner rounds.
 * Any removal, read-side traversal or put must settle before restart.
 */
static inline int dc9_supplier_cleanup_pending(const struct dc9_owner *o,
					       unsigned long long attempt)
{
	for (int i = 0; i < 2; i++) {
		const struct dc9_supplier *s = &o->suppliers[i];

		if (s->id && !(s->attempt == attempt && s->phase == DC9_SUP_OWED &&
		    !s->removed && !s->reader && !s->release && !s->uncertain))
			return 1;
	}
	return 0;
}

static inline int dc9_probing(const struct dc9_owner *o)
{
	return o->wake_hold || o->continuation.id || dc9_suppliers_pending(o) || o->debug.id || dc9_identity_pending(o) || dc9_tearing_down(o) || dc9_gate_pending(o) || dc9_async_pending(o) || o->probe.attempt || o->probe.retry ||
	       o->probe.worker.id ||
	       dc9_probe_resources_pending(o);
}

static inline int dc9_live(const struct dc9_scanout *s, unsigned long long lease)
{
	const struct dc9_owner *o = s->domain;

	return o && &o->scan == s && o->binding && !o->withdrawing &&
	       !o->blocked && !dc9_probing(o) && lease && (o->clients[0] == lease || o->clients[1] == lease);
}

static inline int dc9_producing(const struct dc9_owner *o, enum dc9_source source)
{
	for (int i = 0; i < 4; i++)
		if (o->producers[i].id &&
		    (source == DC9_SOURCE_COUNT || o->producers[i].source == source))
			return 1;
	return 0;
}

static inline int dc9_vb_busy(const struct dc9_scanout *s)
{
	return s->vb[0].id || s->vb[1].id;
}

static inline int dc9_pm_quiet(const struct dc9_owner *o)
{
	return !dc9_vb_busy(&o->scan) && !o->blocked && !dc9_probing(o) &&
	       !o->fence && !dc9_producing(o, DC9_SOURCE_COUNT) &&
	       !o->work[0].id && !o->work[1].id &&
	       (!o->withdrawing || (o->sealed && o->stage == DC9_SOURCE_COUNT));
}

static inline int dc9_last_client(const struct dc9_scanout *s)
{
	const struct dc9_owner *o = s->domain;

	return dc9_pm_quiet(o) && s->lease &&
	       ((o->clients[0] == s->lease && !o->clients[1]) ||
		(o->clients[1] == s->lease && !o->clients[0]));
}

static inline int dc9_owned(const struct dc9_scanout *s, unsigned long long gen)
{
	return s->domain && &s->domain->scan == s &&
	       s->pipe.scanout_hold && s->pipe.powered && s->pipe.generation == gen;
}

/* Model exclusive pins before any operation that could start fetch.
 * A null old mapping is permitted only for an idle cold start.
 */
static inline int dc9_acquire(struct dc9_scanout *s, unsigned long long lease,
			      enum dc9_update path,
			      const struct dc9_prereqs *proof,
			      struct dc9_mapping *old, struct dc9_mapping *next)
{
	int ret;

	if (!dc9_live(s, lease))
		return -ESTALE;
	if (!dc9_pm_quiet(s->domain))
		return -EBUSY;
	if (!proof || proof->timing != 1 || proof->completion != 1 ||
	    proof->fetch_retirement != 1 || proof->backend_idle != 1 ||
	    proof->power_release != 1 || proof->supplier_authority != 1 ||
	    proof->supplier_hold != 1 || !s->flip.ops || !s->flip.ops->trigger ||
	    !s->flip.ops->send)
		return -ENODEV;
	if ((path != DC9_COLD_ENABLE && path != DC9_ADOPT) ||
	    (path == DC9_ADOPT && !old) || !next || old == next ||
	    next->mapped != 1 || (old && old->mapped != 1))
		return -EINVAL;
	if (s->be.phase != DC9_PM_IDLE || s->pipe.scanout_hold ||
	    s->flip.phase != DC9_IDLE || s->flip.event || next->pinned || (old && old->pinned))
		return -EBUSY;
	if (s->be.ticket == ~0ULL || s->flip.id == ~0ULL || s->drain_id == ~0ULL)
		return -EOVERFLOW;
	ret = dc9_begin(&s->pipe);
	if (ret)
		return ret;
	s->lease = lease;
	s->pipe.scanout_hold = 1;
	s->be.error = 0;
	s->path = path;
	s->cookie = 0;
	s->old = old;
	s->next = next;
	if (old)
		old->pinned = 1;
	next->pinned = 1;
	return 0;
}

/* Invalidate before waking the diagnostic waiter. Keep the first error. */
static inline int dc9_stop(struct dc9_scanout *s, unsigned long long gen,
			   enum dc9_result reason)
{
	if (!dc9_owned(s, gen) || s->pipe.stopping ||
	    (reason == DC9_TIMED_OUT && s->flip.phase != DC9_PENDING) ||
	    (reason != DC9_DISABLED && reason != DC9_TIMED_OUT))
		return 0;
	dc9_cancel(&s->pipe);
	dc9_abort(&s->flip, s->cookie, reason);
	return 1;
}

/* Reserve under the owner lock BEFORE calling pm_runtime_resume_and_get
 * outside it. A powered supplier still takes a reference. No vote or
 * callback is required. Recovery cannot bypass a closed admission gate.
 */
static inline int dc9_admitting(const struct dc9_scanout *s, unsigned long long gen)
{
	return dc9_live(s, s->lease) && dc9_owned(s, gen) && s->pipe.owner && !s->pipe.stopping &&
	       !s->pipe.error && !s->draining && !s->be.error && !s->cookie;
}

static inline unsigned long long
dc9_get_begin(struct dc9_scanout *s, unsigned long long gen, enum dc9_operation op)
{
	if (dc9_vb_busy(s) || !dc9_admitting(s, gen) || s->be.phase != DC9_PM_IDLE ||
	    s->be.ticket == ~0ULL ||
	    (op != DC9_BE_RESET && op != DC9_BE_ENABLE && op != DC9_BE_RECOVERY) ||
	    (s->path == DC9_ADOPT && op != DC9_BE_ENABLE))
		return 0;
	s->be.phase = DC9_PM_GETTING;
	s->be.op = op;
	return ++s->be.ticket;
}

static inline int dc9_pm_matches(const struct dc9_scanout *s, unsigned long long gen,
				 unsigned long long ticket, enum dc9_pm_phase phase)
{
	return dc9_owned(s, gen) && ticket && ticket == s->be.ticket &&
	       s->be.phase == phase;
}

/* Return the normalized get error. Even a late success owes a put.
 * A negative resume_and_get result has already balanced usage.
 */
static inline int dc9_get_done(struct dc9_scanout *s, unsigned long long gen,
			       unsigned long long ticket, int result)
{
	if (!dc9_pm_matches(s, gen, ticket, DC9_PM_GETTING))
		return -ESTALE;
	if (result) {
		s->be.phase = result < 0 ? DC9_PM_IDLE : DC9_PM_UNCERTAIN;
		if (result > 0)
			s->domain->blocked = 1;
		s->be.error = result < 0 ? result : -EIO;
		dc9_stop(s, gen, DC9_DISABLED);
		return s->be.error;
	}
	s->be.phase = DC9_PM_HELD;
	return 0;
}

/* Revalidate after the sleeping get. The operation owner alone can
 * transition to put, after its last use, including on cancellation.
 */
static inline int dc9_work_begin(struct dc9_scanout *s, unsigned long long gen,
				 unsigned long long ticket, enum dc9_operation op)
{
	if (!dc9_pm_matches(s, gen, ticket, DC9_PM_HELD) ||
	    s->be.op != op || !dc9_admitting(s, gen))
		return 0;
	s->be.phase = DC9_PM_WORK;
	return 1;
}

static inline int dc9_put_begin(struct dc9_scanout *s, unsigned long long gen,
				unsigned long long ticket)
{
	if (!dc9_pm_matches(s, gen, ticket, DC9_PM_HELD) &&
	    !dc9_pm_matches(s, gen, ticket, DC9_PM_WORK))
		return 0;
	s->be.phase = DC9_PM_PUTTING;
	return 1;
}

/* Only after validating the exact outstanding put. A confirmed decrement
 * settles its own debt even if idle/suspend failed. In either fault case
 * preserve the independent scanout hold and close admission permanently.
 */
static inline void dc9_record_put(struct dc9_scanout *s, unsigned long long ticket,
				  enum dc9_operation backend, enum dc9_vb_phase vblank,
				  struct dc9_put_result result)
{
	if (result.drop == DC9_DROP_CONSUMED && result.status >= 0)
		return;
	if (result.drop != DC9_DROP_CONSUMED && result.drop != DC9_DROP_RESTORED)
		result.drop = DC9_DROP_UNKNOWN;
	if (!s->put_fault.ticket)
		s->put_fault = (struct dc9_put_fault){ticket, backend, vblank, result};
	if (result.status < 0 && !s->pm_error.ticket)
		s->pm_error = (struct dc9_put_fault){ticket, backend, vblank, result};
	s->domain->blocked = 1;
	dc9_stop(s, s->pipe.generation, DC9_DISABLED);
}

/* Both put completions return acceptance, never a PM status. */
static inline int dc9_put_done(struct dc9_scanout *s, unsigned long long gen,
			       unsigned long long ticket, struct dc9_put_result result)
{
	if (!dc9_pm_matches(s, gen, ticket, DC9_PM_PUTTING))
		return 0;
	s->be.phase = result.drop == DC9_DROP_CONSUMED ? DC9_PM_IDLE : DC9_PM_UNCERTAIN;
	if (s->be.phase == DC9_PM_UNCERTAIN || result.status < 0)
		s->be.error = result.status < 0 ? result.status : -EIO;
	dc9_record_put(s, ticket, s->be.op, DC9_VB_RESERVED, result);
	return 1;
}

/* Zero leaves the event with the caller. A failed trigger may have started
 * DMA, so it consumes the event and requires the same drain as a timeout.
 */
static inline unsigned long long
dc9_start(struct dc9_scanout *s, unsigned long long gen, unsigned long long ticket, int active,
	  struct drm_pending_vblank_event **event, const struct dc9_quiet *q)
{
	struct dc9_pipeline *d = &s->pipe;

	if (!dc9_pm_matches(s, gen, ticket, DC9_PM_WORK) ||
	    s->be.op != DC9_BE_ENABLE || !dc9_admitting(s, gen) ||
	    active != 1 || !event || !q)
		return 0;
	if (s->path == DC9_ADOPT ? d->panel.phase != DC9_INHERITED :
	    (!d->ready || d->panel.phase != DC9_AWAKE))
		return 0;
	s->cookie = dc9_submit(&s->flip, event, q);
	if (s->flip.phase == DC9_DRAINING)
		dc9_cancel(d);
	return s->cookie;
}

/* Diagnostic-only omission after a confirmed cold submission. Never
 * reinterpret a panel, acquisition or wait failure as an absent observer.
 */
static inline int dc9_no_observer(struct dc9_scanout *s, unsigned long long gen)
{
	struct dc9_pipeline *d = &s->pipe;

	if (!dc9_owned(s, gen) || !s->cookie || s->path != DC9_COLD_ENABLE ||
	    !d->owner || !d->ready || d->consumed || d->error || d->stopping ||
	    d->panel.phase != DC9_AWAKE)
		return -EINVAL;
	d->ready = 0;
	d->consumed = 1;
	d->panel.phase = DC9_TE_UNAVAILABLE;
	return 0;
}

/* End panel work, not the power lifetime. A failed owner requests drain. */
static inline int dc9_owner_done(struct dc9_scanout *s, unsigned long long gen,
				 int result)
{
	int ret;

	if (!dc9_owned(s, gen) || !s->pipe.owner || s->pipe.pinned)
		return -EBUSY;
	if (!s->cookie && !result && !s->pipe.error)
		result = -ECANCELED;
	ret = dc9_end(&s->pipe, result);
	if (ret)
		dc9_stop(s, gen, DC9_DISABLED);
	if (s->put_fault.ticket)
		return s->put_fault.result.status < 0 ? s->put_fault.result.status : -EIO;
	return s->be.error ? s->be.error : ret;
}

/* Purely hypothetical independent completion, never sourced from TE,
 * elapsed time, the current software cookie or a masked frame IRQ.
 * Keep the displayed mapping pinned beyond successful event delivery.
 */
static inline int dc9_retire(struct dc9_scanout *s, unsigned long long gen,
			     unsigned long long latched,
			     const struct dc9_retirement *r)
{
	if (!dc9_owned(s, gen) || s->pipe.stopping || s->pipe.error ||
	    s->flip.phase != DC9_PENDING || !latched || latched != s->cookie ||
	    !r || r->cookie != latched || r->prior != s->old ||
	    r->unreachable != 1 || r->reads_drained != 1)
		return 0;
	dc9_finish(&s->flip, DC9_PRESENTED);
	if (s->old) {
		s->old->pinned = 0;
		s->old = 0;
	}
	return 1;
}

/* Issue one ticket only after the last possible producer has exited.
 * The worker samples fresh stop evidence after obtaining this ticket.
 */
static inline unsigned long long
dc9_drain_begin(struct dc9_scanout *s, unsigned long long gen)
{
	if (!dc9_owned(s, gen) || !dc9_last_client(s) ||
	    !s->pipe.stopping || s->pipe.owner ||
	    s->pipe.pinned || s->be.phase != DC9_PM_IDLE ||
	    s->draining || s->drain_id == ~0ULL)
		return 0;
	s->draining = 1;
	return ++s->drain_id;
}

/* Require a stable freeze before observing drain. Sample backend idle
 * again after drain, then establish link, panel and interrupt safety.
 * Absent writers must be positively excluded to count as drained.
 */
static inline int dc9_shutdown_ready(const struct dc9_shutdown *p,
				     unsigned long long ticket)
{
	return p && ticket && p->freeze.ticket == ticket &&
	       p->bus.ticket == ticket && p->backend.ticket == ticket &&
	       p->power.ticket == ticket && p->freeze.order &&
	       p->freeze.order < p->bus.order && p->bus.order < p->backend.order &&
	       p->backend.order < p->power.order &&
	       p->issue_frozen == 1 && p->all_reads_drained == 1 &&
	       p->writes_drained == 1 && p->backend_idle == 1 &&
	       p->link_idle == 1 && p->panel_safe == 1 &&
	       p->work_drained == 1 && p->suppliers_exclusive == 1 &&
	       dc9_quiescent(&p->quiet);
}

/* Recheck the ticket after external stop and drain. On failure retain
 * every remaining pin, power and any event indefinitely for a safe retry.
 */
static inline int dc9_release(struct dc9_scanout *s, unsigned long long gen,
			      unsigned long long ticket, const struct dc9_shutdown *p)
{
	struct dc9_pipeline *d = &s->pipe;

	if (!dc9_owned(s, gen) || !dc9_last_client(s) ||
	    !d->stopping || d->owner || d->pinned ||
	    s->be.phase != DC9_PM_IDLE || !s->draining || ticket != s->drain_id)
		return 0;
	s->draining = 0;
	if (!dc9_shutdown_ready(p, ticket))
		return 0;
	if (s->flip.phase == DC9_DRAINING &&
	    !dc9_recover(&s->flip, s->cookie, &p->quiet, p->all_reads_drained))
		return 0;
	if (s->flip.phase != DC9_IDLE || s->flip.event)
		return 0;
	if (s->old)
		s->old->pinned = 0;
	s->next->pinned = 0;
	s->old = s->next = 0;
	s->lease = 0;
	d->scanout_hold = 0;
	return dc9_power_down(d) == 0;
}
#endif
