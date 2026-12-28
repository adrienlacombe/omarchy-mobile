/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef GRIZZLY_DC9X00_CONTINUATION_MODEL_H
#define GRIZZLY_DC9X00_CONTINUATION_MODEL_H
#include "dc9x00-supplier-model.h"

static inline int dc9_cont_valid(const struct dc9_owner *o, unsigned long long b,
				 unsigned long long id)
{
	return dc9_bound(o,b) && id && o->continuation.id==id && !o->continuation.uncertain;
}
/* Reserve before enqueue. Object pins and registry enrollment are external
 * evidence. publication=-1 represents an unacknowledged scheduler result.
 */
static inline unsigned long long dc9_cont_reserve(struct dc9_owner *o, unsigned long long b,
	unsigned long long outer, unsigned long long cb, int counted)
{
	struct dc9_async *j=dc9_callback(o,b,cb);
	struct dc9_generation *g=dc9_generation_find(o,b,o->debug.inner);
	struct dc9_continuation *c=&o->continuation;
	if (!dc9_debug_valid(o,b,outer) || !j || !j->entered || j->callback_uncertain ||
	    j->attempt!=o->debug.attempt || !dc9_attempt(o,b,j->attempt) || !g ||
	    g->committed || g->phase!=DC9_GEN_INVALID || o->debug.rounds!=1 ||
	    c->id || o->continuation_closed || o->withdrawing || o->blocked ||
	    (counted!=0 && counted!=1) || o->probe.pm[1] || o->serial==~0ULL) return 0;
	for(int i=0;i<2;i++)
		if(o->suppliers[i].id && o->suppliers[i].attempt!=j->attempt) return 0;
	c->outer=outer; c->attempt=j->attempt; c->inner=g->id; c->callback=cb;
	c->parent=o->probe.pm[0]; c->counted=counted; c->publication=-1;
	for(int i=0;i<2;i++) c->suppliers[i]=o->suppliers[i].id;
	return c->id=++o->serial;
}
static inline int dc9_cont_unknown(struct dc9_owner *o,unsigned long long b,unsigned long long id)
{
	if(!dc9_cont_valid(o,b,id)) return 0;
	o->continuation.uncertain=1; dc9_withdraw(o,b,1); return 1;
}
static inline int dc9_cont_publish(struct dc9_owner *o,unsigned long long b,unsigned long long id,int queued)
{
	struct dc9_continuation *c=&o->continuation;
	if(!dc9_cont_valid(o,b,id) || c->publication!=-1) return 0;
	if(queued==1) c->publication=1;
	else if(!queued && !c->worker && !c->transferred) c->publication=0;
	else {dc9_cont_unknown(o,b,id);return 0;}
	return 1;
}
/* Inline claim pins only. An explicit later wake must follow early arrival. */
static inline unsigned long long dc9_cont_claim(struct dc9_owner *o,unsigned long long b,unsigned long long id)
{
	struct dc9_continuation *c=&o->continuation;
	if(!dc9_cont_valid(o,b,id) || c->worker || c->removed || c->publication==0 ||
	    o->serial==~0ULL) return 0;
	return c->worker=++o->serial;
}
static inline int dc9_cont_transfer(struct dc9_owner *o,unsigned long long b,unsigned long long id)
{
	struct dc9_continuation *c=&o->continuation;
	if(!dc9_cont_valid(o,b,id) || c->transferred || c->cancel || c->publication==0 ||
	    o->withdrawing || o->continuation_closed) return 0;
	c->transferred=1;return 1;
}
/* ACK suppression of old epilogues and old-helper return. */
static inline int dc9_cont_return(struct dc9_owner *o,unsigned long long b,unsigned long long id)
{
	if(!dc9_cont_valid(o,b,id) || !o->continuation.transferred || o->continuation.returned) return 0;
	o->continuation.returned=1;return 1;
}
static inline int dc9_cont_cancel(struct dc9_owner *o,unsigned long long b,unsigned long long id,int removed)
{
	struct dc9_continuation *c=&o->continuation;
	if(!dc9_cont_valid(o,b,id) || (removed!=0 && removed!=1) || (removed && c->worker)) return 0;
	c->cancel=1;if(removed)c->removed=1;return 1;
}
static inline unsigned long long dc9_cont_cancel_claim(struct dc9_owner *o,unsigned long long b,unsigned long long id)
{
	struct dc9_continuation *c=&o->continuation;
	if(!dc9_cont_valid(o,b,id) || !c->transferred || !c->removed || !c->cancel ||
	    c->worker || o->serial==~0ULL) return 0;
	return c->worker=++o->serial;
}
/* An early worker canceled before transfer returns without effects. */
static inline int dc9_cont_worker_idle(struct dc9_owner *o,unsigned long long b,
	unsigned long long id,unsigned long long w)
{
	struct dc9_continuation *c=&o->continuation;
	if(!dc9_cont_valid(o,b,id) || !w || c->worker!=w || c->transferred ||
	    !c->cancel || c->worker_done) return 0;
	c->worker_done=1;return 1;
}
static inline int dc9_cont_actor(struct dc9_owner *o,unsigned long long b,
	unsigned long long id,unsigned long long actor)
{
	struct dc9_continuation *c=&o->continuation;
	if(!dc9_cont_valid(o,b,id) || c->publication==-1) return 0;
	if(c->transferred) return c->returned && actor && actor==c->worker &&
		(!o->wake_hold || o->wake_run);
	return actor==id && (c->publication==0 || (c->cancel && (c->removed || c->worker_done)));
}
/* Receipt before retirement. Missing records cannot create a receipt. */
static inline int dc9_cont_receipt(struct dc9_owner *o,unsigned long long b,
	unsigned long long id,unsigned long long acquisition)
{
	struct dc9_supplier *s=dc9_supplier_find(o,b,acquisition);
	struct dc9_continuation *c=&o->continuation;
	if(!dc9_cont_valid(o,b,id) || !s || s->uncertain || s->phase!=DC9_SUP_BALANCED ||
	    s->reader || (s->removed && !s->released)) return 0;
	for(int i=0;i<2;i++) if(c->suppliers[i]==acquisition && !c->receipt[i]) {
		c->receipt[i]=1;return 1;
	}
	return 0;
}
/* Surviving-hold resume only. Required supplier topology is adapter evidence. */
static inline unsigned long long dc9_cont_resume(struct dc9_owner *o,unsigned long long b,
	unsigned long long id,unsigned long long w)
{
	struct dc9_continuation *c=&o->continuation;
	struct dc9_generation *g=dc9_generation_find(o,b,c->inner);
	if(!dc9_cont_actor(o,b,id,w) || !c->transferred || c->decision || c->cancel ||
	    o->continuation_closed || o->withdrawing || o->blocked || !g ||
	    g->phase!=DC9_GEN_INVALID || g->committed || o->probe.pm[0]!=c->parent ||
	    !dc9_debug_valid(o,b,c->outer) || o->debug.attempt!=c->attempt ||
	    o->debug.inner!=c->inner || o->debug.rounds!=1 ||
	    !dc9_attempt(o,b,c->attempt) || dc9_tearing_down(o) ||
	    dc9_supplier_cleanup_pending(o,c->attempt) || dc9_resources_pending(&o->probe) ||
	    dc9_producing(o,DC9_SOURCE_COUNT) || o->serial==~0ULL) return 0;
	for(int i=0;i<2;i++) if(c->suppliers[i]) {
		struct dc9_supplier *s=dc9_supplier_find(o,b,c->suppliers[i]);
		if(!s || c->receipt[i] || s->attempt!=c->attempt || s->uncertain || s->removed ||
		    s->reader || s->release || s->phase!=DC9_SUP_OWED) return 0;
	}
	for(int i=0;i<2;i++)
		if(o->generations[i].id && o->generations[i].id!=c->inner) return 0;
	unsigned long long object=g->object;
	c->executing=1;
	int dropped=dc9_debug_drop(o,b,c->outer,c->inner);
	unsigned long long next=dropped?dc9_debug_next(o,b,c->outer,object):0;
	c->executing=0;if(next)c->decision=1;else if(dropped)c->decision=2;return next;
}
static inline int dc9_cont_unwind(struct dc9_owner *o,unsigned long long b,
	unsigned long long id,unsigned long long actor)
{
	if(!dc9_cont_actor(o,b,id,actor) || o->continuation.decision==2) return 0;
	o->continuation.decision=2;return 1;
}
static inline int dc9_cont_drop(struct dc9_owner *o,unsigned long long b,
	unsigned long long id,unsigned long long actor)
{
	struct dc9_continuation *c=&o->continuation;
	if(!dc9_cont_actor(o,b,id,actor) || c->decision!=2) return 0;
	if(!o->debug.inner) return 1;
	c->executing=1;int ret=dc9_debug_drop(o,b,c->outer,o->debug.inner);c->executing=0;return ret;
}
/* Caller PM wrappers authenticate the elected continuation actor. */
static inline int dc9_cont_acquisition(struct dc9_owner *o, unsigned long long b,
	unsigned long long id, unsigned long long actor, unsigned long long acquisition)
{
	if (!dc9_cont_actor(o,b,id,actor) || !o->continuation.decision || !acquisition)
		return 0;
	for (int i=0;i<2;i++)
		if (o->continuation.suppliers[i]==acquisition) return 1;
	return 0;
}
static inline int dc9_cont_parent_put(struct dc9_owner *o,unsigned long long b,
	unsigned long long id,unsigned long long actor,int error)
{
	if (!dc9_cont_actor(o,b,id,actor) || !o->continuation.decision ||
	    !o->continuation.parent || o->probe.pm[0]!=o->continuation.parent) return 0;
	return dc9_probe_put(o,b,o->continuation.parent,error);
}
static inline unsigned long long dc9_cont_supplier_reader(struct dc9_owner *o,unsigned long long b,
	unsigned long long id,unsigned long long actor,unsigned long long acquisition)
{
	if (!dc9_cont_acquisition(o,b,id,actor,acquisition)) return 0;
	return dc9_supplier_reader(o,b,acquisition);
}
static inline int dc9_cont_supplier_caller(struct dc9_owner *o,unsigned long long b,
	unsigned long long id,unsigned long long actor,unsigned long long acquisition,unsigned long long reader)
{
	if (!dc9_cont_acquisition(o,b,id,actor,acquisition)) return 0;
	return dc9_supplier_caller(o,b,acquisition,reader);
}
static inline unsigned long long dc9_cont_supplier_balanced(struct dc9_owner *o,unsigned long long b,
	unsigned long long id,unsigned long long actor,unsigned long long acquisition,int error)
{
	struct dc9_supplier *s=dc9_supplier_find(o,b,acquisition);
	if (!dc9_cont_acquisition(o,b,id,actor,acquisition) || !s || s->worker) return 0;
	return dc9_supplier_balanced(o,b,acquisition,error);
}
static inline int dc9_cont_supplier_reader_done(struct dc9_owner *o,unsigned long long b,
	unsigned long long id,unsigned long long actor,unsigned long long acquisition,unsigned long long reader)
{
	if (!dc9_cont_acquisition(o,b,id,actor,acquisition)) return 0;
	return dc9_supplier_reader_done(o,b,acquisition,reader);
}
/* Final actor ACK includes references and caller-specific count disposition.
 * Raw debt helpers remain trusted accounting primitives outside this layer.
 */
static inline int dc9_cont_complete(struct dc9_owner *o,unsigned long long b,
	unsigned long long id,unsigned long long actor,int count_ack)
{
	struct dc9_continuation *c=&o->continuation;
	if(o->wake_hold || !dc9_cont_actor(o,b,id,actor) || !c->decision || count_ack!=c->counted ||
	    o->probe.attempt || o->probe.pm[0] || o->probe.pm[1] ||
	    dc9_suppliers_pending(o) || dc9_producing(o,DC9_SOURCE_COUNT)) return 0;
	for(int i=0;i<2;i++) if(c->suppliers[i] && !c->receipt[i]) return 0;
	c->executing=1;
	int ret=dc9_debug_done(o,b,c->outer,0) && dc9_callback_done(o,b,c->callback,0);
	c->executing=0;
	if(!ret){dc9_cont_unknown(o,b,id);return 0;}
	*c=(struct dc9_continuation){0};return 1;
}
static inline int dc9_cont_close(struct dc9_owner *o,unsigned long long b)
{
	if(!dc9_bound(o,b))return 0;
	o->continuation_closed=1;dc9_withdraw(o,b,0);
	if(o->continuation.id)o->continuation.cancel=1;
	return 1;
}
/* Per physical owner. Real unregister must close/drain every affected owner. */
static inline int dc9_cont_drained(const struct dc9_owner *o,unsigned long long b)
{
	return dc9_bound(o,b) && o->continuation_closed && !o->continuation.id &&
	       !o->debug.id && !dc9_probing(o) && !dc9_suppliers_pending(o) &&
	       !dc9_producing(o,DC9_SOURCE_COUNT) && !o->probe.pm[0] && !o->probe.pm[1];
}
#endif
