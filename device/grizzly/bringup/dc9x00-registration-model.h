/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef GRIZZLY_DC9X00_REGISTRATION_MODEL_H
#define GRIZZLY_DC9X00_REGISTRATION_MODEL_H
#include "dc9x00-rollback-model.h"
#include <errno.h>

/* One pinned invocation. The namespace lock serializes transitions only.
 * Never pass this capability to a nested callback or hold the lock over
 * a native scan, add, notification, cleanup or wait. */
enum dc9_reg_phase {
	DC9_REG_RESERVED, DC9_REG_CHECKING, DC9_REG_CHECKED,
	DC9_REG_ADDING, DC9_REG_EXPOSED, DC9_REG_LEFT, DC9_REG_LISTED,
	DC9_REG_FAILED
};
struct dc9_registration {
	struct dc9_registration *self;
	struct dc9_registry *r;
	unsigned long long id, epoch, name, bus, driver;
	char spelling[64];
	enum dc9_reg_phase phase;
	int check_error, saved_error, delayed;
	enum dc9_rollback_site site;
};

static inline unsigned long long dc9_reg_begin(struct dc9_registration *a,
	struct dc9_names *table,struct dc9_registry *r,unsigned long long epoch,
	unsigned long long bus,const char *name)
{
	if(!a || !r || !table || a->id || (a->self && (a->self!=a || a->r!=r)) ||
	   r->registration || r->registered || r->cancel_requested ||
	   r->list!=DC9_LIST_NONE || r->rollback_hold || r->serial>~0ULL-2 ||
	   table->serial>~0ULL-2)return 0;
	unsigned long long n=dc9_name_reserve(table,r,epoch,bus,name);
	if(!n)return 0;
	*a=(struct dc9_registration){.self=a,.r=r,.epoch=epoch,.name=n,
		.bus=bus,.driver=r->driver,.id=++table->serial};
	memcpy(a->spelling,name,strlen(name)+1);
	r->cleanup=(struct dc9_cleanup){.epoch=epoch,.name=n,.typed=1,.caller=1};
	r->registration=a;
	return a->id;
}

static inline struct dc9_name *dc9_reg_owner(struct dc9_registration *a,
	unsigned long long id)
{
	if(!a || a->self!=a || !id || a->id!=id || a->r->registration!=a ||
	   a->r->phase!=DC9_REG_OPEN || a->r->driver!=a->driver)return 0;
	struct dc9_name *s=dc9_name_find(a->r,a->epoch,a->name);
	return s && s->bus==a->bus ? s : 0;
}
static inline int dc9_reg_cancel(struct dc9_registration *a,unsigned long long id)
{
	if(!dc9_reg_owner(a,id) || a->r->cancel_requested)return 0;
	a->r->cancel_requested=1;
	return 1;
}
static inline int dc9_reg_unknown(struct dc9_registration *a,unsigned long long id)
{
	if(!dc9_reg_owner(a,id))return 0;
	a->r->uncertain=1;
	return 1;
}

/* Permission for the owner's private presence test. No borrowed pointer.
 * A matching native entry (even if dying) is busy. A missing bus is an
 * error. Only a confirmed absence is represented by zero. */
static inline int dc9_reg_check(struct dc9_registration *a,unsigned long long id)
{
	if(!dc9_reg_owner(a,id) || a->phase!=DC9_REG_RESERVED ||
	   a->r->cancel_requested)return 0;
	a->phase=DC9_REG_CHECKING;
	return 1;
}
static inline int dc9_reg_checked(struct dc9_registration *a,unsigned long long id,int result)
{
	if(!dc9_reg_owner(a,id) || a->phase!=DC9_REG_CHECKING ||
	   result>0 || result < -4095)return 0;
	a->check_error=result;
	a->phase=DC9_REG_CHECKED;
	return 1;
}
static inline int dc9_reg_dispatch(struct dc9_registration *a,unsigned long long id,
	unsigned long long bus,const char *name)
{
	if(!dc9_reg_owner(a,id) || a->phase!=DC9_REG_CHECKED ||
	   a->r->cancel_requested || a->check_error || bus!=a->bus ||
	   !name || strcmp(a->spelling,name))return 0;
	/* Reserve before any possible initialization. Only confirmed
	 * no-object failure can surrender this without a cleanup tail. */
	a->r->cleanup.producer=1;
	a->phase=DC9_REG_ADDING;
	return 1;
}

/* Already-dispatched work must report its actual disposition even if
 * cancellation arrives. Possible exposure never opens public lookup. */
static inline int dc9_reg_expose(struct dc9_registration *a,unsigned long long id)
{
	struct dc9_name *s=dc9_reg_owner(a,id);
	if(!s || a->phase!=DC9_REG_ADDING || s->phase!=DC9_RESERVED)return 0;
	s->phase=DC9_EXPOSED;
	a->phase=DC9_REG_EXPOSED;
	return 1;
}
static inline int dc9_reg_withdraw(struct dc9_registration *a,unsigned long long id)
{
	struct dc9_name *s=dc9_reg_owner(a,id);
	if(!s || a->phase!=DC9_REG_EXPOSED)return 0;
	s->phase=DC9_WITHDRAWN;
	a->phase=DC9_REG_LEFT;
	return 1;
}
static inline int dc9_reg_list(struct dc9_registration *a,unsigned long long id)
{
	if(!dc9_reg_owner(a,id) || a->phase!=DC9_REG_EXPOSED)return 0;
	a->r->list=DC9_LIST_VISIBLE;
	a->phase=DC9_REG_LISTED;
	return 1;
}

/* Receipt of outer success after all callbacks. A pending close transfers
 * the live registration to normal unregister, preserving its name. */
static inline int dc9_reg_success(struct dc9_registration *a,unsigned long long id)
{
	if(!dc9_reg_owner(a,id) || a->phase!=DC9_REG_LISTED)return 0;
	struct dc9_registry *r=a->r;
	r->registered=1;
	if(r->cancel_requested)r->phase=DC9_REG_CLOSING;
	r->registration=0;
	a->id=0;
	return 1;
}

/* Atomic handoff to the caller's rollback controller. Failure to acquire
 * that controller leaves the registration pinned. No replay of native work. */
static inline unsigned long long dc9_reg_fail(struct dc9_registration *a,
	unsigned long long id,struct dc9_rollback *rb,enum dc9_rollback_site site,
	int error,int delayed)
{
	if(!dc9_reg_owner(a,id) || (unsigned)site>DC9_RB_GROUP ||
	   error>=0 || error < -4095 || (delayed!=0 && delayed!=1))return 0;
	struct dc9_registry *r=a->r;
	switch(a->phase) {
	case DC9_REG_RESERVED:
		/* Native bus validation may fail before the private check. */
		if(site!=DC9_RB_EARLY_NONE ||
		   (error!=-EINVAL && !(r->cancel_requested && error==-ECANCELED)))return 0;
		break;
	case DC9_REG_CHECKED:
		if(site!=DC9_RB_EARLY_NONE ||
		   (a->check_error ? error!=a->check_error :
		    !r->cancel_requested || error!=-ECANCELED))return 0;
		break;
	case DC9_REG_ADDING:
		if(site>DC9_RB_EARLY_KOBJ)return 0;
		break;
	case DC9_REG_LEFT:
		if(site!=DC9_RB_EARLY_KOBJ)return 0;
		break;
	case DC9_REG_LISTED:
		if(site<DC9_RB_ATTACH)return 0;
		break;
	case DC9_REG_FAILED:
		if(site!=a->site || error!=a->saved_error || delayed!=a->delayed)return 0;
		break;
	default:
		return 0;
	}
	r->registration=0;
	unsigned long long t=dc9_rollback_begin(rb,r,a->epoch,site,0,error,delayed);
	if(!t) {
		r->registration=a;
		r->cancel_requested=1;
		a->phase=DC9_REG_FAILED;
		a->site=site;
		a->saved_error=error;
		a->delayed=delayed;
		return 0;
	}
	r->cancel_requested=0;
	a->id=0;
	return t;
}
#endif
