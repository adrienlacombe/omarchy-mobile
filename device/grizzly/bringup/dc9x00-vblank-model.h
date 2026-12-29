/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef GRIZZLY_DC9X00_VBLANK_MODEL_H
#define GRIZZLY_DC9X00_VBLANK_MODEL_H

#include "dc9x00-scanout-model.h"

/*
 * Offline only. Serialize with the scanout lock, never across queue or
 * PM calls. Each ticket denotes a distinct callback with its own lifetime.
 * No shared work item, hardware action or implicit temporary disable get.
 * Return values describe acceptance of evidence, not PM success.
 */
static inline struct dc9_vblank *
dc9_vb_find(struct dc9_scanout *s, unsigned long long gen, unsigned long long id)
{
	if (id && dc9_owned(s, gen))
		for (int i = 0; i < 2; i++)
			if (s->vb[i].id == id)
				return &s->vb[i];
	return 0;
}

static inline int dc9_vb_live(const struct dc9_scanout *s)
{
	return dc9_live(s, s->lease) && !s->pipe.stopping && !s->pipe.error &&
	       !s->draining && !s->be.error && s->be.phase == DC9_PM_IDLE;
}

static inline unsigned long long dc9_vb_queue(struct dc9_scanout *s,
					      unsigned long long lease, unsigned long long gen)
{
	struct dc9_vblank *free_slot = 0;

	if (!dc9_owned(s, gen) || s->lease != lease || !dc9_vb_live(s) ||
	    s->domain->serial == ~0ULL)
		return 0;
	for (int i = 0; i < 2; i++) {
		struct dc9_vblank *v = &s->vb[i];

		if (!v->id)
			free_slot = v;
		else if (!v->disabled || v->temp == DC9_TEMP_CALLBACK)
			return 0;
	}
	if (!free_slot)
		return 0;
	/* Never revive an old disable callback, even if publication of
	 * the replacement fails or its entire lifetime ends first.
	 */
	for (int i = 0; i < 2; i++)
		if (s->vb[i].id)
			s->vb[i].superseded = 1;
	free_slot->id = ++s->domain->serial;
	return free_slot->id;
}

/* Reserve before get-if-active. The queue reservation has no external
 * effect. Do not expose it to worker publication until an inactive miss.
 */
static inline unsigned long long dc9_vb_active_begin(struct dc9_scanout *s,
						     unsigned long long lease,
						     unsigned long long gen)
{
	unsigned long long id = dc9_vb_queue(s, lease, gen);

	if (id)
		dc9_vb_find(s, gen, id)->phase = DC9_VB_ACTIVE_GETTING;
	return id;
}

enum dc9_active_action {
	DC9_ACTIVE_REJECT, DC9_ACTIVE_END, DC9_ACTIVE_QUEUE,
	DC9_ACTIVE_RETAIN, DC9_ACTIVE_RELEASE
};

/* Only a live zero can proceed to worker publication on the same ID.
 * Positive inline gets never publish a worker. Require explicit caller
 * exit, including after balancing a late success. Negative results end
 * the request under the lock without trying a different PM operation.
 */
static inline enum dc9_active_action
dc9_vb_active_done(struct dc9_scanout *s, unsigned long long gen,
		   unsigned long long id, int result)
{
	struct dc9_vblank *v = dc9_vb_find(s, gen, id);

	if (!v || v->phase != DC9_VB_ACTIVE_GETTING)
		return DC9_ACTIVE_REJECT;
	if (!result && !v->disabled && dc9_vb_live(s)) {
		v->phase = DC9_VB_RESERVED;
		return DC9_ACTIVE_QUEUE;
	}
	if (result <= 0) {
		*v = (struct dc9_vblank){0};
		return DC9_ACTIVE_END;
	}
	v->publication = DC9_VB_PUBLISHED;
	if (!v->disabled && dc9_vb_live(s)) {
		v->phase = DC9_VB_RETAINED;
		return DC9_ACTIVE_RETAIN;
	}
	v->disabled = 1;
	v->phase = DC9_VB_INLINE;
	return DC9_ACTIVE_RELEASE;
}

static inline void dc9_vb_reap(struct dc9_vblank *v)
{
	if (v->publication == DC9_VB_PUBLISHED && v->exited &&
	    v->phase == DC9_VB_RELEASED && v->temp == DC9_TEMP_NONE)
		*v = (struct dc9_vblank){0};
}

static inline void dc9_vb_fault(struct dc9_scanout *s, struct dc9_vblank *v)
{
	v->phase = DC9_VB_UNCERTAIN;
	s->domain->blocked = 1;
	dc9_stop(s, s->pipe.generation, DC9_DISABLED);
}

/* Zero requires definitive non-publication. A raw false queue return
 * cannot certify this. The callback may have already run to completion.
 */
static inline int dc9_vb_publish(struct dc9_scanout *s, unsigned long long gen,
				 unsigned long long id, int published)
{
	struct dc9_vblank *v = dc9_vb_find(s, gen, id);

	if (!v || v->phase == DC9_VB_ACTIVE_GETTING || v->publication != DC9_VB_PUBLISHING)
		return 0;
	if (!published && v->phase == DC9_VB_RESERVED) {
		*v = (struct dc9_vblank){0};
		return 1;
	}
	if (published != 1) {
		/* Preserve any in-flight get or put for its exact completion. */
		v->publication = DC9_VB_UNKNOWN;
		s->domain->blocked = 1;
		dc9_stop(s, gen, DC9_DISABLED);
		return 0;
	}
	v->publication = DC9_VB_PUBLISHED;
	dc9_vb_reap(v);
	return 1;
}

static inline int dc9_vb_disable(struct dc9_scanout *s, unsigned long long gen,
				 unsigned long long id)
{
	struct dc9_vblank *v = dc9_vb_find(s, gen, id);

	if (!v || v->disabled || v->phase == DC9_VB_UNCERTAIN)
		return 0;
	v->disabled = 1;
	return 1;
}

/* Requires external proof of callback quiescence without a get. */
static inline int dc9_vb_cancelled(struct dc9_scanout *s, unsigned long long gen,
				   unsigned long long id)
{
	struct dc9_vblank *v = dc9_vb_find(s, gen, id);

	if (!v || v->publication != DC9_VB_PUBLISHED || v->phase != DC9_VB_RESERVED ||
	    (!v->disabled && !s->pipe.stopping))
		return 0;
	*v = (struct dc9_vblank){0};
	return 1;
}

static inline int dc9_vb_start(struct dc9_scanout *s, unsigned long long gen,
			       unsigned long long id)
{
	struct dc9_vblank *v = dc9_vb_find(s, gen, id);

	if (!v || v->phase != DC9_VB_RESERVED || v->disabled || !dc9_vb_live(s))
		return 0;
	v->phase = DC9_VB_GETTING;
	return 1;
}

/* Normalized resume_and_get. Even a canceled late success owes a put. */
static inline int dc9_vb_got(struct dc9_scanout *s, unsigned long long gen,
			     unsigned long long id, int result)
{
	struct dc9_vblank *v = dc9_vb_find(s, gen, id);

	if (!v || v->phase != DC9_VB_GETTING)
		return 0;
	if (result > 0) {
		dc9_vb_fault(s, v);
	} else if (result < 0) {
		v->disabled = 1;
		v->phase = DC9_VB_RELEASED;
	} else {
		v->phase = DC9_VB_WORKER;
	}
	return 1;
}

static inline int dc9_vb_retain(struct dc9_scanout *s, unsigned long long gen,
				unsigned long long id)
{
	struct dc9_vblank *v = dc9_vb_find(s, gen, id);

	if (!v || v->phase != DC9_VB_WORKER || v->disabled || v->putting || !dc9_vb_live(s))
		return 0;
	v->phase = DC9_VB_RETAINED;
	return 1;
}

static inline int dc9_vb_exit(struct dc9_scanout *s, unsigned long long gen,
			      unsigned long long id)
{
	struct dc9_vblank *v = dc9_vb_find(s, gen, id);

	if (!v || v->exited || (v->phase != DC9_VB_RELEASED && v->phase != DC9_VB_RETAINED &&
				v->phase != DC9_VB_UNCERTAIN))
		return 0;
	v->exited = 1;
	dc9_vb_reap(v);
	return 1;
}

/* Alternative to plain disable. Claim the retained ticket and reserve
 * get-if-active under one lock before dropping it for the PM call.
 */
static inline int dc9_vb_temp_begin(struct dc9_scanout *s, unsigned long long gen,
				    unsigned long long id)
{
	struct dc9_vblank *v = dc9_vb_find(s, gen, id);

	if (!v || v->phase != DC9_VB_RETAINED || v->disabled || v->putting ||
	    v->temp != DC9_TEMP_NONE || !dc9_vb_live(s))
		return 0;
	v->disabled = 1;
	v->temp = DC9_TEMP_GETTING;
	return 1;
}

/* A positive result owes a distinct put, even after stop or replacement.
 * Neither an inactive device nor a failed get supplies a temporary ref.
 */
static inline int dc9_vb_temp_got(struct dc9_scanout *s, unsigned long long gen,
				  unsigned long long id, int result)
{
	struct dc9_vblank *v = dc9_vb_find(s, gen, id);

	if (!v || v->temp != DC9_TEMP_GETTING)
		return 0;
	v->temp = result > 0 ? DC9_TEMP_HELD : DC9_TEMP_NONE;
	return 1;
}

/* Optional simulated use. Replacement closes entry permanently. A
 * callback already admitted must return before either put or re-enable.
 */
static inline int dc9_vb_temp_enter(struct dc9_scanout *s, unsigned long long gen,
				    unsigned long long id)
{
	struct dc9_vblank *v = dc9_vb_find(s, gen, id);

	if (!v || v->temp != DC9_TEMP_HELD || v->superseded || !dc9_vb_live(s))
		return 0;
	v->temp = DC9_TEMP_CALLBACK;
	return 1;
}

static inline int dc9_vb_temp_leave(struct dc9_scanout *s, unsigned long long gen,
				    unsigned long long id)
{
	struct dc9_vblank *v = dc9_vb_find(s, gen, id);

	if (!v || v->temp != DC9_TEMP_CALLBACK)
		return 0;
	v->temp = DC9_TEMP_RETURNED;
	return 1;
}

static inline int dc9_vb_put_begin(struct dc9_scanout *s, unsigned long long gen,
				   unsigned long long id, enum dc9_vb_phase kind)
{
	struct dc9_vblank *v = dc9_vb_find(s, gen, id);

	if (!v)
		return 0;
	if (kind == DC9_VB_TEMP) {
		if (v->temp != DC9_TEMP_HELD && v->temp != DC9_TEMP_RETURNED)
			return 0;
		v->temp = DC9_TEMP_PUTTING;
		return 1;
	}
	if (v->temp != DC9_TEMP_NONE || (kind != DC9_VB_WORKER && kind != DC9_VB_RETAINED &&
				        kind != DC9_VB_INLINE) ||
	    v->phase != kind || v->putting || (!v->disabled && !s->pipe.stopping))
		return 0;
	v->putting = 1;
	return 1;
}

/* Only the named reference can settle. A temporary PM error after
 * consumption still allows balancing the already owed retained put.
 */
static inline int dc9_vb_put_done(struct dc9_scanout *s, unsigned long long gen,
				  unsigned long long id, enum dc9_vb_phase kind,
				  struct dc9_put_result result)
{
	struct dc9_vblank *v = dc9_vb_find(s, gen, id);

	if (!v)
		return 0;
	if (kind == DC9_VB_TEMP) {
		if (v->temp != DC9_TEMP_PUTTING)
			return 0;
		v->temp = result.drop == DC9_DROP_CONSUMED ? DC9_TEMP_NONE : DC9_TEMP_UNCERTAIN;
	} else {
		if (!v->putting || v->phase != kind || kind == DC9_VB_UNCERTAIN)
			return 0;
		v->putting = 0;
		v->phase = result.drop == DC9_DROP_CONSUMED ? DC9_VB_RELEASED : DC9_VB_UNCERTAIN;
	}
	dc9_record_put(s, id, 0, kind, result);
	dc9_vb_reap(v);
	return 1;
}
#endif
