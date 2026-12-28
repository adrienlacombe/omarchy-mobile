/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef GRIZZLY_DC9X00_ASYNC_MODEL_H
#define GRIZZLY_DC9X00_ASYNC_MODEL_H

#include "dc9x00-probe-model.h"

/* Reserve both identities under the owner lock before taking the device
 * reference. An existing pass must name itself. No lock across scheduling,
 * callback execution or PM. Refusal forbids dispatch, including inline.
 */
static inline unsigned long long
dc9_schedule(struct dc9_owner *o, unsigned long long b, unsigned long long pass,
	     unsigned long long *callback)
{
	struct dc9_probe *p = &o->probe;

	if (!callback || !dc9_bound(o, b) || o->withdrawing || o->blocked ||
	    (p->rescan && p->worker.retry == p->rescan) || dc9_gate_conflict(o, pass) ||
	    o->serial >= ~0ULL - 1 || p->retry ||
	    (pass ? !dc9_attempt(o, b, pass) : (p->worker.id || !dc9_probe_ready(o, b))))
		return 0;
	for (int i = 0; i < 2; i++) {
		struct dc9_async *job = &p->async_jobs[i];

		if (!job->issuer && !job->callback) {
			job->issuer = ++o->serial;
			*callback = job->callback = ++o->serial;
			return job->issuer;
		}
	}
	return 0;
}

/* ACK after scheduler return. Zero certifies no callback AND a confirmed
 * rollback put. A cookie or an empty pending list certifies neither.
 */
static inline int dc9_schedule_done(struct dc9_owner *o, unsigned long long b,
				    unsigned long long issuer, int delivered)
{
	if (!dc9_bound(o, b) || !issuer)
		return 0;
	for (int i = 0; i < 2; i++) {
		struct dc9_async *job = &o->probe.async_jobs[i];

		if (job->issuer != issuer || job->issuer_uncertain)
			continue;
		if (delivered == 1) {
			job->issuer = 0;
		} else if (!delivered && job->callback && !job->entered) {
			*job = (struct dc9_async){0};
		} else {
			job->issuer_uncertain = 1;
			dc9_withdraw(o, b, 1);
			return 0;
		}
		return 1;
	}
	return 0;
}

static inline struct dc9_async *
dc9_callback(struct dc9_owner *o, unsigned long long b, unsigned long long c)
{
	if (dc9_bound(o, b) && c)
		for (int i = 0; i < 2; i++)
			if (o->probe.async_jobs[i].callback == c)
				return &o->probe.async_jobs[i];
	return 0;
}

/* Entry confers cleanup authority only, even after withdrawal. */
static inline int dc9_callback_enter(struct dc9_owner *o, unsigned long long b,
				     unsigned long long c)
{
	struct dc9_async *job = dc9_callback(o, b, c);

	if (!job || job->entered)
		return 0;
	job->entered = 1;
	return 1;
}

/* After dead/claimed checks, before parent PM or match. Consume even a
 * denied decision. Inline recursion cannot borrow the caller's attempt.
 */
static inline unsigned long long
dc9_callback_start(struct dc9_owner *o, unsigned long long b, unsigned long long c)
{
	struct dc9_async *job = dc9_callback(o, b, c);

	if (!job || !job->entered || job->decided || job->callback_uncertain)
		return 0;
	job->decided = 1;
	job->overlap = !!(o->probe.attempt || o->probe.worker.id ||
			  o->probe.async_jobs[0].attempt || o->probe.async_jobs[1].attempt);
	if (!dc9_probe_ready(o, b) || o->probe.retry || o->probe.worker.id)
		return 0;
	for (int i = 0; i < 2; i++)
		if (o->probe.async_jobs[i].attempt)
			return 0;
	job->attempt = ++o->serial;
	return o->probe.attempt = job->attempt;
}

enum dc9_probe_target { DC9_PARENT_PM, DC9_SUPPLIER_PM };

/* Linearization point for each individual activation, including a get
 * with no new ON vote. A get_sync error still owes a usage drop.
 */
static inline unsigned long long
dc9_probe_get(struct dc9_owner *o, unsigned long long b, unsigned long long a,
	      enum dc9_probe_target target)
{
	if (!dc9_attempt(o, b, a) || dc9_gate_conflict(o, a) || o->withdrawing || o->blocked ||
	    (unsigned int)target > DC9_SUPPLIER_PM || o->probe.pm[target] ||
	    o->serial == ~0ULL)
		return 0;
	return o->probe.pm[target] = ++o->serial;
}

/* Confirm balance and transfer any downstream work before this ACK. */
static inline int dc9_probe_put(struct dc9_owner *o, unsigned long long b,
				unsigned long long id, int error)
{
	if (!dc9_bound(o, b) || !id)
		return 0;
	for (int i = 0; i < 2; i++)
		if (o->probe.pm[i] == id && !o->probe.pm_uncertain[i]) {
			if (error) {
				o->probe.pm_uncertain[i] = 1;
				dc9_withdraw(o, b, 1);
				return 0;
			}
			o->probe.pm[i] = 0;
			return 1;
		}
	return 0;
}

/* Only after final device put, retry/child handoff and callback return.
 * Dead, claimed and denied callbacks still need this acknowledgment.
 */
static inline int dc9_callback_done(struct dc9_owner *o, unsigned long long b,
				    unsigned long long c, int error)
{
	struct dc9_async *job = dc9_callback(o, b, c);

	if (!job || !job->entered || job->callback_uncertain ||
	    (o->continuation.id && o->continuation.callback == c && !o->continuation.executing))
		return 0;
	if (error) {
		job->callback_uncertain = 1;
		dc9_withdraw(o, b, 1);
		return 0;
	}
	if (job->rescan && job->rescan == o->probe.retry && !o->probe.published)
		return 0;
	if (job->attempt && job->attempt == o->probe.attempt)
		return 0;
	*job = (struct dc9_async){
		.issuer = job->issuer, .issuer_uncertain = job->issuer_uncertain
	};
	return 1;
}
#endif
