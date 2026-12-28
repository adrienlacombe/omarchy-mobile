/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef GRIZZLY_DC9X00_SUPPLIER_MODEL_H
#define GRIZZLY_DC9X00_SUPPLIER_MODEL_H

#include "dc9x00-debug-model.h"

static inline struct dc9_supplier *
dc9_supplier_find(struct dc9_owner *o, unsigned long long b, unsigned long long id)
{
	if (dc9_bound(o, b) && id)
		for (int i = 0; i < 2; i++)
			if (o->suppliers[i].id == id)
				return &o->suppliers[i];
	return 0;
}

/* Unknown dispatch or reference disposition cannot be retried as success. */
static inline int dc9_supplier_unknown(struct dc9_owner *o, unsigned long long b,
				       unsigned long long id)
{
	struct dc9_supplier *s = dc9_supplier_find(o, b, id);

	if (!s || s->uncertain)
		return 0;
	s->uncertain = 1;
	dc9_withdraw(o, b, 1);
	return 1;
}

/* Before flag publication/get_sync, with object pins and SRCU enrollment.
 * key identifies a non-reused link incarnation, never only its endpoints.
 */
static inline unsigned long long
dc9_supplier_begin(struct dc9_owner *o, unsigned long long b,
		    unsigned long long a, unsigned long long key)
{
	if (!dc9_attempt(o, b, a) || !key || o->withdrawing || o->blocked ||
	    o->serial == ~0ULL)
		return 0;
	for (int i = 0; i < 2; i++)
		if (o->suppliers[i].id && o->suppliers[i].key == key)
			return 0;
	for (int i = 0; i < 2; i++) {
		struct dc9_supplier *s = &o->suppliers[i];

		if (!s->id) {
			s->key = key;
			s->attempt = a;
			return s->id = ++o->serial;
		}
	}
	return 0;
}

/* Negative get_sync still owes a usage decrement. */
static inline int dc9_supplier_got(struct dc9_owner *o, unsigned long long b,
				    unsigned long long id)
{
	struct dc9_supplier *s = dc9_supplier_find(o, b, id);

	if (!s || s->uncertain || s->phase != DC9_SUP_GETTING)
		return 0;
	s->phase = DC9_SUP_OWED;
	return 1;
}

static inline int dc9_supplier_unlink(struct dc9_owner *o, unsigned long long b,
				       unsigned long long id)
{
	struct dc9_supplier *s = dc9_supplier_find(o, b, id);

	if (!s || s->uncertain || s->removed)
		return 0;
	s->removed = 1;
	return 1;
}

/* Reader reservation precedes unlink. A captured reader may still put
 * after unlink, while release must wait for read-side quiescence.
 */
static inline unsigned long long
dc9_supplier_reader(struct dc9_owner *o, unsigned long long b, unsigned long long id)
{
	struct dc9_supplier *s = dc9_supplier_find(o, b, id);

	if (!s || s->uncertain || s->removed || s->reader ||
	    s->phase != DC9_SUP_OWED || o->serial == ~0ULL)
		return 0;
	return s->reader = ++o->serial;
}

static inline int dc9_supplier_reader_done(struct dc9_owner *o, unsigned long long b,
					    unsigned long long id, unsigned long long r)
{
	struct dc9_supplier *s = dc9_supplier_find(o, b, id);

	if (!s || !r || s->reader != r || s->uncertain || s->phase == DC9_SUP_PUTTING)
		return 0;
	s->reader = 0;
	return 1;
}

static inline int dc9_supplier_caller(struct dc9_owner *o, unsigned long long b,
				       unsigned long long id, unsigned long long r)
{
	struct dc9_supplier *s = dc9_supplier_find(o, b, id);

	if (!s || s->uncertain || s->release || !r || s->reader != r ||
	    s->phase != DC9_SUP_OWED)
		return 0;
	s->phase = DC9_SUP_PUTTING;
	return 1;
}

/* Requires external proof of removal synchronization, beyond this local
 * reader count. It excludes later callers but never duplicates a put.
 */
static inline int dc9_supplier_release(struct dc9_owner *o, unsigned long long b,
					unsigned long long id)
{
	struct dc9_supplier *s = dc9_supplier_find(o, b, id);

	if (!s || s->uncertain || !s->removed || s->release || s->reader ||
	    s->phase == DC9_SUP_GETTING || s->phase == DC9_SUP_PUTTING)
		return 0;
	s->release = 1;
	return 1;
}

static inline int dc9_supplier_worker(struct dc9_owner *o, unsigned long long b,
				       unsigned long long id)
{
	struct dc9_supplier *s = dc9_supplier_find(o, b, id);

	if (!s || s->uncertain || !s->release || s->worker || s->phase != DC9_SUP_OWED)
		return 0;
	s->worker = 1;
	s->phase = DC9_SUP_PUTTING;
	return 1;
}

/* Known usage balance is separate from idle return status. Retain the
 * record and its independent downstream child after clearing the debt.
 */
static inline unsigned long long
dc9_supplier_balanced(struct dc9_owner *o, unsigned long long b,
		       unsigned long long id, int error)
{
	struct dc9_supplier *s = dc9_supplier_find(o, b, id);
	unsigned long long child;

	if (!s || s->uncertain || s->phase != DC9_SUP_PUTTING)
		return 0;
	if (error || !(child = dc9_handoff_pm(o, b, DC9_SUPPLIER))) {
		s->uncertain = 1;
		dc9_withdraw(o, b, 1);
		return 0;
	}
	s->phase = DC9_SUP_BALANCED;
	return child;
}

/* Final worker return follows its explicit idle request and object puts,
 * even when a prior caller already balanced preactivation.
 */
static inline unsigned long long
dc9_supplier_released(struct dc9_owner *o, unsigned long long b,
		       unsigned long long id, int error)
{
	struct dc9_supplier *s = dc9_supplier_find(o, b, id);
	unsigned long long child;

	if (!s || s->uncertain || !s->release || s->released || s->phase != DC9_SUP_BALANCED)
		return 0;
	if (error || !(child = dc9_handoff_pm(o, b, DC9_SUPPLIER))) {
		s->uncertain = 1;
		dc9_withdraw(o, b, 1);
		return 0;
	}
	s->released = 1;
	return child;
}

static inline int dc9_supplier_retire(struct dc9_owner *o, unsigned long long b,
				       unsigned long long id)
{
	struct dc9_supplier *s = dc9_supplier_find(o, b, id);

	if (!s || s->uncertain || s->reader || s->phase != DC9_SUP_BALANCED ||
	    (s->removed && !s->released))
		return 0;
	*s = (struct dc9_supplier){0};
	return 1;
}
#endif
