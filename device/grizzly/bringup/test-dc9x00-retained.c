// SPDX-License-Identifier: GPL-2.0-only
#include "dc9x00-generation-model.h"
#include "test-dc9x00-fence.h"
#ifdef NDEBUG
#error "Retained resource tests require assertions"
#endif
typedef unsigned long long token;

/* Exhaustive phase refusal matrix, including accounting-only invalidation. */
static void phases(enum dc9_attachment_phase phase, int invalid)
{
	struct dc9_owner o={0};
	token b=dc9_bind(&o,1,0), a=dc9_probe_begin(&o,b);
	token g=dc9_generation_allocate(&o,b,a,1);
	token l=dc9_link_begin(&o,b,a,2);
	token d=dc9_attach_begin(&o,b,a,3,0);
	assert(g && l && d && dc9_link_event(&o,b,l,DC9_LINK_USER));
	assert(dc9_generation_commit(&o,b,a,g));
	if(invalid) assert(dc9_generation_invalidate(&o,b,g));
	/* Inject a state solely to prove the transfer guard covers every phase. */
	for(int i=0;i<3;i++)if(o.probe.domains[i].id==d)o.probe.domains[i].phase=phase;
	int eligible=phase==DC9_MEMBER || phase==DC9_SETTLED;
	assert(!!dc9_generation_transfer(&o,b,g)==eligible);
	if(!eligible) {
		assert(!o.probe.links[0].generation);
		assert(!dc9_generation_tail(&o,b,a,g));
		return;
	}
	assert(!dc9_generation_transfer(&o,b,g));
	assert(dc9_generation_tail(&o,b,a,g));
	assert(!!dc9_probing(&o)==!!invalid);
	assert(!dc9_generation_retire(&o,b,g));
	if(!invalid) assert(dc9_generation_invalidate(&o,b,g));
	assert(dc9_probing(&o));
	assert(dc9_link_event(&o,b,l,DC9_DROP_USER));
	token c=dc9_link_event(&o,b,l,DC9_WORKER_DONE);
	assert(c && !dc9_generation_retire(&o,b,g));
	assert(dc9_produced(&o,b,c,0));
	assert(dc9_domain_event(&o,b,d,DC9_UNLINKED));
	c=dc9_domain_event(&o,b,d,DC9_DETACH_TAIL);
	assert(c && !dc9_generation_retire(&o,b,g));
	assert(dc9_produced(&o,b,c,0));
	assert(dc9_generation_retire(&o,b,g));
	assert(dc9_withdraw(&o,b,0));fence_all(&o,b);
}
static void atomic(void)
{
	struct dc9_owner o={0};
	token b=dc9_bind(&o,1,0),a=dc9_probe_begin(&o,b);
	token g=dc9_generation_allocate(&o,b,a,1);
	token x=dc9_link_begin(&o,b,a,10),y=dc9_link_begin(&o,b,a,10);
	assert(x && y && dc9_link_event(&o,b,x,DC9_LINK_USER));
	assert(dc9_generation_commit(&o,b,a,g));
	assert(!dc9_generation_transfer(&o,b,g) && !o.probe.links[0].generation);
	assert(dc9_link_event(&o,b,y,DC9_LINK_USER));
	token p=dc9_generation_get(&o,b,g,DC9_PARENT_PM);
	assert(p && !dc9_generation_transfer(&o,b,g));
	assert(dc9_probe_put(&o,b,p,0));
	struct dc9_owner copied=o;
	assert(!dc9_generation_transfer(&copied,b,g));
	assert(!dc9_generation_transfer(&o,b+1,g));
	assert(!dc9_generation_transfer(&o,b,g+1));
	assert(dc9_generation_transfer(&o,b,g));
	assert(dc9_generation_tail(&o,b,a,g) && !dc9_probing(&o));
	assert(dc9_generation_invalidate(&o,b,g));
	assert(dc9_link_event(&o,b,x,DC9_DROP_USER));
	assert(!dc9_link_event(&o,b,x,DC9_WORKER_DONE));
	assert(dc9_link_event(&o,b,y,DC9_DROP_USER));
	token c=dc9_link_event(&o,b,y,DC9_WORKER_DONE);
	assert(c && !o.probe.links[0].id && !o.probe.links[1].id);
	assert(!dc9_generation_retire(&o,b,g) && dc9_produced(&o,b,c,0));
	assert(dc9_generation_retire(&o,b,g));
}
static void cleanup_before_tail(void)
{
	struct dc9_owner o={0};
	token b=dc9_bind(&o,1,0),a=dc9_probe_begin(&o,b);
	token g=dc9_generation_allocate(&o,b,a,1);
	token d=dc9_attach_begin(&o,b,a,3,0);
	token c=dc9_domain_event(&o,b,d,DC9_ADDED);
	assert(c && dc9_produced(&o,b,c,0));
	assert(dc9_generation_commit(&o,b,a,g));
	assert(dc9_generation_transfer(&o,b,g));
	assert(dc9_generation_invalidate(&o,b,g));
	assert(dc9_domain_event(&o,b,d,DC9_UNLINKED));
	assert(dc9_generation_tail(&o,b,a,g));
	assert(!dc9_generation_retire(&o,b,g));
	c=dc9_domain_event(&o,b,d,DC9_DETACH_TAIL);
	assert(c && !dc9_generation_retire(&o,b,g));
	assert(dc9_produced(&o,b,c,0) && dc9_generation_retire(&o,b,g));
}
int main(void)
{
	for(int p=DC9_ATTACHING;p<=DC9_ROLLBACK;p++)
		for(int i=0;i<2;i++)phases(p,i);
	atomic();cleanup_before_tail();
	return 0;
}
