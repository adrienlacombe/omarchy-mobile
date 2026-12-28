/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef GRIZZLY_DC9X00_ROLLBACK_MODEL_H
#define GRIZZLY_DC9X00_ROLLBACK_MODEL_H
#include "dc9x00-registry-model.h"

enum dc9_rollback_site {
	DC9_RB_EARLY_NONE, DC9_RB_EARLY_BUS, DC9_RB_EARLY_KOBJ,
	DC9_RB_ATTACH, DC9_RB_MODULE, DC9_RB_GROUP
};
enum dc9_rollback_event {
	DC9_RB_END, DC9_RB_DETACH, DC9_RB_DELIST, DC9_RB_KOBJ,
	DC9_RB_BUSPUT, DC9_RB_MODULEPUT
};
struct dc9_rollback {
	struct dc9_rollback *self;
	struct dc9_registry *registry;
	unsigned long long id, epoch, caller_issuer;
	enum dc9_rollback_site site;
	int index, entered, returned, uncertain;
};

/* The registration caller and rollback actor are one pinned lifetime.
 * A nonzero caller_issuer explicitly transfers that issuer before drain;
 * spawned publishers retain distinct tickets. Never wait for self-return.
 * Caller verifies the fatal site and acquired resources against source.
 */
static inline unsigned long long dc9_rollback_begin(struct dc9_rollback *rb,
	struct dc9_registry *r, unsigned long long epoch, enum dc9_rollback_site site,
	unsigned long long caller_issuer)
{
	if(!rb || (rb->self && (rb->self!=rb || rb->registry!=r)) || rb->id ||
	   !dc9_registry_valid(r,epoch) || r->uncertain || r->phase!=DC9_REG_OPEN ||
	   r->rollback_hold || (unsigned int)site>DC9_RB_GROUP || r->serial==~0ULL) return 0;
	if(caller_issuer) {
		int found=0;
		for(int i=0;i<8;i++)if(r->issuers[i].id==caller_issuer)found=1;
		if(!found)return 0;
	}
	*rb=(struct dc9_rollback){.self=rb,.registry=r,.epoch=epoch,
		.id=++r->serial,.site=site,.caller_issuer=caller_issuer};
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
/* Call only outside device/parent/registry locks once owner unwind and all
 * asynchronous publication/return ACKs have completed. No native wait here.
 */
static inline int dc9_rollback_enter(struct dc9_rollback *rb,unsigned long long id)
{
	if(!dc9_rollback_valid(rb,id) || rb->entered ||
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
	rb->index++;return 1;
}
/* Native cleanup and the registration function have returned. Object and
 * module reference lifetime evidence is supplied by the adapter.
 */
static inline int dc9_rollback_return(struct dc9_rollback *rb,unsigned long long id)
{
	if(!dc9_rollback_valid(rb,id) || !rb->entered || rb->returned ||
	   dc9_rollback_expected(rb)!=DC9_RB_END)return 0;
	rb->returned=1;return 1;
}
static inline int dc9_rollback_finish(struct dc9_rollback *rb,unsigned long long id)
{
	if(!dc9_rollback_valid(rb,id) || !rb->returned ||
	   !dc9_registry_drained(rb->registry,rb->epoch))return 0;
	rb->registry->rollback_hold=0;
	if(!dc9_registry_retire(rb->registry,rb->epoch)) {
		rb->registry->rollback_hold=id;
		dc9_rollback_unknown(rb,id);return 0;
	}
	rb->id=0;return 1;
}
#endif
