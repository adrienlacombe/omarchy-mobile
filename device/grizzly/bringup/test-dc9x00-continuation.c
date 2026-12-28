// SPDX-License-Identifier: GPL-2.0-only
#include "dc9x00-continuation-model.h"
#include "test-dc9x00-fence.h"
#include <assert.h>
#include <stdio.h>
#ifdef NDEBUG
#error "Continuation schedules require assertions"
#endif
typedef unsigned long long token;
struct run {struct dc9_owner o;token b,issuer,c,a,outer,p,s,g,id,w;};
static void ack(struct run *v,token t){assert(t&&dc9_produced(&v->o,v->b,t,0));}
static void setup(struct run *v,int counted)
{
 v->b=dc9_bind(&v->o,1,0);
 v->issuer=dc9_schedule(&v->o,v->b,0,&v->c);
 assert(v->issuer&&dc9_callback_enter(&v->o,v->b,v->c));
 v->a=dc9_callback_start(&v->o,v->b,v->c);
 v->outer=dc9_debug_begin(&v->o,v->b,v->a);
 v->p=dc9_debug_get(&v->o,v->b,v->outer,DC9_PARENT_PM);
 v->s=dc9_supplier_begin(&v->o,v->b,v->a,10);
 assert(v->p&&v->s&&dc9_supplier_got(&v->o,v->b,v->s));
 v->g=dc9_debug_next(&v->o,v->b,v->outer,42);
 assert(v->g&&dc9_generation_invalidate(&v->o,v->b,v->g));
 v->id=dc9_cont_reserve(&v->o,v->b,v->outer,v->c,counted);
 assert(v->id&&!dc9_callback_done(&v->o,v->b,v->c,0));
}
static void balance(struct run *v)
{
 token actor=v->o.continuation.transferred?v->w:v->id;
 assert(!dc9_cont_parent_put(&v->o,v->b,v->id,actor+1000,0));
 token r=dc9_cont_supplier_reader(&v->o,v->b,v->id,actor,v->s);
 assert(r&&dc9_cont_supplier_caller(&v->o,v->b,v->id,actor,v->s,r));
 ack(v,dc9_cont_supplier_balanced(&v->o,v->b,v->id,actor,v->s,0));
 assert(dc9_cont_supplier_reader_done(&v->o,v->b,v->id,actor,v->s,r));
 assert(dc9_cont_receipt(&v->o,v->b,v->id,v->s));
 assert(dc9_supplier_retire(&v->o,v->b,v->s));
 assert(dc9_cont_parent_put(&v->o,v->b,v->id,actor,0));
}
static void finish_unwind(struct run *v,token actor,int counted)
{
 assert(dc9_cont_unwind(&v->o,v->b,v->id,actor));
 balance(v);
 assert(dc9_cont_drop(&v->o,v->b,v->id,actor));
 assert(dc9_probe_failed(&v->o,v->b,v->a));
 assert(dc9_probe_tail(&v->o,v->b,v->a));
 assert(!dc9_cont_complete(&v->o,v->b,v->id,actor,!counted));
 assert(dc9_cont_complete(&v->o,v->b,v->id,actor,counted));
 if(v->o.continuation_closed)assert(!dc9_cont_drained(&v->o,v->b));
 assert(dc9_schedule_done(&v->o,v->b,v->issuer,1));
}
static void early(int counted)
{
 struct run v={0};setup(&v,counted);
 struct dc9_owner copy=v.o;
 assert(!dc9_cont_claim(&copy,v.b,v.id));
 assert(!dc9_cont_claim(&v.o,v.b+1,v.id));
 assert(!dc9_cont_claim(&v.o,v.b,v.id+1));
 v.w=dc9_cont_claim(&v.o,v.b,v.id);assert(v.w);
 assert(!dc9_cont_claim(&v.o,v.b,v.id));
 assert(!dc9_cont_resume(&v.o,v.b,v.id,v.w));
 assert(dc9_cont_publish(&v.o,v.b,v.id,1));
 assert(!dc9_cont_resume(&v.o,v.b,v.id,v.w));
 assert(dc9_cont_transfer(&v.o,v.b,v.id));
 assert(!dc9_cont_resume(&v.o,v.b,v.id,v.w));
 assert(dc9_cont_return(&v.o,v.b,v.id));
 token next=dc9_cont_resume(&v.o,v.b,v.id,v.w);
 assert(next&&next!=v.g);
 assert(!dc9_cont_resume(&v.o,v.b,v.id,v.w));
 assert(dc9_generation_commit(&v.o,v.b,v.a,next));
 balance(&v);
 assert(dc9_generation_tail(&v.o,v.b,v.a,next));
 assert(!dc9_cont_complete(&v.o,v.b,v.id,v.w,!counted));
 assert(dc9_cont_complete(&v.o,v.b,v.id,v.w,counted));
 assert(dc9_schedule_done(&v.o,v.b,v.issuer,1));
}
static void noqueue(void)
{
 struct run v={0};setup(&v,1);
 assert(dc9_cont_publish(&v.o,v.b,v.id,0));
 assert(!dc9_cont_claim(&v.o,v.b,v.id));
 finish_unwind(&v,v.id,1);
}
static void canceled(int transfer)
{
 struct run v={0};setup(&v,1);
 assert(dc9_cont_publish(&v.o,v.b,v.id,1));
 if(transfer){assert(dc9_cont_transfer(&v.o,v.b,v.id));assert(dc9_cont_return(&v.o,v.b,v.id));}
 assert(dc9_cont_cancel(&v.o,v.b,v.id,1));
 if(transfer){v.w=dc9_cont_cancel_claim(&v.o,v.b,v.id);assert(v.w);}
 finish_unwind(&v,transfer?v.w:v.id,1);
}
static void closed(void)
{
 struct run v={0};setup(&v,1);
 assert(dc9_cont_publish(&v.o,v.b,v.id,1));
 v.w=dc9_cont_claim(&v.o,v.b,v.id);assert(v.w);
 assert(dc9_cont_transfer(&v.o,v.b,v.id)&&dc9_cont_return(&v.o,v.b,v.id));
 assert(dc9_cont_close(&v.o,v.b));
 assert(!dc9_cont_drained(&v.o,v.b));
 assert(!dc9_cont_resume(&v.o,v.b,v.id,v.w));
 finish_unwind(&v,v.w,1);
 assert(dc9_cont_drained(&v.o,v.b));
}
static void unknown(void)
{
 struct run v={0};setup(&v,1);
 assert(dc9_cont_unknown(&v.o,v.b,v.id));
 assert(!dc9_cont_publish(&v.o,v.b,v.id,1));
 assert(!dc9_cont_complete(&v.o,v.b,v.id,v.id,1));
}
static void removed(void)
{
 struct run v={0};setup(&v,1);
 assert(dc9_cont_publish(&v.o,v.b,v.id,1));
 v.w=dc9_cont_claim(&v.o,v.b,v.id);assert(v.w);
 assert(dc9_cont_transfer(&v.o,v.b,v.id)&&dc9_cont_return(&v.o,v.b,v.id));
 assert(dc9_supplier_unlink(&v.o,v.b,v.s));
 assert(dc9_supplier_release(&v.o,v.b,v.s)&&dc9_supplier_worker(&v.o,v.b,v.s));
 ack(&v,dc9_supplier_balanced(&v.o,v.b,v.s,0));
 ack(&v,dc9_supplier_released(&v.o,v.b,v.s,0));
 assert(dc9_cont_receipt(&v.o,v.b,v.id,v.s));
 assert(dc9_supplier_retire(&v.o,v.b,v.s));
 assert(!dc9_cont_resume(&v.o,v.b,v.id,v.w));
 assert(dc9_cont_unwind(&v.o,v.b,v.id,v.w));
 assert(dc9_cont_parent_put(&v.o,v.b,v.id,v.w,0));
 assert(dc9_cont_drop(&v.o,v.b,v.id,v.w));
 assert(dc9_probe_failed(&v.o,v.b,v.a)&&dc9_probe_tail(&v.o,v.b,v.a));
 assert(dc9_cont_complete(&v.o,v.b,v.id,v.w,1));
 assert(dc9_schedule_done(&v.o,v.b,v.issuer,1));
}
static void early_cancel(void)
{
 struct run v={0};setup(&v,1);
 v.w=dc9_cont_claim(&v.o,v.b,v.id);assert(v.w);
 assert(dc9_cont_publish(&v.o,v.b,v.id,1));
 assert(!dc9_cont_cancel(&v.o,v.b,v.id,1));
 assert(dc9_cont_cancel(&v.o,v.b,v.id,0));
 assert(!dc9_cont_unwind(&v.o,v.b,v.id,v.id));
 assert(dc9_cont_worker_idle(&v.o,v.b,v.id,v.w));
 assert(!dc9_cont_worker_idle(&v.o,v.b,v.id,v.w));
 finish_unwind(&v,v.id,1);
}
static void publication_unknown(void)
{
 struct run v={0};setup(&v,1);
 assert(!dc9_cont_publish(&v.o,v.b,v.id,-1));
 assert(!dc9_cont_publish(&v.o,v.b,v.id,1));
 assert(!dc9_cont_claim(&v.o,v.b,v.id));
}
static void resumed_failure(int closing)
{
 struct run v={0};setup(&v,1);
 assert(dc9_cont_publish(&v.o,v.b,v.id,1));
 v.w=dc9_cont_claim(&v.o,v.b,v.id);assert(v.w);
 assert(dc9_cont_transfer(&v.o,v.b,v.id)&&dc9_cont_return(&v.o,v.b,v.id));
 token next=dc9_cont_resume(&v.o,v.b,v.id,v.w);
 assert(next&&next!=v.g);
 assert(dc9_generation_invalidate(&v.o,v.b,next));
 if(closing)assert(dc9_cont_close(&v.o,v.b));
 finish_unwind(&v,v.w,1);
 if(closing)assert(dc9_cont_drained(&v.o,v.b));
}
/* Each event gets one opportunity before explicit final recovery. The
 * 120 orders test early/late claim and missed notifications without
 * assuming that a scheduler eventually repeats a rejected operation.
 */
static void permuted(const int order[])
{
 struct run v={0};setup(&v,1);
 for(int i=0;i<5;i++) {
  switch(order[i]) {
  case 0: assert(dc9_cont_publish(&v.o,v.b,v.id,1));break;
  case 1: v.w=dc9_cont_claim(&v.o,v.b,v.id);assert(v.w);break;
  case 2: (void)dc9_cont_transfer(&v.o,v.b,v.id);break;
  case 3: (void)dc9_cont_return(&v.o,v.b,v.id);break;
  case 4: assert(dc9_cont_cancel(&v.o,v.b,v.id,0));break;
  }
  int ready=v.o.continuation.transferred && v.o.continuation.returned &&
            v.o.continuation.publication==1 && v.w && !v.o.continuation.cancel;
  token next=dc9_cont_resume(&v.o,v.b,v.id,v.w);
  if(next) {
   assert(ready);
   assert(v.o.debug.inner==next && next!=v.g);
  }
  assert(!dc9_callback_done(&v.o,v.b,v.c,0));
 }
 if(v.o.continuation.transferred) {
  if(!v.o.continuation.returned)assert(dc9_cont_return(&v.o,v.b,v.id));
 } else assert(dc9_cont_worker_idle(&v.o,v.b,v.id,v.w));
 if(v.o.debug.inner!=v.g)
  assert(dc9_generation_invalidate(&v.o,v.b,v.o.debug.inner));
 finish_unwind(&v,v.o.continuation.transferred?v.w:v.id,1);
}
static int permutations(int order[],int depth,int mask)
{
 if(depth==5){permuted(order);return 1;}
 int total=0;
 for(int i=0;i<5;i++)if(!(mask&(1<<i))){
  order[depth]=i;total+=permutations(order,depth+1,mask|(1<<i));
 }
 return total;
}
int main(void)
{
 int order[5];assert(permutations(order,0,0)==120);
 early(0);early(1);noqueue();canceled(0);canceled(1);closed();unknown();removed();early_cancel();publication_unknown();resumed_failure(0);resumed_failure(1);
 puts("PASS 120 event orders and 12 continuation scenarios");return 0;
}
