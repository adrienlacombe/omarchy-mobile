// SPDX-License-Identifier: GPL-2.0-only
#include "dc9x00-unregister-model.h"
#include <assert.h>
#include <stdio.h>
#ifdef NDEBUG
#error "Unregister tests require assertions"
#endif

typedef unsigned long long token;
struct fixture {
	struct dc9_names table;
	struct dc9_registry r;
	struct dc9_registration a;
	struct dc9_unregister u;
	token e, n, id;
};

static void start(struct fixture *v,int cancel)
{
	v->e=dc9_registry_open(&v->r,8);
	token i=dc9_reg_begin(&v->a,&v->table,&v->r,v->e,1,"d/0");
	v->n=v->r.name_id;
	assert(i && dc9_reg_check(&v->a,i) && dc9_reg_checked(&v->a,i,0));
	assert(dc9_reg_dispatch(&v->a,i,1,"d/0") && dc9_reg_expose(&v->a,i));
	assert(dc9_reg_list(&v->a,i));
	if(cancel)assert(dc9_reg_cancel(&v->a,i));
	assert(dc9_reg_success(&v->a,i));
}

static int step(struct fixture *v,enum dc9_un_event ev)
{
	struct dc9_unregister copy=v->u;
	assert(!dc9_unregister_step(&copy,v->id,ev));
	assert(!dc9_unregister_step(&v->u,0,ev));
	assert(!dc9_unregister_finish(&v->u,v->id));
	assert(!dc9_name_withdraw(&v->r,v->e,v->n));
	int ok=dc9_unregister_step(&v->u,v->id,ev);
	if(ok)assert(!dc9_unregister_step(&v->u,v->id,ev));
	return ok;
}

static void complete(struct fixture *v,int leave,int release,int tail)
{
	token cursor=dc9_list_get(&v->r,v->e,0);
	assert(cursor && !dc9_list_get(&v->r,v->e,1));
	for(int i=0;i<=DC9_UN_DONE;i++) {
		if(i==leave)assert(step(v,DC9_UN_LEAVE));
		if(i==release)assert(step(v,DC9_UN_RELEASE));
		if(i<release)assert(!step(v,DC9_UN_TAIL));
		if(i==tail)assert(step(v,DC9_UN_TAIL));
		if(i==DC9_UN_DONE)break;
		if(i==DC9_UN_PREPUT) {
			assert(!dc9_list_get(&v->r,v->e,0));
			assert(!step(v,DC9_UN_PREPUT));
			assert(dc9_list_put(&v->r,v->e,cursor));
		}
		assert(!step(v,i+1));
		assert(step(v,i));
	}
	assert(dc9_unregister_finish(&v->u,v->id));
	assert(!dc9_unregister_finish(&v->u,v->id));
	assert(!v->r.name_id && !v->r.cancel_requested && !v->r.registered);
}

static void schedules(void)
{
	struct fixture v={0};
	token stale=0;
	int total=0;
	for(int l=DC9_UN_PUT;l<=DC9_UN_DONE;l++)
	for(int p=l;p<=DC9_UN_DONE;p++)
	for(int t=p;t<=DC9_UN_DONE;t++)
	for(int cancel=0;cancel<2;cancel++) {
		start(&v,cancel);
		if(!cancel)assert(dc9_registry_close(&v.r,v.e));
		v.id=dc9_unregister_begin(&v.u,&v.r,v.e);
		assert(v.id && v.id!=stale);
		assert(!dc9_unregister_step(&v.u,stale,DC9_UN_GROUPS));
		assert(!step(&v,DC9_UN_RELEASE) && !step(&v,DC9_UN_LEAVE));
		complete(&v,l,p,t);
		stale=v.id;
		total++;
	}
	assert(total==70);
}

static void drain(void)
{
	struct fixture v={0};
	struct dc9_owner o={0};
	start(&v,0);
	token b=dc9_bind(&o,1,0);
	token issuer=dc9_registry_admit(&v.r,v.e,&o,b);
	token q=dc9_lookup_begin(&v.r,v.e,v.n);
	assert(q && issuer && dc9_lookup_hit(&v.r,v.e,v.n,q));
	token child=dc9_lookup_retain(&v.r,v.e,v.n,q);
	assert(child && dc9_registry_close(&v.r,v.e));
	assert(!dc9_unregister_begin(&v.u,&v.r,v.e));
	token owner=dc9_registry_owner_id(&v.r,v.e,&o,b);
	assert(dc9_registry_close_owner_delivery(&v.r,v.e,owner,0));
	assert(dc9_registry_owner_ack(&v.r,v.e,owner));
	assert(!dc9_unregister_begin(&v.u,&v.r,v.e));
	assert(dc9_registry_issuer_done(&v.r,v.e,issuer,0));
	assert(!dc9_unregister_begin(&v.u,&v.r,v.e));
	assert(dc9_lookup_end(&v.r,v.e,v.n,q));
	assert(!dc9_unregister_begin(&v.u,&v.r,v.e));
	assert(dc9_lookup_release(&v.r,v.e,v.n,child));
	v.id=dc9_unregister_begin(&v.u,&v.r,v.e);
	assert(v.id && o.registry_hold);
	complete(&v,DC9_UN_PUT,DC9_UN_DONE,DC9_UN_DONE);
	assert(!o.registry_hold);
}

static void exhaustion(void)
{
	struct fixture v={0};
	start(&v,0);
	token tickets[8];
	for(int i=0;i<8;i++)assert((tickets[i]=dc9_manual_begin(&v.r,v.e,0)));
	assert(!dc9_manual_begin(&v.r,v.e,1));
	for(int i=0;i<8;i++)assert(dc9_manual_end(&v.r,v.e,tickets[i],0));
	v.table.serial=v.r.serial=~0ULL;
	assert(!dc9_manual_begin(&v.r,v.e,0));
	assert(dc9_registry_close(&v.r,v.e));
	v.id=dc9_unregister_begin(&v.u,&v.r,v.e);
	assert(v.id && step(&v,DC9_UN_GROUPS));
	assert(dc9_unregister_unknown(&v.u,v.id));
	assert(!step(&v,DC9_UN_BUS));
	assert(!dc9_registry_retire(&v.r,v.e) && v.r.name_id==v.n);
}

int main(void)
{
	schedules();drain();exhaustion();
	puts("PASS 70 unregister schedules plus owner drain, capacity and uncertainty");
	return 0;
}
