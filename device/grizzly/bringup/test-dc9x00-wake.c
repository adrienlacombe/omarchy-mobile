// SPDX-License-Identifier: GPL-2.0-only
#include "dc9x00-wake-model.h"
#include <assert.h>
#include <stdio.h>
#ifdef NDEBUG
#error "Wake schedules require assertions"
#endif
typedef unsigned long long token;
struct fixture {struct dc9_owner o;struct dc9_wake w;token b,issuer,cb,a,outer,g,c,worker;};
static void setup(struct fixture *f)
{
 f->b=dc9_bind(&f->o,1,0);
 f->issuer=dc9_schedule(&f->o,f->b,0,&f->cb);
 assert(f->issuer && dc9_callback_enter(&f->o,f->b,f->cb));
 f->a=dc9_callback_start(&f->o,f->b,f->cb);
 f->outer=dc9_debug_begin(&f->o,f->b,f->a);
 f->g=dc9_debug_next(&f->o,f->b,f->outer,42);
 assert(f->g && dc9_generation_invalidate(&f->o,f->b,f->g));
 f->c=dc9_cont_reserve(&f->o,f->b,f->outer,f->cb,1);
 assert(f->c && dc9_cont_publish(&f->o,f->b,f->c,1));
 f->worker=dc9_cont_claim(&f->o,f->b,f->c);
 assert(f->worker && dc9_wake_init(&f->w,&f->o,f->b,f->c));
}
static void transferred(struct fixture *f)
{
 assert(dc9_wake_transfer(&f->w));
 assert(dc9_wake_return(&f->w));
}
static void finish(struct fixture *f)
{
 assert(!f->w.running && !f->w.publisher);
 assert(dc9_cont_close(&f->o,f->b));assert(dc9_wake_close(&f->w));
 assert(!dc9_cont_drained(&f->o,f->b));
 if(f->w.queued)assert(dc9_wake_canceled(&f->w,f->w.queued));
 if(!f->w.disabled){token p=dc9_wake_publish(&f->w);assert(p && dc9_wake_published(&f->w,p,DC9_WAKE_NOQUEUE));}
 token r=dc9_wake_recover(&f->w);assert(r && !dc9_wake_ready(&f->w,r));
 assert(!dc9_cont_resume(&f->o,f->b,f->c,f->worker));
 assert(dc9_cont_unwind(&f->o,f->b,f->c,f->worker));
 assert(dc9_cont_drop(&f->o,f->b,f->c,f->worker));
 assert(dc9_probe_failed(&f->o,f->b,f->a)&&dc9_probe_tail(&f->o,f->b,f->a));
 assert(!dc9_cont_complete(&f->o,f->b,f->c,f->worker,1));
 assert(!dc9_wake_release(&f->w)&&dc9_wake_end(&f->w,r));
 assert(dc9_wake_drained(&f->w)&&dc9_wake_release(&f->w));
 assert(dc9_wake_drained(&f->w));
 assert(dc9_cont_complete(&f->o,f->b,f->c,f->worker,1));
 assert(!dc9_cont_drained(&f->o,f->b));
 assert(dc9_schedule_done(&f->o,f->b,f->issuer,1));assert(dc9_cont_drained(&f->o,f->b));
}
static void early(void)
{
 struct fixture f={0};setup(&f);
 assert(dc9_wake_notify(&f.w));token p=dc9_wake_publish(&f.w);
 token r=dc9_wake_run(&f.w,p);assert(r && !dc9_wake_ready(&f.w,r));
 assert(!dc9_cont_resume(&f.o,f.b,f.c,f.worker));
 assert(dc9_wake_end(&f.w,r));assert(!dc9_wake_publish(&f.w));
 assert(dc9_wake_published(&f.w,p,DC9_WAKE_NEW));
 transferred(&f);p=dc9_wake_publish(&f.w);
 assert(p && dc9_wake_published(&f.w,p,DC9_WAKE_NEW));
 assert(!dc9_cont_resume(&f.o,f.b,f.c,f.worker));
 r=dc9_wake_run(&f.w,p);assert(r && dc9_wake_ready(&f.w,r));
 assert(dc9_wake_end(&f.w,r));finish(&f);
}
static void coalesced(int dispatch_before_ack)
{
 struct fixture f={0};setup(&f);transferred(&f);
 token p=dc9_wake_publish(&f.w);assert(p&&dc9_wake_published(&f.w,p,DC9_WAKE_NEW));
 assert(dc9_wake_notify(&f.w));token q=dc9_wake_publish(&f.w),r=0;
 assert(q && !dc9_wake_publish(&f.w));
 if(dispatch_before_ack){r=dc9_wake_run(&f.w,p);assert(r);}
 assert(dc9_wake_published(&f.w,q,DC9_WAKE_COALESCED));
 if(!r)r=dc9_wake_run(&f.w,p);
 assert(r && dc9_wake_ready(&f.w,r));assert(dc9_wake_end(&f.w,r));
 finish(&f);
}
static void during_run(void)
{
 struct fixture f={0};setup(&f);transferred(&f);
 token p=dc9_wake_publish(&f.w);assert(p&&dc9_wake_published(&f.w,p,DC9_WAKE_NEW));
 token r=dc9_wake_run(&f.w,p);assert(r);
 assert(dc9_wake_notify(&f.w));token q=dc9_wake_publish(&f.w);
 assert(q&&dc9_wake_published(&f.w,q,DC9_WAKE_NEW));
 assert(!dc9_wake_run(&f.w,q));assert(dc9_wake_end(&f.w,r));
 assert(f.w.epoch>f.w.seen);r=dc9_wake_run(&f.w,q);assert(r&&dc9_wake_end(&f.w,r));
 finish(&f);
}
static void disabled(void)
{
 struct fixture f={0};setup(&f);transferred(&f);
 token p=dc9_wake_publish(&f.w);assert(p&&dc9_wake_published(&f.w,p,DC9_WAKE_NOQUEUE));
 assert(!dc9_wake_publish(&f.w)&&!dc9_wake_recover(&f.w));
 assert(!dc9_wake_drained(&f.w));finish(&f);
}
static void negatives(int which)
{
 struct fixture f={0};setup(&f);transferred(&f);
 struct dc9_wake copy=f.w;assert(!dc9_wake_notify(&copy));
 token p=dc9_wake_publish(&f.w);assert(p);
 assert(!dc9_wake_published(&f.w,p+1,DC9_WAKE_NEW));
 if(which==0)assert(!dc9_wake_published(&f.w,p,DC9_WAKE_COALESCED));
 if(which==1){token r=dc9_wake_run(&f.w,p);assert(r);assert(!dc9_wake_published(&f.w,p,DC9_WAKE_NOQUEUE));}
 if(which==2)assert(!dc9_wake_published(&f.w,p,-1));
 assert(f.w.uncertain&&!dc9_wake_release(&f.w)&&f.o.wake_hold);
}
static void exhaustion(void)
{
 struct fixture f={0};setup(&f);transferred(&f);
 f.o.serial=~0ULL;
 assert(!dc9_wake_publish(&f.w)&&f.o.wake_hold&&!dc9_wake_release(&f.w));
 f.w.epoch=~0ULL;
 assert(!dc9_wake_notify(&f.w)&&f.w.uncertain&&f.o.blocked);
 assert(!dc9_wake_release(&f.w));
}
/* A pending delivery can start between publisher snapshot and the
 * actual queue call. The newly queued delivery can also run before ACK.
 */
static void covered_new_early(void)
{
 struct fixture f={0};setup(&f);transferred(&f);
 token p=dc9_wake_publish(&f.w);
 assert(p && dc9_wake_published(&f.w,p,DC9_WAKE_NEW));
 assert(dc9_wake_notify(&f.w));
 token q=dc9_wake_publish(&f.w);assert(q);
 token r=dc9_wake_run(&f.w,p);assert(r && dc9_wake_end(&f.w,r));
 r=dc9_wake_run(&f.w,q);assert(r);
 assert(dc9_wake_ready(&f.w,r) && dc9_wake_end(&f.w,r));
 assert(dc9_wake_published(&f.w,q,DC9_WAKE_NEW));
 assert(!f.w.queued);
 finish(&f);
}
int main(void)
{
 early();coalesced(0);coalesced(1);during_run();disabled();
 for (int i = 0; i < 3; i++)
  negatives(i);
 exhaustion();
 covered_new_early();
 puts("PASS 10 wake schedules: early arrival, coalescing, running requeue, disabled recovery, uncertainty and exhaustion");return 0;
}
