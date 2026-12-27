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
	int stop;
};

struct dc9_scanout {
	struct dc9_pipeline pipe;
	struct dc9_flip flip;
	struct dc9_mapping *old;
	struct dc9_mapping *next;
	enum dc9_update path;
	unsigned long long cookie;
	unsigned long long drain_id;
	int draining;
};

static inline int dc9_owned(const struct dc9_scanout *s, unsigned long long gen)
{
	return s->pipe.scanout_hold && s->pipe.powered && s->pipe.generation == gen;
}

/* Model exclusive pins before any operation that could start fetch.
 * A null old mapping is permitted only for an idle cold start.
 */
static inline int dc9_acquire(struct dc9_scanout *s, enum dc9_update path,
			      const struct dc9_prereqs *proof,
			      struct dc9_mapping *old, struct dc9_mapping *next)
{
	int ret;

	if (!proof || proof->timing != 1 || proof->completion != 1 ||
	    proof->stop != 1 || !s->flip.ops || !s->flip.ops->trigger ||
	    !s->flip.ops->send)
		return -ENODEV;
	if ((path != DC9_COLD_ENABLE && path != DC9_ADOPT) ||
	    (path == DC9_ADOPT && !old) || !next || old == next ||
	    next->mapped != 1 || (old && old->mapped != 1))
		return -EINVAL;
	if (s->pipe.scanout_hold || s->flip.phase != DC9_IDLE || s->flip.event ||
	    next->pinned || (old && old->pinned))
		return -EBUSY;
	if (s->flip.id == ~0ULL || s->drain_id == ~0ULL)
		return -EOVERFLOW;
	ret = dc9_begin(&s->pipe);
	if (ret)
		return ret;
	s->pipe.scanout_hold = 1;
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

/* Zero leaves the event with the caller. A failed trigger may have started
 * DMA, so it consumes the event and requires the same drain as a timeout.
 */
static inline unsigned long long
dc9_start(struct dc9_scanout *s, unsigned long long gen, int active,
	  struct drm_pending_vblank_event **event, const struct dc9_quiet *q)
{
	struct dc9_pipeline *d = &s->pipe;

	if (!dc9_owned(s, gen) || !d->owner || d->stopping || d->error ||
	    active != 1 || !event || !q || s->cookie)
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
	return ret;
}

/* Purely hypothetical independent completion, never sourced from TE,
 * elapsed time, the current software cookie or a masked frame IRQ.
 * Keep the displayed mapping pinned beyond successful event delivery.
 */
static inline int dc9_retire(struct dc9_scanout *s, unsigned long long gen,
			     unsigned long long latched, int old_fetch_retired)
{
	if (!dc9_owned(s, gen) || s->pipe.stopping || s->pipe.error ||
	    s->flip.phase != DC9_PENDING || !latched || latched != s->cookie ||
	    old_fetch_retired != 1)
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
	if (!dc9_owned(s, gen) || !s->pipe.stopping || s->pipe.owner ||
	    s->pipe.pinned || s->draining || s->drain_id == ~0ULL)
		return 0;
	s->draining = 1;
	return ++s->drain_id;
}

/* Recheck the ticket after external stop and drain. On failure retain
 * every remaining pin, power and any event indefinitely for a safe retry.
 */
static inline int dc9_release(struct dc9_scanout *s, unsigned long long gen,
			      unsigned long long ticket, const struct dc9_quiet *q,
			      int fetch_stopped)
{
	struct dc9_pipeline *d = &s->pipe;

	if (!dc9_owned(s, gen) || !d->stopping || d->owner || d->pinned ||
	    !s->draining || ticket != s->drain_id)
		return 0;
	s->draining = 0;
	if (!q || !dc9_quiescent(q) || fetch_stopped != 1)
		return 0;
	if (s->flip.phase == DC9_DRAINING &&
	    !dc9_recover(&s->flip, s->cookie, q, fetch_stopped))
		return 0;
	if (s->flip.phase != DC9_IDLE || s->flip.event)
		return 0;
	if (s->old)
		s->old->pinned = 0;
	s->next->pinned = 0;
	s->old = s->next = 0;
	d->scanout_hold = 0;
	return dc9_power_down(d) == 0;
}
#endif
