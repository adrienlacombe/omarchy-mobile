// SPDX-License-Identifier: GPL-2.0-only
#include "dc9x00-generation-model.h"
#include <assert.h>
#include <stdio.h>

#ifdef NDEBUG
#error "Generation tests require assertions"
#endif
typedef unsigned long long token;
static void failed_reprobe(void)
{
 struct dc9_owner o={0};
 token b=dc9_bind(&o,1,0), a=dc9_probe_begin(&o,b);
 token g=dc9_generation_allocate(&o,b,a,42);
 assert(g && !dc9_generation_allocate(&o,b,a,42));
 struct dc9_owner copied=o;
 assert(!dc9_generation_commit(&copied,b,a,g));
 assert(!dc9_generation_commit(&o,b,a+1,g));
 assert(dc9_generation_invalidate(&o,b,g));
 assert(!dc9_generation_commit(&o,b,a,g));
 assert(!dc9_generation_retire(&o,b,g));
 assert(dc9_probe_failed(&o,b,a) && dc9_probe_tail(&o,b,a));
 assert(dc9_generation_retire(&o,b,g));
 a=dc9_probe_begin(&o,b);
 token fresh=dc9_generation_allocate(&o,b,a,42);
 assert(fresh && fresh!=g);
 assert(!dc9_generation_commit(&o,b,a,g));
 assert(dc9_generation_commit(&o,b,a,fresh));
 assert(dc9_generation_tail(&o,b,a,fresh));
 assert(!dc9_generation_retire(&o,b,fresh));
}
static void teardown(void)
{
 struct dc9_owner o={0};
 token b=dc9_bind(&o,1,0), a=dc9_probe_begin(&o,b);
 token g=dc9_generation_allocate(&o,b,a,42);
 assert(g && !dc9_generation_get(&o,b,g+1,DC9_PARENT_PM));
 token pm=dc9_generation_get(&o,b,g,DC9_PARENT_PM);
 assert(pm && dc9_generation_commit(&o,b,a,g));
 assert(!dc9_generation_tail(&o,b,a,g));
 assert(dc9_probe_put(&o,b,pm,0));
 assert(dc9_generation_tail(&o,b,a,g));
 assert(!dc9_generation_teardown(&o,b,g));
 assert(dc9_withdraw(&o,b,0));
 token t=dc9_generation_teardown(&o,b,g), p=dc9_teardown_get(&o,b,t);
 assert(t && p && dc9_teardown_got(&o,b,t,p));
 assert(dc9_generation_invalidate(&o,b,g));
 assert(!dc9_generation_retire(&o,b,g));
 assert(!dc9_probe_begin(&o,b));
 assert(!dc9_generation_allocate(&o,b,a,42));
 assert(dc9_generation_check(&o,b,t));
 assert(dc9_teardown_put(&o,b,t,p));
 token child=dc9_teardown_balanced(&o,b,t,p,0);
 assert(child && !dc9_generation_remove(&o,b,t));
 assert(dc9_teardown_done(&o,b,t,0));
 assert(!dc9_generation_retire(&o,b,g));
 assert(dc9_produced(&o,b,child,0));
 assert(dc9_generation_retire(&o,b,g));
 assert(!dc9_generation_teardown(&o,b,g));
}
static void direct_bind(void)
{
 struct dc9_owner o={0};
 token b=dc9_bind(&o,1,0), a=dc9_probe_begin(&o,b);
 token g=dc9_generation_allocate(&o,b,a,99);
 assert(g && !dc9_generation_get(&o,b,g+1,DC9_PARENT_PM));
 token pm=dc9_generation_get(&o,b,g,DC9_PARENT_PM);
 assert(pm && dc9_generation_commit(&o,b,a,g));
 assert(!dc9_generation_tail(&o,b,a,g));
 assert(dc9_probe_put(&o,b,pm,0));
 assert(!dc9_generation_commit(&o,b,a,g));
 assert(dc9_generation_tail(&o,b,a,g));
 assert(dc9_withdraw(&o,b,0));
 token t=dc9_generation_teardown(&o,b,g), p=dc9_teardown_get(&o,b,t);
 assert(t && p && dc9_teardown_got(&o,b,t,p));
 assert(dc9_generation_check(&o,b,t));
 assert(dc9_teardown_put(&o,b,t,p));
 token child=dc9_teardown_balanced(&o,b,t,p,0);
 assert(child && dc9_generation_remove(&o,b,t));
 assert(dc9_generation_invalidate(&o,b,g));
 assert(!dc9_generation_remove(&o,b,t));
 assert(!dc9_generation_retire(&o,b,g));
 assert(dc9_teardown_done(&o,b,t,0));
 assert(dc9_produced(&o,b,child,0));
 assert(dc9_generation_retire(&o,b,g));
 assert(!dc9_generation_invalidate(&o,b,g));
}
static void exhaust(void)
{
 struct dc9_owner o={0};
 token b=dc9_bind(&o,1,0),a=dc9_probe_begin(&o,b);
 o.serial=~0ULL;
 assert(!dc9_generation_allocate(&o,b,a,42));
}
static void invalidated_success_tail(void)
{
 struct dc9_owner o={0};
 token b=dc9_bind(&o,1,0), a=dc9_probe_begin(&o,b);
 token g=dc9_generation_allocate(&o,b,a,42);
 assert(g && !dc9_generation_get(&o,b,g+1,DC9_PARENT_PM));
 token pm=dc9_generation_get(&o,b,g,DC9_PARENT_PM);
 assert(pm && dc9_generation_commit(&o,b,a,g));
 assert(!dc9_generation_tail(&o,b,a,g));
 assert(dc9_probe_put(&o,b,pm,0));
 assert(!dc9_probe_failed(&o,b,a));
 assert(dc9_generation_invalidate(&o,b,g));
 assert(!dc9_probe_failed(&o,b,a));
 assert(!dc9_generation_retire(&o,b,g));
 assert(dc9_generation_tail(&o,b,a,g));
 assert(!dc9_generation_tail(&o,b,a,g));
 assert(dc9_generation_retire(&o,b,g));
}
int main(void)
{
 failed_reprobe();teardown();direct_bind();exhaust();invalidated_success_tail();
 puts("PASS 5 generation scenarios: failed re-probe, stale teardown, direct bind exhaustion and invalidated success tail");
 return 0;
}
