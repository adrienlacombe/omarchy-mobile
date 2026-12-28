// SPDX-License-Identifier: GPL-2.0-only
#include "dc9x00-rollback-model.h"
#include <assert.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#ifdef NDEBUG
#error "Join schedules require assertions"
#endif

typedef unsigned long long token;
enum event { SIGNAL, LAST_USE, JOIN, ENTER, RETURN, FINISH, COUNT };

static int apply(struct dc9_rollback *rb, token t, token w, int error,
                 int *out, enum event event)
{
	switch (event) {
	case SIGNAL: return dc9_rollback_signal(rb,t,w);
	case LAST_USE: return dc9_rollback_worker_done(rb,t,w);
	case JOIN: return dc9_rollback_join(rb,t,w);
	case ENTER: return dc9_rollback_enter(rb,t);
	case RETURN: return dc9_rollback_return(rb,t,error);
	case FINISH: return dc9_rollback_finish(rb,t,out);
	default: assert(0); return 0;
	}
}

/* No native drops at EARLY_NONE. Try every event order once, reject
 * duplicates, then finish the missing suffix in order. */
static void replay(const enum event *order)
{
	struct dc9_registry r={0};
	struct dc9_rollback rb={0};
	token e=dc9_registry_open(&r,8);
	token t=dc9_rollback_begin(&rb,&r,e,DC9_RB_EARLY_NONE,0,-EEXIST,1);
	token w=rb.worker;
	int out=123;
	enum event next=SIGNAL;
	assert(t && w && t!=w);
	for(int i=0;i<COUNT;i++) {
		enum event ev=order[i];
		int expected=ev==next;
		assert(apply(&rb,t,w,-EEXIST,&out,ev)==expected);
		if(expected) next++;
		assert(out==(next==COUNT ? -EEXIST : 123));
		if(expected) {
			int other=321;
			assert(!apply(&rb,t,w,-EEXIST,&other,ev));
			assert(other==321);
		}
		if(next!=COUNT) assert(r.rollback_hold==t && !dc9_registry_retire(&r,e));
	}
	for(;next<COUNT;next++) assert(apply(&rb,t,w,-EEXIST,&out,next));
	assert(out==-EEXIST && !r.epoch && !r.rollback_hold);
}

static int permute(enum event *order, int depth, unsigned used)
{
	if(depth==COUNT) { replay(order); return 1; }
	int n=0;
	for(int i=0;i<COUNT;i++) if(!(used&(1u<<i))) {
		order[depth]=i;
		n+=permute(order,depth+1,used|(1u<<i));
	}
	return n;
}

static void reuse(void)
{
	struct dc9_registry r={0};
	struct dc9_rollback rb={0};
	token old=0, previous=0;
	for(int i=0;i<2;i++) {
		int error=i ? -4095 : -1;
		token e=dc9_registry_open(&r,8);
		token t=dc9_rollback_begin(&rb,&r,e,DC9_RB_EARLY_NONE,0,error,1);
		token w=rb.worker;
		int out=123;
		assert(t && w && t!=old && w!=previous);
		for(enum event ev=SIGNAL;ev<COUNT;ev++) {
			struct dc9_rollback copy=rb;
			assert(!apply(&copy,t,w,error,&out,ev));
			assert(!apply(&rb,old,w,error,&out,ev));
			if(ev<=JOIN) {
				assert(!apply(&rb,t,previous,error,&out,ev));
				assert(!apply(&rb,t,t,error,&out,ev));
			}
			if(ev==FINISH) assert(!dc9_rollback_finish(&rb,t,NULL));
			assert(out==123 && r.rollback_hold==t);
			assert(apply(&rb,t,w,error,&out,ev));
		}
		assert(out==error && !r.epoch);
		old=t; previous=w;
	}
}

static void uncertain(enum event at)
{
	struct dc9_registry r={0};
	struct dc9_rollback rb={0};
	token e=dc9_registry_open(&r,8);
	token t=dc9_rollback_begin(&rb,&r,e,DC9_RB_EARLY_NONE,0,-EIO,1);
	token w=rb.worker;
	int out=123;
	for(enum event ev=SIGNAL;ev<at;ev++) assert(apply(&rb,t,w,-EIO,&out,ev));
	if(at==RETURN) assert(!dc9_rollback_return(&rb,t,-EAGAIN));
	else assert(dc9_rollback_unknown(&rb,t));
	assert(r.uncertain && rb.uncertain);
	for(enum event ev=SIGNAL;ev<COUNT;ev++) assert(!apply(&rb,t,w,-EIO,&out,ev));
	assert(out==123 && r.rollback_hold==t && !dc9_registry_retire(&r,e));
}

static void issuer(void)
{
	struct dc9_registry r={0};
	struct dc9_rollback rb={0};
	struct dc9_owner o={0};
	token e=dc9_registry_open(&r,8), b=dc9_bind(&o,1,0);
	token caller=dc9_registry_admit(&r,e,&o,b);
	token other=dc9_registry_admit(&r,e,&o,b), owner=o.registry_hold;
	const int bad[]={0,1,INT_MAX,-4096,INT_MIN};
	assert(caller && other && owner);
	token serial=r.serial;
	for(unsigned i=0;i<sizeof(bad)/sizeof(*bad);i++) {
		assert(!dc9_rollback_begin(&rb,&r,e,DC9_RB_EARLY_BUS,caller,bad[i],1));
		assert(r.serial==serial && !r.rollback_hold && !rb.id && r.phase==DC9_REG_OPEN);
	}
	r.serial=~0ULL-1;
	assert(!dc9_rollback_begin(&rb,&r,e,DC9_RB_EARLY_BUS,caller,-ENOMEM,1));
	assert(r.serial==~0ULL-1 && !r.rollback_hold && !rb.id && r.phase==DC9_REG_OPEN);
	assert(dc9_registry_issuer_done(&r,e,caller,0));
	/* Use the final ticket for synchronous cleanup. No worker may participate. */
	token t=dc9_rollback_begin(&rb,&r,e,DC9_RB_EARLY_BUS,0,-ENOMEM,0);
	assert(t && !rb.worker && !dc9_rollback_enter(&rb,t));
	assert(dc9_registry_close_owner_delivery(&r,e,owner,NULL));
	assert(dc9_registry_owner_ack(&r,e,owner));
	assert(dc9_registry_issuer_done(&r,e,other,0));
	assert(!dc9_rollback_signal(&rb,t,0));
	assert(!dc9_rollback_worker_done(&rb,t,0));
	assert(!dc9_rollback_join(&rb,t,0));
	assert(dc9_rollback_enter(&rb,t));
	assert(dc9_rollback_step(&rb,t,DC9_RB_BUSPUT));
	int out=123;
	assert(dc9_rollback_return(&rb,t,-ENOMEM));
	assert(dc9_rollback_finish(&rb,t,&out) && out==-ENOMEM && !o.registry_hold);
}

static void delayed_issuer(void)
{
	struct dc9_registry r={0};
	struct dc9_rollback rb={0};
	struct dc9_owner o={0};
	token e=dc9_registry_open(&r,8), b=dc9_bind(&o,1,0);
	token caller=dc9_registry_admit(&r,e,&o,b);
	token other=dc9_registry_admit(&r,e,&o,b), owner=o.registry_hold;
	assert(caller && other && owner);
	r.serial=~0ULL-2;
	token t=dc9_rollback_begin(&rb,&r,e,DC9_RB_EARLY_NONE,caller,-EIO,1);
	token w=rb.worker;
	assert(t && w && r.serial==~0ULL);
	assert(!dc9_registry_issuer_done(&r,e,caller,0));
	assert(!dc9_rollback_signal(&rb,t,w));
	assert(dc9_registry_close_owner_delivery(&r,e,owner,NULL));
	assert(dc9_registry_owner_ack(&r,e,owner));
	assert(!dc9_rollback_signal(&rb,t,w));
	assert(dc9_registry_issuer_done(&r,e,other,0));
	int out=123;
	for(enum event ev=SIGNAL;ev<COUNT;ev++) {
		assert(o.registry_hold==owner && out==123);
		assert(apply(&rb,t,w,-EIO,&out,ev));
	}
	assert(out==-EIO && !o.registry_hold && !dc9_registry_open(&r,8));
}

int main(void)
{
	enum event order[COUNT];
	assert(permute(order,0,0)==720);
	reuse();
	for(enum event at=SIGNAL;at<COUNT;at++) uncertain(at);
	issuer();
	delayed_issuer();
	puts("PASS 720 rollback join permutations plus reuse, uncertainty, errno and exhaustion checks");
	return 0;
}
