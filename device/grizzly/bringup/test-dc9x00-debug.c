// SPDX-License-Identifier: GPL-2.0-only
#include "dc9x00-debug-model.h"
#include <assert.h>
#include <stdio.h>
#ifdef NDEBUG
#error "Debug reprobe tests require assertions"
#endif
typedef unsigned long long token;
static void inner_success(void)
{
 struct dc9_owner o={0};
 token b=dc9_bind(&o,1,0), a=dc9_probe_begin(&o,b);
 token outer=dc9_debug_begin(&o,b,a);
 assert(outer && !dc9_debug_begin(&o,b,a));
 struct dc9_owner copied=o;
 assert(!dc9_debug_get(&copied,b,outer,DC9_PARENT_PM));
 token parent=dc9_debug_get(&o,b,outer,DC9_PARENT_PM);
 token supplier=dc9_debug_get(&o,b,outer,DC9_SUPPLIER_PM);
 assert(parent && supplier);
 token first=dc9_debug_next(&o,b,outer,42);
 assert(first && !dc9_debug_get(&o,b,outer,DC9_PARENT_PM));
 assert(!dc9_generation_allocate(&o,b,a,42));
 assert(!dc9_debug_drop(&o,b,outer,first));
 assert(!dc9_debug_next(&o,b,outer,42));
 assert(dc9_generation_invalidate(&o,b,first));
 assert(dc9_debug_drop(&o,b,outer,first));
 assert(o.probe.pm[0] && o.probe.pm[1]);
 token second=dc9_debug_next(&o,b,outer,42);
 assert(second && second!=first);
 assert(!dc9_generation_commit(&o,b,a,first));
 assert(dc9_generation_commit(&o,b,a,second));
 assert(!dc9_generation_tail(&o,b,a,second));
 assert(!dc9_debug_done(&o,b,outer,0));
 assert(dc9_probe_put(&o,b,parent,0) && dc9_probe_put(&o,b,supplier,0));
 assert(dc9_generation_tail(&o,b,a,second));
 assert(dc9_debug_done(&o,b,outer,0));
 assert(!dc9_debug_done(&o,b,outer,0));
}
static void child_block(void)
{
 struct dc9_owner o={0};
 token b=dc9_bind(&o,1,0), a=dc9_probe_begin(&o,b);
 token outer=dc9_debug_begin(&o,b,a), parent=dc9_debug_get(&o,b,outer,DC9_PARENT_PM);
 token g=dc9_debug_next(&o,b,outer,42);
 token l=dc9_link_begin(&o,b,a,10);
 assert(outer && parent && g && l && dc9_link_event(&o,b,l,DC9_LINK_USER));
 assert(dc9_generation_invalidate(&o,b,g));
 assert(!dc9_debug_drop(&o,b,outer,g));
 assert(!dc9_debug_next(&o,b,outer,42));
 assert(dc9_link_event(&o,b,l,DC9_DROP_USER));
 token c=dc9_link_event(&o,b,l,DC9_WORKER_DONE);
 assert(c && !dc9_debug_drop(&o,b,outer,g));
 assert(dc9_produced(&o,b,c,0));
 assert(dc9_debug_drop(&o,b,outer,g));
 token second=dc9_debug_next(&o,b,outer,42);
 assert(second && dc9_generation_invalidate(&o,b,second));
 assert(dc9_debug_drop(&o,b,outer,second));
 assert(!dc9_debug_next(&o,b,outer,42));
 assert(dc9_probe_put(&o,b,parent,0));
 assert(dc9_probe_failed(&o,b,a) && dc9_probe_tail(&o,b,a));
 assert(dc9_debug_done(&o,b,outer,0));
}
static void stop(int reason)
{
 struct dc9_owner o={0};
 token b=dc9_bind(&o,1,0), a=dc9_probe_begin(&o,b);
 token outer=dc9_debug_begin(&o,b,a), parent=dc9_debug_get(&o,b,outer,DC9_PARENT_PM);
 token g=dc9_debug_next(&o,b,outer,42);
 assert(outer && parent && g && dc9_generation_invalidate(&o,b,g));
 assert(dc9_debug_drop(&o,b,outer,g));
 if(reason==0) assert(dc9_withdraw(&o,b,0));
 if(reason==1) o.serial=~0ULL;
 if(reason==2) {
  assert(!dc9_debug_done(&o,b,outer,-1));
  assert(!dc9_debug_done(&o,b,outer,0));
 }
 assert(!dc9_debug_next(&o,b,outer,42));
 assert(dc9_probe_put(&o,b,parent,0));
 assert(dc9_probe_failed(&o,b,a) && dc9_probe_tail(&o,b,a));
 if(reason==2) assert(!dc9_debug_done(&o,b,outer,0));
 else assert(dc9_debug_done(&o,b,outer,0));
}
static void second_failure(void)
{
 struct dc9_owner o={0};
 token b=dc9_bind(&o,1,0),a=dc9_probe_begin(&o,b);
 token outer=dc9_debug_begin(&o,b,a);
 token p=dc9_debug_get(&o,b,outer,DC9_PARENT_PM);
 token g=dc9_debug_next(&o,b,outer,42);
 assert(p && g && !dc9_generation_allocate(&o,b,a,42));
 assert(!dc9_generation_commit(&o,b,a,g));
 assert(!dc9_generation_get(&o,b,g,DC9_SUPPLIER_PM));
 assert(dc9_generation_invalidate(&o,b,g));
 assert(dc9_debug_drop(&o,b,outer,g));
 token next=dc9_debug_next(&o,b,outer,42);
 assert(next && next!=g && !dc9_generation_commit(&o,b,a,g));
 assert(dc9_generation_invalidate(&o,b,next));
 assert(dc9_debug_drop(&o,b,outer,next));
 assert(!dc9_debug_next(&o,b,outer,42));
 assert(!dc9_debug_done(&o,b,outer,0));
 assert(dc9_probe_put(&o,b,p,0));
 assert(dc9_probe_failed(&o,b,a) && dc9_probe_tail(&o,b,a));
 assert(dc9_debug_done(&o,b,outer,0));
}
int main(void)
{
 inner_success();child_block();second_failure();for(int i=0;i<3;i++)stop(i);
 puts("PASS 6 debug schedules: distinct inner identities, child cleanup, second failure, withdrawal, exhaustion and uncertainty");
 return 0;
}
