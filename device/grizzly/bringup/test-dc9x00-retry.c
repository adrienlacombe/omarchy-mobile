// SPDX-License-Identifier: GPL-2.0-only
/* Serialized failed probes and handoff to deferred work. No live PM. */
#include "dc9x00-probe-model.h"
#include "test-dc9x00-fence.h"
#include <assert.h>

#ifdef NDEBUG
#error "Retry schedules require assertions"
#endif

typedef unsigned long long token;

enum step { PUBLISH, TAIL, CANCEL, START, WITHDRAW, STEPS };

/* Each operation gets one turn, including deliberately premature calls.
 * After withdrawal, finish any rejected tail or missed cancellation.
 */
static void replay(const enum step order[], int queued)
{
	struct dc9_owner o = { 0 };
	token b = dc9_bind(&o, 1, 0), a = dc9_probe_begin(&o, b), r, next = 0, w = 0;
	int published = 0, pending = 0, tail = 0, withdrawn = 0;

	assert(b && a && !dc9_probe_tail(&o, b, a));
	assert(!dc9_retry_reserve(&o, b, a));
	assert(dc9_probe_failed(&o, b, a));
	r = dc9_retry_reserve(&o, b, a);
	assert(r && r != a && !dc9_retry_reserve(&o, b, a));
	for (int i = 0; i < STEPS; i++) {
		switch (order[i]) {
		case PUBLISH:
			assert(dc9_retry_publish(&o, b, r, queued));
			published = 1;
			pending = queued;
			assert(!dc9_retry_publish(&o, b, r, queued));
			break;
		case TAIL:
			assert(!!dc9_probe_tail(&o, b, a) == published);
			tail = published;
			break;
		case CANCEL:
			assert(!!dc9_retry_cancel(&o, b, r) == pending);
			pending = 0;
			break;
		case START:
			w = dc9_retry_claim(&o, b, r);
			assert(!!w == (pending && !withdrawn));
			next = dc9_retry_start(&o, b, r, w);
			assert(!!next == (tail && pending && !withdrawn));
			if (w && !next) {
				assert(dc9_worker_done(&o, b, w, 0));
				pending = 0;
			}
			if (next) {
				assert(next != a && next != r);
				assert(!dc9_probe_failed(&o, b, a));
				pending = 0;
			}
			break;
		case WITHDRAW:
			assert(dc9_withdraw(&o, b, 0));
			withdrawn = 1;
			break;
		default:
			assert(0);
		}
		if (!tail || pending || next) {
			assert(!dc9_probe_begin(&o, b));
			assert(!dc9_fence_begin(&o, b, DC9_LINK));
		}
		assert(!dc9_seal(&o, b) && !dc9_cleanup_begin(&o, b));
	}
	if (!tail)
		assert(dc9_probe_tail(&o, b, a));
	if (next) {
		assert(dc9_probe_failed(&o, b, next));
		assert(!dc9_retry_reserve(&o, b, next));
		assert(dc9_probe_tail(&o, b, next));
		assert(dc9_worker_done(&o, b, w, 0));
	}
	assert(!dc9_retry_start(&o, b, r, w));
	assert(!!dc9_retry_cancel(&o, b, r) == pending);
	assert(!dc9_retry_cancel(&o, b, r));
	fence_all(&o, b);
	assert(dc9_cleanup_begin(&o, b));
}

static int permute(enum step order[], int n, unsigned seen)
{
	int count = 0;

	if (n == STEPS) {
		replay(order, 0);
		replay(order, 1);
		return 2;
	}
	for (int i = 0; i < STEPS; i++) {
		if (seen & (1U << i))
			continue;
		order[n] = i;
		count += permute(order, n + 1, seen | (1U << i));
	}
	return count;
}

static token defer(struct dc9_owner *o, token b, token a)
{
	assert(a && dc9_probe_failed(o, b, a));
	token r = dc9_retry_reserve(o, b, a);

	assert(r && dc9_retry_publish(o, b, r, 1));
	assert(dc9_probe_tail(o, b, a));
	return r;
}

static void turnover(void)
{
	struct dc9_owner o = { 0 };
	token b = dc9_bind(&o, 1, 0), a = dc9_probe_begin(&o, b);
	token r = defer(&o, b, a), t, new_b, fresh, retry;

	assert(dc9_withdraw(&o, b, 0) && dc9_retry_cancel(&o, b, r));
	fence_all(&o, b);
	t = dc9_cleanup_begin(&o, b);
	struct dc9_shutdown proof = {
		.freeze = { t, 1 }, .bus = { t, 2 }, .backend = { t, 3 },
		.power = { t, 4 }, .issue_frozen = 1, .all_reads_drained = 1,
		.writes_drained = 1, .backend_idle = 1, .link_idle = 1,
		.panel_safe = 1, .work_drained = 1, .suppliers_exclusive = 1,
		.quiet = { 1, 1, 1, 1, 1 }
	};
	assert(t && dc9_cleanup_done(&o, b, t, &proof));
	new_b = dc9_bind(&o, 1, 0);
	fresh = dc9_probe_begin(&o, new_b);
	assert(new_b && new_b != b && fresh && fresh != a);
	assert(!dc9_probe_failed(&o, b, fresh));
	assert(!dc9_probe_failed(&o, new_b, a));
	retry = defer(&o, new_b, fresh);
	assert(retry != r && !dc9_retry_publish(&o, b, retry, -EIO));
	token w = dc9_retry_claim(&o, new_b, retry);
	assert(w && !dc9_retry_start(&o, b, retry, w) && !dc9_retry_cancel(&o, b, retry));
	assert(!dc9_retry_start(&o, new_b, r, w) && !dc9_retry_cancel(&o, new_b, r));
	assert(dc9_retry_start(&o, new_b, retry, w));
}

static void delayed(enum dc9_source src)
{
	struct dc9_owner o = { 0 };
	token b = dc9_bind(&o, 1, 0), a = dc9_probe_begin(&o, b);
	token r = defer(&o, b, a), id = dc9_produce(&o, b, src);

	token w = dc9_retry_claim(&o, b, r);
	assert(id && w && !dc9_retry_start(&o, b, r, w));
	assert(dc9_produced(&o, b, id, 0));
	assert(dc9_retry_start(&o, b, r, w));
}

static void exhaustion(void)
{
	struct dc9_owner o = { .serial = ~0ULL - 3 };
	token b = dc9_bind(&o, 1, 0), a = dc9_probe_begin(&o, b);
	token r = defer(&o, b, a);

	assert(r == ~0ULL && !dc9_retry_claim(&o, b, r));
	assert(dc9_withdraw(&o, b, 0) && dc9_retry_cancel(&o, b, r));
	assert(!dc9_fence_begin(&o, b, DC9_LINK));
	assert(!dc9_seal(&o, b));
}

static void forced(void)
{
	struct dc9_owner o = { 0 };
	token b = dc9_bind(&o, 1, 0), a = dc9_probe_begin(&o, b), r;

	assert(a && dc9_probe_failed(&o, b, a));
	r = dc9_retry_reserve(&o, b, a);
	assert(r && dc9_withdraw(&o, b, 1));
	assert(dc9_retry_publish(&o, b, r, 1) && dc9_probe_tail(&o, b, a));
	assert(!dc9_retry_claim(&o, b, r) && dc9_retry_cancel(&o, b, r));
	assert(!dc9_fence_begin(&o, b, DC9_LINK) && !dc9_bind(&o, 1, 0));
}

static void unknown(void)
{
	struct dc9_owner o = { 0 };
	token b = dc9_bind(&o, 1, 0), a = dc9_probe_begin(&o, b), r;

	assert(a && dc9_probe_failed(&o, b, a));
	r = dc9_retry_reserve(&o, b, a);
	assert(r);
	dc9_retry_publish(&o, b, r, -EIO);
	assert(o.blocked && !dc9_retry_claim(&o, b, r));
	assert(!dc9_fence_begin(&o, b, DC9_LINK) && !dc9_bind(&o, 1, 0));
}

int main(void)
{
	enum step order[STEPS];

	assert(permute(order, 0, 0) == 240);
	turnover();
	for (enum dc9_source src = DC9_LINK; src < DC9_SOURCE_COUNT; src++)
		delayed(src);
	exhaustion();
	forced();
	unknown();
	return 0;
}
