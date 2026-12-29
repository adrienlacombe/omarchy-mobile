// SPDX-License-Identifier: GPL-2.0-only
#include "dc9x00-unregister-model.h"
#include <assert.h>
#include <stdio.h>
#ifdef NDEBUG
#error "Manual callback schedules require assertions"
#endif

typedef unsigned long long token;
enum event { BIND, UNBIND, BIND_DONE, UNBIND_DONE, CLOSE, REMOVE, COUNT };
struct fixture {
	struct dc9_names table;
	struct dc9_registry r;
	struct dc9_registration a;
	struct dc9_unregister u;
	token e;
};

static void denied(struct fixture *v)
{
	assert(!dc9_manual_begin(&v->r,v->e,0));
	assert(!dc9_manual_begin(&v->r,v->e,1));
}

static void start(struct fixture *v,int cancel)
{
	v->e=dc9_registry_open(&v->r,8);
	assert(v->e);
	denied(v);
	token id=dc9_reg_begin(&v->a,&v->table,&v->r,v->e,1,"d/0");
	assert(id && dc9_reg_check(&v->a,id));
	assert(dc9_reg_checked(&v->a,id,0));
	assert(dc9_reg_dispatch(&v->a,id,1,"d/0"));
	assert(dc9_reg_expose(&v->a,id));
	denied(v);
	assert(dc9_reg_list(&v->a,id));
	/* Manual files can already exist inside bus_add_driver. */
	denied(v);
	if(cancel) {
		assert(dc9_reg_cancel(&v->a,id));
		denied(v);
	}
	assert(!dc9_unregister_begin(&v->u,&v->r,v->e));
	assert(dc9_reg_success(&v->a,id));
}

static void finish_callback(struct fixture *v,token t,int kind)
{
	struct dc9_registry copy=v->r;
	assert(!dc9_manual_end(&copy,v->e,t,kind));
	assert(!dc9_manual_end(&v->r,v->e+1,t,kind));
	assert(!dc9_manual_end(&v->r,v->e,t,!kind));
	assert(dc9_manual_end(&v->r,v->e,t,kind)==!!t);
	assert(!dc9_manual_end(&v->r,v->e,t,kind));
}

/* Early callback returns cannot discharge later acquisitions. A refused
 * unregister must remain retryable after the last callback returns. */
static void replay(const enum event *order,int cancel)
{
	struct fixture v={0};
	token active[2]={0},owner=0;
	int closed=cancel;
	start(&v,cancel);
	for(int i=0;i<COUNT;i++) {
		enum event ev=order[i];
		if(ev==BIND || ev==UNBIND) {
			active[ev]=dc9_manual_begin(&v.r,v.e,ev);
			assert(!!active[ev]==!closed);
			if(active[0] && active[1])assert(active[0]!=active[1]);
		} else if(ev==BIND_DONE || ev==UNBIND_DONE) {
			int kind=ev-BIND_DONE;
			finish_callback(&v,active[kind],kind);
			active[kind]=0;
		} else if(ev==CLOSE) {
			if(!closed)assert(dc9_registry_close(&v.r,v.e));
			closed=1;
		} else {
			assert(ev==REMOVE);
			owner=dc9_unregister_begin(&v.u,&v.r,v.e);
			assert(!!owner==(closed && !active[0] && !active[1]));
		}
		if(closed)denied(&v);
		assert(!dc9_registry_retire(&v.r,v.e));
	}
	for(int kind=0;kind<2;kind++)if(active[kind]) {
		assert(!dc9_unregister_begin(&v.u,&v.r,v.e));
		finish_callback(&v,active[kind],kind);
	}
	if(!owner)assert(dc9_unregister_begin(&v.u,&v.r,v.e));
	struct dc9_unregister other={0};
	assert(!dc9_unregister_begin(&v.u,&v.r,v.e));
	assert(!dc9_unregister_begin(&other,&v.r,v.e));
	denied(&v);
}

static int permute(enum event *order,int depth,unsigned used)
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

static void reuse(int kind)
{
	struct fixture v={0};
	start(&v,0);
	struct dc9_registry copy=v.r;
	assert(!dc9_manual_begin(&copy,v.e,kind));
	assert(!dc9_manual_begin(&v.r,v.e+1,kind));
	assert(!dc9_manual_begin(&v.r,v.e,2));
	token old=dc9_manual_begin(&v.r,v.e,kind);
	assert(old);
	finish_callback(&v,old,kind);
	token fresh=dc9_manual_begin(&v.r,v.e,kind);
	assert(fresh && fresh!=old);
	assert(dc9_registry_close(&v.r,v.e));
	assert(!dc9_manual_end(&v.r,v.e,old,kind));
	assert(!dc9_unregister_begin(&v.u,&v.r,v.e));
	finish_callback(&v,fresh,kind);
	copy=v.r;
	assert(!dc9_unregister_begin(&v.u,&copy,v.e));
	assert(!dc9_unregister_begin(&v.u,&v.r,v.e+1));
	assert(dc9_unregister_begin(&v.u,&v.r,v.e));
}

int main(void)
{
	enum event order[COUNT];
	assert(permute(order,0,0)==1440);
	reuse(0);reuse(1);
	puts("PASS 1440 manual callback schedules plus stale ticket and copy controls");
	return 0;
}
