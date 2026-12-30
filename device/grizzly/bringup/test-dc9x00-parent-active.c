// SPDX-License-Identifier: GPL-2.0-only
/* Replay one possible ownership mapping for the v127 VO branch order.
 * WR parent-active establishes no supplier path or work identity. The
 * tickets, transfer, callback exits and drop receipts below are injected.
 * Aggregate PO counts do not supply any of them.
 */
#include "test-dc9x00-vblank-fixture.h"

static void history(int unknown, int late_exit)
{
	struct dc9_owner o = { 0 };
	struct dc9_mapping next = { 0 };
	struct dc9_scanout *s = &o.scan;
	token g = setup(&o, &next), worker = 0;
	int puts = 0;

	for (int n = 0; n < 4; n++) {
		token id = dc9_vb_active_begin(s, s->lease, g);

		assert(id && id != worker);
		if (n == 2) {
			assert(dc9_vb_active_done(s, g, id, 0) == DC9_ACTIVE_QUEUE);
			assert(dc9_vb_publish(s, g, id, 1));
			assert(dc9_vb_start(s, g, id) && dc9_vb_got(s, g, id, 0));
			assert(!dc9_vb_exit(s, g, id) && !dc9_vb_temp_begin(s, g, id));
			assert(dc9_vb_retain(s, g, id));
			worker = id;
		} else {
			assert(dc9_vb_active_done(s, g, id, 1) == DC9_ACTIVE_RETAIN);
		}
		if (worker != id || !late_exit)
			assert(dc9_vb_exit(s, g, id));
		assert(dc9_vb_temp_begin(s, g, id));
		assert(!dc9_vb_cancelled(s, g, id));
		assert(dc9_vb_temp_got(s, g, id, 1));
		assert(!dc9_vb_put_begin(s, g, id, DC9_VB_WORKER));
		assert(!dc9_vb_put_begin(s, g, id, DC9_VB_RETAINED));

		for (int j = 0; j < 2; j++) {
			enum dc9_vb_phase k = j ? DC9_VB_RETAINED : DC9_VB_TEMP;
			struct dc9_put_result r = ++puts == unknown ?
						DC9_TEST_UNKNOWN(0) : DC9_TEST_DROP;

			assert(!dc9_vb_put_begin(s, g, id, DC9_VB_WORKER));
			assert(dc9_vb_put_begin(s, g, id, k));
			if (worker && worker != id)
				assert(!dc9_vb_put_done(s, g, worker, k, DC9_TEST_DROP));
			assert(dc9_vb_put_done(s, g, id, k, r));
			assert(!dc9_vb_put_done(s, g, id, k, DC9_TEST_DROP));
			if (puts != unknown)
				continue;
			if (worker && late_exit)
				assert(dc9_vb_exit(s, g, worker));
			assert(o.blocked && !s->pm_error.ticket && s->put_fault.ticket == id);
			assert(s->put_fault.vblank == k && dc9_vb_find(s, g, id));
			assert(!dc9_vb_put_begin(s, g, id, DC9_VB_RETAINED));
			assert(!dc9_vb_put_begin(s, g, id, DC9_VB_TEMP));
			assert(!dc9_vb_active_begin(s, s->lease, g));
			assert(dc9_owner_done(s, g, -ECANCELED) == -EIO);
			assert(dc9_vb_busy(s) && !dc9_drain_begin(s, g));
			assert(next.pinned && s->pipe.scanout_hold);
			return;
		}
	}
	assert(puts == 8 && !unknown && !o.blocked);
	assert(dc9_owner_done(s, g, -ECANCELED) == -ECANCELED);
	if (late_exit) {
		assert(dc9_vb_busy(s) && !dc9_drain_begin(s, g));
		assert(dc9_vb_exit(s, g, worker));
	}
	assert(!dc9_vb_exit(s, g, worker));
	assert(!dc9_vb_busy(s) && dc9_drain_begin(s, g));
	assert(next.pinned && s->pipe.scanout_hold);
}

/* Without a transfer witness the get stays with its worker. A later
 * cancellation or another enable cannot manufacture a retained owner.
 */
static void no_transfer(void)
{
	struct dc9_owner o = { 0 };
	struct dc9_mapping next = { 0 };
	struct dc9_scanout *s = &o.scan;
	token g = setup(&o, &next), a = queue(s, g), b;

	assert(dc9_vb_start(s, g, a) && dc9_vb_got(s, g, a, 0));
	assert(!dc9_vb_temp_begin(s, g, a) && !dc9_vb_exit(s, g, a));
	assert(dc9_vb_disable(s, g, a));
	b = queue(s, g);
	assert(b != a && !dc9_vb_retain(s, g, a));
	assert(dc9_vb_disable(s, g, b) && dc9_vb_cancelled(s, g, b));
	assert(dc9_owner_done(s, g, -ECANCELED) == -ECANCELED);
	assert(!dc9_vb_cancelled(s, g, a) && !dc9_drain_begin(s, g));
	assert(!dc9_vb_put_begin(s, g, a, DC9_VB_RETAINED));
	assert(!dc9_vb_put_begin(s, g, a, DC9_VB_TEMP));
	assert(dc9_vb_busy(s) && next.pinned && s->pipe.scanout_hold);
}

int main(void)
{
	for (int unknown = 0; unknown <= 8; unknown++) {
		history(unknown, 0);
		history(unknown, 1);
	}
	no_transfer();
	return 0;
}
