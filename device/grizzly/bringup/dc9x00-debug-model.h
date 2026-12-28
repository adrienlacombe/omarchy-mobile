/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef GRIZZLY_DC9X00_DEBUG_MODEL_H
#define GRIZZLY_DC9X00_DEBUG_MODEL_H

#include "dc9x00-generation-model.h"

/* Outer admission precedes supplier/parent activation. It spans both
 * inner pointer incarnations and survives their cleanup and invalidation.
 */
static inline unsigned long long
dc9_debug_begin(struct dc9_owner *o, unsigned long long b, unsigned long long a)
{
	if (!dc9_attempt(o, b, a) || o->debug.id || o->withdrawing || o->blocked ||
	    dc9_identity_present(o) || dc9_resources_pending(&o->probe) ||
	    o->probe.pm[0] || o->probe.pm[1] ||
	    dc9_producing(o, DC9_SOURCE_COUNT) || o->serial == ~0ULL)
		return 0;
	o->debug.attempt = a;
	return o->debug.id = ++o->serial;
}

static inline int dc9_debug_valid(const struct dc9_owner *o, unsigned long long b,
				   unsigned long long id)
{
	return dc9_bound(o, b) && id && o->debug.id == id && !o->debug.uncertain;
}

static inline unsigned long long
dc9_debug_get(struct dc9_owner *o, unsigned long long b, unsigned long long id,
	       enum dc9_probe_target target)
{
	if (!dc9_debug_valid(o, b, id) || o->debug.rounds)
		return 0;
	return dc9_probe_get(o, b, o->debug.attempt, target);
}

/* Kernel debug removal is one-shot. Drain old inner resources before a
 * fresh incarnation. Never borrow or release the outer PM tickets here.
 */
static inline unsigned long long
dc9_debug_next(struct dc9_owner *o, unsigned long long b, unsigned long long id,
		unsigned long long object)
{
	struct dc9_debug_outer *outer = &o->debug;

	if ((o->continuation.id && !o->continuation.executing) ||
	    o->continuation_closed || !dc9_debug_valid(o, b, id) || !object || outer->inner ||
	    outer->rounds >= 2 || !dc9_attempt(o, b, outer->attempt) ||
	    o->withdrawing || o->blocked || dc9_identity_present(o) ||
	    dc9_supplier_cleanup_pending(o, o->debug.attempt) || dc9_resources_pending(&o->probe) || dc9_producing(o, DC9_SOURCE_COUNT) ||
	    dc9_tearing_down(o) || o->serial == ~0ULL)
		return 0;
	struct dc9_generation *g = &o->generations[0];
	g->id = ++o->serial;
	g->object = object;
	g->attempt = outer->attempt;
	g->phase = DC9_GEN_ATTEMPT;
	outer->rounds++;
	return outer->inner = g->id;
}

/* Only an uncommitted inner may be discarded here. All its cleanup must
 * have acknowledged return, including domain detach and PM children.
 * Successful final membership continues through ordinary bound ownership.
 */
static inline int dc9_debug_drop(struct dc9_owner *o, unsigned long long b,
				  unsigned long long id, unsigned long long inner)
{
	struct dc9_generation *g = dc9_generation_find(o, b, inner);

	if ((o->continuation.id && !o->continuation.executing) ||
	    !dc9_debug_valid(o, b, id) || !g || o->debug.inner != inner ||
	    g->phase != DC9_GEN_INVALID || g->committed ||
	    dc9_supplier_cleanup_pending(o, o->debug.attempt) || dc9_resources_pending(&o->probe) || dc9_producing(o, DC9_SOURCE_COUNT) ||
	    dc9_tearing_down(o))
		return 0;
	*g = (struct dc9_generation){0};
	o->debug.inner = 0;
	return 1;
}

/* ACK after outer return, idle/put disposition and independent child
 * handoffs. A final bound or invalidated committed identity can outlive
 * the outer caller. Unknown completion remains permanently pinned.
 */
static inline int dc9_debug_done(struct dc9_owner *o, unsigned long long b,
				  unsigned long long id, int error)
{
	if ((o->continuation.id && !o->continuation.executing) || !dc9_debug_valid(o, b, id))
		return 0;
	if (error) {
		o->debug.uncertain = 1;
		dc9_withdraw(o, b, 1);
		return 0;
	}
	if (dc9_suppliers_pending(o) || o->probe.attempt || o->probe.pm[0] || o->probe.pm[1] ||
	    dc9_producing(o, DC9_SOURCE_COUNT))
		return 0;
	if (o->debug.inner) {
		struct dc9_generation *g = dc9_generation_find(o, b, o->debug.inner);

		if (!g || !g->committed)
			return 0;
	}
	o->debug = (struct dc9_debug_outer){0};
	return 1;
}
#endif
