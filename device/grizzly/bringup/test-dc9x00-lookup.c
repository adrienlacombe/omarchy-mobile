// SPDX-License-Identifier: GPL-2.0-only
#include "dc9x00-rollback-model.h"
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#ifdef NDEBUG
#error "Lookup schedules require assertions"
#endif

typedef unsigned long long token;
enum event { ISSUER, LATE_HIT, MISS, CHILD_A, CHILD_B, COUNT };

/* A failed directory creation may already have exposed its name. Run
 * every order of issuer completion and the two independent last uses. */
static void transient(const enum event *order,int delayed)
{
	struct dc9_names names={0};
	struct dc9_registry r={0}, contender={0};
	struct dc9_rollback rb={0};
	token e=dc9_registry_open(&r,8), other=dc9_registry_open(&contender,9);
	char key[]="d/0";
	token n=dc9_name_reserve(&names,&r,e,1,key);
	key[0]='x';
	assert(n && e==other);
	assert(!dc9_name_reserve(&names,&contender,other,1,"d!0"));
	assert(dc9_name_publish(&r,e,n));
	assert(!dc9_name_publish(&r,e,n));
	token hit=dc9_lookup_begin(&r,e,n);
	token late=dc9_lookup_begin(&r,e,n);
	token miss=dc9_lookup_begin(&r,e,n);
	assert(hit && late && miss && hit!=late && hit!=miss && late!=miss);
	assert(!dc9_lookup_retain(&r,e,n,hit));
	assert(dc9_lookup_hit(&r,e,n,hit));
	assert(!dc9_lookup_hit(&r,e,n,hit));
	token a=dc9_lookup_retain(&r,e,n,hit), b=dc9_lookup_retain(&r,e,n,hit);
	assert(a && b && a!=b);
	assert(!dc9_lookup_end(&r,e,n,a));
	assert(!dc9_lookup_release(&r,e,n,hit));
	assert(dc9_name_withdraw(&r,e,n));
	assert(!dc9_lookup_begin(&r,e,n));
	assert(!dc9_lookup_retain(&r,e,n,hit));
	assert(!dc9_name_publish(&r,e,n));
	token t=dc9_rollback_begin(&rb,&r,e,DC9_RB_EARLY_KOBJ,0,-EEXIST,delayed);
	assert(t && !dc9_rollback_lookup_closed(&rb,t));
	if(delayed) {
		assert(dc9_rollback_signal(&rb,t,rb.worker));
		assert(dc9_rollback_worker_done(&rb,t,rb.worker));
		assert(!dc9_rollback_enter(&rb,t));
		assert(dc9_rollback_join(&rb,t,rb.worker));
	}
	assert(dc9_rollback_enter(&rb,t));
	int out=123;
	for(int i=0;i<COUNT;i++) {
		assert(!dc9_rollback_lookup_closed(&rb,t));
		assert(!dc9_rollback_preput(&rb,t));
		assert(!dc9_rollback_step(&rb,t,DC9_RB_KOBJ));
		assert(!dc9_rollback_finish(&rb,t,&out) && out==123);
		assert(!dc9_name_reserve(&names,&contender,other,1,"d/0"));
		switch(order[i]) {
		case LATE_HIT:
			assert(dc9_lookup_hit(&r,e,n,late));
			assert(!dc9_lookup_retain(&r,e,n,late));
			assert(dc9_lookup_end(&r,e,n,late));
			break;
		case MISS:
			assert(dc9_lookup_end(&r,e,n,miss));
			assert(!dc9_lookup_hit(&r,e,n,miss));
			break;
		case ISSUER:
			assert(dc9_lookup_end(&r,e,n,hit));
			assert(!dc9_lookup_end(&r,e,n,hit));
			break;
		case CHILD_A:
		case CHILD_B: {
			token user=order[i]==CHILD_A ? a : b;
			assert(dc9_lookup_release(&r,e,n,user));
			assert(!dc9_lookup_release(&r,e,n,user));
			break;
		}
		default: assert(0);
		}
	}
	assert(dc9_rollback_lookup_closed(&rb,t));
	assert(dc9_rollback_preput(&rb,t));
	assert(dc9_rollback_step(&rb,t,DC9_RB_KOBJ));
	assert(dc9_cleanup_free(&r,e,r.name_id));
	assert(dc9_cleanup_tail(&r,e,r.name_id));
	assert(dc9_rollback_step(&rb,t,DC9_RB_BUSPUT));
	assert(dc9_rollback_return(&rb,t,-EEXIST));
	assert(!dc9_name_reserve(&names,&contender,other,1,"d!0"));
	assert(dc9_rollback_finish(&rb,t,&out) && out==-EEXIST);
	token next=dc9_name_reserve(&names,&contender,other,1,"d!0");
	assert(next && next!=n && dc9_name_publish(&contender,other,next));
	assert(!dc9_name_withdraw(&contender,other,n));
	assert(!dc9_lookup_begin(&contender,other,n));
	assert(!dc9_lookup_release(&contender,other,next,a));
	assert(!dc9_lookup_end(&contender,other,next,late));
}

static int permute(enum event *order,int depth,unsigned used)
{
	if(depth==COUNT) {
		transient(order,0);
		transient(order,1);
		return 2;
	}
	int n=0;
	for(int i=0;i<COUNT;i++)if(!(used&(1u<<i))) {
		order[depth]=i;
		n+=permute(order,depth+1,used|(1u<<i));
	}
	return n;
}

static void isolation(void)
{
	struct dc9_names names={0};
	struct dc9_registry r={0}, other={0};
	token e=dc9_registry_open(&r,8), f=dc9_registry_open(&other,8);
	assert(!dc9_name_reserve(&names,&r,e,1,""));
	token n=dc9_name_reserve(&names,&r,e,1,"display");
	assert(n && dc9_name_publish(&r,e,n));
	struct dc9_names table_copy=names;
	assert(!dc9_name_reserve(&table_copy,&other,f,2,"display"));
	token m=dc9_name_reserve(&names,&other,f,2,"display");
	assert(m && m!=n && dc9_name_publish(&other,f,m));
	token lookup=dc9_lookup_begin(&r,e,n);
	assert(lookup && dc9_lookup_hit(&r,e,n,lookup));
	token user=dc9_lookup_retain(&r,e,n,lookup);
	struct dc9_registry copy=r;
	assert(user && !dc9_lookup_release(&copy,e,n,user));
	assert(!dc9_lookup_end(&copy,e,n,lookup));
	assert(!dc9_lookup_release(&other,f,n,user));
	assert(!dc9_lookup_release(&other,f,m,user));
	assert(dc9_lookup_end(&r,e,n,lookup));
	assert(dc9_lookup_release(&r,e,n,user));
	assert(dc9_registry_close(&r,e));
	assert(!dc9_lookup_begin(&r,e,n));
	assert(!dc9_registry_retire(&r,e));
	assert(dc9_lookup_begin(&other,f,m));
}

static void table_capacity(void)
{
	struct dc9_names names={0};
	struct dc9_registry r[5]={0};
	token epoch[5];
	for(int i=0;i<5;i++)epoch[i]=dc9_registry_open(&r[i],8);
	for(int i=0;i<4;i++)assert(dc9_name_reserve(&names,&r[i],epoch[i],i+1,"display"));
	token serial=names.serial;
	assert(!dc9_name_reserve(&names,&r[4],epoch[4],5,"display"));
	assert(names.serial==serial && !r[4].name_id);
	struct dc9_rollback rb={0};
	token t=dc9_rollback_begin(&rb,&r[1],epoch[1],DC9_RB_EARLY_NONE,0,-ENOMEM,0);
	assert(t && dc9_rollback_enter(&rb,t));
	assert(dc9_rollback_return(&rb,t,-ENOMEM));
	int out=123;
	assert(dc9_rollback_finish(&rb,t,&out) && out==-ENOMEM);
	assert(dc9_name_reserve(&names,&r[4],epoch[4],5,"display"));
}

static void capacity(void)
{
	struct dc9_names names={0};
	struct dc9_registry r={0}, contender={0};
	struct dc9_rollback rb={0};
	token e=dc9_registry_open(&r,8), f=dc9_registry_open(&contender,9);
	char long_key[65];
	memset(long_key,'a',64);
	long_key[64]=0;
	assert(!dc9_name_reserve(&names,&r,e,1,long_key));
	long_key[63]=0;
	token n=dc9_name_reserve(&names,&r,e,1,long_key);
	assert(n && dc9_name_publish(&r,e,n));
	token searches[8], users[8];
	for(int i=0;i<8;i++) {
		searches[i]=dc9_lookup_begin(&r,e,n);
		assert(searches[i] && dc9_lookup_hit(&r,e,n,searches[i]));
		users[i]=dc9_lookup_retain(&r,e,n,searches[i]);
		assert(users[i]);
	}
	assert(!dc9_lookup_begin(&r,e,n));
	assert(!dc9_lookup_retain(&r,e,n,searches[0]));
	for(int i=0;i<8;i++) {
		assert(dc9_lookup_release(&r,e,n,users[i]));
		assert(dc9_lookup_end(&r,e,n,searches[i]));
	}
	names.serial=~0ULL-1;
	token last=dc9_lookup_begin(&r,e,n);
	assert(last && dc9_lookup_hit(&r,e,n,last));
	assert(!dc9_lookup_retain(&r,e,n,last));
	assert(!dc9_lookup_begin(&r,e,n));
	assert(!dc9_name_reserve(&names,&contender,f,2,"new"));
	assert(dc9_name_withdraw(&r,e,n));
	token t=dc9_rollback_begin(&rb,&r,e,DC9_RB_EARLY_KOBJ,0,-ENOMEM,0);
	assert(t && dc9_rollback_enter(&rb,t));
	assert(!dc9_rollback_lookup_closed(&rb,t));
	assert(dc9_lookup_end(&r,e,n,last));
	assert(dc9_rollback_lookup_closed(&rb,t));
	assert(dc9_rollback_unknown(&rb,t));
	assert(!dc9_rollback_preput(&rb,t) && r.name_id==n);
}

/* Closing a visible name stops fanout even before withdrawal. The
 * last child and the independent withdrawal receipt can arrive either way. */
static void listed(int child_first)
{
	struct dc9_names names={0};
	struct dc9_registry r={0};
	struct dc9_rollback rb={0};
	token e=dc9_registry_open(&r,8);
	assert(!dc9_rollback_begin(&rb,&r,e,DC9_RB_EARLY_KOBJ,0,-EIO,0));
	token n=dc9_name_reserve(&names,&r,e,1,"display");
	assert(n && !dc9_lookup_begin(&r,e,n) && !dc9_list_publish(&r,e));
	assert(dc9_name_publish(&r,e,n));
	assert(!dc9_rollback_begin(&rb,&r,e,DC9_RB_EARLY_BUS,0,-EIO,0));
	assert(dc9_list_publish(&r,e));
	token q=dc9_lookup_begin(&r,e,n);
	assert(q && dc9_lookup_hit(&r,e,n,q));
	token child=dc9_lookup_retain(&r,e,n,q);
	token t=dc9_rollback_begin(&rb,&r,e,DC9_RB_ATTACH,0,-EIO,1);
	assert(child && t && !dc9_lookup_retain(&r,e,n,q));
	assert(!dc9_lookup_begin(&r,e,n) && dc9_lookup_end(&r,e,n,q));
	assert(dc9_rollback_signal(&rb,t,rb.worker));
	assert(dc9_rollback_worker_done(&rb,t,rb.worker));
	assert(dc9_rollback_join(&rb,t,rb.worker));
	assert(dc9_rollback_enter(&rb,t) && dc9_rollback_delist(&rb,t));
	assert(dc9_rollback_step(&rb,t,DC9_RB_DELIST));
	assert(dc9_rollback_terminal(&rb,t));
	for(int i=0;i<2;i++) {
		if(!i || !child_first)assert(!dc9_rollback_lookup_closed(&rb,t));
		assert(!dc9_rollback_preput(&rb,t));
		if(i==child_first)assert(dc9_name_withdraw(&r,e,n));
		else assert(dc9_lookup_release(&r,e,n,child));
	}
	assert(dc9_rollback_lookup_closed(&rb,t) && dc9_rollback_preput(&rb,t));
	assert(dc9_rollback_step(&rb,t,DC9_RB_KOBJ));
	assert(dc9_cleanup_free(&r,e,r.name_id));
	assert(dc9_cleanup_tail(&r,e,r.name_id));
	assert(dc9_rollback_step(&rb,t,DC9_RB_BUSPUT));
	assert(dc9_rollback_return(&rb,t,-EIO));
	int out=0;
	assert(dc9_rollback_finish(&rb,t,&out) && out==-EIO);
}

int main(void)
{
	enum event order[COUNT];
	assert(permute(order,0,0)==240);
	listed(0);listed(1);
	isolation();
	table_capacity();
	capacity();
	puts("PASS 240 transient lookup schedules plus alias, retained user, bus isolation and capacity checks");
	return 0;
}
