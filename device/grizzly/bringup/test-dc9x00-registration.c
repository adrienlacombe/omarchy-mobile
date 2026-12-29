// SPDX-License-Identifier: GPL-2.0-only
#include "dc9x00-registration-model.h"
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#ifdef NDEBUG
#error "Registration schedules require assertions"
#endif

typedef unsigned long long token;
enum event { CHECK, RESULT, DISPATCH, EXPOSE, LIST, SUCCESS, CANCEL, COUNT };
struct fixture {
	struct dc9_names table;
	struct dc9_registry r,other;
	struct dc9_registration a;
	struct dc9_rollback rb;
	token e,f,id,n;
};

static void start(struct fixture *v)
{
	v->e=dc9_registry_open(&v->r,8);
	if(!v->f)v->f=dc9_registry_open(&v->other,9);
	v->id=dc9_reg_begin(&v->a,&v->table,&v->r,v->e,1,"d/0");
	v->n=v->r.name_id;
	assert(v->e && v->f && v->id && v->n);
}

static int apply(struct dc9_registration *a,token id,enum event ev)
{
	switch(ev) {
	case CHECK: return dc9_reg_check(a,id);
	case RESULT: return dc9_reg_checked(a,id,0);
	case DISPATCH: return dc9_reg_dispatch(a,id,1,"d/0");
	case EXPOSE: return dc9_reg_expose(a,id);
	case LIST: return dc9_reg_list(a,id);
	case SUCCESS: return dc9_reg_success(a,id);
	case CANCEL: return dc9_reg_cancel(a,id);
	default: assert(0); return 0;
	}
}

static void guarded(struct fixture *v)
{
	struct dc9_registration nested={0};
	assert(!dc9_reg_begin(&nested,&v->table,&v->other,v->f,1,"d!0"));
	assert(!dc9_lookup_begin(&v->r,v->e,v->n));
	assert(!dc9_registry_close(&v->r,v->e));
	assert(!dc9_registry_retire(&v->r,v->e));
	assert(!dc9_name_publish(&v->r,v->e,v->n));
	assert(!dc9_list_publish(&v->r,v->e));
	assert(!dc9_name_withdraw(&v->r,v->e,v->n));
	assert(!dc9_rollback_begin(&v->rb,&v->r,v->e,DC9_RB_EARLY_NONE,0,-EBUSY,0));
}

static void fail_early(struct fixture *v,int error,int delayed)
{
	token t=dc9_reg_fail(&v->a,v->id,&v->rb,DC9_RB_EARLY_NONE,error,delayed);
	assert(t && v->r.phase==DC9_REG_CLOSING);
	assert(!dc9_reg_fail(&v->a,v->id,&v->rb,DC9_RB_EARLY_NONE,error,delayed));
	if(delayed) {
		assert(dc9_rollback_signal(&v->rb,t,v->rb.worker));
		assert(dc9_rollback_worker_done(&v->rb,t,v->rb.worker));
		assert(dc9_rollback_join(&v->rb,t,v->rb.worker));
	}
	assert(dc9_rollback_enter(&v->rb,t));
	assert(dc9_rollback_return(&v->rb,t,error));
	assert(!dc9_name_reserve(&v->table,&v->other,v->f,1,"d!0"));
	int out=123;
	assert(dc9_rollback_finish(&v->rb,t,&out) && out==error);
	token old=v->id;
	start(v);
	assert(v->id!=old && !dc9_reg_check(&v->a,old));
}

/* Try each operation once in every order. Refused operations must not
 * advance the attempt. Then complete any outstanding ordered suffix. */
static void replay(const enum event *order)
{
	struct fixture v={0};
	start(&v);
	enum event next=CHECK;
	int canceled=0;
	for(int i=0;i<COUNT;i++) {
		enum event ev=order[i];
		int expected=ev==CANCEL ? next<=SUCCESS :
			ev==next && !(canceled && (ev==CHECK || ev==DISPATCH));
		if(next<=SUCCESS)guarded(&v);
		struct dc9_registration copy=v.a;
		assert(!apply(&copy,v.id,ev));
		assert(!apply(&v.a,0,ev));
		assert(apply(&v.a,v.id,ev)==expected);
		if(expected) {
			assert(!apply(&v.a,v.id,ev));
			if(ev==CANCEL)canceled=1;
			else next++;
		}
	}
	if(canceled && next<=DISPATCH) {
		if(next==RESULT) {
			assert(!dc9_reg_fail(&v.a,v.id,&v.rb,DC9_RB_EARLY_NONE,-ECANCELED,0));
			assert(dc9_reg_checked(&v.a,v.id,0));
		}
		fail_early(&v,-ECANCELED,1);
		return;
	}
	for(;next<=SUCCESS;next++) {
		guarded(&v);
		assert(apply(&v.a,v.id,next));
	}
	assert(v.r.phase==(canceled ? DC9_REG_CLOSING : DC9_REG_OPEN));
	assert(v.r.name_id==v.n && v.r.list==DC9_LIST_VISIBLE);
	assert(!dc9_reg_fail(&v.a,v.id,&v.rb,DC9_RB_ATTACH,-EIO,0));
	assert(!dc9_name_reserve(&v.table,&v.other,v.f,1,"d!0"));
	token q=dc9_lookup_begin(&v.r,v.e,v.n);
	assert(!!q==!canceled);
	if(q)assert(dc9_lookup_end(&v.r,v.e,v.n,q));
}

static int permute(enum event *order,int depth,unsigned used)
{
	if(depth==COUNT) { replay(order); return 1; }
	int n=0;
	for(int i=0;i<COUNT;i++)if(!(used&(1u<<i))) {
		order[depth]=i;
		n+=permute(order,depth+1,used|(1u<<i));
	}
	return n;
}

static void duplicate(int cancel)
{
	struct fixture v={0};
	start(&v);
	assert(dc9_reg_check(&v.a,v.id));
	if(cancel)assert(dc9_reg_cancel(&v.a,v.id));
	assert(dc9_reg_checked(&v.a,v.id,-EBUSY));
	assert(!dc9_reg_checked(&v.a,v.id,0));
	assert(!dc9_reg_dispatch(&v.a,v.id,1,"d/0"));
	assert(!dc9_reg_fail(&v.a,v.id,&v.rb,DC9_RB_EARLY_NONE,-ECANCELED,0));
	fail_early(&v,-EBUSY,cancel);
}

static void cancellation_error(void)
{
	struct fixture v={0};
	start(&v);
	assert(!dc9_reg_fail(&v.a,v.id,&v.rb,DC9_RB_EARLY_NONE,-ECANCELED,0));
	fail_early(&v,-EINVAL,0);
	assert(dc9_reg_check(&v.a,v.id));
	assert(!dc9_reg_checked(&v.a,v.id,1));
	assert(!dc9_reg_checked(&v.a,v.id,-4096));
	assert(dc9_reg_checked(&v.a,v.id,0));
	assert(!dc9_reg_fail(&v.a,v.id,&v.rb,DC9_RB_EARLY_NONE,-ECANCELED,0));
	assert(!dc9_reg_fail(&v.a,v.id,&v.rb,DC9_RB_EARLY_NONE,-EIO,0));
	assert(dc9_reg_cancel(&v.a,v.id));
	assert(!dc9_reg_fail(&v.a,v.id,&v.rb,DC9_RB_EARLY_NONE,-EIO,0));
	fail_early(&v,-ECANCELED,0);
}

static void identity(void)
{
	struct fixture v={0};
	start(&v);
	assert(dc9_reg_check(&v.a,v.id));
	assert(dc9_reg_checked(&v.a,v.id,0));
	assert(!dc9_reg_dispatch(&v.a,v.id,2,"d/0"));
	assert(!dc9_reg_dispatch(&v.a,v.id,1,"other"));
	assert(dc9_reg_unknown(&v.a,v.id));
	assert(v.r.uncertain && !dc9_reg_dispatch(&v.a,v.id,1,"d/0"));
	assert(!dc9_registry_retire(&v.r,v.e));
	assert(!dc9_name_reserve(&v.table,&v.other,v.f,1,"d!0"));
}

static void blocked_handoff(void)
{
	struct fixture v={0};
	start(&v);
	v.r.serial=~0ULL-2;
	for(int i=CHECK;i<=LIST;i++)assert(apply(&v.a,v.id,i));
	assert(!dc9_list_get(&v.r,v.e,0));
	assert(!dc9_reg_fail(&v.a,v.id,0,DC9_RB_ATTACH,-EIO,1));
	guarded(&v);
	assert(!dc9_reg_success(&v.a,v.id));
	assert(!dc9_reg_fail(&v.a,v.id,&v.rb,DC9_RB_MODULE,-EIO,1));
	assert(!dc9_reg_fail(&v.a,v.id,&v.rb,DC9_RB_ATTACH,-ENOMEM,1));
	assert(!dc9_reg_fail(&v.a,v.id,&v.rb,DC9_RB_ATTACH,-EIO,0));
	assert(dc9_reg_fail(&v.a,v.id,&v.rb,DC9_RB_ATTACH,-EIO,1));
	assert(v.rb.worker==~0ULL && v.rb.saved_error==-EIO);
}

static void transient(void)
{
	struct fixture v={0};
	start(&v);
	for(int i=CHECK;i<=EXPOSE;i++)assert(apply(&v.a,v.id,i));
	assert(dc9_reg_cancel(&v.a,v.id));
	assert(!dc9_reg_fail(&v.a,v.id,&v.rb,DC9_RB_EARLY_KOBJ,-EEXIST,0));
	assert(dc9_reg_withdraw(&v.a,v.id));
	assert(!dc9_reg_list(&v.a,v.id));
	assert(dc9_reg_fail(&v.a,v.id,&v.rb,DC9_RB_EARLY_KOBJ,-EEXIST,0));
	assert(v.rb.saved_error==-EEXIST);
}

int main(void)
{
	enum event order[COUNT];
	blocked_handoff();transient();
	assert(permute(order,0,0)==5040);
	duplicate(0);duplicate(1);identity();cancellation_error();
	puts("PASS 5040 registration event orders plus duplicate, identity and uncertainty controls");
	return 0;
}
