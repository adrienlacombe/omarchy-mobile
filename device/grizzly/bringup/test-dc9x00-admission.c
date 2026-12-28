// SPDX-License-Identifier: GPL-2.0-only
#include "dc9x00-admission-model.h"
#include "test-dc9x00-fence.h"
#ifdef NDEBUG
#error "Admission tests require assertions"
#endif
typedef unsigned long long token;

static void retry(int cut)
{
	struct dc9_owner o = {0};
	token b=dc9_bind(&o,1,0), a=dc9_probe_begin(&o,b), c, c2;
	token s=dc9_schedule(&o,b,a,&c), t=dc9_schedule(&o,b,a,&c2);
	assert(s && t && dc9_callback_enter(&o,b,c));
	assert(!dc9_callback_start(&o,b,c));
	token r=dc9_rescan_reserve(&o,b,c);
	assert(r && !dc9_callback_done(&o,b,c,0));
	assert(dc9_callback_enter(&o,b,c2) && !dc9_callback_start(&o,b,c2));
	assert(!dc9_rescan_reserve(&o,b,c2));
	assert(dc9_probe_failed(&o,b,a) && !dc9_retry_reserve(&o,b,a));
	if(cut==1) assert(dc9_withdraw(&o,b,0));
	if(cut==2) {
		assert(!dc9_retry_publish(&o,b,r,-1));
		assert(!dc9_retry_publish(&o,b,r,1) && o.probe.retry==r);
		return;
	}
	assert(dc9_retry_publish(&o,b,r,1));
	assert(!dc9_retry_claim(&o,b,r));
	assert(dc9_probe_tail(&o,b,a));
	assert(dc9_callback_done(&o,b,c,0) && dc9_callback_done(&o,b,c2,0));
	assert(dc9_schedule_done(&o,b,t,1) && !dc9_retry_claim(&o,b,r));
	assert(dc9_schedule_done(&o,b,s,1));
	if(cut==1) assert(dc9_retry_cancel(&o,b,r));
	else {
		token w=dc9_retry_claim(&o,b,r), next;
		assert(w && !dc9_retry_start(&o,b,r,w));
		if(cut==3) {
			assert(!dc9_rescan_start(&o,b,r,w,0));
			assert(!dc9_rescan_start(&o,b,r,w,1));
		} else if(cut==4) {
			assert(dc9_withdraw(&o,b,0));
			assert(!dc9_rescan_start(&o,b,r,w,1));
		} else {
			next=dc9_rescan_start(&o,b,r,w,1);
			assert(next && !dc9_schedule(&o,b,next,&c));
			token p=dc9_probe_get(&o,b,next,DC9_PARENT_PM);
			assert(p && dc9_probe_put(&o,b,p,0));
			assert(dc9_probe_failed(&o,b,next) && dc9_probe_tail(&o,b,next));
		}
		assert(dc9_worker_done(&o,b,w,0));
	}
	if(!o.withdrawing) assert(dc9_withdraw(&o,b,0));
	fence_all(&o,b);
}
static void gates(void)
{
	struct dc9_owner o={0};
	token b=dc9_bind(&o,1,0), g=dc9_gate_begin(&o,b,DC9_INTERFACE_REGISTER);
	token add=dc9_gate_begin(&o,b,DC9_BUS_ADD), a=dc9_gate_attempt(&o,b,add);
	assert(g && a && !dc9_gate_done(&o,b,add,0));
	token p=dc9_probe_get(&o,b,a,DC9_PARENT_PM);
	assert(p);
	token remove=dc9_gate_begin(&o,b,DC9_BUS_REMOVE), c=0;
	assert(remove && !dc9_probe_get(&o,b,a,DC9_SUPPLIER_PM));
	assert(!dc9_schedule(&o,b,a,&c));
	assert(dc9_probe_put(&o,b,p,0) && dc9_probe_failed(&o,b,a));
	assert(dc9_probe_tail(&o,b,a));
	token other=dc9_gate_begin(&o,b,DC9_DRIVER_REGISTER);
	assert(other && !dc9_gate_attempt(&o,b,other));
	assert(dc9_gate_done(&o,b,remove,0) && dc9_gate_done(&o,b,add,0));
	assert(!dc9_gate_attempt(&o,b,other) && dc9_gate_done(&o,b,other,0));
	assert(dc9_withdraw(&o,b,0) && !dc9_gate_begin(&o,b,DC9_BUS_ADD));
	assert(!dc9_fence_begin(&o,b,DC9_LINK) && dc9_gate_done(&o,b,g,0));
	token f=dc9_fence_begin(&o,b,DC9_LINK);
	remove=dc9_gate_begin(&o,b,DC9_BUS_REMOVE);
	assert(f && remove && dc9_gate_done(&o,b,remove,0));
	assert(!dc9_fence_done(&o,b,DC9_LINK,f,0));
	fence_all(&o,b);
	assert(!dc9_gate_begin(&o,b,DC9_BUS_REMOVE));
}
static void limits(void)
{
	struct dc9_owner o={0};
	token b=dc9_bind(&o,1,0), ids[4];
	for(int i=0;i<4;i++) assert((ids[i]=dc9_gate_begin(&o,b,DC9_BUS_ADD)));
	assert(!dc9_gate_begin(&o,b,DC9_BUS_ADD));
	assert(!dc9_gate_done(&o,b+1,ids[0],0));
	assert(!dc9_gate_done(&o,b,ids[0],-1));
	assert(!dc9_gate_done(&o,b,ids[0],0));
	for(int i=1;i<4;i++) assert(dc9_gate_done(&o,b,ids[i],0));
	assert(o.blocked && dc9_gate_pending(&o));
}
static void collision(void)
{
	struct dc9_owner o={0};
	token b=dc9_bind(&o,1,0), a=dc9_probe_begin(&o,b), c;
	token s=dc9_schedule(&o,b,a,&c);
	assert(s && dc9_callback_enter(&o,b,c) && !dc9_callback_start(&o,b,c));
	assert(dc9_probe_failed(&o,b,a));
	token r=dc9_retry_reserve(&o,b,a);
	assert(r && !dc9_rescan_reserve(&o,b,c));
	assert(dc9_retry_publish(&o,b,r,1) && dc9_probe_tail(&o,b,a));
	assert(dc9_callback_done(&o,b,c,0) && dc9_schedule_done(&o,b,s,1));
	assert(dc9_withdraw(&o,b,0) && dc9_retry_cancel(&o,b,r));
	fence_all(&o,b);
}
int main(void)
{
	for(int i=0;i<5;i++) retry(i);
	gates(); limits(); collision();
	return 0;
}
