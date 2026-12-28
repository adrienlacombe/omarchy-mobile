// SPDX-License-Identifier: GPL-2.0-only
/* Deterministic owner-lock cuts. PM results and final puts are synthetic. */
#include "dc9x00-async-model.h"
#include "test-dc9x00-fence.h"

#ifdef NDEBUG
#error "Async schedules require assertions"
#endif

typedef unsigned long long token;

enum step { ENTER, START, PARENT, SUPPLIER, FAIL, BALANCE, TAIL, RETURN, END };

/* Independently place scheduler return and withdrawal at every boundary.
 * A denied decision is consumed even if the blocking condition clears.
 */
static void cuts(int issuer, int close, int force)
{
	struct dc9_owner o = { 0 };
	token b = dc9_bind(&o, 1, 0), c = 0, s = dc9_schedule(&o, b, 0, &c);
	token a = 0, parent = 0, supplier = 0;

	assert(s && c && s != c && !dc9_callback_done(&o, b, c, 0));
	assert(!dc9_callback_enter(&o, b, s) && !dc9_schedule_done(&o, b, c, 1));
	assert(!dc9_callback_enter(&o, b + 1, c) && !dc9_callback_start(&o, b, c));
	for (int i = 0; i <= END; i++) {
		if (i == close)
			assert(dc9_withdraw(&o, b, force));
		if (i == issuer) {
			assert(dc9_schedule_done(&o, b, s, 1));
			assert(!dc9_schedule_done(&o, b, s, 1));
		}
		if (i == END)
			break;
		assert(dc9_async_pending(&o) && !dc9_probe_begin(&o, b));
		assert(!dc9_join(&o, b, 1) && !dc9_fence_begin(&o, b, DC9_LINK));
		switch (i) {
		case ENTER:
			assert(dc9_callback_enter(&o, b, c) && !dc9_callback_enter(&o, b, c));
			break;
		case START:
			a = dc9_callback_start(&o, b, c);
			assert(!!a == (close > START) && !dc9_callback_start(&o, b, c));
			break;
		case PARENT:
			parent = dc9_probe_get(&o, b, a, DC9_PARENT_PM);
			assert(!!parent == (close > PARENT));
			assert(!dc9_probe_get(&o, b, a, DC9_PARENT_PM));
			break;
		case SUPPLIER:
			supplier = dc9_probe_get(&o, b, a, DC9_SUPPLIER_PM);
			assert(!!supplier == (close > SUPPLIER));
			break;
		case FAIL:
			if (a) {
				assert(!dc9_callback_done(&o, b, c, 0));
				assert(dc9_probe_failed(&o, b, a));
				if (parent)
					assert(!dc9_probe_tail(&o, b, a));
			}
			break;
		case BALANCE:
			if (parent)
				assert(dc9_probe_put(&o, b, parent, 0));
			assert(!dc9_probe_put(&o, b, parent, 0));
			if (supplier) {
				assert(!dc9_probe_tail(&o, b, a));
				assert(dc9_probe_put(&o, b, supplier, 0));
			}
			break;
		case TAIL:
			if (a)
				assert(dc9_probe_tail(&o, b, a));
			break;
		case RETURN:
			assert(dc9_callback_done(&o, b, c, 0));
			assert(!dc9_callback_done(&o, b, c, 0));
			assert(dc9_async_pending(&o) == (issuer == END));
			if (issuer == END && close < END)
				assert(!dc9_fence_begin(&o, b, DC9_LINK));
			break;
		}
	}
	assert(!dc9_async_pending(&o));
	if (!force)
		fence_all(&o, b);
	else
		assert(o.blocked && !dc9_fence_begin(&o, b, DC9_LINK));
}

static void nested(void)
{
	struct dc9_owner o = { 0 };
	token b = dc9_bind(&o, 1, 0), x, y, spare = 0;
	token s = dc9_schedule(&o, b, 0, &x), t, a, r, w;

	assert(s && dc9_callback_enter(&o, b, x));
	a = dc9_callback_start(&o, b, x);
	assert(a && !dc9_schedule(&o, b, 0, &spare));
	t = dc9_schedule(&o, b, a, &y);
	assert(t && !dc9_schedule(&o, b, a, &spare) && !spare);
	assert(dc9_callback_enter(&o, b, y) && !dc9_callback_start(&o, b, y));
	assert(dc9_probe_failed(&o, b, a));
	r = dc9_retry_reserve(&o, b, a);
	assert(r && !dc9_probe_tail(&o, b, a));
	assert(dc9_retry_publish(&o, b, r, 1) && dc9_probe_tail(&o, b, a));
	w = dc9_retry_claim(&o, b, r);
	assert(w && !dc9_retry_start(&o, b, r, w));
	assert(dc9_callback_done(&o, b, x, 0) && dc9_schedule_done(&o, b, t, 1));
	assert(!dc9_retry_start(&o, b, r, w) && dc9_callback_done(&o, b, y, 0));
	assert(!dc9_retry_start(&o, b, r, w) && dc9_schedule_done(&o, b, s, 1));
	a = dc9_retry_start(&o, b, r, w);
	assert(a && dc9_probe_failed(&o, b, a) && dc9_probe_tail(&o, b, a));
	assert(dc9_worker_done(&o, b, w, 0));
	t = dc9_schedule(&o, b, 0, &y);
	assert(t && !dc9_callback_enter(&o, b, x));
	assert(dc9_schedule_done(&o, b, t, 0) && !dc9_callback_enter(&o, b, y));
	assert(dc9_withdraw(&o, b, 0));
	fence_all(&o, b);
}

static void uncertain(int which)
{
	struct dc9_owner o = { 0 };
	token b = dc9_bind(&o, 1, 0), c, s = dc9_schedule(&o, b, 0, &c);

	assert(s && dc9_callback_enter(&o, b, c));
	if (which == 0) {
		assert(dc9_callback_done(&o, b, c, 0));
		assert(!dc9_schedule_done(&o, b, s, 0));
		assert(!dc9_schedule_done(&o, b, s, 1));
	} else if (which == 1) {
		assert(!dc9_callback_done(&o, b, c, -1));
		assert(!dc9_callback_done(&o, b, c, 0));
		assert(dc9_schedule_done(&o, b, s, 1));
	} else {
		token a = dc9_callback_start(&o, b, c);
		token p = dc9_probe_get(&o, b, a, DC9_PARENT_PM);
		token q = dc9_probe_get(&o, b, a, DC9_SUPPLIER_PM);

		assert(p && q && !dc9_probe_put(&o, b, p, -1));
		assert(!dc9_probe_put(&o, b, p, 0) && dc9_probe_put(&o, b, q, 0));
		assert(dc9_probe_failed(&o, b, a) && !dc9_probe_tail(&o, b, a));
	}
	assert(o.blocked && dc9_async_pending(&o) && !dc9_fence_begin(&o, b, DC9_LINK));
}

/* A failed get_sync still needs a put. A callback competing during
 * the first callback's final put cannot reuse its rejected decision.
 */
static void overlap(void)
{
	struct dc9_owner o = { 0 };
	token b = dc9_bind(&o, 1, 0), x, y;
	token s = dc9_schedule(&o, b, 0, &x), t = dc9_schedule(&o, b, 0, &y);
	token a, p;

	assert(s && t && dc9_schedule_done(&o, b, t, 1));
	assert(dc9_callback_enter(&o, b, x) && dc9_callback_enter(&o, b, y));
	a = dc9_callback_start(&o, b, x);
	assert(a && !dc9_probe_get(&o, b, a, (enum dc9_probe_target)-1));
	p = dc9_probe_get(&o, b, a, DC9_PARENT_PM);
	assert(p && dc9_probe_failed(&o, b, a));
	assert(!dc9_probe_get(&o, b, a, DC9_SUPPLIER_PM) && !dc9_probe_tail(&o, b, a));
	assert(dc9_probe_put(&o, b, p, 0) && dc9_probe_tail(&o, b, a));
	assert(!dc9_callback_start(&o, b, y));
	assert(dc9_callback_done(&o, b, x, 0) && dc9_schedule_done(&o, b, s, 1));
	assert(!dc9_callback_start(&o, b, y));
	assert(!dc9_probe_get(&o, b, a, DC9_PARENT_PM));
	assert(dc9_callback_done(&o, b, y, 0) && dc9_withdraw(&o, b, 0));
	fence_all(&o, b);
}

int main(void)
{
	struct dc9_owner o = { 0 };
	token b = dc9_bind(&o, 1, 0), c = 0;

	for (int i = 0; i <= END; i++)
		for (int j = 0; j <= END; j++)
			for (int k = 0; k < 2; k++)
				cuts(i, j, k);
	nested();
	overlap();
	for (int i = 0; i < 3; i++)
		uncertain(i);
	o.serial = ~0ULL - 1;
	assert(!dc9_schedule(&o, b, 0, &c) && !c && !dc9_async_pending(&o));
	return 0;
}
