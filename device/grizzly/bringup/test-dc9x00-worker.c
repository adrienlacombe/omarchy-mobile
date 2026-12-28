// SPDX-License-Identifier: GPL-2.0-only
/* Serialized deferred-list and worker events. All final puts are synthetic. */
#include "dc9x00-probe-model.h"
#include "test-dc9x00-fence.h"

#ifdef NDEBUG
#error "Worker schedules require assertions"
#endif

typedef unsigned long long token;

static token publish(struct dc9_owner *o, token b, token a)
{
	assert(a && dc9_probe_failed(o, b, a));
	token r = dc9_retry_reserve(o, b, a);

	assert(r && !dc9_retry_claim(o, b, r));
	assert(dc9_retry_publish(o, b, r, 1));
	return r;
}

enum step { CLAIM, OLD_TAIL, CANCEL, START, NEW_TAIL, PUT, WITHDRAW, STEPS };

/* Each operation gets one turn, even when too early. Keep the outstanding
 * obligations independently of the model, then settle any remaining ones.
 */
static void replay(const enum step order[], int force)
{
	struct dc9_owner o = { 0 };
	token b = dc9_bind(&o, 1, 0), a = dc9_probe_begin(&o, b);
	token r = publish(&o, b, a), w = 0, next = 0;
	int old = 1, queued = 1, worker = 0, active = 0, closed = 0;

	for (int i = 0; i < STEPS; i++) {
		switch (order[i]) {
		case CLAIM:
			w = dc9_retry_claim(&o, b, r);
			assert(!!w == (queued && !closed));
			if (w) {
				assert(w != r && w != a);
				worker = 1;
				queued = 0;
				assert(!dc9_retry_claim(&o, b, r));
				assert(!dc9_retry_cancel(&o, b, r));
			}
			break;
		case OLD_TAIL:
			assert(dc9_probe_tail(&o, b, a));
			old = 0;
			break;
		case CANCEL:
			assert(!!dc9_retry_cancel(&o, b, r) == queued);
			queued = 0;
			break;
		case START:
			next = dc9_retry_start(&o, b, r, w);
			assert(!!next == (worker && !old && !closed));
			if (next) {
				assert(next != w && next != r && next != a);
				assert(dc9_probe_failed(&o, b, next));
				active = 1;
			}
			break;
		case NEW_TAIL:
			assert(!!dc9_probe_tail(&o, b, next) == active);
			active = 0;
			break;
		case PUT:
			assert(!!dc9_worker_done(&o, b, w, 0) == (worker && !active));
			if (!active)
				worker = 0;
			break;
		case WITHDRAW:
			assert(dc9_withdraw(&o, b, force));
			closed = 1;
			break;
		default:
			assert(0);
		}
		if (old || queued || worker || active) {
			assert(!dc9_fence_begin(&o, b, DC9_LINK));
			assert(!dc9_probe_begin(&o, b));
		}
	}
	if (old)
		assert(dc9_probe_tail(&o, b, a));
	if (active)
		assert(dc9_probe_tail(&o, b, next));
	if (worker)
		assert(dc9_worker_done(&o, b, w, 0));
	assert(!dc9_worker_done(&o, b, w, -EIO));
	assert(!!dc9_retry_cancel(&o, b, r) == queued);
	if (force) {
		assert(o.blocked && !dc9_fence_begin(&o, b, DC9_LINK));
	} else {
		fence_all(&o, b);
		assert(dc9_cleanup_begin(&o, b));
	}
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

static void repeated(int cancel_successor)
{
	struct dc9_owner o = { 0 };
	token b = dc9_bind(&o, 1, 0), a = dc9_probe_begin(&o, b);
	token r = publish(&o, b, a), previous = 0;

	assert(dc9_probe_tail(&o, b, a));
	for (int i = 0; i < 32; i++) {
		token w = dc9_retry_claim(&o, b, r);

		assert(w && w != previous);
		assert(!dc9_worker_done(&o, b, previous, -EIO));
		assert(!dc9_worker_done(&o, b + 1, w, -EIO));
		assert(!dc9_produced(&o, b, w, -EIO));
		assert(!dc9_retry_start(&o, b, r, previous));
		assert(!dc9_retry_start(&o, b + 1, r, w));
		a = dc9_retry_start(&o, b, r, w);
		assert(a && !dc9_retry_start(&o, b, r, w));
		token successor = publish(&o, b, a);

		assert(successor != r && !dc9_retry_cancel(&o, b, r));
		assert(!dc9_worker_done(&o, b, w, 0));
		assert(dc9_probe_tail(&o, b, a));
		assert(!dc9_retry_claim(&o, b, successor));
		assert(!dc9_retry_start(&o, b, successor, w));
		if (i == 31 && cancel_successor) {
			assert(dc9_retry_cancel(&o, b, successor));
			assert(!dc9_probe_begin(&o, b));
			assert(dc9_withdraw(&o, b, 0));
			assert(!dc9_fence_begin(&o, b, DC9_LINK));
		}
		assert(dc9_worker_done(&o, b, w, 0));
		previous = w;
		r = successor;
	}
	if (!cancel_successor) {
		assert(dc9_withdraw(&o, b, 0));
		assert(!dc9_fence_begin(&o, b, DC9_LINK));
		assert(dc9_retry_cancel(&o, b, r));
	}
	fence_all(&o, b);
}

static void exhausted_after_claim(void)
{
	struct dc9_owner o = { .serial = ~0ULL - 4 };
	token b = dc9_bind(&o, 1, 0), a = dc9_probe_begin(&o, b);
	token r = publish(&o, b, a), w = dc9_retry_claim(&o, b, r);

	assert(w == ~0ULL && dc9_probe_tail(&o, b, a));
	assert(!dc9_retry_start(&o, b, r, w));
	assert(!dc9_retry_cancel(&o, b, r) && dc9_probing(&o));
	assert(dc9_worker_done(&o, b, w, 0));
	assert(!dc9_probing(&o) && !dc9_probe_begin(&o, b));
}

static void uncertain_put(int started)
{
	struct dc9_owner o = { 0 };
	token b = dc9_bind(&o, 1, 0), a = dc9_probe_begin(&o, b);
	token r = publish(&o, b, a), w = dc9_retry_claim(&o, b, r);

	assert(w && dc9_probe_tail(&o, b, a));
	if (started) {
		token next = dc9_retry_start(&o, b, r, w);

		assert(next && dc9_probe_failed(&o, b, next) && dc9_probe_tail(&o, b, next));
	}
	assert(dc9_worker_done(&o, b, w, -EIO));
	assert(o.blocked && dc9_probing(&o));
	assert(!dc9_worker_done(&o, b, w, 0) && !dc9_worker_done(&o, b, w, -EIO));
	assert(!dc9_retry_cancel(&o, b, r) && !dc9_fence_begin(&o, b, DC9_LINK));
}

/* A separate downstream callback can outlive the worker. Its producer
 * pin must survive the worker's put, including after another deferral.
 */
static void downstream(int withdraw)
{
	struct dc9_owner o = { 0 };
	token b = dc9_bind(&o, 1, 0), a = dc9_probe_begin(&o, b);
	token r = publish(&o, b, a), w = dc9_retry_claim(&o, b, r);
	token next, successor, callback, fresh;

	assert(w && dc9_probe_tail(&o, b, a));
	next = dc9_retry_start(&o, b, r, w);
	callback = dc9_produce(&o, b, DC9_LINK);
	successor = publish(&o, b, next);
	assert(callback && dc9_probe_tail(&o, b, next));
	assert(dc9_worker_done(&o, b, w, 0));
	if (withdraw) {
		assert(dc9_withdraw(&o, b, 0) && dc9_retry_cancel(&o, b, successor));
		assert(!dc9_fence_begin(&o, b, DC9_LINK));
		assert(dc9_produced(&o, b, callback, 0));
	} else {
		fresh = dc9_retry_claim(&o, b, successor);
		assert(fresh && !dc9_retry_start(&o, b, successor, fresh));
		assert(dc9_produced(&o, b, callback, 0));
		next = dc9_retry_start(&o, b, successor, fresh);
		assert(next && dc9_probe_failed(&o, b, next) && dc9_probe_tail(&o, b, next));
		assert(dc9_withdraw(&o, b, 0) && dc9_worker_done(&o, b, fresh, 0));
	}
	fence_all(&o, b);
}

int main(void)
{
	enum step order[STEPS];

	assert(permute(order, 0, 0) == 10080);
	exhausted_after_claim();
	uncertain_put(0);
	uncertain_put(1);
	downstream(0);
	downstream(1);
	repeated(0);
	repeated(1);
	return 0;
}
