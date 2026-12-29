// SPDX-License-Identifier: GPL-2.0-only
#include "dc9x00-registration-model.h"
#include <assert.h>
#include <stdio.h>
#ifdef NDEBUG
#error "Cleanup schedules require assertions"
#endif

typedef unsigned long long token;
struct fixture {
	struct dc9_registry r, contender;
	struct dc9_names table;
	struct dc9_registration a;
	struct dc9_rollback rb;
	token e, n, id, other;
};

static void begin(struct fixture *v,enum dc9_rollback_site site,int transient,int worker)
{
	v->e=dc9_registry_open(&v->r,8);
	if(!v->other)v->other=dc9_registry_open(&v->contender,9);
	token a=dc9_reg_begin(&v->a,&v->table,&v->r,v->e,1,"d/0");
	v->n=v->r.name_id;
	assert(a && dc9_reg_check(&v->a,a) && dc9_reg_checked(&v->a,a,0));
	assert(dc9_reg_dispatch(&v->a,a,1,"d/0"));
	token reader=0;
	if(transient || site>=DC9_RB_ATTACH) {
		assert(dc9_reg_expose(&v->a,a));
		if(transient)assert(dc9_reg_withdraw(&v->a,a));
		else {
			assert(dc9_reg_list(&v->a,a));
			reader=dc9_list_get(&v->r,v->e,0);
			assert(reader);
		}
	}
	if(worker)assert(dc9_reg_cancel(&v->a,a));
	v->id=dc9_reg_fail(&v->a,a,&v->rb,site,-EIO,worker);
	assert(v->id);
	if(worker) {
		assert(dc9_rollback_signal(&v->rb,v->id,v->rb.worker));
		assert(dc9_rollback_worker_done(&v->rb,v->id,v->rb.worker));
		assert(dc9_rollback_join(&v->rb,v->id,v->rb.worker));
	}
	assert(dc9_rollback_enter(&v->rb,v->id));
	assert(!dc9_name_withdraw(&v->r,v->e,v->n));
	if(site==DC9_RB_MODULE)assert(dc9_rollback_step(&v->rb,v->id,DC9_RB_DETACH));
	if(site>=DC9_RB_ATTACH) {
		assert(dc9_rollback_delist(&v->rb,v->id));
		assert(dc9_rollback_step(&v->rb,v->id,DC9_RB_DELIST));
		assert(dc9_rollback_terminal(&v->rb,v->id));
	}
	if(site==DC9_RB_GROUP) {
		assert(dc9_rollback_step(&v->rb,v->id,DC9_RB_DETACH));
		assert(dc9_rollback_step(&v->rb,v->id,DC9_RB_MODULEPUT));
	}
	assert(!dc9_cleanup_leave(&v->r,v->e,v->n));
	assert(!dc9_cleanup_free(&v->r,v->e,v->n));
	assert(!dc9_cleanup_tail(&v->r,v->e,v->n));
	if(site<DC9_RB_EARLY_KOBJ)return;
	/* Public lookup has drained. Published names are still in the kset. */
	assert(dc9_rollback_lookup_closed(&v->rb,v->id));
	if(reader) {
		assert(!dc9_rollback_preput(&v->rb,v->id));
		assert(dc9_list_put(&v->r,v->e,reader));
	}
	assert(dc9_rollback_preput(&v->rb,v->id));
	assert(!dc9_rollback_preput(&v->rb,v->id));
}

static void pending(struct fixture *v)
{
	int out=123;
	assert(!dc9_rollback_finish(&v->rb,v->id,&out) && out==123);
	assert(!dc9_registry_retire(&v->r,v->e));
	assert(!dc9_name_reserve(&v->table,&v->contender,v->other,1,"d!0"));
}

static void finish(struct fixture *v)
{
	int out=0;
	assert(dc9_rollback_finish(&v->rb,v->id,&out) && out==-EIO);
	assert(!dc9_rollback_finish(&v->rb,v->id,&out));
	assert(!dc9_cleanup_tail(&v->r,v->e,v->n));
}

/* Preserve each actor's own order. Bit i selects the cleanup actor. */
static void replay(struct fixture *v,enum dc9_rollback_site site,int transient,
	int worker,unsigned mask,int count)
{
	token stale_epoch=v->e,stale_name=v->n;
	begin(v,site,transient,worker);
	int cleanup=site>=DC9_RB_ATTACH ? 0 : 1;
	int caller=0;
	for(int i=0;i<count;i++) {
		pending(v);
		assert(!dc9_name_withdraw(&v->r,v->e,v->n));
		assert(!dc9_cleanup_leave(&v->r,stale_epoch,v->n));
		assert(!dc9_cleanup_free(&v->r,v->e,stale_name));
		assert(!dc9_cleanup_tail(&v->r,v->e,stale_name));
		if(cleanup!=0)assert(!dc9_cleanup_leave(&v->r,v->e,v->n));
		if(cleanup!=1)assert(!dc9_cleanup_free(&v->r,v->e,v->n));
		if(cleanup!=2)assert(!dc9_cleanup_tail(&v->r,v->e,v->n));
		if(mask&(1u<<i)) {
			switch(cleanup++) {
			case 0: assert(dc9_cleanup_leave(&v->r,v->e,v->n));break;
			case 1: assert(dc9_cleanup_free(&v->r,v->e,v->n));break;
			case 2: assert(dc9_cleanup_tail(&v->r,v->e,v->n));break;
			default: assert(0);
			}
		} else {
			if(!caller)assert(dc9_rollback_step(&v->rb,v->id,DC9_RB_KOBJ));
			else if(caller<=1+(site==DC9_RB_GROUP))
				assert(dc9_rollback_step(&v->rb,v->id,DC9_RB_BUSPUT));
			else assert(dc9_rollback_return(&v->rb,v->id,-EIO));
			caller++;
		}
	}
	assert(cleanup==3 && caller==3+(site==DC9_RB_GROUP));
	assert(!dc9_cleanup_tail(&v->r,v->e,v->n));
	finish(v);
}

static void uncertain(void)
{
	struct fixture v={0};
	begin(&v,DC9_RB_ATTACH,0,0);
	struct dc9_registry copy=v.r;
	assert(!dc9_cleanup_leave(&copy,v.e,v.n));
	assert(dc9_cleanup_leave(&v.r,v.e,v.n));
	assert(dc9_cleanup_free(&v.r,v.e,v.n));
	assert(dc9_rollback_step(&v.rb,v.id,DC9_RB_KOBJ));
	assert(dc9_rollback_step(&v.rb,v.id,DC9_RB_BUSPUT));
	assert(dc9_rollback_return(&v.rb,v.id,-EIO));
	pending(&v);
	assert(dc9_rollback_unknown(&v.rb,v.id));
	assert(!dc9_cleanup_tail(&v.r,v.e,v.n));
	pending(&v);
}

int main(void)
{
	struct fixture v={0};
	int total=0;
	for(int site=DC9_RB_EARLY_KOBJ;site<=DC9_RB_GROUP;site++)
	for(int transient=0;transient<=(site==DC9_RB_EARLY_KOBJ);transient++)
	for(int worker=0;worker<2;worker++) {
		int cleanup=2+(site>=DC9_RB_ATTACH);
		int count=cleanup+3+(site==DC9_RB_GROUP);
		for(unsigned mask=0;mask<(1u<<count);mask++) {
			int bits=0;
			for(unsigned m=mask;m;m>>=1)bits+=m&1;
			if(bits!=cleanup)continue;
			replay(&v,site,transient,worker,mask,count);
			total++;
		}
	}
	assert(total==190);
	uncertain();
	for(int site=DC9_RB_EARLY_NONE;site<=DC9_RB_EARLY_BUS;site++) {
		begin(&v,site,0,0);
		if(site==DC9_RB_EARLY_BUS)assert(dc9_rollback_step(&v.rb,v.id,DC9_RB_BUSPUT));
		assert(dc9_rollback_return(&v.rb,v.id,-EIO));
		finish(&v);
	}
	puts("PASS 190 rollback cleanup interleavings plus two uninitialized controls");
	return 0;
}
