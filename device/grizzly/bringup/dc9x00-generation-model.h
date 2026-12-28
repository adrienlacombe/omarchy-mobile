/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef GRIZZLY_DC9X00_GENERATION_MODEL_H
#define GRIZZLY_DC9X00_GENERATION_MODEL_H

#include "dc9x00-teardown-model.h"

static inline struct dc9_generation *
dc9_generation_find(struct dc9_owner *o, unsigned long long b, unsigned long long g)
{
	if (dc9_bound(o, b) && g)
		for (int i = 0; i < 2; i++)
			if (o->generations[i].id == g)
				return &o->generations[i];
	return 0;
}

static inline unsigned long long dc9_generation_current(const struct dc9_owner *o)
{
	for (int i = 0; i < 2; i++)
		if (o->generations[i].phase == DC9_GEN_BOUND)
			return o->generations[i].id;
	return 0;
}

/* Before the first PM call or pointer publication. Object references are
 * external obligations. Neither an address nor a notification is a generation.
 */
static inline unsigned long long
dc9_generation_allocate(struct dc9_owner *o, unsigned long long b,
			 unsigned long long a, unsigned long long object)
{
	if (o->debug.id || !dc9_attempt(o, b, a) || !object || o->withdrawing || o->blocked ||
	    dc9_generation_current(o) || o->serial == ~0ULL ||
	    o->probe.pm[0] || o->probe.pm[1])
		return 0;
	for (int i = 0; i < 2; i++)
		if (o->generations[i].attempt == a)
			return 0;
	for (int i = 0; i < 2; i++) {
		struct dc9_generation *g = &o->generations[i];

		if (!g->id) {
			g->object = object;
			g->attempt = a;
			g->phase = DC9_GEN_ATTEMPT;
			return g->id = ++o->serial;
		}
	}
	return 0;
}

/* The typed PM path requires allocated identity before activation. */
static inline unsigned long long
dc9_generation_get(struct dc9_owner *o, unsigned long long b, unsigned long long id,
		    enum dc9_probe_target target)
{
	struct dc9_generation *g = dc9_generation_find(o, b, id);

	if (o->debug.id || !g || g->phase == DC9_GEN_INVALID)
		return 0;
	return dc9_probe_get(o, b, g->attempt, target);
}

/* Commit before driver-bound publication, under device and owner serialization. */
static inline int dc9_generation_commit(struct dc9_owner *o, unsigned long long b,
					unsigned long long a, unsigned long long id)
{
	struct dc9_generation *g = dc9_generation_find(o, b, id);

	if ((o->debug.id && (o->debug.rounds != 2 || o->debug.inner != id)) ||
	    !g || g->phase != DC9_GEN_ATTEMPT || g->attempt != a ||
	    !dc9_attempt(o, b, a) || o->withdrawing || o->blocked ||
	    dc9_generation_current(o))
		return 0;
	g->phase = DC9_GEN_BOUND;
	g->committed = 1;
	return 1;
}

/* All-or-nothing accounting handoff, including an invalidated committed
 * generation whose original success tail has not returned yet. It creates
 * no new membership and never restores current identity.
 */
static inline int dc9_generation_transfer(struct dc9_owner *o, unsigned long long b,
					  unsigned long long id)
{
	struct dc9_generation *g = dc9_generation_find(o, b, id);
	struct dc9_probe *p = &o->probe;

	if (!g || !g->committed || !dc9_attempt(o, b, g->attempt) ||
	    dc9_suppliers_pending(o) || p->pm[0] || p->pm[1] || dc9_producing(o, DC9_SOURCE_COUNT))
		return 0;
	for (int i = 0; i < 2; i++) {
		struct dc9_link_use *u = &p->links[i];

		if (u->id && (u->attempt != g->attempt || u->generation ||
		    !u->resolved || u->dropped || u->release_pending || u->early))
			return 0;
	}
	for (int i = 0; i < 3; i++) {
		struct dc9_attachment *d = &p->domains[i];

		if (d->id && (d->attempt != g->attempt || d->generation ||
		    (d->phase != DC9_MEMBER && d->phase != DC9_SETTLED)))
			return 0;
	}
	for (int i = 0; i < 2; i++)
		if (p->links[i].id)
			p->links[i].generation = id;
	for (int i = 0; i < 3; i++)
		if (p->domains[i].id)
			p->domains[i].generation = id;
	return 1;
}

static inline int dc9_generation_untransferred(const struct dc9_owner *o,
					       unsigned long long id)
{
	for (int i = 0; i < 2; i++)
		if (o->probe.links[i].id && o->probe.links[i].generation != id)
			return 1;
	for (int i = 0; i < 3; i++)
		if (o->probe.domains[i].id && o->probe.domains[i].generation != id)
			return 1;
	return 0;
}

/* A success has its own outer tail. Never report success as probe failure. */
static inline int dc9_generation_tail(struct dc9_owner *o, unsigned long long b,
				      unsigned long long a, unsigned long long id)
{
	struct dc9_generation *g = dc9_generation_find(o, b, id);
	struct dc9_probe *p = &o->probe;

	if (!g || !g->committed || g->attempt != a ||
	    !dc9_attempt(o, b, a) || dc9_suppliers_pending(o) || p->pm[0] || p->pm[1] ||
	    p->retry || dc9_generation_untransferred(o, id) || dc9_producing(o, DC9_SOURCE_COUNT))
		return 0;
	p->attempt = 0;
	p->reserved = 0;
	return 1;
}

/* Before driver clear. Preserve the old record for every outstanding tail. */
static inline int dc9_generation_invalidate(struct dc9_owner *o, unsigned long long b,
					    unsigned long long id)
{
	struct dc9_generation *g = dc9_generation_find(o, b, id);

	if (!g || (g->phase != DC9_GEN_ATTEMPT && g->phase != DC9_GEN_BOUND))
		return 0;
	g->phase = DC9_GEN_INVALID;
	return 1;
}

static inline int dc9_generation_retire(struct dc9_owner *o, unsigned long long b,
					unsigned long long id)
{
	struct dc9_generation *g = dc9_generation_find(o, b, id);

	if (o->continuation.id || dc9_suppliers_pending(o) || o->debug.id || !g || g->phase != DC9_GEN_INVALID || o->probe.attempt ||
	    o->probe.retry || o->probe.worker.id || o->probe.pm[0] || o->probe.pm[1] ||
	    o->work[0].id || o->work[1].id || o->scan.pipe.scanout_hold ||
	    dc9_async_pending(o) ||
	    dc9_gate_pending(o) || dc9_resources_pending(&o->probe) ||
	    dc9_producing(o, DC9_SOURCE_COUNT))
		return 0;
	for (int i = 0; i < 2; i++)
		if (o->teardown[i].id && o->teardown[i].driver == id)
			return 0;
	*g = (struct dc9_generation){0};
	return 1;
}

/* Adapter entry points derive identity from records. Raw teardown helpers
 * implement debt accounting only and require this typed admission.
 */
static inline unsigned long long
dc9_generation_teardown(struct dc9_owner *o, unsigned long long b, unsigned long long id)
{
	struct dc9_generation *g = dc9_generation_find(o, b, id);

	if (!g || g->phase != DC9_GEN_BOUND || dc9_generation_current(o) != id)
		return 0;
	return dc9_teardown_begin(o, b, id);
}

static inline int dc9_generation_check(struct dc9_owner *o, unsigned long long b,
				       unsigned long long t)
{
	return dc9_teardown_check(o, b, t, dc9_generation_current(o));
}

static inline int dc9_generation_remove(struct dc9_owner *o, unsigned long long b,
					unsigned long long t)
{
	return dc9_teardown_remove(o, b, t, dc9_generation_current(o));
}
#endif
