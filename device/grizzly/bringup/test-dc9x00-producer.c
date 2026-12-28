// SPDX-License-Identifier: GPL-2.0-only
/* Serialized producer callbacks. All fence acknowledgments are synthetic. */
#include "dc9x00-owner-model.h"
#include <assert.h>

#ifdef NDEBUG
#error "Producer schedules require assertions"
#endif

typedef unsigned long long token;

static token close_source(struct dc9_owner *o, token b, enum dc9_source src)
{
	token t = dc9_fence_begin(o, b, src);

	assert(t && !dc9_fence_begin(o, b, src));
	assert(!dc9_seal(o, b) && !dc9_cleanup_begin(o, b));
	assert(!dc9_fence_done(o, b, src, 0, 0));
	assert(!dc9_fence_done(o, b, src, t + 1, -EIO));
	assert(!dc9_fence_done(o, b, src == DC9_LINK ? DC9_DOMAIN : DC9_LINK, t, 0));
	assert(dc9_fence_done(o, b, src, t, 0));
	assert(!dc9_fence_done(o, b, src, t, -EIO));
	assert(!dc9_produce(o, b, src) && !dc9_fence_begin(o, b, src));
	return t;
}

/* Model two domain issuers even when the kernel schedules just one worker.
 * Close each source at its earliest legal boundary, independently checking
 * every failed close against the remaining issuers and withdrawal state.
 */
enum step { LINK_DONE, SUPPLIER_DONE, DOMAIN_A, DOMAIN_B, WITHDRAW, STEPS };

static void replay(const enum step order[])
{
	struct dc9_owner o = { 0 };
	token b = dc9_bind(&o, 1, 0);
	const enum dc9_source src[] = { DC9_LINK, DC9_SUPPLIER, DC9_DOMAIN, DC9_DOMAIN };
	int live[] = { 1, 1, 2 }, withdrawn = 0;
	enum dc9_source cursor = DC9_LINK;
	token ids[WITHDRAW];

	assert(b);
	for (int i = 0; i < WITHDRAW; i++) {
		ids[i] = dc9_produce(&o, b, src[i]);
		assert(ids[i]);
		for (int j = 0; j < i; j++)
			assert(ids[i] != ids[j]);
	}
	assert(!dc9_produce(&o, b, DC9_DOMAIN));
	for (int i = 0; i < STEPS; i++) {
		enum step st = order[i];

		assert(!dc9_seal(&o, b) && !dc9_cleanup_begin(&o, b));
		if (st == WITHDRAW) {
			assert(dc9_withdraw(&o, b, 0));
			withdrawn = 1;
		} else {
			assert(!dc9_produced(&o, b + 1, ids[st], -EIO));
			assert(dc9_produced(&o, b, ids[st], 0));
			assert(!dc9_produced(&o, b, ids[st], -EIO));
			live[src[st]]--;
		}
		while (cursor < DC9_SOURCE_COUNT) {
			for (enum dc9_source s = cursor + 1; s < DC9_SOURCE_COUNT; s++)
				assert(!dc9_fence_begin(&o, b, s));
			if (!withdrawn || live[cursor]) {
				assert(!dc9_fence_begin(&o, b, cursor));
				break;
			}
			close_source(&o, b, cursor);
			cursor++;
		}
	}
	assert(cursor == DC9_SOURCE_COUNT);
	assert(!dc9_cleanup_begin(&o, b) && dc9_seal(&o, b));
	assert(!dc9_seal(&o, b) && dc9_cleanup_begin(&o, b));
}

static int permute(enum step order[], int n, unsigned seen)
{
	int count = 0;

	if (n == STEPS) {
		replay(order);
		return 1;
	}
	for (int i = 0; i < STEPS; i++) {
		if (seen & (1U << i))
			continue;
		order[n] = i;
		count += permute(order, n + 1, seen | (1U << i));
	}
	return count;
}

/* The last link release requests supplier idle, which can create a second
 * domain obligation. Completing the first batch cannot cover the second.
 */
static void cascade(void)
{
	struct dc9_owner o = { 0 };
	token b = dc9_bind(&o, 1, 0);
	token link = dc9_produce(&o, b, DC9_LINK);
	token first = dc9_produce(&o, b, DC9_DOMAIN), idle, second;

	assert(link && first && dc9_withdraw(&o, b, 0));
	assert(!dc9_fence_begin(&o, b, DC9_LINK));
	idle = dc9_produce(&o, b, DC9_SUPPLIER);
	assert(idle && dc9_produced(&o, b, link, 0));
	close_source(&o, b, DC9_LINK);
	assert(!dc9_fence_begin(&o, b, DC9_SUPPLIER));
	second = dc9_produce(&o, b, DC9_DOMAIN);
	assert(second && second != first && dc9_produced(&o, b, idle, 0));
	close_source(&o, b, DC9_SUPPLIER);
	assert(dc9_produced(&o, b, first, 0));
	assert(!dc9_produced(&o, b, first, 0));
	assert(!dc9_fence_begin(&o, b, DC9_DOMAIN) && !dc9_seal(&o, b));
	assert(dc9_produced(&o, b, second, 0));
	close_source(&o, b, DC9_DOMAIN);
	assert(dc9_seal(&o, b) && dc9_cleanup_begin(&o, b));
}

enum cut { STILL_LIVE, ALREADY_DONE, PRODUCER_ERROR, FENCE_ERROR, FORCED };

static void interrupt_fence(enum dc9_source src, enum cut cut)
{
	struct dc9_owner o = { 0 };
	token b = dc9_bind(&o, 1, 0), t, late, retry;

	assert(dc9_withdraw(&o, b, 0));
	for (enum dc9_source s = DC9_LINK; s < src; s++)
		close_source(&o, b, s);
	t = dc9_fence_begin(&o, b, src);
	assert(t);
	if (cut == FORCED) {
		assert(dc9_withdraw(&o, b, 1));
		assert(!dc9_fence_done(&o, b, src, t, 0));
	} else if (cut == FENCE_ERROR) {
		assert(dc9_fence_done(&o, b, src, t, -EIO));
	} else {
		late = dc9_produce(&o, b, src);
		assert(late && !dc9_fence_begin(&o, b, src));
		if (cut != STILL_LIVE)
			assert(dc9_produced(&o, b, late, cut == PRODUCER_ERROR ? -EIO : 0));
		assert(!dc9_fence_begin(&o, b, src));
		assert(!dc9_fence_done(&o, b, src, t, 0));
		if (cut == STILL_LIVE) {
			assert(!dc9_fence_begin(&o, b, src));
			assert(dc9_produced(&o, b, late, 0));
		}
	}
	assert(!dc9_seal(&o, b) && !dc9_cleanup_begin(&o, b));
	retry = dc9_fence_begin(&o, b, src);
	if (cut == STILL_LIVE || cut == ALREADY_DONE) {
		assert(retry && retry != t);
		assert(!dc9_fence_done(&o, b, src, t, -EIO));
		assert(dc9_fence_done(&o, b, src, retry, 0));
		for (enum dc9_source s = src + 1; s < DC9_SOURCE_COUNT; s++)
			close_source(&o, b, s);
		assert(dc9_seal(&o, b) && dc9_cleanup_begin(&o, b));
	} else {
		assert(!retry && o.blocked && !dc9_bind(&o, 1, 0));
	}
}

static void rebind(void)
{
	struct dc9_owner o = { 0 };
	token b = dc9_bind(&o, 1, 0), id = dc9_produce(&o, b, DC9_LINK);
	token old, t, next, fresh;

	assert(id && dc9_withdraw(&o, b, 0) && dc9_produced(&o, b, id, 0));
	old = close_source(&o, b, DC9_LINK);
	close_source(&o, b, DC9_SUPPLIER);
	close_source(&o, b, DC9_DOMAIN);
	assert(dc9_seal(&o, b));
	t = dc9_cleanup_begin(&o, b);
	struct dc9_shutdown proof = {
		.freeze = { t, 1 }, .bus = { t, 2 }, .backend = { t, 3 },
		.power = { t, 4 }, .issue_frozen = 1, .all_reads_drained = 1,
		.writes_drained = 1, .backend_idle = 1, .link_idle = 1,
		.panel_safe = 1, .work_drained = 1, .suppliers_exclusive = 1,
		.quiet = { 1, 1, 1, 1, 1 }
	};
	assert(t && dc9_cleanup_done(&o, b, t, &proof));
	next = dc9_bind(&o, 1, 0);
	assert(next && next != b && !dc9_produce(&o, b, DC9_LINK));
	fresh = dc9_produce(&o, next, DC9_LINK);
	assert(fresh && fresh != id && dc9_withdraw(&o, next, 0));
	assert(!dc9_produced(&o, b, fresh, -EIO));
	assert(!dc9_produced(&o, next, id, -EIO));
	assert(!dc9_fence_begin(&o, next, DC9_LINK));
	assert(dc9_produced(&o, next, fresh, 0));
	t = dc9_fence_begin(&o, next, DC9_LINK);
	assert(t && t != old);
	assert(!dc9_fence_done(&o, b, DC9_LINK, t, -EIO));
	assert(!dc9_fence_done(&o, next, DC9_LINK, old, -EIO));
	assert(dc9_fence_done(&o, next, DC9_LINK, t, 0));
}

static void exhaustion(void)
{
	struct dc9_owner o = { .serial = ~0ULL - 2 };
	token b = dc9_bind(&o, 1, 0), id;

	assert(b && !dc9_produce(&o, b, DC9_SOURCE_COUNT));
	assert(!dc9_produce(&o, b, (enum dc9_source)-1));
	id = dc9_produce(&o, b, DC9_LINK);
	assert(id && !dc9_produce(&o, b, DC9_LINK));
	assert(dc9_withdraw(&o, b, 0) && dc9_produced(&o, b, id, 0));
	assert(!dc9_fence_begin(&o, b, DC9_LINK));
	assert(!dc9_seal(&o, b) && !dc9_cleanup_begin(&o, b));
}

int main(void)
{
	enum step order[STEPS];

	assert(permute(order, 0, 0) == 120);
	cascade();
	rebind();
	exhaustion();
	for (enum dc9_source s = DC9_LINK; s < DC9_SOURCE_COUNT; s++)
		for (enum cut cut = STILL_LIVE; cut <= FORCED; cut++)
			interrupt_fence(s, cut);
	return 0;
}
