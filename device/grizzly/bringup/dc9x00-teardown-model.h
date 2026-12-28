/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef GRIZZLY_DC9X00_TEARDOWN_MODEL_H
#define GRIZZLY_DC9X00_TEARDOWN_MODEL_H

#include "dc9x00-admission-model.h"

/* Enter under device serialization for a pinned, bound incarnation.
 * key is externally verified and never reused. Withdrawal precedes entry.
 * The owner lock is nested only for model transitions, never across PM.
 */
static inline unsigned long long
dc9_teardown_begin(struct dc9_owner *o, unsigned long long b, unsigned long long key)
{
	if (!dc9_bound(o, b) || !key || !o->withdrawing || o->blocked ||
	    o->sealed || o->stage != DC9_LINK || o->serial == ~0ULL)
		return 0;
	for (int i = 0; i < 2; i++) {
		struct dc9_teardown *t = &o->teardown[i];

		if (!t->id) {
			o->scan.draining = 0;
			if (o->fence)
				o->dirty = 1;
			t->driver = key;
			return t->id = ++o->serial;
		}
	}
	return 0;
}

static inline struct dc9_teardown *
dc9_teardown_find(struct dc9_owner *o, unsigned long long b, unsigned long long id)
{
	if (dc9_bound(o, b) && id)
		for (int i = 0; i < 2; i++)
			if (o->teardown[i].id == id)
				return &o->teardown[i];
	return 0;
}

static inline unsigned long long
dc9_teardown_get(struct dc9_owner *o, unsigned long long b, unsigned long long id)
{
	struct dc9_teardown *t = dc9_teardown_find(o, b, id);

	if (!t || t->phase || t->uncertain || o->blocked || o->serial == ~0ULL)
		return 0;
	t->phase = 1;
	return t->get = ++o->serial;
}

/* Return from get_sync, including an error, still creates a put debt. */
static inline int dc9_teardown_got(struct dc9_owner *o, unsigned long long b,
				   unsigned long long id, unsigned long long get)
{
	struct dc9_teardown *t = dc9_teardown_find(o, b, id);

	if (!t || t->uncertain || t->phase != 1 || !get || t->get != get)
		return 0;
	t->phase = 2;
	return 1;
}

/* Recheck under the device lock after consumer unbind may have dropped
 * it. Changed identity authorizes only the old caller's balancing put.
 */
static inline int dc9_teardown_check(struct dc9_owner *o, unsigned long long b,
				     unsigned long long id, unsigned long long current)
{
	struct dc9_teardown *t = dc9_teardown_find(o, b, id);

	if (!t || t->uncertain || t->phase != 2 || t->checked)
		return 0;
	t->checked = 1;
	t->same = current == t->driver;
	return 1;
}

static inline int dc9_teardown_put(struct dc9_owner *o, unsigned long long b,
				   unsigned long long id, unsigned long long get)
{
	struct dc9_teardown *t = dc9_teardown_find(o, b, id);

	if (!t || t->uncertain || t->phase != 2 || !t->checked || !get || t->get != get)
		return 0;
	t->phase = 3;
	return 1;
}

/* error is unresolved usage disposition, never the put_sync idle errno.
 * Reserve downstream ownership before retiring the usage debt.
 */
static inline unsigned long long
dc9_teardown_balanced(struct dc9_owner *o, unsigned long long b,
		      unsigned long long id, unsigned long long get, int error)
{
	struct dc9_teardown *t = dc9_teardown_find(o, b, id);
	unsigned long long child;

	if (!t || t->uncertain || t->phase != 3 || !get || t->get != get)
		return 0;
	if (error || !(child = dc9_handoff_pm(o, b, DC9_SUPPLIER))) {
		t->uncertain = 1;
		dc9_withdraw(o, b, 1);
		return 0;
	}
	t->phase = 4;
	return child;
}

/* Keep device serialization from recheck through this call and removal.
 * The supplied identity is a proof obligation of the adapter.
 */
static inline int dc9_teardown_remove(struct dc9_owner *o, unsigned long long b,
				      unsigned long long id, unsigned long long current)
{
	struct dc9_teardown *t = dc9_teardown_find(o, b, id);

	if (!t || t->uncertain || t->phase != 4 || !t->same ||
	    t->removed || current != t->driver || o->blocked)
		return 0;
	t->removed = 1;
	return 1;
}

/* After helper return and transfer of all cleanup children. A skipped
 * changed-driver caller cannot certify removal of the replacement.
 */
static inline int dc9_teardown_done(struct dc9_owner *o, unsigned long long b,
				    unsigned long long id, int error)
{
	struct dc9_teardown *t = dc9_teardown_find(o, b, id);

	if (!t || t->uncertain)
		return 0;
	if (error) {
		t->uncertain = 1;
		dc9_withdraw(o, b, 1);
		return 0;
	}
	if (t->phase != 4 || (t->same && !t->removed))
		return 0;
	*t = (struct dc9_teardown){0};
	return 1;
}
#endif
