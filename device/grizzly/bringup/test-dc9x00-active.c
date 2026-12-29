// SPDX-License-Identifier: GPL-2.0-only
/* Model the v121 branch order. Each consumption is an injected premise,
 * never an inference from the aggregate raw or normalized return counts.
 */
#include "test-dc9x00-vblank-fixture.h"

static token begin(struct dc9_scanout *s, token g)
{
	token id = dc9_vb_active_begin(s, s->lease, g);

	assert(id && !dc9_vb_active_begin(s, s->lease, g));
	assert(!dc9_vb_start(s, g, id) && !dc9_vb_cancelled(s, g, id));
	assert(!dc9_vb_publish(s, g, id, 0) && !dc9_vb_publish(s, g, id, 1));
	assert(!dc9_vb_got(s, g, id, 0) && !dc9_vb_exit(s, g, id));
	assert(!dc9_vb_active_done(s, g + 1, id, 1));
	assert(!dc9_vb_active_done(s, g, id + 1, 1));
	return id;
}

static void history(int unknown, int delayed)
{
	struct dc9_owner o = { 0 };
	struct dc9_mapping next = { 0 };
	struct dc9_scanout *s = &o.scan;
	token g = setup(&o, &next), worker = 0;
	int puts = 0;

	for (int n = 0; n < 4; n++) {
		token id = begin(s, g);
		int queued = n == 2;
		enum dc9_active_action a = dc9_vb_active_done(s, g, id, !queued);

		assert(!dc9_vb_active_done(s, g, id, 1));
		if (queued) {
			worker = id;
			assert(a == DC9_ACTIVE_QUEUE && dc9_vb_publish(s, g, id, 1));
			assert(dc9_vb_start(s, g, id) && dc9_vb_disable(s, g, id));
			assert(!dc9_vb_cancelled(s, g, id) && dc9_vb_got(s, g, id, 0));
			assert(!dc9_vb_retain(s, g, id) && !dc9_vb_temp_begin(s, g, id));
		} else {
			assert(a == DC9_ACTIVE_RETAIN && !dc9_vb_start(s, g, id));
			assert(dc9_vb_exit(s, g, id) && dc9_vb_temp_begin(s, g, id));
			assert(dc9_vb_temp_got(s, g, id, 1));
		}
		for (int j = queued; j <= 1; j++) {
			enum dc9_vb_phase k = queued ? DC9_VB_WORKER :
					      j ? DC9_VB_RETAINED : DC9_VB_TEMP;
			struct dc9_put_result r = DC9_TEST_DROP;

			if (++puts == unknown)
				r.drop = DC9_DROP_UNKNOWN;
			assert(dc9_vb_put_begin(s, g, id, k));
			assert(dc9_vb_put_done(s, g, id, k, r));
			assert(!dc9_vb_put_done(s, g, id, k, DC9_TEST_DROP));
			if (puts == unknown) {
				assert(!dc9_vb_put_begin(s, g, id, DC9_VB_RETAINED));
				assert(!dc9_vb_active_begin(s, s->lease, g));
				assert(o.blocked && s->put_fault.ticket == id && !s->pm_error.ticket);
				assert(s->put_fault.vblank == k);
				if (queued || (worker && delayed))
					assert(dc9_vb_exit(s, g, worker));
				if (worker && worker != id)
					assert(!dc9_vb_find(s, g, worker));
				assert(dc9_owner_done(s, g, -ECANCELED) == -EIO);
				assert(!s->pipe.owner && dc9_vb_find(s, g, id));
				assert(!dc9_vb_exit(s, g, id) && !dc9_vb_put_begin(s, g, id, k));
				assert(dc9_vb_busy(s) && !dc9_drain_begin(s, g));
				assert(next.pinned && s->pipe.scanout_hold);
				return;
			}
		}
		if (queued && !delayed)
			assert(dc9_vb_exit(s, g, id));
	}
	if (delayed)
		assert(dc9_vb_busy(s) && dc9_vb_exit(s, g, worker));
	assert(!unknown && puts == 7 && !dc9_vb_busy(s) && !o.blocked);
	assert(next.pinned && s->pipe.scanout_hold);
}

static void late(int result, int stop)
{
	struct dc9_owner o = { 0 };
	struct dc9_mapping next = { 0 };
	struct dc9_scanout *s = &o.scan;
	token g = setup(&o, &next), id = begin(s, g), other = 0;

	if (stop)
		assert(dc9_stop(s, g, DC9_DISABLED));
	else {
		assert(dc9_vb_disable(s, g, id));
		other = queue(s, g);
	}
	assert(!dc9_vb_cancelled(s, g, id));
	if (result > 0) {
		assert(dc9_vb_active_done(s, g, id, result) == DC9_ACTIVE_RELEASE);
		assert(!dc9_vb_retain(s, g, id) && !dc9_vb_exit(s, g, id));
		assert(!dc9_vb_put_begin(s, g, id, DC9_VB_WORKER));
		release_ref(s, g, id, DC9_VB_INLINE);
		assert(dc9_vb_exit(s, g, id));
	} else {
		assert(dc9_vb_active_done(s, g, id, result) == DC9_ACTIVE_END);
	}
	assert(!dc9_vb_find(s, g, id));
	if (other)
		assert(dc9_vb_disable(s, g, other) && dc9_vb_cancelled(s, g, other));
	assert(!dc9_vb_busy(s));
}

/* End panel ownership before the late put returns. A consumed reference
 * can retire its ticket, but the PM error must still prevent teardown.
 */
static void inline_fault(struct dc9_put_result r)
{
	struct dc9_owner o = { 0 };
	struct dc9_mapping next = { 0 };
	struct dc9_scanout *s = &o.scan;
	token g = setup(&o, &next), id = begin(s, g);
	int owed = r.drop != DC9_DROP_CONSUMED;

	assert(dc9_vb_disable(s, g, id));
	assert(dc9_vb_active_done(s, g, id, 1) == DC9_ACTIVE_RELEASE);
	assert(dc9_vb_put_begin(s, g, id, DC9_VB_INLINE));
	assert(dc9_owner_done(s, g, -ECANCELED) == -ECANCELED);
	assert(!s->pipe.owner && !dc9_drain_begin(s, g));
	assert(!dc9_vb_exit(s, g, id));
	assert(!dc9_vb_put_done(s, g, id, DC9_VB_RETAINED, r));
	assert(dc9_vb_put_done(s, g, id, DC9_VB_INLINE, r));
	assert(dc9_vb_exit(s, g, id));
	assert(!dc9_vb_put_done(s, g, id, DC9_VB_INLINE, DC9_TEST_DROP));
	assert(!dc9_vb_put_begin(s, g, id, DC9_VB_INLINE));
	assert(!!dc9_vb_find(s, g, id) == owed && dc9_vb_busy(s) == owed);
	assert(o.blocked && s->put_fault.ticket == id && s->put_fault.vblank == DC9_VB_INLINE);
	assert(s->put_fault.result.drop == r.drop && s->put_fault.result.status == r.status);
	assert(s->pm_error.ticket == (r.status < 0 ? id : 0));
	if (r.status < 0)
		assert(s->pm_error.vblank == DC9_VB_INLINE && s->pm_error.result.status == r.status);
	assert(!dc9_vb_active_begin(s, s->lease, g) && !dc9_drain_begin(s, g));
	assert(dc9_withdraw(&o, o.binding, 0) && !dc9_fence_begin(&o, o.binding, DC9_LINK));
	assert(next.pinned && s->pipe.scanout_hold);
}

int main(void)
{
	struct dc9_owner o = { 0 };
	struct dc9_mapping next = { 0 };
	struct dc9_scanout *s = &o.scan;
	token g = setup(&o, &next), id = begin(s, g);

	assert(dc9_vb_active_done(s, g, id, -EINVAL) == DC9_ACTIVE_END);
	assert(!dc9_vb_busy(s) && !dc9_vb_start(s, g, id));
	inline_fault(DC9_TEST_UNKNOWN(0));
	inline_fault((struct dc9_put_result){ DC9_DROP_CONSUMED, -EINVAL });
	inline_fault((struct dc9_put_result){ DC9_DROP_RESTORED, -EINVAL });
	for (int i = 0; i <= 7; i++)
		for (int delay = 0; delay <= 1; delay++)
			history(i, delay);
	for (int result = -1; result <= 2; result++)
		for (int stop = 0; stop <= 1; stop++)
			late(result, stop);
	return 0;
}
