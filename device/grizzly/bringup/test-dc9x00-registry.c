// SPDX-License-Identifier: GPL-2.0-only
#include "dc9x00-registry-model.h"
#include <assert.h>
#include <stdio.h>
#ifdef NDEBUG
#error "Registry tests require assertions"
#endif

typedef unsigned long long token;
struct fixture {struct dc9_owner o;token b,issuer,callback,a,outer,g,continuation,registry_issuer;};
static void enroll(struct dc9_registry *r,token epoch,struct fixture *v,int continuation)
{
	v->b=dc9_bind(&v->o,1,0);
	v->registry_issuer=dc9_registry_admit(r,epoch,&v->o,v->b);
	assert(v->b && v->registry_issuer && v->o.registry_hold);
	if(!continuation)return;
	v->issuer=dc9_schedule(&v->o,v->b,0,&v->callback);
	assert(v->issuer && dc9_callback_enter(&v->o,v->b,v->callback));
	v->a=dc9_callback_start(&v->o,v->b,v->callback);
	v->outer=dc9_debug_begin(&v->o,v->b,v->a);
	v->g=dc9_debug_next(&v->o,v->b,v->outer,42);
	assert(v->g && dc9_generation_invalidate(&v->o,v->b,v->g));
	v->continuation=dc9_registry_cont_reserve(r,epoch,v->registry_issuer,v->outer,v->callback,1);
	assert(v->continuation);
}
static void close_owner(struct dc9_registry *r,token epoch,struct fixture *v)
{
	token id=dc9_registry_owner_id(r,epoch,&v->o,v->b);
	struct dc9_registry_owner *s=dc9_registry_snapshot(r,epoch,id);
	assert(s && s->owner==&v->o && s->binding==v->b);
	assert(!dc9_registry_snapshot(r,epoch,id));
	assert(!dc9_registry_owner_ack(r,epoch,id));
	assert(dc9_cont_close(s->owner,s->binding));
	assert(dc9_registry_owner_closed(r,epoch,id));
	assert(!dc9_registry_snapshot(r,epoch,id));
	assert(!dc9_registry_owner_closed(r,epoch,id));
}
static void finish_owner(struct dc9_registry *r,token epoch,struct fixture *v,int late)
{
	token id=dc9_registry_owner_id(r,epoch,&v->o,v->b);
	assert(!dc9_registry_drained(r,epoch));
	if(v->continuation) {
		assert(!dc9_registry_cont_reserve(r,epoch,v->registry_issuer,v->outer,v->callback,1));
		assert(dc9_cont_publish(&v->o,v->b,v->continuation,0));
		assert(dc9_cont_unwind(&v->o,v->b,v->continuation,v->continuation));
		assert(dc9_cont_drop(&v->o,v->b,v->continuation,v->continuation));
		assert(dc9_probe_failed(&v->o,v->b,v->a) && dc9_probe_tail(&v->o,v->b,v->a));
		assert(dc9_cont_complete(&v->o,v->b,v->continuation,v->continuation,1));
		/* Original scheduling publisher still owns its independent return. */
		assert(!dc9_registry_owner_ack(r,epoch,id));
		assert(dc9_schedule_done(&v->o,v->b,v->issuer,1));
	}
	assert(dc9_registry_owner_ack(r,epoch,id));
	assert(!dc9_registry_owner_ack(r,epoch,id));
	assert(!dc9_registry_drained(r,epoch));
	if(!late)assert(dc9_registry_issuer_done(r,epoch,v->registry_issuer,0));
}
static void multiple(int late)
{
	struct dc9_registry r={0};struct fixture v[3]={0};
	token epoch=dc9_registry_open(&r,8);
	assert(epoch);
	for(int i=0;i<3;i++)enroll(&r,epoch,&v[i],i!=2);
	assert(!dc9_registry_snapshot(&r,epoch,v[0].o.registry_hold));
	struct dc9_registry copy=r;
	assert(!dc9_registry_close(&copy,epoch));
	assert(!dc9_registry_close(&r,epoch+1));
	assert(dc9_registry_close(&r,epoch));
	for(int i=0;i<3;i++) {
		assert(!dc9_registry_admit(&r,epoch,&v[i].o,v[i].b));
		close_owner(&r,epoch,&v[i]);
	}
	for(int i=2;i>=0;i--)finish_owner(&r,epoch,&v[i],late);
	if(late)for(int i=0;i<3;i++)assert(dc9_registry_issuer_done(&r,epoch,v[i].registry_issuer,0));
	assert(dc9_registry_drained(&r,epoch));
	assert(dc9_registry_retire(&r,epoch));
	assert(!dc9_registry_drained(&r,epoch));
	for(int i=0;i<3;i++)assert(!v[i].o.registry_hold);
	token fresh=dc9_registry_open(&r,8);
	assert(fresh && fresh!=epoch && !dc9_registry_close(&r,epoch));
	assert(dc9_registry_close(&r,fresh) && dc9_registry_retire(&r,fresh));
}
static void close_first(void)
{
	struct dc9_registry r={0};struct dc9_owner o={0};
	token e=dc9_registry_open(&r,8),b=dc9_bind(&o,1,0);
	assert(e && b && dc9_registry_close(&r,e));
	assert(!dc9_registry_admit(&r,e,&o,b) && !o.registry_hold);
	assert(dc9_registry_drained(&r,e) && dc9_registry_retire(&r,e));
}
static void capacities(void)
{
	struct dc9_registry r={0},other={0};struct fixture v[5]={0};
	token e=dc9_registry_open(&r,8),e2=dc9_registry_open(&other,9);
	for(int i=0;i<4;i++)enroll(&r,e,&v[i],0);
	v[4].b=dc9_bind(&v[4].o,1,0);
	assert(!dc9_registry_admit(&r,e,&v[4].o,v[4].b) && !v[4].o.registry_hold);
	assert(!dc9_registry_admit(&other,e2,&v[0].o,v[0].b));
	token more[4];for(int i=0;i<4;i++)assert((more[i]=dc9_registry_admit(&r,e,&v[0].o,v[0].b)));
	assert(!dc9_registry_admit(&r,e,&v[0].o,v[0].b));
	assert(dc9_registry_close(&r,e));
	for(int i=0;i<4;i++){close_owner(&r,e,&v[i]);finish_owner(&r,e,&v[i],0);}
	for(int i=0;i<4;i++)assert(dc9_registry_issuer_done(&r,e,more[i],0));
	assert(dc9_registry_drained(&r,e) && dc9_registry_retire(&r,e));
}
static void uncertainty(void)
{
	struct dc9_registry r={0};struct fixture v={0};
	token e=dc9_registry_open(&r,8);enroll(&r,e,&v,0);
	assert(!dc9_registry_issuer_done(&r,e,v.registry_issuer,-1));
	assert(!dc9_registry_issuer_done(&r,e,v.registry_issuer,0));
	assert(dc9_registry_close(&r,e));close_owner(&r,e,&v);
	assert(dc9_registry_owner_ack(&r,e,v.o.registry_hold));
	assert(!dc9_registry_drained(&r,e) && !dc9_registry_retire(&r,e));
}
static void exhausted(void)
{
	struct dc9_registry r={.serial=~0ULL};
	assert(!dc9_registry_open(&r,8));r.serial=0;
	token e=dc9_registry_open(&r,8);struct dc9_owner o={0};token b=dc9_bind(&o,1,0);
	r.serial=~0ULL-1;
	assert(!dc9_registry_admit(&r,e,&o,b) && !o.registry_hold);
	r.serial=~0ULL;assert(!dc9_registry_admit(&r,e,&o,b));
}
int main(void)
{
	multiple(0);multiple(1);close_first();capacities();uncertainty();exhausted();
	puts("PASS 6 driver-registry schedules across enrolled unbound owners and delayed issuers");return 0;
}
