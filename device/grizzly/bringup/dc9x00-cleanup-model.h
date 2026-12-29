/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef GRIZZLY_DC9X00_CLEANUP_MODEL_H
#define GRIZZLY_DC9X00_CLEANUP_MODEL_H
#include "dc9x00-lookup-model.h"

/* Arm under exclusion before the one potentially final put. The caller
 * must already own the ordered pre-put step. No native calls under lock. */
static inline int dc9_cleanup_arm(struct dc9_registry *r,unsigned long long epoch)
{
	struct dc9_cleanup *c=&r->cleanup;
	if(!c->caller || !c->producer || c->armed || c->epoch!=epoch ||
	   c->name!=r->name_id || !dc9_name_drained(r,epoch) ||
	   !dc9_list_quiet(r) || !dc9_registry_drained(r,epoch))return 0;
	c->armed=1;
	return 1;
}

/* Receipts use a saved external cookie, never driver-private storage.
 * Lookup and list admission have closed. The final reference can be
 * released on another task after the original caller returns. */
static inline struct dc9_name *dc9_cleanup_owner(struct dc9_registry *r,
	unsigned long long epoch,unsigned long long name)
{
	if(!r || !r->cleanup.armed || !r->cleanup.producer ||
	   r->cleanup.epoch!=epoch || r->cleanup.name!=name)return 0;
	return dc9_name_find(r,epoch,name);
}
static inline int dc9_cleanup_leave(struct dc9_registry *r,
	unsigned long long epoch,unsigned long long name)
{
	struct dc9_name *s=dc9_cleanup_owner(r,epoch,name);
	if(!s || s->phase!=DC9_EXPOSED)return 0;
	s->phase=DC9_WITHDRAWN;
	return 1;
}
static inline int dc9_cleanup_free(struct dc9_registry *r,
	unsigned long long epoch,unsigned long long name)
{
	struct dc9_name *s=dc9_cleanup_owner(r,epoch,name);
	if(!s || s->phase==DC9_EXPOSED || r->cleanup.freed)return 0;
	r->cleanup.freed=1;
	return 1;
}
/* After saved-name disposal and parent put, including the no-parent case.
 * The producer has no further access after this acknowledgement. */
static inline int dc9_cleanup_tail(struct dc9_registry *r,
	unsigned long long epoch,unsigned long long name)
{
	if(!dc9_cleanup_owner(r,epoch,name) || !r->cleanup.freed)return 0;
	r->cleanup.producer=0;
	return 1;
}
#endif
