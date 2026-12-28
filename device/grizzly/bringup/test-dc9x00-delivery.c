// SPDX-License-Identifier: GPL-2.0-only
#include "dc9x00-wake-model.h"
#include "dc9x00-registry-model.h"
#include "test-dc9x00-fence.h"
#ifdef NDEBUG
#error "Delivery integration requires assertions"
#endif
typedef unsigned long long token;

/* Driver enrollment precedes every original scheduling/probe effect.
 * Wake publication may return after its run, but cannot retire early.
 */
static void integration(int early)
{
	struct dc9_registry registry={0};
	struct dc9_owner o={0};
	struct dc9_wake wake={0};
	token epoch=dc9_registry_open(&registry,7),b=dc9_bind(&o,1,0);
	token admission=dc9_registry_admit(&registry,epoch,&o,b);
	token cb,issuer=dc9_schedule(&o,b,0,&cb);
	assert(admission && issuer && dc9_callback_enter(&o,b,cb));
	token a=dc9_callback_start(&o,b,cb),outer=dc9_debug_begin(&o,b,a);
	token parent=dc9_debug_get(&o,b,outer,DC9_PARENT_PM);
	token supplier=dc9_supplier_begin(&o,b,a,10);
	assert(parent && supplier && dc9_supplier_got(&o,b,supplier));
	token first=dc9_debug_next(&o,b,outer,42);
	assert(first && dc9_generation_invalidate(&o,b,first));
	token c=dc9_registry_cont_reserve(&registry,epoch,admission,outer,cb,1);
	assert(c && dc9_cont_publish(&o,b,c,1));
	token worker=dc9_cont_claim(&o,b,c);
	assert(worker && dc9_wake_init(&wake,&o,b,c));
	assert(dc9_wake_transfer(&wake) && dc9_wake_return(&wake));
	assert(!dc9_cont_resume(&o,b,c,worker));
	token publication=dc9_wake_publish(&wake);
	assert(publication);
	if(!early)assert(dc9_wake_published(&wake,publication,DC9_WAKE_NEW));
	token run=dc9_wake_run(&wake,publication);
	assert(run && dc9_wake_ready(&wake,run));
	token second=dc9_cont_resume(&o,b,c,worker);
	assert(second && second!=first && dc9_generation_commit(&o,b,a,second));
	token reader=dc9_cont_supplier_reader(&o,b,c,worker,supplier);
	assert(reader && dc9_cont_supplier_caller(&o,b,c,worker,supplier,reader));
	token child=dc9_cont_supplier_balanced(&o,b,c,worker,supplier,0);
	assert(child && dc9_cont_supplier_reader_done(&o,b,c,worker,supplier,reader));
	assert(dc9_cont_receipt(&o,b,c,supplier) && dc9_supplier_retire(&o,b,supplier));
	assert(dc9_produced(&o,b,child,0) && dc9_cont_parent_put(&o,b,c,worker,0));
	assert(dc9_generation_tail(&o,b,a,second));
	assert(!dc9_cont_complete(&o,b,c,worker,1));
	assert(dc9_wake_end(&wake,run));
	if(early) {
		assert(!dc9_wake_release(&wake));
		assert(dc9_wake_published(&wake,publication,DC9_WAKE_NEW));
	}
	assert(dc9_wake_close(&wake));
	publication=dc9_wake_publish(&wake);
	assert(publication && dc9_wake_published(&wake,publication,DC9_WAKE_NEW));
	run=dc9_wake_run(&wake,publication);
	assert(run && !dc9_wake_ready(&wake,run));
	assert(!dc9_cont_resume(&o,b,c,worker));
	assert(dc9_wake_end(&wake,run) && dc9_wake_drained(&wake));
	assert(!dc9_cont_complete(&o,b,c,worker,1));
	assert(dc9_wake_release(&wake) && dc9_cont_complete(&o,b,c,worker,1));
	assert(dc9_registry_close(&registry,epoch));
	token ownerid=dc9_registry_owner_id(&registry,epoch,&o,b);
	assert(dc9_registry_snapshot(&registry,epoch,ownerid));
	assert(!dc9_registry_snapshot(&registry,epoch,ownerid));
	assert(dc9_cont_close(&o,b) && dc9_registry_owner_closed(&registry,epoch,ownerid));
	assert(!dc9_registry_owner_ack(&registry,epoch,ownerid));
	assert(dc9_schedule_done(&o,b,issuer,1));
	assert(dc9_registry_owner_ack(&registry,epoch,ownerid));
	assert(!dc9_registry_drained(&registry,epoch));
	assert(dc9_generation_invalidate(&o,b,second));
	assert(dc9_generation_retire(&o,b,second));
	assert(!dc9_fence_begin(&o,b,DC9_LINK));
	assert(dc9_registry_issuer_done(&registry,epoch,admission,0));
	assert(dc9_registry_drained(&registry,epoch));
	assert(dc9_registry_retire(&registry,epoch));
	assert(!o.registry_hold && !o.wake_hold && !o.wake_run);
	fence_all(&o,b);
}
static void unregister_pending(void)
{
	struct dc9_registry registry={0};
	struct dc9_owner o={0};
	struct dc9_wake wake={0};
	token epoch=dc9_registry_open(&registry,7),b=dc9_bind(&o,1,0);
	token admission=dc9_registry_admit(&registry,epoch,&o,b),cb;
	token issuer=dc9_schedule(&o,b,0,&cb);
	assert(admission && issuer && dc9_callback_enter(&o,b,cb));
	token a=dc9_callback_start(&o,b,cb),outer=dc9_debug_begin(&o,b,a);
	token inner=dc9_debug_next(&o,b,outer,42);
	assert(inner && dc9_generation_invalidate(&o,b,inner));
	token c=dc9_registry_cont_reserve(&registry,epoch,admission,outer,cb,1);
	assert(c && dc9_cont_publish(&o,b,c,1));
	token worker=dc9_cont_claim(&o,b,c);
	assert(worker && dc9_wake_init(&wake,&o,b,c));
	assert(dc9_wake_transfer(&wake) && dc9_wake_return(&wake));
	token p=dc9_wake_publish(&wake);
	assert(p && dc9_wake_published(&wake,p,DC9_WAKE_NEW));
	assert(dc9_registry_close(&registry,epoch));
	token ownerid=dc9_registry_owner_id(&registry,epoch,&o,b);
	assert(!dc9_registry_close_owner_delivery(&registry,epoch,ownerid,0));
	assert(dc9_registry_close_owner_delivery(&registry,epoch,ownerid,&wake));
	assert(!dc9_registry_owner_ack(&registry,epoch,ownerid));
	token q=dc9_wake_publish(&wake);
	assert(q && dc9_wake_published(&wake,q,DC9_WAKE_COALESCED));
	token run=dc9_wake_run(&wake,p);
	assert(run && !dc9_wake_ready(&wake,run));
	assert(!dc9_cont_resume(&o,b,c,worker));
	assert(dc9_cont_unwind(&o,b,c,worker) && dc9_cont_drop(&o,b,c,worker));
	assert(dc9_probe_failed(&o,b,a) && dc9_probe_tail(&o,b,a));
	assert(dc9_wake_end(&wake,run) && dc9_wake_release(&wake));
	assert(dc9_cont_complete(&o,b,c,worker,1));
	assert(!dc9_registry_owner_ack(&registry,epoch,ownerid));
	assert(dc9_schedule_done(&o,b,issuer,1));
	assert(dc9_registry_owner_ack(&registry,epoch,ownerid));
	assert(!dc9_registry_drained(&registry,epoch));
	assert(dc9_registry_issuer_done(&registry,epoch,admission,0));
	assert(dc9_registry_retire(&registry,epoch));fence_all(&o,b);
}
int main(void)
{
	integration(0);integration(1);unregister_pending();
	return 0;
}
