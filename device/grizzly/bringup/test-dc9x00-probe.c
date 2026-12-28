// SPDX-License-Identifier: GPL-2.0-only
/* Synthetic core dispositions, never inferred from callback errors. */
#include "dc9x00-probe-model.h"
#include "test-dc9x00-fence.h"

#ifdef NDEBUG
#error "Probe tests require assertions"
#endif

typedef unsigned long long token;

static void finish(struct dc9_owner *o, token b, token a)
{
	assert(dc9_probe_failed(o, b, a));
	assert(!dc9_attach_begin(o, b, a, 1, 0));
	assert(!dc9_link_begin(o, b, a, 1));
	assert(dc9_probe_tail(o, b, a));
	assert(!dc9_probe_tail(o, b, a));
}

static void settle(struct dc9_owner *o, token b, token id)
{
	assert(id > 1 && dc9_produced(o, b, id, 0));
	assert(!dc9_produced(o, b, id, -EIO));
}

/* Two users of one object, or two independent objects. A release must
 * transfer idle before allowing the supplier fence to start.
 */
static void links(int shared, int survives, int reverse)
{
	struct dc9_owner o = { 0 };
	token b = dc9_bind(&o, 1, 0), a = dc9_probe_begin(&o, b);
	token x = dc9_link_begin(&o, b, a, 10);
	token y = dc9_link_begin(&o, b, a, shared ? 10 : 11);
	token first = reverse ? y : x, last = reverse ? x : y, r, idle;
	enum dc9_link_event end = survives ? DC9_SURVIVOR_GATED : DC9_WORKER_DONE;

	assert(x && y && x != y && !dc9_link_begin(&o, b, a, 12));
	assert(!dc9_produced(&o, b, x, 0));
	assert(dc9_link_event(&o, b, first, DC9_LINK_USER));
	assert(dc9_link_event(&o, b, last, DC9_LINK_USER));
	assert(dc9_probe_failed(&o, b, a));
	r = dc9_retry_reserve(&o, b, a);
	assert(r && dc9_retry_publish(&o, b, r, 1) && dc9_probe_tail(&o, b, a));
	token w = dc9_retry_claim(&o, b, r);
	assert(w && !dc9_retry_start(&o, b, r, w));
	assert(!dc9_link_event(&o, b, first, end));
	assert(dc9_link_event(&o, b, first, DC9_DROP_USER));
	assert(!dc9_link_event(&o, b, first, DC9_DROP_USER));
	if (shared)
		assert(!dc9_link_event(&o, b, first, end));
	else
		assert(dc9_link_event(&o, b, first, DC9_SURVIVOR_GATED));
	assert(!dc9_retry_start(&o, b, r, w));
	assert(dc9_link_event(&o, b, last, DC9_DROP_USER));
	assert(!dc9_retry_start(&o, b, r, w));
	idle = dc9_link_event(&o, b, last, end);
	assert(idle && !dc9_link_event(&o, b, first, end));
	if (!survives) {
		assert(!dc9_retry_start(&o, b, r, w));
		settle(&o, b, idle);
	}
	token next = dc9_retry_start(&o, b, r, w);
	assert(next && next != a);
	assert(!dc9_link_begin(&o, b, a, 10));
	finish(&o, b, next);
	assert(dc9_worker_done(&o, b, w, 0));
}

static void failed_registration(void)
{
	struct dc9_owner o = { 0 };
	token b = dc9_bind(&o, 1, 0), a = dc9_probe_begin(&o, b);
	token x = dc9_link_begin(&o, b, a, 10), y = dc9_link_begin(&o, b, a, 11);
	token idle, fence;

	assert(dc9_link_event(&o, b, x, DC9_NO_OBJECT));
	assert(dc9_withdraw(&o, b, 0));
	assert(!dc9_link_begin(&o, b, a, 12));
	assert(dc9_link_event(&o, b, y, DC9_RELEASE_PENDING));
	finish(&o, b, a);
	assert(!dc9_fence_begin(&o, b, DC9_LINK));
	assert(!dc9_link_event(&o, b, y, DC9_SURVIVOR_GATED));
	assert(!dc9_link_event(&o, b, y, DC9_NO_OBJECT));
	idle = dc9_link_event(&o, b, y, DC9_WORKER_DONE);
	fence = dc9_fence_begin(&o, b, DC9_LINK);
	assert(fence && dc9_fence_done(&o, b, DC9_LINK, fence, 0));
	assert(!dc9_fence_begin(&o, b, DC9_SUPPLIER));
	settle(&o, b, idle);
}

static void partial(int cut)
{
	struct dc9_owner o = { 0 };
	token b = dc9_bind(&o, 1, 0), a = dc9_probe_begin(&o, b);
	token d[3], off[3];

	for (int i = 0; i < 3; i++) {
		d[i] = dc9_attach_begin(&o, b, a, 7, i);
		assert(d[i] && !dc9_attach_begin(&o, b, a, 7, i));
		assert(!dc9_produced(&o, b, d[i], 0));
		settle(&o, b, dc9_domain_event(&o, b, d[i], DC9_ADDED));
	}
	assert(!dc9_attach_begin(&o, b, a, 8, 0));
	/* KMS skips index zero. Get of the final member can fail. */
	for (int i = 1; i <= 2; i++) {
		assert(dc9_domain_event(&o, b, d[i], DC9_GET));
		assert(!dc9_domain_event(&o, b, d[i], DC9_UNLINKED));
		if (i == 2)
			assert(dc9_withdraw(&o, b, 0));
		assert(dc9_domain_event(&o, b, d[i], i == cut ? DC9_GET_BALANCED : DC9_GET_OK));
	}
	finish(&o, b, a);
	assert(!dc9_domain_event(&o, b, d[0], DC9_GET));
	assert(!dc9_domain_event(&o, b, d[0], DC9_PUT));
	for (int i = 2; i > 0; i--) {
		if (i == cut) {
			assert(!dc9_domain_event(&o, b, d[i], DC9_PUT));
			continue;
		}
		assert(!dc9_domain_event(&o, b, d[i], DC9_UNLINKED));
		assert(dc9_domain_event(&o, b, d[i], DC9_PUT));
		assert(!dc9_domain_event(&o, b, d[i], DC9_UNLINKED));
		settle(&o, b, dc9_domain_event(&o, b, d[i], DC9_PUT_BALANCED));
		assert(!dc9_domain_event(&o, b, d[i], DC9_PUT));
	}
	for (int i = 2; i >= 0; i--) {
		assert(!dc9_domain_event(&o, b, d[i], DC9_DETACH_TAIL));
		assert(dc9_domain_event(&o, b, d[i], DC9_UNLINKED));
		assert(!dc9_domain_event(&o, b, d[i], DC9_ROLLBACK_TAIL));
		assert(!dc9_fence_begin(&o, b, DC9_LINK));
		off[i] = dc9_domain_event(&o, b, d[i], DC9_DETACH_TAIL);
		assert(!dc9_domain_event(&o, b, d[i], DC9_DETACH_TAIL));
	}
	for (int i = 0; i < 3; i++)
		settle(&o, b, off[i]);
	fence_all(&o, b);
	assert(dc9_cleanup_begin(&o, b));
}

static void rollback(int disposition)
{
	struct dc9_owner o = { 0 };
	token b = dc9_bind(&o, 1, 0), a = dc9_probe_begin(&o, b);
	token x = dc9_attach_begin(&o, b, a, 7, 0);
	token y = dc9_attach_begin(&o, b, a, 8, 0);

	assert(x && y && x != y);
	finish(&o, b, a);
	assert(dc9_withdraw(&o, b, 0));
	assert(!dc9_fence_begin(&o, b, DC9_LINK));
	assert(dc9_domain_event(&o, b, x, DC9_NEVER_ADDED));
	assert(!dc9_domain_event(&o, b, x, DC9_ADDED));
	assert(!dc9_fence_begin(&o, b, DC9_LINK));
	if (disposition == 0) {
		assert(!dc9_domain_event(&o, b, y, DC9_DOMAIN_UNKNOWN));
		assert(o.blocked && !dc9_fence_begin(&o, b, DC9_LINK));
		return;
	}
	if (disposition == 1) {
		assert(dc9_domain_event(&o, b, y, DC9_UNLINKED));
		assert(!dc9_fence_begin(&o, b, DC9_LINK));
		assert(!dc9_domain_event(&o, b, y, DC9_DETACH_TAIL));
		assert(dc9_domain_event(&o, b, y, DC9_ROLLBACK_TAIL));
	} else {
		settle(&o, b, dc9_domain_event(&o, b, y, DC9_ADDED));
		assert(!dc9_domain_event(&o, b, y, DC9_GET));
		assert(dc9_domain_event(&o, b, y, DC9_UNLINKED));
		settle(&o, b, dc9_domain_event(&o, b, y, DC9_DETACH_TAIL));
	}
	fence_all(&o, b);
}

static void early(int conflict)
{
	struct dc9_owner o = { 0 };
	token b = dc9_bind(&o, 1, 0), l = dc9_join(&o, b, 1);
	token a = dc9_probe_begin(&o, b), x = dc9_link_begin(&o, b, a, 10);
	token idle = dc9_link_event(&o, b, x, DC9_EARLY_WORKER);

	assert(l && idle && !dc9_link_event(&o, b, x, DC9_EARLY_WORKER));
	assert(!dc9_link_begin(&o, b, a, 10));
	assert(!dc9_queue_resume(&o, b, l));
	finish(&o, b, a);
	if (conflict) {
		assert(!dc9_link_event(&o, b, x, DC9_NO_OBJECT) && o.blocked);
		return;
	}
	assert(dc9_link_event(&o, b, x, DC9_RELEASE_PENDING));
	assert(!dc9_queue_resume(&o, b, l));
	settle(&o, b, idle);
	token w = dc9_queue_resume(&o, b, l);
	assert(w && dc9_enqueue_done(&o, b, w, 1));
	assert(!dc9_probe_begin(&o, b));
	idle = dc9_produce(&o, b, DC9_SUPPLIER);
	assert(idle && !dc9_dispatch_work(&o, b, w));
	settle(&o, b, idle);
	assert(dc9_dispatch_work(&o, b, w) && dc9_complete(&o, b, w, 0));
}

static void capacity(int link)
{
	struct dc9_owner o = { 0 };
	token b = dc9_bind(&o, 1, 0), a = dc9_probe_begin(&o, b);
	token x = dc9_link_begin(&o, b, a, 10);
	token y = dc9_link_begin(&o, b, a, 10);
	token d = dc9_attach_begin(&o, b, a, 7, 0);

	assert(dc9_link_event(&o, b, x, DC9_LINK_USER));
	assert(dc9_link_event(&o, b, y, DC9_RELEASE_PENDING));
	assert(dc9_link_event(&o, b, x, DC9_DROP_USER));
	assert(!dc9_link_event(&o, b, x, DC9_SURVIVOR_GATED));
	for (int i = 0; i < 4; i++)
		assert(dc9_produce(&o, b, DC9_DOMAIN));
	if (link)
		assert(!dc9_link_event(&o, b, y, DC9_WORKER_DONE));
	else
		assert(!dc9_domain_event(&o, b, d, DC9_ADDED));
	assert(o.blocked && !dc9_seal(&o, b));
}

int main(void)
{
	for (int i = 0; i < 8; i++)
		links(i & 1, i & 2, i & 4);
	failed_registration();
	partial(0);
	partial(2);
	for (int i = 0; i < 3; i++)
		rollback(i);
	for (int i = 0; i < 2; i++) {
		early(i);
		capacity(i);
	}
	return 0;
}
