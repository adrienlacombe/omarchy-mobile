// SPDX-License-Identifier: GPL-2.0-only
/* All orders below are serialized at the platform lock. A dispatched
 * operation can sleep until its completion. No device callbacks run.
 */
#include "dc9x00-owner-model.h"
#include <assert.h>

#ifdef NDEBUG
#error "Owner schedules require assertions"
#endif

static struct dc9_shutdown proof(unsigned long long t)
{
	return (struct dc9_shutdown){
		.freeze = { t, 1 }, .bus = { t, 2 }, .backend = { t, 3 },
		.power = { t, 4 }, .issue_frozen = 1, .all_reads_drained = 1,
		.writes_drained = 1, .backend_idle = 1, .link_idle = 1,
		.panel_safe = 1, .work_drained = 1, .suppliers_exclusive = 1,
		.quiet = { 1, 1, 1, 1, 1 }
	};
}

enum step { WITHDRAW, SEAL, LEAVE_A, LEAVE_B, DISPATCH, DONE_A, DONE_B, COUNT };

/* Start with two compatible clients, one queued and one dispatched job.
 * At each cut, attempt forced removal instead of trusting a clean exit.
 */
static void replay(const enum step order[], int force_at)
{
	struct dc9_owner o = { 0 };
	unsigned long long b = dc9_bind(&o, 1, 1);
	unsigned long long x = dc9_join(&o, b, 7), y = dc9_join(&o, b, 7);
	unsigned long long a = dc9_queue_cleanup(&o, b), z = dc9_queue_cleanup(&o, b);
	unsigned long long ticket;
	struct dc9_shutdown p;
	int withdrawn = 0, sealed = 0, forced = 0, started = 0;

	assert(b && x && y && x != y && a && z && a != z);
	assert(dc9_dispatch_work(&o, b, z));
	assert(!dc9_complete(&o, b, a, 0));
	assert(!dc9_cancel_work(&o, b, z));
	for (int i = 0; i <= COUNT; i++) {
		if (i == force_at) {
			assert(dc9_withdraw(&o, b, 1));
			forced = 1;
		}
		assert(!dc9_bind(&o, 1, 1));
		if (withdrawn || forced)
			assert(!dc9_join(&o, b, 7));
		if (sealed || forced)
			assert(!dc9_queue_cleanup(&o, b));
		if (i == COUNT)
			break;
		/* Every proper prefix still has at least one obligation. */
		assert(!dc9_cleanup_begin(&o, b));
		switch (order[i]) {
		case WITHDRAW:
			if (!forced)
				assert(dc9_withdraw(&o, b, 0));
			withdrawn = 1;
			break;
		case SEAL:
			assert(dc9_seal(&o, b));
			sealed = 1;
			break;
		case LEAVE_A:
		case LEAVE_B: {
			unsigned long long lease = order[i] == LEAVE_A ? x : y;

			assert(dc9_leave(&o, b, lease));
			assert(!dc9_leave(&o, b, lease));
			break;
		}
		case DISPATCH:
			started = dc9_dispatch_work(&o, b, a);
			assert(started == !forced);
			if (forced)
				assert(dc9_cancel_work(&o, b, a));
			assert(!dc9_dispatch_work(&o, b, a));
			assert(!dc9_cancel_work(&o, b, a));
			break;
		case DONE_A:
			assert(dc9_complete(&o, b, a, 0) == started);
			assert(!dc9_complete(&o, b, a, 0));
			break;
		case DONE_B:
			assert(dc9_complete(&o, b, z, 0));
			assert(!dc9_complete(&o, b, z, 0));
			break;
		default:
			assert(0);
		}
	}
	ticket = dc9_cleanup_begin(&o, b);
	if (forced) {
		assert(!ticket && !dc9_bind(&o, 1, 0));
		return;
	}
	assert(ticket && !dc9_cleanup_begin(&o, b));
	p = proof(ticket);
	assert(dc9_cleanup_done(&o, b, ticket, &p));
	assert(!dc9_cleanup_done(&o, b, ticket, &p));
	assert(dc9_bind(&o, 1, 0));
}

static int enumerate(enum step order[], int n, unsigned seen)
{
	int count = 0;

	if (n == COUNT) {
		for (int i = 0; i <= COUNT + 1; i++)
			replay(order, i);
		return 1;
	}
	for (int i = 0; i < COUNT; i++) {
		if ((seen & (1U << i)) || (i == SEAL && !(seen & (1U << WITHDRAW))) ||
		    (i == DONE_A && !(seen & (1U << DISPATCH))))
			continue;
		order[n] = i;
		count += enumerate(order, n + 1, seen | (1U << i));
	}
	return count;
}

/* A cleanup callback can outlive withdrawal. Only the original binding
 * can account for it, even when a replacement uses the same config.
 */
static void turnover(int fault, int force)
{
	struct dc9_owner o = { 0 };
	unsigned long long b = dc9_bind(&o, 1, 0);
	unsigned long long x = dc9_join(&o, b, 7);
	unsigned long long work, fresh, first, retry, next, lease;
	struct dc9_shutdown p;

	assert(b && x && dc9_withdraw(&o, b, 0));
	work = dc9_queue_cleanup(&o, b);
	assert(work && dc9_seal(&o, b));
	assert(dc9_leave(&o, b, x));
	assert(!dc9_cleanup_begin(&o, b));
	assert(dc9_dispatch_work(&o, b, work));
	assert(!dc9_cleanup_begin(&o, b));
	assert(dc9_complete(&o, b, work, fault ? -EIO : 0));
	assert(!dc9_complete(&o, b, work, 0));
	first = dc9_cleanup_begin(&o, b);
	if (fault) {
		assert(!first && !dc9_bind(&o, 1, 0));
		return;
	}
	assert(first);
	p = proof(first);
	p.work_drained = 0;
	assert(!dc9_cleanup_done(&o, b, first, &p));
	p.work_drained = 1;
	assert(!dc9_cleanup_done(&o, b, first, &p));
	retry = dc9_cleanup_begin(&o, b);
	assert(retry && retry != first);
	assert(!dc9_cleanup_done(&o, b, first, &p));
	p = proof(retry);
	if (force) {
		assert(dc9_withdraw(&o, b, 1));
		assert(!dc9_cleanup_done(&o, b, retry, &p));
		assert(!dc9_bind(&o, 1, 1));
		return;
	}
	assert(dc9_cleanup_done(&o, b, retry, &p));
	next = dc9_bind(&o, 1, 0);
	assert(next && next != b);
	lease = dc9_join(&o, next, 7);
	fresh = dc9_queue_cleanup(&o, next);
	assert(lease && fresh && dc9_dispatch_work(&o, next, fresh));
	assert(!dc9_leave(&o, b, lease));
	assert(!dc9_withdraw(&o, b, 1));
	assert(!dc9_complete(&o, b, fresh, -EIO));
	assert(!dc9_complete(&o, b, work, -EIO));
	assert(!dc9_cleanup_done(&o, b, retry, &p));
	assert(dc9_leave(&o, next, lease));
	assert(dc9_withdraw(&o, next, 0));
	assert(dc9_seal(&o, next));
	assert(!dc9_cleanup_begin(&o, next));
	assert(dc9_complete(&o, next, fresh, 0));
	first = dc9_cleanup_begin(&o, next);
	assert(first);
	p = proof(first);
	assert(!dc9_cleanup_done(&o, b, first, &p));
	assert(dc9_cleanup_done(&o, next, first, &p));
}

int main(void)
{
	enum step order[COUNT];

	/* 7! / 4 causal orders, each with a clean run and eight force cuts. */
	assert(enumerate(order, 0, 0) == 1260);
	turnover(0, 0);
	turnover(0, 1);
	turnover(1, 0);
	return 0;
}
