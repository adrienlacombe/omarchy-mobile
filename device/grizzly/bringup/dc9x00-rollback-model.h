/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef GRIZZLY_DC9X00_ROLLBACK_MODEL_H
#define GRIZZLY_DC9X00_ROLLBACK_MODEL_H
#include "dc9x00-cleanup-model.h"

enum dc9_rollback_site {
	DC9_RB_EARLY_NONE, DC9_RB_EARLY_BUS, DC9_RB_EARLY_KOBJ,
	DC9_RB_ATTACH, DC9_RB_MODULE, DC9_RB_GROUP
};
enum dc9_rollback_event {
	DC9_RB_END, DC9_RB_DETACH, DC9_RB_DELIST, DC9_RB_KOBJ,
	DC9_RB_BUSPUT, DC9_RB_MODULEPUT
};
enum dc9_rollback_phase {
	DC9_RB_INLINE, DC9_RB_PENDING, DC9_RB_SIGNALED, DC9_RB_DONE, DC9_RB_JOINED
};
struct dc9_rollback {
	struct dc9_rollback *self;
	struct dc9_registry *registry;
	unsigned long long id, epoch, caller_issuer, worker;
	enum dc9_rollback_phase phase;
	int saved_error;
	int delist_started, terminal, lookup_closed, put_started;
	enum dc9_rollback_site site;
	int index, entered, returned, uncertain;
};

/* The registration caller and rollback actor are one pinned lifetime.
 * A nonzero caller_issuer explicitly transfers that issuer before drain;
 * spawned publishers retain distinct tickets. Never wait for self-return.
 * Select inline only when there will be no worker. Reserve both identities
 * under the admission lock before publishing any delayed work.
 * Caller verifies the fatal site and acquired resources against source.
 */
static inline unsigned long long dc9_rollback_begin(struct dc9_rollback *rb,
	struct dc9_registry *r, unsigned long long epoch, enum dc9_rollback_site site,
	unsigned long long caller_issuer, int error, int delayed)
{
	if(!rb || (rb->self && (rb->self!=rb || rb->registry!=r)) || rb->id ||
	   !dc9_registry_valid(r,epoch) || r->uncertain || r->phase!=DC9_REG_OPEN ||
	   r->registration || r->registered || r->rollback_hold || (unsigned int)site>DC9_RB_GROUP || error>=0 ||
	   (site>=DC9_RB_ATTACH ? r->list!=DC9_LIST_VISIBLE : r->list!=DC9_LIST_NONE) ||
	   error < -4095 || (delayed!=0 && delayed!=1) ||
	   r->serial > ~0ULL - (delayed ? 2ULL : 1ULL)) return 0;
	struct dc9_name *name=dc9_name_find(r,epoch,r->name_id);
	if(site>=DC9_RB_EARLY_KOBJ && !name)return 0;
	if(site<DC9_RB_EARLY_KOBJ && r->name_id &&
	   (!name || name->phase!=DC9_RESERVED))return 0;
	if(caller_issuer) {
		int found=0;
		for(int i=0;i<8;i++)if(r->issuers[i].id==caller_issuer)found=1;
		if(!found)return 0;
	}
	*rb=(struct dc9_rollback){.self=rb,.registry=r,.epoch=epoch,
		.id=++r->serial,.site=site,.caller_issuer=caller_issuer,.saved_error=error};
	if(delayed) {
		rb->worker=++r->serial;
		rb->phase=DC9_RB_PENDING;
	}
	/* Standalone rollback replays enter here with an acquired-resource
	 * inventory. Typed attempts reserved both pins before dispatch. */
	if(!r->cleanup.caller)
		r->cleanup=(struct dc9_cleanup){.epoch=epoch,.name=r->name_id,
			.caller=1,.producer=site>=DC9_RB_EARLY_KOBJ};
	if(site<DC9_RB_EARLY_KOBJ)r->cleanup.producer=0;
	r->rollback_hold=rb->id;
	if(caller_issuer) {
		/* Admission lock covers handoff, issuer retirement and close. */
		for(int i=0;i<8;i++)if(r->issuers[i].id==caller_issuer)
			r->issuers[i]=(struct dc9_registry_issuer){0};
	}
	dc9_registry_close(r,epoch);
	return rb->id;
}
static inline int dc9_rollback_valid(const struct dc9_rollback *rb,unsigned long long id)
{
	return rb && rb->self==rb && id && rb->id==id && !rb->uncertain &&
	       dc9_registry_valid(rb->registry,rb->epoch) &&
	       rb->registry->rollback_hold==id && !rb->registry->uncertain;
}
static inline int dc9_rollback_unknown(struct dc9_rollback *rb,unsigned long long id)
{
	if(!dc9_rollback_valid(rb,id))return 0;
	rb->uncertain=1;rb->registry->uncertain=1;return 1;
}
/* Serialized receipts, scoped to this persistent controller and attempt.
 * Unknown dispatch or join disposition must go to rollback_unknown.
 * A signal can precede the wait and is never proof of worker exit.
 */
static inline int dc9_rollback_signal(struct dc9_rollback *rb,
	unsigned long long id, unsigned long long worker)
{
	if(!dc9_rollback_valid(rb,id) || rb->phase!=DC9_RB_PENDING ||
	   rb->worker!=worker || !dc9_registry_drained(rb->registry,rb->epoch))return 0;
	rb->phase=DC9_RB_SIGNALED;
	return 1;
}
/* Final worker access to caller-owned state. */
static inline int dc9_rollback_worker_done(struct dc9_rollback *rb,
	unsigned long long id, unsigned long long worker)
{
	if(!dc9_rollback_valid(rb,id) || rb->phase!=DC9_RB_SIGNALED ||
	   rb->worker!=worker)return 0;
	rb->phase=DC9_RB_DONE;
	return 1;
}
/* Caller ACK after independent confirmation of worker quiescence. */
static inline int dc9_rollback_join(struct dc9_rollback *rb,
	unsigned long long id, unsigned long long worker)
{
	if(!dc9_rollback_valid(rb,id) || rb->phase!=DC9_RB_DONE ||
	   rb->worker!=worker || !dc9_registry_drained(rb->registry,rb->epoch))return 0;
	rb->phase=DC9_RB_JOINED;
	return 1;
}
/* Call only outside device/parent/registry locks once owner unwind and all
 * asynchronous publication/return ACKs have completed. No native wait here.
 */
static inline int dc9_rollback_enter(struct dc9_rollback *rb,unsigned long long id)
{
	if(!dc9_rollback_valid(rb,id) || rb->entered ||
	   (rb->phase!=DC9_RB_INLINE && rb->phase!=DC9_RB_JOINED) ||
	   !dc9_registry_drained(rb->registry,rb->epoch))return 0;
	rb->entered=1;return 1;
}
static inline enum dc9_rollback_event dc9_rollback_expected(const struct dc9_rollback *rb)
{
	static const enum dc9_rollback_event plans[6][7]={
		{DC9_RB_END},
		{DC9_RB_BUSPUT,DC9_RB_END},
		{DC9_RB_KOBJ,DC9_RB_BUSPUT,DC9_RB_END},
		{DC9_RB_DELIST,DC9_RB_KOBJ,DC9_RB_BUSPUT,DC9_RB_END},
		{DC9_RB_DETACH,DC9_RB_DELIST,DC9_RB_KOBJ,DC9_RB_BUSPUT,DC9_RB_END},
		{DC9_RB_DELIST,DC9_RB_DETACH,DC9_RB_MODULEPUT,DC9_RB_KOBJ,
		 DC9_RB_BUSPUT,DC9_RB_BUSPUT,DC9_RB_END}
	};
	if((unsigned int)rb->site>DC9_RB_GROUP || rb->index<0 || rb->index>=7)return DC9_RB_END;
	return plans[rb->site][rb->index];
}
/* Arm before the native call. The terminal hook may run synchronously
 * inside delist or later on the last iterator's task. */
static inline int dc9_rollback_delist(struct dc9_rollback *rb,unsigned long long id)
{
	if(!dc9_rollback_valid(rb,id) || !rb->entered || rb->delist_started ||
	   dc9_rollback_expected(rb)!=DC9_RB_DELIST ||
	   rb->registry->list!=DC9_LIST_VISIBLE)return 0;
	rb->delist_started=1;
	return 1;
}
/* Independent evidence of final node use, including any terminal hook.
 * A pending start can still owe an external storage pin at this point. */
static inline int dc9_rollback_terminal(struct dc9_rollback *rb,unsigned long long id)
{
	if(!dc9_rollback_valid(rb,id) || !rb->delist_started || rb->terminal)return 0;
	rb->registry->list=DC9_LIST_WITHDRAWN;
	rb->terminal=1;
	return 1;
}
/* Validate the recorded publication disposition and every last use. */
static inline int dc9_rollback_lookup_closed(struct dc9_rollback *rb,unsigned long long id)
{
	if(!dc9_rollback_valid(rb,id) || !rb->entered || rb->lookup_closed ||
	   rb->site<DC9_RB_EARLY_KOBJ || !dc9_name_drained(rb->registry,rb->epoch))return 0;
	rb->lookup_closed=1;
	return 1;
}
/* One-shot permission BEFORE the potentially final private reference drop.
 * Reaching KOBJ in the plan proves that any required delist has returned.
 */
static inline int dc9_rollback_preput(struct dc9_rollback *rb,unsigned long long id)
{
	if(!dc9_rollback_valid(rb,id) || !rb->entered || rb->put_started ||
	   dc9_rollback_expected(rb)!=DC9_RB_KOBJ || !rb->lookup_closed ||
	   !dc9_registry_drained(rb->registry,rb->epoch) ||
	   !dc9_list_quiet(rb->registry) || !dc9_name_drained(rb->registry,rb->epoch))return 0;
	if(rb->site>=DC9_RB_ATTACH &&
	   (!rb->terminal || rb->registry->list!=DC9_LIST_WITHDRAWN))return 0;
	if(!dc9_cleanup_arm(rb->registry,rb->epoch))return 0;
	rb->put_started=1;
	return 1;
}
/* Receipt AFTER each significant native operation's confirmed return.
 * enter authorizes one sequential native cleanup invocation. These receipts
 * do not authorize a retry of an already-dispatched reference decrement.
 */
static inline int dc9_rollback_step(struct dc9_rollback *rb,unsigned long long id,
	enum dc9_rollback_event event)
{
	if(!dc9_rollback_valid(rb,id) || !rb->entered || rb->returned ||
	   event==DC9_RB_END || dc9_rollback_expected(rb)!=event ||
	   !dc9_registry_drained(rb->registry,rb->epoch))return 0;
	if(event==DC9_RB_DELIST) {
		if(!rb->delist_started)return 0;
		rb->registry->list=DC9_LIST_WITHDRAWN;
	}
	if(event==DC9_RB_KOBJ) {
		if(!rb->put_started)return 0;
		rb->registry->list=DC9_LIST_NONE;
	}
	rb->index++;return 1;
}
/* Native cleanup and the registration function have returned. Object and
 * module reference lifetime evidence is supplied by the adapter.
 */
static inline int dc9_rollback_return(struct dc9_rollback *rb,unsigned long long id,int observed)
{
	if(!dc9_rollback_valid(rb,id) || !rb->entered || rb->returned ||
	   dc9_rollback_expected(rb)!=DC9_RB_END)return 0;
	if(observed!=rb->saved_error) {
		dc9_rollback_unknown(rb,id);
		return 0;
	}
	rb->registry->cleanup.caller=0;
	rb->returned=1;return 1;
}
/* Only the original outer caller consumes the result. out is separate
 * caller storage and remains unchanged on refusal. */
static inline int dc9_rollback_finish(struct dc9_rollback *rb,unsigned long long id,int *out)
{
	if(!out || !dc9_rollback_valid(rb,id) || !rb->returned ||
	   !dc9_registry_drained(rb->registry,rb->epoch))return 0;
	int error=rb->saved_error;
	/* Hold namespace exclusion across retirement and slot release. */
	struct dc9_registry *r=rb->registry;
	struct dc9_name *name=dc9_name_find(r,rb->epoch,r->name_id);
	if(r->cleanup.caller || r->cleanup.producer)return 0;
	if(r->name_id && !dc9_name_quiet(r,rb->epoch))return 0;
	r->name_id=0;
	r->rollback_hold=0;
	if(!dc9_registry_retire(r,rb->epoch)) {
		if(name)r->name_id=name->id;
		r->rollback_hold=id;
		dc9_rollback_unknown(rb,id);return 0;
	}
	if(name)*name=(struct dc9_name){0};
	rb->id=0;
	*out=error;
	return 1;
}
#endif
