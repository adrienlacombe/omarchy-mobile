// SPDX-License-Identifier: GPL-2.0-only
#include "dc9x00-rollback-model.h"
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#ifdef NDEBUG
#error "Reader schedules require assertions"
#endif

typedef unsigned long long token;
static int publish_list(struct dc9_names *names,struct dc9_registry *r,token e)
{
	token n=dc9_name_reserve(names,r,e,1,"display");
	return n && dc9_name_publish(r,e,n) && dc9_list_publish(r,e);
}
enum evidence { DELIST_RETURN, FINAL_USE, START_EXIT, HEAD_EXIT, LOOKUP, COUNT };

/* Cursor tickets also protect the external borrow before acquisition
 * and after node release. Their final ACK can lag the terminal hook. */
static void replay(const enum evidence order[COUNT], int delayed)
{
	struct dc9_names names={0};struct dc9_registry r={0};
	struct dc9_rollback rb={0};
	token e=dc9_registry_open(&r,8);
	assert(!dc9_rollback_begin(&rb,&r,e,DC9_RB_ATTACH,0,-EIO,delayed));
	assert(publish_list(&names,&r,e));
	assert(!dc9_list_publish(&r,e));
	assert(!dc9_rollback_begin(&rb,&r,e,DC9_RB_EARLY_KOBJ,0,-EIO,delayed));
	token start=dc9_list_get(&r,e,1);
	token t=dc9_rollback_begin(&rb,&r,e,DC9_RB_ATTACH,0,-EIO,delayed);
	assert(start && t && !dc9_list_get(&r,e,1));
	assert(!dc9_rollback_delist(&rb,t));
	if(delayed) {
		assert(dc9_rollback_signal(&rb,t,rb.worker));
		assert(dc9_rollback_worker_done(&rb,t,rb.worker));
		assert(!dc9_rollback_enter(&rb,t));
		assert(dc9_rollback_join(&rb,t,rb.worker));
	}
	assert(dc9_rollback_enter(&rb,t));
	assert(!dc9_rollback_terminal(&rb,t));
	assert(!dc9_rollback_step(&rb,t,DC9_RB_DELIST));
	assert(dc9_rollback_delist(&rb,t));
	assert(!dc9_rollback_delist(&rb,t));
	token head=dc9_list_get(&r,e,0);
	assert(head && head!=start);
	int out=123;
	for(int i=0;i<COUNT;i++) {
		assert(!dc9_rollback_preput(&rb,t));
		assert(!dc9_rollback_step(&rb,t,DC9_RB_KOBJ));
		assert(!dc9_rollback_return(&rb,t,-EIO));
		assert(!dc9_rollback_finish(&rb,t,&out) && out==123);
		assert(!dc9_registry_retire(&r,e));
		switch(order[i]) {
		case DELIST_RETURN:
			assert(dc9_rollback_step(&rb,t,DC9_RB_DELIST));
			assert(!dc9_list_get(&r,e,0));
			break;
		case FINAL_USE:
			assert(dc9_rollback_terminal(&rb,t));
			assert(!dc9_rollback_terminal(&rb,t));
			assert(!dc9_list_get(&r,e,0));
			break;
		case START_EXIT:
		case HEAD_EXIT: {
			token reader=order[i]==START_EXIT ? start : head;
			assert(dc9_list_put(&r,e,reader));
			assert(!dc9_list_put(&r,e,reader));
			break;
		}
		case LOOKUP:
			assert(dc9_name_withdraw(&r,e,r.name_id));
			assert(dc9_rollback_lookup_closed(&rb,t));
			assert(!dc9_rollback_lookup_closed(&rb,t));
			break;
		default: assert(0);
		}
	}
	struct dc9_rollback copy=rb;
	assert(!dc9_rollback_preput(&copy,t));
	assert(!dc9_rollback_step(&rb,t,DC9_RB_KOBJ));
	assert(dc9_rollback_preput(&rb,t));
	assert(!dc9_rollback_preput(&rb,t));
	assert(dc9_rollback_step(&rb,t,DC9_RB_KOBJ));
	assert(dc9_cleanup_free(&r,e,r.name_id));
	assert(dc9_cleanup_tail(&r,e,r.name_id));
	assert(dc9_rollback_step(&rb,t,DC9_RB_BUSPUT));
	assert(dc9_rollback_return(&rb,t,-EIO));
	assert(dc9_rollback_finish(&rb,t,&out) && out==-EIO);
	token fresh=dc9_registry_open(&r,8);
	assert(fresh && fresh!=e && publish_list(&names,&r,fresh));
	token next=dc9_list_get(&r,fresh,0);
	assert(next && !dc9_list_put(&r,e,next) && !dc9_list_put(&r,fresh,head));
	assert(!dc9_rollback_terminal(&rb,t));
	assert(dc9_list_put(&r,fresh,next));
	assert(dc9_registry_close(&r,fresh) && !dc9_registry_retire(&r,fresh));
}

static int permute(enum evidence *order,int depth,unsigned used)
{
	if(depth==COUNT) {
		replay(order,0);
		replay(order,1);
		return 2;
	}
	int n=0;
	for(int i=0;i<COUNT;i++)if(!(used&(1u<<i))) {
		order[depth]=i;
		n+=permute(order,depth+1,used|(1u<<i));
	}
	return n;
}

static void capacity(void)
{
	struct dc9_names names={0};struct dc9_registry r={0};
	struct dc9_rollback rb={0};
	token e=dc9_registry_open(&r,8), readers[8];
	assert(!dc9_list_get(&r,e,0) && publish_list(&names,&r,e));
	for(int i=0;i<8;i++) {
		readers[i]=dc9_list_get(&r,e,i%2);
		assert(readers[i]);
	}
	assert(!dc9_list_get(&r,e,0));
	token t=dc9_rollback_begin(&rb,&r,e,DC9_RB_ATTACH,0,-ENOMEM,0);
	assert(t && dc9_rollback_enter(&rb,t));
	assert(dc9_rollback_delist(&rb,t));
	for(int i=0;i<8;i++)assert(dc9_list_put(&r,e,readers[i]));
	assert(dc9_rollback_step(&rb,t,DC9_RB_DELIST));
	assert(dc9_rollback_terminal(&rb,t));
	assert(dc9_name_withdraw(&r,e,r.name_id));
	assert(dc9_rollback_lookup_closed(&rb,t));
	assert(dc9_rollback_preput(&rb,t));
	assert(dc9_rollback_unknown(&rb,t));
	assert(!dc9_rollback_step(&rb,t,DC9_RB_KOBJ));
	assert(!dc9_rollback_preput(&rb,t) && r.rollback_hold==t);
}

int main(void)
{
	enum evidence order[COUNT];
	assert(permute(order,0,0)==240);
	capacity();
	puts("PASS 240 driver-list release schedules plus capacity and uncertain put");
	return 0;
}
