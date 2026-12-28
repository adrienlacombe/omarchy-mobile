/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef GRIZZLY_DC9X00_ADMISSION_MODEL_H
#define GRIZZLY_DC9X00_ADMISSION_MODEL_H

#include "dc9x00-async-model.h"

/* Enter before publication or callback effects. Each add and remove is
 * independent of registration and of its counterpart. Only authorized
 * removal cleanup may enter after withdrawal, never after link closure.
 */
static inline unsigned long long
dc9_gate_begin(struct dc9_owner *o, unsigned long long b, enum dc9_gate_kind kind)
{
	if (!dc9_bound(o, b) || o->blocked || o->stage != DC9_LINK ||
	    (unsigned int)kind > DC9_BUS_REMOVE || o->serial == ~0ULL ||
	    (o->withdrawing && kind != DC9_BUS_REMOVE))
		return 0;
	for (int i = 0; i < 4; i++) {
		struct dc9_gate *g = &o->probe.gates[i];

		if (!g->id) {
			o->scan.draining = 0;
			if (o->fence)
				o->dirty = 1;
			g->kind = kind;
			return g->id = ++o->serial;
		}
	}
	return 0;
}

/* Gate entry alone cannot authorize PM. Reserve before synchronous
 * matching that can touch power or publish a deferred attempt.
 */
static inline unsigned long long
dc9_gate_attempt(struct dc9_owner *o, unsigned long long b, unsigned long long id)
{
	if (!dc9_bound(o, b) || !id)
		return 0;
	for (int i = 0; i < 4; i++) {
		struct dc9_gate *g = &o->probe.gates[i];

		if (g->id != id)
			continue;
		if (g->decided || (g->kind != DC9_DRIVER_REGISTER && g->kind != DC9_BUS_ADD))
			return 0;
		g->decided = 1;
		if (!dc9_probe_ready(o, b) || dc9_async_pending(o) ||
		    o->probe.worker.id || o->probe.retry)
			return 0;
		g->attempt = ++o->serial;
		return o->probe.attempt = g->attempt;
	}
	return 0;
}

/* After return and independent child handoffs. Error means unresolved
 * disposition, not a match failure or the callback's return code.
 */
static inline int dc9_gate_done(struct dc9_owner *o, unsigned long long b,
				unsigned long long id, int error)
{
	if (!dc9_bound(o, b) || !id)
		return 0;
	for (int i = 0; i < 4; i++) {
		struct dc9_gate *g = &o->probe.gates[i];

		if (g->id != id || g->uncertain)
			continue;
		if (error) {
			g->uncertain = 1;
			dc9_withdraw(o, b, 1);
			return 0;
		}
		if (g->attempt && g->attempt == o->probe.attempt)
			return 0;
		*g = (struct dc9_gate){0};
		return 1;
	}
	return 0;
}

/* A callback denied during overlap may reserve one fresh rescan before
 * its final put. Publish under queue serialization with dc9_retry_publish.
 * Existing deferred work wins. Never overwrite or borrow its identity.
 */
static inline unsigned long long
dc9_rescan_reserve(struct dc9_owner *o, unsigned long long b, unsigned long long c)
{
	struct dc9_async *job = dc9_callback(o, b, c);
	struct dc9_probe *p = &o->probe;

	if (!job || !job->overlap || job->attempt || job->rescan || p->rescan ||
	    p->retry || p->reserved || o->withdrawing || o->blocked || o->serial == ~0ULL)
		return 0;
	job->rescan = ++o->serial;
	p->rescan = job->rescan;
	return p->retry = job->rescan;
}

/* The worker revalidates the pinned device under device serialization
 * and scans current drivers synchronously. A skip still owes worker_done.
 */
static inline unsigned long long
dc9_rescan_start(struct dc9_owner *o, unsigned long long b, unsigned long long r,
		 unsigned long long w, int live_unclaimed)
{
	struct dc9_probe *p = &o->probe;

	if (!dc9_bound(o, b) || !r || r != p->rescan || r != p->retry ||
	    !p->published || !w || w != p->worker.id || r != p->worker.retry ||
	    p->worker.checked)
		return 0;
	p->worker.checked = 1;
	if (live_unclaimed != 1 || !dc9_probe_open(o, b))
		return 0;
	p->retry = 0;
	p->published = 0;
	p->worker.attempt = ++o->serial;
	return p->attempt = p->worker.attempt;
}
#endif
