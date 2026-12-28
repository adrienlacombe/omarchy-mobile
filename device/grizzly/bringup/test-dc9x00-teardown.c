// SPDX-License-Identifier: GPL-2.0-only
#include "dc9x00-teardown-model.h"
#include "test-dc9x00-fence.h"
#ifdef NDEBUG
#error "Teardown tests require assertions"
#endif
typedef unsigned long long token;

static void normal(int changed, int fence)
{
	struct dc9_owner o={0};
	token b=dc9_bind(&o,1,0), f=0, t, g, child;
	assert(!dc9_teardown_begin(&o,b,1));
	assert(dc9_withdraw(&o,b,0));
	if(fence) assert((f=dc9_fence_begin(&o,b,DC9_LINK)));
	t=dc9_teardown_begin(&o,b,1);
	assert(t && !dc9_teardown_begin(&o,b+1,1));
	assert(!dc9_teardown_done(&o,b,t,0));
	g=dc9_teardown_get(&o,b,t);
	assert(g && !dc9_teardown_get(&o,b,t));
	assert(!dc9_teardown_got(&o,b,t,g+1));
	assert(dc9_teardown_got(&o,b,t,g));
	assert(!dc9_teardown_put(&o,b,t,g));
	assert(dc9_teardown_check(&o,b,t,changed?2:1));
	assert(!dc9_teardown_check(&o,b,t,1));
	assert(dc9_teardown_put(&o,b,t,g));
	child=dc9_teardown_balanced(&o,b,t,g,0);
	assert(child && !dc9_teardown_balanced(&o,b,t,g,0));
	assert(!dc9_teardown_remove(&o,b,t,2));
	if(!changed) assert(dc9_teardown_remove(&o,b,t,1));
	else assert(!dc9_teardown_remove(&o,b,t,1));
	assert(dc9_teardown_done(&o,b,t,0));
	assert(!dc9_teardown_done(&o,b,t,0));
	if(f) assert(!dc9_fence_done(&o,b,DC9_LINK,f,0));
	f=dc9_fence_begin(&o,b,DC9_LINK);
	assert(f && dc9_fence_done(&o,b,DC9_LINK,f,0));
	assert(!dc9_fence_begin(&o,b,DC9_SUPPLIER));
	assert(dc9_produced(&o,b,child,0));
	for(int i=DC9_SUPPLIER;i<DC9_SOURCE_COUNT;i++) {
		f=dc9_fence_begin(&o,b,i);
		assert(f && dc9_fence_done(&o,b,i,f,0));
	}
	assert(dc9_seal(&o,b) && !dc9_teardown_begin(&o,b,1));
}
static void nested(void)
{
	struct dc9_owner o={0};
	token b=dc9_bind(&o,1,0), t[2],g[2],c[2];
	assert(dc9_withdraw(&o,b,0));
	for(int i=0;i<2;i++) {
		t[i]=dc9_teardown_begin(&o,b,1);
		g[i]=dc9_teardown_get(&o,b,t[i]);
		assert(t[i] && g[i] && dc9_teardown_got(&o,b,t[i],g[i]));
	}
	assert(!dc9_teardown_begin(&o,b,2));
	for(int i=1;i>=0;i--) {
		assert(dc9_teardown_check(&o,b,t[i],i?1:2));
		assert(dc9_teardown_put(&o,b,t[i],g[i]));
		assert((c[i]=dc9_teardown_balanced(&o,b,t[i],g[i],0)));
		assert(!!dc9_teardown_remove(&o,b,t[i],1)==!!i);
		assert(dc9_teardown_done(&o,b,t[i],0));
		if(i) assert(!dc9_fence_begin(&o,b,DC9_LINK));
	}
	for(int i=0;i<2;i++) assert(dc9_produced(&o,b,c[i],0));
	fence_all(&o,b);
}
static void uncertain(int tail)
{
	struct dc9_owner o={0};
	token b=dc9_bind(&o,1,0), t,g,c;
	assert(dc9_withdraw(&o,b,0));
	t=dc9_teardown_begin(&o,b,1);g=dc9_teardown_get(&o,b,t);
	assert(g && dc9_teardown_got(&o,b,t,g));
	assert(dc9_teardown_check(&o,b,t,2) && dc9_teardown_put(&o,b,t,g));
	if(tail) {
		c=dc9_teardown_balanced(&o,b,t,g,0);
		assert(c && !dc9_teardown_done(&o,b,t,-1));
		assert(!dc9_teardown_done(&o,b,t,0));
		assert(dc9_produced(&o,b,c,0));
	} else {
		assert(!dc9_teardown_balanced(&o,b,t,g,-1));
		assert(!dc9_teardown_balanced(&o,b,t,g,0));
	}
	assert(o.blocked && dc9_tearing_down(&o));
	assert(!dc9_fence_begin(&o,b,DC9_LINK));
}
int main(void)
{
	for(int i=0;i<2;i++)for(int j=0;j<2;j++)normal(i,j);
	nested();uncertain(0);uncertain(1);
	return 0;
}
