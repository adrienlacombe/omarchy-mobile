// SPDX-License-Identifier: GPL-2.0-only
#include "dc9x00-rollback-model.h"
#include <assert.h>
#include <stdio.h>
#include <errno.h>
#ifdef NDEBUG
#error "Rollback schedules require assertions"
#endif
typedef unsigned long long token;
static int publish_list(struct dc9_names *names,struct dc9_registry *r,token e)
{
	token n=dc9_name_reserve(names,r,e,1,"display");
	return n && dc9_name_publish(r,e,n) && dc9_list_publish(r,e);
}
struct fixture {struct dc9_owner o;token b,admit,issuer,cb,a,outer,g,c;};
static void enroll(struct dc9_registry *r,token e,struct fixture *v,int live)
{
 v->b=dc9_bind(&v->o,1,0);
 v->admit=dc9_registry_admit(r,e,&v->o,v->b);
 assert(v->admit);
 if(!live)return;
 v->issuer=dc9_schedule(&v->o,v->b,0,&v->cb);
 assert(v->issuer&&dc9_callback_enter(&v->o,v->b,v->cb));
 v->a=dc9_callback_start(&v->o,v->b,v->cb);
 v->outer=dc9_debug_begin(&v->o,v->b,v->a);
 v->g=dc9_debug_next(&v->o,v->b,v->outer,42);
 assert(v->g&&dc9_generation_invalidate(&v->o,v->b,v->g));
 v->c=dc9_registry_cont_reserve(r,e,v->admit,v->outer,v->cb,1);
 assert(v->c);
}
static void close_owner(struct dc9_registry *r,token e,struct fixture *v)
{
 token id=dc9_registry_owner_id(r,e,&v->o,v->b);
 assert(dc9_registry_close_owner_delivery(r,e,id,NULL));
 assert(!dc9_registry_cont_reserve(r,e,v->admit,v->outer,v->cb,1));
 if(v->c){
  assert(dc9_cont_publish(&v->o,v->b,v->c,0));
  assert(dc9_cont_unwind(&v->o,v->b,v->c,v->c));
  assert(dc9_cont_drop(&v->o,v->b,v->c,v->c));
  assert(dc9_probe_failed(&v->o,v->b,v->a)&&dc9_probe_tail(&v->o,v->b,v->a));
  assert(dc9_cont_complete(&v->o,v->b,v->c,v->c,1));
  assert(!dc9_registry_owner_ack(r,e,id));
 }
}
static void acknowledge_owner(struct dc9_registry *r,token e,struct fixture *v)
{
 token id=dc9_registry_owner_id(r,e,&v->o,v->b);
 if(v->issuer)assert(dc9_schedule_done(&v->o,v->b,v->issuer,1));
 assert(dc9_registry_owner_ack(r,e,id));
 assert(dc9_registry_issuer_done(r,e,v->admit,0));
}
static void events(struct dc9_rollback *rb,token t,int group)
{
 assert(!dc9_rollback_return(rb,t,-EIO));
 assert(!dc9_rollback_step(rb,t,DC9_RB_KOBJ));
 if(group){
  assert(dc9_rollback_delist(rb,t));
  assert(dc9_rollback_step(rb,t,DC9_RB_DELIST));
  assert(dc9_rollback_step(rb,t,DC9_RB_DETACH));
  assert(dc9_rollback_step(rb,t,DC9_RB_MODULEPUT));
 }else{
  assert(dc9_rollback_step(rb,t,DC9_RB_DETACH));
  assert(dc9_rollback_delist(rb,t));
  assert(dc9_rollback_step(rb,t,DC9_RB_DELIST));
 }
 assert(dc9_rollback_terminal(rb,t));
 assert(dc9_name_withdraw(rb->registry,rb->epoch,rb->registry->name_id));
 assert(dc9_rollback_lookup_closed(rb,t));
 assert(dc9_rollback_preput(rb,t));
 assert(dc9_rollback_step(rb,t,DC9_RB_KOBJ));
 assert(dc9_cleanup_free(rb->registry,rb->epoch,rb->registry->name_id));
 assert(dc9_cleanup_tail(rb->registry,rb->epoch,rb->registry->name_id));
 assert(!dc9_rollback_step(rb,t,DC9_RB_KOBJ));
 assert(dc9_rollback_step(rb,t,DC9_RB_BUSPUT));
 if(group)assert(dc9_rollback_step(rb,t,DC9_RB_BUSPUT));
 assert(!dc9_rollback_step(rb,t,DC9_RB_BUSPUT));
}
static void pending(int group,int handoff)
{
 struct dc9_names names={0};struct dc9_registry r={0};struct dc9_rollback rb={0};int out=0;struct fixture v[2]={0};
 token e=dc9_registry_open(&r,8);enroll(&r,e,&v[0],1);enroll(&r,e,&v[1],0);
 assert(publish_list(&names,&r,e));
 token caller=handoff?dc9_registry_admit(&r,e,&v[1].o,v[1].b):0;
 token t=dc9_rollback_begin(&rb,&r,e,group?DC9_RB_GROUP:DC9_RB_MODULE,caller,-EIO,1);
 assert(t&&!dc9_rollback_enter(&rb,t));
 if(caller)assert(!dc9_registry_issuer_done(&r,e,caller,0));
 struct dc9_owner late={0};token b=dc9_bind(&late,1,0);
 assert(!dc9_registry_admit(&r,e,&late,b));
 assert(!dc9_registry_cont_reserve(&r,e,v[0].admit,v[0].outer,v[0].cb,1));
 close_owner(&r,e,&v[0]);close_owner(&r,e,&v[1]);
 assert(!dc9_rollback_enter(&rb,t));
 acknowledge_owner(&r,e,&v[0]);assert(!dc9_rollback_enter(&rb,t));
 assert(!dc9_rollback_signal(&rb,t,rb.worker));
 acknowledge_owner(&r,e,&v[1]);
 assert(!dc9_rollback_enter(&rb,t));
 assert(dc9_rollback_signal(&rb,t,rb.worker));
 assert(!dc9_rollback_enter(&rb,t));
 assert(dc9_rollback_worker_done(&rb,t,rb.worker));
 assert(!dc9_rollback_enter(&rb,t));
 assert(dc9_rollback_join(&rb,t,rb.worker));
 assert(dc9_rollback_enter(&rb,t));
 assert(!dc9_registry_retire(&r,e));
 assert(!dc9_rollback_enter(&rb,t));
 events(&rb,t,group);
 assert(dc9_rollback_return(&rb,t,-EIO));
 assert(!dc9_rollback_return(&rb,t,-EIO));
 assert(dc9_rollback_finish(&rb,t,&out)&&out==-EIO);
 assert(!dc9_rollback_finish(&rb,t,&out));
 assert(!v[0].o.registry_hold&&!v[1].o.registry_hold);
 token fresh=dc9_registry_open(&r,8);assert(fresh&&fresh!=e);
 assert(!dc9_rollback_enter(&rb,t));
 assert(dc9_registry_close(&r,fresh)&&dc9_registry_retire(&r,fresh));
}
static void early(int which)
{
 struct dc9_names names={0};struct dc9_registry r={0};struct dc9_rollback rb={0};int out=0;
 token e=dc9_registry_open(&r,8);
 enum dc9_rollback_site kind=which==0?DC9_RB_EARLY_NONE:which==1?DC9_RB_EARLY_BUS:DC9_RB_EARLY_KOBJ;
 if(which==2)assert(dc9_name_reserve(&names,&r,e,1,"display"));
 token t=dc9_rollback_begin(&rb,&r,e,kind,0,-EIO,0);assert(t);
 assert(dc9_rollback_enter(&rb,t));
 if(which==2){
  assert(!dc9_rollback_step(&rb,t,DC9_RB_KOBJ));
  assert(!dc9_rollback_preput(&rb,t));
  assert(dc9_rollback_lookup_closed(&rb,t));
  assert(dc9_rollback_preput(&rb,t));
  assert(dc9_rollback_step(&rb,t,DC9_RB_KOBJ));
  assert(dc9_cleanup_free(&r,e,r.name_id));
  assert(dc9_cleanup_tail(&r,e,r.name_id));
 }
 if(which)assert(dc9_rollback_step(&rb,t,DC9_RB_BUSPUT));
 assert(dc9_rollback_return(&rb,t,-EIO)&&dc9_rollback_finish(&rb,t,&out)&&out==-EIO);
}
static void unknown(int partial)
{
 struct dc9_names names={0};struct dc9_registry r={0};struct dc9_rollback rb={0};int out=0;
 token e=dc9_registry_open(&r,8);assert(publish_list(&names,&r,e));
 token t=dc9_rollback_begin(&rb,&r,e,DC9_RB_MODULE,0,-EIO,0);
 assert(t);
 if(partial)assert(dc9_rollback_enter(&rb,t)&&dc9_rollback_step(&rb,t,DC9_RB_DETACH));
 assert(dc9_rollback_unknown(&rb,t));
 assert(!dc9_rollback_enter(&rb,t));
 assert(!dc9_rollback_step(&rb,t,DC9_RB_DETACH));
 assert(!dc9_rollback_return(&rb,t,-EIO)&&!dc9_rollback_finish(&rb,t,&out));
}
static void attach_failure(void)
{
 struct dc9_names names={0};struct dc9_registry r={0};struct dc9_rollback rb={0};int out=0;
 token e=dc9_registry_open(&r,8);assert(publish_list(&names,&r,e));
 token t=dc9_rollback_begin(&rb,&r,e,DC9_RB_ATTACH,0,-EIO,0);
 assert(t&&dc9_rollback_enter(&rb,t));
 struct dc9_rollback copy=rb;
 assert(!dc9_rollback_step(&copy,t,DC9_RB_DELIST));
 assert(!dc9_registry_retire(&r,e));
 assert(!dc9_rollback_step(&rb,t,DC9_RB_DETACH));
 assert(dc9_rollback_delist(&rb,t));
 assert(dc9_rollback_terminal(&rb,t));
 assert(dc9_rollback_step(&rb,t,DC9_RB_DELIST));
 assert(dc9_name_withdraw(&r,e,r.name_id));
 assert(dc9_rollback_lookup_closed(&rb,t));
 assert(dc9_rollback_preput(&rb,t));
 assert(dc9_rollback_step(&rb,t,DC9_RB_KOBJ));
 assert(dc9_cleanup_free(&r,e,r.name_id));
 assert(dc9_cleanup_tail(&r,e,r.name_id));
 assert(dc9_rollback_step(&rb,t,DC9_RB_BUSPUT));
 assert(dc9_rollback_return(&rb,t,-EIO)&&dc9_rollback_finish(&rb,t,&out)&&out==-EIO);
}
static void exhausted(void)
{
 struct dc9_names names={0};struct dc9_registry r={0};struct dc9_rollback rb={0};
 token e=dc9_registry_open(&r,8);assert(publish_list(&names,&r,e));r.serial=~0ULL;
 assert(!dc9_rollback_begin(&rb,&r,e,DC9_RB_MODULE,0,-EIO,0));
 assert(!rb.id&&!r.rollback_hold&&r.phase==DC9_REG_OPEN);
}
int main(void)
{
 for(int group=0;group<2;group++)for(int handoff=0;handoff<2;handoff++)pending(group,handoff);
 for(int i=0;i<3;i++)early(i);
 unknown(0);unknown(1);attach_failure();exhausted();
 puts("PASS 11 independent rollback schedules: early failure, pending callbacks, late issuers, caller handoff and uncertainty");
 return 0;
}
