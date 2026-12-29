// SPDX-License-Identifier: GPL-2.0-only
/* Serialized lock boundaries. PM calls and worker dispatch are simulated. */
#include "test-dc9x00-vblank-fixture.h"

/* Insert disable before dispatch, during the get, before the locked
 * decision or after retention. Run the replacement before settling A.
 */
static void race(int cut)
{
	struct dc9_owner o = { 0 };
	struct dc9_mapping next = { 0 };
	struct dc9_scanout *s = &o.scan;
	token g = setup(&o, &next), a = queue(s, g), b;

	assert(!dc9_vb_cancelled(s, g, a));
	if (cut > 0)
		assert(dc9_vb_start(s, g, a));
	if (cut > 1)
		assert(dc9_vb_got(s, g, a, 0));
	if (cut == 3) {
		assert(dc9_vb_retain(s, g, a));
		assert(!dc9_vb_retain(s, g, a));
		assert(!dc9_vb_put_begin(s, g, a, DC9_VB_RETAINED));
		assert(dc9_vb_exit(s, g, a));
	}
	assert(dc9_vb_disable(s, g, a));
	assert(!dc9_vb_disable(s, g, a));
	b = queue(s, g);
	assert(a != b && !dc9_vb_retain(s, g, a));
	assert(!dc9_complete(&o, o.binding, a, 0));
	assert(!dc9_cancel_work(&o, o.binding, b));
	assert(dc9_vb_start(s, g, b));
	assert(dc9_vb_got(s, g, b, 0));
	assert(dc9_vb_retain(s, g, b));
	assert(dc9_vb_exit(s, g, b));
	if (!cut) {
		assert(dc9_vb_cancelled(s, g, a));
		assert(!dc9_vb_cancelled(s, g, a));
		assert(!dc9_vb_start(s, g, a));
	} else if (cut < 3) {
		assert(!dc9_vb_cancelled(s, g, a));
		if (cut == 1)
			assert(dc9_vb_got(s, g, a, 0));
		assert(!dc9_vb_got(s, g, a, 0));
		assert(!dc9_vb_retain(s, g, a));
		assert(!dc9_vb_exit(s, g, a));
		release_ref(s, g, a, DC9_VB_WORKER);
		assert(dc9_vb_exit(s, g, a));
	} else {
		release_ref(s, g, a, DC9_VB_RETAINED);
	}
	assert(!dc9_vb_exit(s, g, a) && !dc9_vb_disable(s, g, a));
	assert(dc9_vb_busy(s) && !dc9_vb_queue(s, s->lease, g));
	assert(dc9_vb_disable(s, g, b));
	release_ref(s, g, b, DC9_VB_RETAINED);
	assert(!dc9_vb_busy(s) && next.pinned && s->pipe.scanout_hold);
	assert(!s->cookie && s->flip.phase == DC9_IDLE && !s->flip.event);
}

static void publication(void)
{
	struct dc9_owner o = { 0 };
	struct dc9_mapping next = { 0 };
	struct dc9_scanout *s = &o.scan;
	token g = setup(&o, &next), id;

	assert(!dc9_vb_queue(s, 0, g));
	assert(!dc9_vb_queue(s, s->lease + 1, g));
	assert(!dc9_vb_queue(s, s->lease, g + 1));
	id = dc9_vb_queue(s, s->lease, g);
	assert(id && !dc9_vb_start(s, g, 0));
	assert(!dc9_vb_disable(s, g + 1, id));
	assert(dc9_vb_publish(s, g, id, 0));
	assert(!dc9_vb_busy(s) && !dc9_vb_start(s, g, id));

	/* The worker may finish before the enqueue caller returns. */
	id = dc9_vb_queue(s, s->lease, g);
	assert(id && dc9_vb_start(s, g, id));
	assert(dc9_vb_got(s, g, id, -EIO));
	assert(!dc9_vb_retain(s, g, id));
	assert(!dc9_vb_put_begin(s, g, id, DC9_VB_WORKER));
	assert(dc9_vb_exit(s, g, id));
	assert(dc9_vb_busy(s) && dc9_vb_publish(s, g, id, 1));
	assert(!dc9_vb_busy(s));
}

static struct dc9_shutdown evidence(token t)
{
	return (struct dc9_shutdown){
		.freeze = { t, 1 }, .bus = { t, 2 }, .backend = { t, 3 },
		.power = { t, 4 }, .issue_frozen = 1, .all_reads_drained = 1,
		.writes_drained = 1, .backend_idle = 1, .link_idle = 1,
		.panel_safe = 1, .work_drained = 1, .suppliers_exclusive = 1,
		.quiet = { 1, 1, 1, 1, 1 }
	};
}

static void teardown(int withdraw)
{
	struct dc9_owner o = { 0 };
	struct dc9_mapping next = { 0 };
	struct dc9_scanout *s = &o.scan;
	token g = setup(&o, &next), a = queue(s, g), b = o.binding, t, fresh;
	struct dc9_shutdown p;

	assert(dc9_vb_start(s, g, a));
	assert(dc9_vb_disable(s, g, a));
	assert(dc9_owner_done(s, g, -ECANCELED) < 0);
	assert(!s->pipe.owner && s->pipe.stopping && !s->pipe.pinned);
	if (withdraw)
		assert(dc9_withdraw(&o, b, 0));
	assert(!dc9_vb_queue(s, s->lease, g));
	assert(!dc9_drain_begin(s, g));
	assert(dc9_vb_got(s, g, a, 0));
	assert(!dc9_vb_retain(s, g, a));
	assert(!dc9_fence_begin(&o, b, DC9_LINK));
	release_ref(s, g, a, DC9_VB_WORKER);
	assert(!dc9_drain_begin(s, g) && !dc9_fence_begin(&o, b, DC9_LINK));
	assert(dc9_vb_exit(s, g, a));
	if (withdraw)
		fence_all(&o, b);
	t = dc9_drain_begin(s, g);
	assert(t && next.pinned);
	p = evidence(t);
	assert(dc9_release(s, g, t, &p));
	assert(!next.pinned && !s->pipe.powered);
	assert(dc9_leave(&o, b, o.clients[0]));
	if (!withdraw) {
		assert(dc9_withdraw(&o, b, 0));
		fence_all(&o, b);
	}
	t = dc9_cleanup_begin(&o, b);
	p = evidence(t);
	assert(t && dc9_cleanup_done(&o, b, t, &p));
	fresh = setup(&o, &next);
	assert(fresh != g && o.binding != b);
	t = queue(s, fresh);
	assert(!dc9_vb_disable(s, g, t) && !dc9_vb_disable(s, g, a));
	assert(!dc9_vb_put_done(s, g, a, DC9_VB_WORKER, DC9_TEST_DROP));
	assert(dc9_vb_disable(s, fresh, t) && dc9_vb_cancelled(s, fresh, t));
	assert(!dc9_vb_busy(s));
}

static void uncertain(int cut)
{
	struct dc9_owner o = { 0 };
	struct dc9_mapping next = { 0 };
	struct dc9_scanout *s = &o.scan;
	token g = setup(&o, &next), a = dc9_vb_queue(s, s->lease, g);

	assert(a);
	if (!cut) {
		dc9_vb_publish(s, g, a, -1);
	} else if (cut == 1) {
		assert(dc9_vb_start(s, g, a));
		dc9_vb_publish(s, g, a, 0);
	} else {
		assert(dc9_vb_publish(s, g, a, 1) && dc9_vb_start(s, g, a));
		if (cut == 2) {
			dc9_vb_got(s, g, a, 1);
		} else {
			enum dc9_vb_phase kind = cut == 3 ? DC9_VB_WORKER : DC9_VB_RETAINED;

			assert(dc9_vb_got(s, g, a, 0));
			if (kind == DC9_VB_RETAINED)
				assert(dc9_vb_retain(s, g, a));
			assert(dc9_vb_disable(s, g, a));
			assert(dc9_vb_put_begin(s, g, a, kind));
			dc9_vb_put_done(s, g, a, kind, DC9_TEST_UNKNOWN(-EIO));
			assert(!dc9_vb_put_begin(s, g, a, kind));
			assert(!dc9_vb_put_done(s, g, a, kind, DC9_TEST_DROP));
		}
	}
	assert(o.blocked && next.pinned && dc9_vb_busy(s));
	assert(!dc9_vb_queue(s, s->lease, g) && !dc9_drain_begin(s, g));
}

/* Exhaust both slots with disabled callbacks. Reuse storage, never IDs. */
static void bounded(void)
{
	struct dc9_owner o = { 0 };
	struct dc9_mapping next = { 0 };
	struct dc9_scanout *s = &o.scan;
	token g = setup(&o, &next), a, b, c;
	token be = dc9_get_begin(s, g, DC9_BE_RESET);

	assert(be && !dc9_vb_queue(s, s->lease, g));
	assert(!dc9_get_done(s, g, be, 0));
	assert(!dc9_vb_queue(s, s->lease, g));
	assert(dc9_put_begin(s, g, be));
	assert(!dc9_vb_queue(s, s->lease, g));
	assert(dc9_put_done(s, g, be, DC9_TEST_DROP));
	a = queue(s, g);
	assert(!dc9_get_begin(s, g, DC9_BE_RESET));
	assert(dc9_vb_disable(s, g, a));
	b = queue(s, g);
	assert(dc9_vb_disable(s, g, b));
	assert(!dc9_vb_queue(s, s->lease, g));
	assert(dc9_vb_cancelled(s, g, a));
	o.serial = ~0ULL - 1;
	c = queue(s, g);
	assert(c == ~0ULL && !dc9_vb_start(s, g, a));
	assert(!dc9_vb_disable(s, g, a) && dc9_vb_disable(s, g, c));
	assert(dc9_vb_cancelled(s, g, c) && dc9_vb_cancelled(s, g, b));
	assert(!dc9_vb_busy(s) && !dc9_vb_queue(s, s->lease, g));
}

/* Forced loss closes admission, even after a late success is settled. */
static void forced(void)
{
	struct dc9_owner o = { 0 };
	struct dc9_mapping next = { 0 };
	struct dc9_scanout *s = &o.scan;
	token g = setup(&o, &next), a = queue(s, g);

	assert(dc9_vb_start(s, g, a));
	assert(dc9_withdraw(&o, o.binding, 1));
	assert(dc9_vb_got(s, g, a, 0));
	assert(!dc9_vb_retain(s, g, a));
	release_ref(s, g, a, DC9_VB_WORKER);
	assert(dc9_vb_exit(s, g, a));
	assert(dc9_owner_done(s, g, -ECANCELED) < 0);
	assert(!dc9_vb_busy(s) && !dc9_vb_queue(s, s->lease, g));
	assert(!dc9_fence_begin(&o, o.binding, DC9_LINK));
	assert(!dc9_drain_begin(s, g) && next.pinned && o.blocked);
}

/* Publication uncertainty pins the callback record but must never
 * overwrite the direction or ownership of an outstanding PM operation.
 */
static void issuer_fault(int cut)
{
	struct dc9_owner o = { 0 };
	struct dc9_mapping next = { 0 };
	struct dc9_scanout *s = &o.scan;
	token g = setup(&o, &next), a = dc9_vb_queue(s, s->lease, g);
	int kind = cut == 2 ? DC9_VB_RETAINED : DC9_VB_WORKER;

	assert(a && dc9_vb_start(s, g, a));
	if (cut) {
		assert(dc9_vb_got(s, g, a, 0));
		if (cut == 2)
			assert(dc9_vb_retain(s, g, a));
		assert(dc9_vb_disable(s, g, a));
		assert(dc9_vb_put_begin(s, g, a, kind));
	}
	assert(!dc9_vb_publish(s, g, a, -1));
	assert(!dc9_vb_publish(s, g, a, 1));
	if (!cut) {
		assert(dc9_vb_got(s, g, a, 0));
		assert(!dc9_vb_retain(s, g, a));
		assert(dc9_vb_put_begin(s, g, a, kind));
	}
	assert(dc9_vb_put_done(s, g, a, kind, DC9_TEST_DROP));
	assert(!dc9_vb_put_done(s, g, a, kind, DC9_TEST_DROP));
	assert(dc9_vb_exit(s, g, a));
	assert(o.blocked && dc9_vb_busy(s) && next.pinned);
}

/* The previous worker completes while its replacement is still pending. */
static void pending_replacement(void)
{
	struct dc9_owner o = { 0 };
	struct dc9_mapping next = { 0 };
	struct dc9_scanout *s = &o.scan;
	token g = setup(&o, &next), a = queue(s, g), b;

	assert(dc9_vb_start(s, g, a) && dc9_vb_disable(s, g, a));
	b = queue(s, g);
	assert(dc9_vb_got(s, g, a, 0) && !dc9_vb_retain(s, g, a));
	release_ref(s, g, a, DC9_VB_WORKER);
	assert(dc9_vb_exit(s, g, a));
	assert(dc9_vb_start(s, g, b) && dc9_vb_got(s, g, b, 0));
	assert(dc9_vb_retain(s, g, b));
	assert(dc9_owner_done(s, g, -ECANCELED) < 0);
	assert(!dc9_drain_begin(s, g));
	release_ref(s, g, b, DC9_VB_RETAINED);
	assert(!dc9_drain_begin(s, g));
	assert(dc9_vb_exit(s, g, b) && dc9_drain_begin(s, g));
}

/* Neither a queued callback nor a completed worker releases the
 * publisher. A clean stop needs proof from both sides in either order.
 */
static void publication_stop(int ran)
{
	struct dc9_owner o = { 0 };
	struct dc9_mapping next = { 0 };
	struct dc9_scanout *s = &o.scan;
	token g = setup(&o, &next), a = dc9_vb_queue(s, s->lease, g);

	assert(a);
	if (ran) {
		assert(dc9_vb_start(s, g, a));
		assert(dc9_vb_got(s, g, a, 0));
		assert(dc9_vb_retain(s, g, a) && dc9_vb_exit(s, g, a));
	}
	assert(dc9_owner_done(s, g, -ECANCELED) < 0);
	if (ran)
		release_ref(s, g, a, DC9_VB_RETAINED);
	assert(!dc9_vb_start(s, g, a) && !dc9_vb_cancelled(s, g, a));
	assert(!dc9_drain_begin(s, g));
	assert(dc9_vb_publish(s, g, a, 1));
	if (!ran) {
		assert(!dc9_drain_begin(s, g));
		assert(dc9_vb_cancelled(s, g, a));
	}
	assert(!dc9_vb_busy(s) && dc9_drain_begin(s, g));
}

/* Disable can use the temporary reference only before a replacement.
 * The publisher and enable worker may still be returning independently.
 */
static void disable_callback(int cut)
{
	struct dc9_owner o = { 0 };
	struct dc9_mapping next = { 0 };
	struct dc9_scanout *s = &o.scan;
	token g = setup(&o, &next), a = dc9_vb_queue(s, s->lease, g), b;

	assert(a && dc9_vb_start(s, g, a) && dc9_vb_got(s, g, a, 0));
	assert(dc9_vb_retain(s, g, a) && dc9_vb_temp_begin(s, g, a));
	assert(!dc9_vb_temp_enter(s, g, a));
	if (cut == 0) {
		b = queue(s, g);
		assert(dc9_vb_disable(s, g, b) && dc9_vb_cancelled(s, g, b));
	}
	assert(dc9_vb_temp_got(s, g, a, 1));
	assert(!dc9_vb_temp_leave(s, g, a));
	if (cut == 1) {
		b = dc9_vb_queue(s, s->lease, g);
		assert(b && dc9_vb_publish(s, g, b, 0));
	}
	if (cut >= 2) {
		assert(dc9_vb_temp_enter(s, g, a));
		assert(!dc9_vb_temp_enter(s, g, a));
		assert(!dc9_vb_queue(s, s->lease, g));
		assert(!dc9_vb_temp_leave(s, g + 1, a));
		assert(!dc9_vb_put_begin(s, g, a, DC9_VB_TEMP));
		assert(!dc9_vb_put_begin(s, g, a, DC9_VB_RETAINED));
		if (cut == 3)
			assert(dc9_owner_done(s, g, -ECANCELED) < 0);
		assert(dc9_vb_temp_leave(s, g, a));
		assert(!dc9_vb_temp_leave(s, g, a));
	}
	assert(!dc9_vb_temp_enter(s, g, a));
	assert(dc9_vb_put_begin(s, g, a, DC9_VB_TEMP));
	assert(dc9_vb_put_done(s, g, a, DC9_VB_TEMP, DC9_TEST_DROP));
	assert(!dc9_vb_temp_enter(s, g, a));
	release_ref(s, g, a, DC9_VB_RETAINED);
	assert(dc9_vb_busy(s) && dc9_vb_exit(s, g, a));
	assert(dc9_vb_busy(s) && dc9_vb_publish(s, g, a, 1));
	assert(!dc9_vb_busy(s) && next.pinned);
	if (cut == 3)
		assert(dc9_drain_begin(s, g));
}

int main(void)
{
	for (int cut = 0; cut < 4; cut++)
		disable_callback(cut);
	publication_stop(0);
	publication_stop(1);
	for (int cut = 0; cut < 3; cut++)
		issuer_fault(cut);
	pending_replacement();
	for (int cut = 0; cut < 4; cut++)
		race(cut);
	for (int cut = 0; cut < 5; cut++)
		uncertain(cut);
	bounded();
	forced();
	publication();
	teardown(0);
	teardown(1);
	return 0;
}
