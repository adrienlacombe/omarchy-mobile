// SPDX-License-Identifier: GPL-2.0-only
#include "dc9x00-supplier-model.h"
#include <assert.h>
#include <stdio.h>
#ifdef NDEBUG
#error "Supplier ownership tests require assertions"
#endif
typedef unsigned long long token;
static void ack(struct dc9_owner *o,token b,token child){assert(child && dc9_produced(o,b,child,0));}
static void caller_path(void)
{
 struct dc9_owner o={0}; token b=dc9_bind(&o,1,0),a=dc9_probe_begin(&o,b);
 token id=dc9_supplier_begin(&o,b,a,10); assert(id);
 struct dc9_owner copy=o;
 assert(!dc9_supplier_got(&copy,b,id));
 assert(!dc9_supplier_got(&o,b+1,id));
 assert(dc9_supplier_got(&o,b,id) && !dc9_supplier_got(&o,b,id));
 token r=dc9_supplier_reader(&o,b,id);assert(r);
 assert(!dc9_supplier_caller(&o,b,id,r+1));
 assert(dc9_supplier_caller(&o,b,id,r));
 assert(!dc9_supplier_caller(&o,b,id,r));
 assert(!dc9_supplier_worker(&o,b,id));
 ack(&o,b,dc9_supplier_balanced(&o,b,id,0));
 assert(!dc9_supplier_balanced(&o,b,id,0));
 assert(!dc9_supplier_retire(&o,b,id));
 assert(dc9_supplier_reader_done(&o,b,id,r));
 assert(!dc9_supplier_reader_done(&o,b,id,r));
 assert(dc9_supplier_retire(&o,b,id));
 assert(!dc9_supplier_got(&o,b,id));
}
static void release_path(int unlink_during_get,int captured)
{
 struct dc9_owner o={0}; token b=dc9_bind(&o,1,0),a=dc9_probe_begin(&o,b);
 token id=dc9_supplier_begin(&o,b,a,10);assert(id);
 if(unlink_during_get){assert(dc9_supplier_unlink(&o,b,id));assert(!dc9_supplier_release(&o,b,id));}
 assert(dc9_supplier_got(&o,b,id));
 token r=captured?dc9_supplier_reader(&o,b,id):0;
 if(!unlink_during_get)assert(dc9_supplier_unlink(&o,b,id));
 assert(!dc9_supplier_unlink(&o,b,id));
 if(captured){assert(r && !dc9_supplier_release(&o,b,id));assert(dc9_supplier_reader_done(&o,b,id,r));}
 assert(!dc9_supplier_retire(&o,b,id));
 assert(dc9_supplier_release(&o,b,id));
 assert(!dc9_supplier_release(&o,b,id));
 assert(dc9_supplier_worker(&o,b,id));
 assert(!dc9_supplier_worker(&o,b,id));
 ack(&o,b,dc9_supplier_balanced(&o,b,id,0));
 ack(&o,b,dc9_supplier_released(&o,b,id,0));
 assert(!dc9_supplier_released(&o,b,id,0));
 assert(dc9_supplier_retire(&o,b,id));
}
static void raced_caller(int claim_before_unlink)
{
 struct dc9_owner o={0};token b=dc9_bind(&o,1,0),a=dc9_probe_begin(&o,b);
 token id=dc9_supplier_begin(&o,b,a,10);assert(id&&dc9_supplier_got(&o,b,id));
 token r=dc9_supplier_reader(&o,b,id);assert(r);
 if(claim_before_unlink)assert(dc9_supplier_caller(&o,b,id,r));
 assert(dc9_supplier_unlink(&o,b,id));
 if(!claim_before_unlink)assert(dc9_supplier_caller(&o,b,id,r));
 assert(!dc9_supplier_release(&o,b,id));
 assert(!dc9_supplier_reader_done(&o,b,id,r));
 assert(!dc9_supplier_release(&o,b,id));
 ack(&o,b,dc9_supplier_balanced(&o,b,id,0));
 assert(dc9_supplier_reader_done(&o,b,id,r));
 assert(dc9_supplier_release(&o,b,id));
 assert(!dc9_supplier_worker(&o,b,id));
 ack(&o,b,dc9_supplier_released(&o,b,id,0));
 assert(dc9_supplier_retire(&o,b,id));
}
static void replacement(void)
{
 struct dc9_owner o={0}; token b=dc9_bind(&o,1,0),a=dc9_probe_begin(&o,b);
 token old=dc9_supplier_begin(&o,b,a,10);assert(old&&dc9_supplier_got(&o,b,old));
 assert(!dc9_supplier_begin(&o,b,a,10));
 assert(dc9_supplier_unlink(&o,b,old));
 assert(!dc9_supplier_begin(&o,b,a,10));
 token fresh=dc9_supplier_begin(&o,b,a,11);
 assert(fresh&&fresh!=old&&dc9_supplier_got(&o,b,fresh));
 assert(!dc9_supplier_begin(&o,b,a,12));
 assert(dc9_supplier_release(&o,b,old)&&dc9_supplier_worker(&o,b,old));
 ack(&o,b,dc9_supplier_balanced(&o,b,old,0));
 ack(&o,b,dc9_supplier_released(&o,b,old,0));
 assert(dc9_supplier_retire(&o,b,old));
 token r=dc9_supplier_reader(&o,b,fresh);assert(r);
 assert(!dc9_supplier_caller(&o,b,old,r));
 assert(dc9_supplier_caller(&o,b,fresh,r));
 ack(&o,b,dc9_supplier_balanced(&o,b,fresh,0));
 assert(dc9_supplier_reader_done(&o,b,fresh,r));
 assert(dc9_supplier_retire(&o,b,fresh));
}
static void uncertainty(int release_error)
{
 struct dc9_owner o={0}; token b=dc9_bind(&o,1,0),a=dc9_probe_begin(&o,b);
 token id=dc9_supplier_begin(&o,b,a,10);assert(id&&dc9_supplier_got(&o,b,id));
 assert(dc9_supplier_unlink(&o,b,id)&&dc9_supplier_release(&o,b,id));
 assert(dc9_supplier_worker(&o,b,id));
 if(release_error){ack(&o,b,dc9_supplier_balanced(&o,b,id,0));assert(!dc9_supplier_released(&o,b,id,-1));assert(!dc9_supplier_released(&o,b,id,0));}
 else {assert(!dc9_supplier_balanced(&o,b,id,-1));assert(!dc9_supplier_balanced(&o,b,id,0));}
 assert(o.blocked&&!dc9_supplier_retire(&o,b,id));
}
static void exhaustion(void)
{
 struct dc9_owner o={0};token b=dc9_bind(&o,1,0),a=dc9_probe_begin(&o,b);o.serial=~0ULL;
 assert(!dc9_supplier_begin(&o,b,a,10));
}
static void unknown_get(void)
{
 struct dc9_owner o={0};token b=dc9_bind(&o,1,0),a=dc9_probe_begin(&o,b);
 token id=dc9_supplier_begin(&o,b,a,10);assert(id);
 assert(dc9_supplier_unknown(&o,b,id));
 assert(!dc9_supplier_unknown(&o,b,id));
 assert(!dc9_supplier_got(&o,b,id)&&!dc9_supplier_unlink(&o,b,id));
 assert(!dc9_supplier_retire(&o,b,id)&&o.blocked);
}
static void debug_survivor(void)
{
 struct dc9_owner o={0};token b=dc9_bind(&o,1,0),a=dc9_probe_begin(&o,b);
 token outer=dc9_debug_begin(&o,b,a),id=dc9_supplier_begin(&o,b,a,10);
 assert(outer&&id&&dc9_supplier_got(&o,b,id));
 token first=dc9_debug_next(&o,b,outer,42);assert(first);
 assert(dc9_generation_invalidate(&o,b,first));
 token r=dc9_supplier_reader(&o,b,id);assert(r);
 assert(!dc9_debug_drop(&o,b,outer,first));
 assert(dc9_supplier_reader_done(&o,b,id,r));
 assert(dc9_debug_drop(&o,b,outer,first));
 token next=dc9_debug_next(&o,b,outer,42);assert(next&&next!=first);
 assert(dc9_generation_invalidate(&o,b,next)&&dc9_debug_drop(&o,b,outer,next));
 r=dc9_supplier_reader(&o,b,id);assert(r&&dc9_supplier_caller(&o,b,id,r));
 ack(&o,b,dc9_supplier_balanced(&o,b,id,0));
 assert(dc9_supplier_reader_done(&o,b,id,r)&&dc9_supplier_retire(&o,b,id));
 assert(dc9_probe_failed(&o,b,a)&&dc9_probe_tail(&o,b,a)&&dc9_debug_done(&o,b,outer,0));
}
static void outer_debug(void)
{
 struct dc9_owner o={0};
 token b=dc9_bind(&o,1,0),a=dc9_probe_begin(&o,b);
 token outer=dc9_debug_begin(&o,b,a);
 token id=dc9_supplier_begin(&o,b,a,10);
 assert(outer && id && dc9_supplier_got(&o,b,id));
 token p=dc9_debug_get(&o,b,outer,DC9_PARENT_PM);
 token g=dc9_debug_next(&o,b,outer,42);
 assert(p && g && dc9_generation_invalidate(&o,b,g));
 assert(dc9_debug_drop(&o,b,outer,g));
 token next=dc9_debug_next(&o,b,outer,42);
 assert(next && next!=g && dc9_generation_commit(&o,b,a,next));
 assert(dc9_probe_put(&o,b,p,0));
 assert(!dc9_generation_tail(&o,b,a,next));
 token r=dc9_supplier_reader(&o,b,id);
 assert(r && dc9_supplier_caller(&o,b,id,r));
 token child=dc9_supplier_balanced(&o,b,id,0);
 assert(child && dc9_supplier_reader_done(&o,b,id,r));
 assert(dc9_supplier_retire(&o,b,id));
 assert(!dc9_generation_tail(&o,b,a,next));
 assert(dc9_produced(&o,b,child,0));
 assert(dc9_generation_tail(&o,b,a,next));
 assert(dc9_debug_done(&o,b,outer,0));
}
int main(void)
{
 outer_debug();caller_path();release_path(0,0);release_path(1,0);release_path(0,1);
 raced_caller(0);raced_caller(1);replacement();uncertainty(0);uncertainty(1);exhaustion();unknown_get();debug_survivor();
 puts("PASS supplier ownership schedules: caller/release ownership, SRCU ordering, replacement, uncertainty and exhaustion");return 0;
}
