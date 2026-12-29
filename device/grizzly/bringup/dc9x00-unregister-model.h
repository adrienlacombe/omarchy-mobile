/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef GRIZZLY_DC9X00_UNREGISTER_MODEL_H
#define GRIZZLY_DC9X00_UNREGISTER_MODEL_H
#include "dc9x00-registration-model.h"

/* Enter before bus lookup or matching. Hold external lifetime pins.
 * Manual unbind is distinct from internal detach. */
static inline unsigned long long dc9_manual_begin(struct dc9_registry *r,
	unsigned long long epoch, int unbind)
{
	if(!r || !r->registered || !dc9_registry_accepts(r) ||
	   r->list!=DC9_LIST_VISIBLE || (unbind!=0 && unbind!=1))return 0;
	struct dc9_name *s=dc9_name_find(r,epoch,r->name_id);
	if(!s || s->phase!=DC9_EXPOSED || r->names->serial==~0ULL)return 0;
	for(int i=0;i<8;i++)if(!r->manual[i].id) {
		r->manual[i].unbind=unbind;
		return r->manual[i].id=++r->names->serial;
	}
	return 0;
}

static inline int dc9_manual_end(struct dc9_registry *r,unsigned long long epoch,
	unsigned long long ticket,int unbind)
{
	if(!r || !ticket || !dc9_registry_valid(r,epoch) || r->uncertain)return 0;
	for(int i=0;i<8;i++)if(r->manual[i].id==ticket && r->manual[i].unbind==unbind) {
		r->manual[i].id=0;
		return 1;
	}
	return 0;
}

enum dc9_un_event {
	DC9_UN_GROUPS, DC9_UN_BUS, DC9_UN_ATTRS, DC9_UN_DELIST,
	DC9_UN_DETACH, DC9_UN_MODULE, DC9_UN_PREPUT, DC9_UN_PUT,
	DC9_UN_BUS1, DC9_UN_BUS2, DC9_UN_RETURN, DC9_UN_DONE,
	DC9_UN_LEAVE, DC9_UN_RELEASE, DC9_UN_TAIL
};
struct dc9_unregister {
	struct dc9_unregister *self;
	struct dc9_registry *r;
	unsigned long long id, name;
	enum dc9_un_event next;
};

/* One normal removal per successful epoch. Reuse its nonwrapping
 * identity so even an exhausted issuer pool can still close. */
static inline unsigned long long dc9_unregister_begin(struct dc9_unregister *u,
	struct dc9_registry *r,unsigned long long epoch)
{
	if(!u || !r || u->id || (u->self && (u->self!=u || u->r!=r)) ||
	   !r->registered || r->removal || r->list!=DC9_LIST_VISIBLE ||
	   !dc9_registry_drained(r,epoch))return 0;
	struct dc9_name *s=dc9_name_find(r,epoch,r->name_id);
	if(!s || s->phase!=DC9_EXPOSED)return 0;
	for(int i=0;i<8;i++)if(s->searches[i].id || s->users[i])return 0;
	*u=(struct dc9_unregister){.self=u,.r=r,.id=epoch,.name=s->id};
	r->removal=u;
	return epoch;
}

static inline struct dc9_name *dc9_unregister_owner(struct dc9_unregister *u,
	unsigned long long id)
{
	if(!u || u->self!=u || !id || u->id!=id || u->r->removal!=u ||
	   !u->r->registered || !dc9_registry_drained(u->r,id))return 0;
	return dc9_name_find(u->r,id,u->name);
}

static inline int dc9_unregister_unknown(struct dc9_unregister *u,unsigned long long id)
{
	if(!dc9_unregister_owner(u,id))return 0;
	u->r->uncertain=1;
	return 1;
}

/* PREPUT authorizes the single decrement. All other steps are receipts.
 * ATTRS includes completed removal of any exposed manual entry points.
 * LEAVE, RELEASE and TAIL can occur inside the put or after outer return. */
static inline int dc9_unregister_step(struct dc9_unregister *u,unsigned long long id,
	enum dc9_un_event event)
{
	struct dc9_name *s=dc9_unregister_owner(u,id);
	if(!s)return 0;
	struct dc9_registry *r=u->r;
	if(event==DC9_UN_LEAVE)return dc9_cleanup_leave(r,id,u->name);
	if(event==DC9_UN_RELEASE)return dc9_cleanup_free(r,id,u->name);
	if(event==DC9_UN_TAIL)return dc9_cleanup_tail(r,id,u->name);
	if(event!=u->next || event>=DC9_UN_DONE)return 0;
	if(event==DC9_UN_DELIST)r->list=DC9_LIST_WITHDRAWN;
	if(event==DC9_UN_PREPUT &&
	   (r->list!=DC9_LIST_WITHDRAWN || !dc9_cleanup_arm(r,id)))return 0;
	if(event==DC9_UN_RETURN)r->cleanup.caller=0;
	u->next++;
	return 1;
}

/* External pins protect this record independently of driver private data.
 * Consume the reservation and registry pins atomically under exclusion. */
static inline int dc9_unregister_finish(struct dc9_unregister *u,unsigned long long id)
{
	struct dc9_name *s=dc9_unregister_owner(u,id);
	if(!s || u->next!=DC9_UN_DONE || u->r->cleanup.caller ||
	   u->r->cleanup.producer ||
	   !dc9_name_quiet(u->r,id) || !dc9_list_quiet(u->r))return 0;
	struct dc9_registry *r=u->r;
	r->registered=0;
	r->removal=0;
	r->list=DC9_LIST_NONE;
	r->name_id=0;
	if(!dc9_registry_retire(r,id)) {
		r->registered=1;
		r->removal=u;
		r->list=DC9_LIST_WITHDRAWN;
		r->name_id=s->id;
		r->uncertain=1;
		return 0;
	}
	r->cancel_requested=0;
	*s=(struct dc9_name){0};
	u->id=0;
	return 1;
}
#endif
