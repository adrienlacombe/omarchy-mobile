// SPDX-License-Identifier: GPL-2.0-only
/* The PM status is neither an ownership receipt nor the acceptance bit. */
#include "test-dc9x00-vblank-fixture.h"

static const struct dc9_put_result poison = { DC9_DROP_UNKNOWN, -EIO };

static void backend(struct dc9_scanout *s, token g, token id, struct dc9_put_result r)
{
	assert(id && !dc9_get_done(s, g, id, 0));
	assert(dc9_put_begin(s, g, id));
	assert(!dc9_put_done(s, g + 1, id, poison));
	assert(!dc9_put_done(s, g, id + 1, poison));
	assert(!s->domain->blocked && !s->put_fault.ticket);
	assert(dc9_put_done(s, g, id, r) == 1);
	assert(!dc9_put_done(s, g, id, poison));
	assert(!dc9_put_begin(s, g, id));
	assert(s->be.phase == (r.drop == DC9_DROP_CONSUMED ? DC9_PM_IDLE : DC9_PM_UNCERTAIN));
}

static void vblank(struct dc9_scanout *s, token g, token id,
		   enum dc9_vb_phase kind, struct dc9_put_result r)
{
	enum dc9_vb_phase other = kind == DC9_VB_TEMP ? DC9_VB_RETAINED : DC9_VB_TEMP;

	assert(dc9_vb_start(s, g, id) && dc9_vb_got(s, g, id, 0));
	if (kind != DC9_VB_WORKER)
		assert(dc9_vb_retain(s, g, id) && dc9_vb_exit(s, g, id));
	if (kind == DC9_VB_TEMP) {
		assert(dc9_vb_temp_begin(s, g, id));
		assert(dc9_vb_temp_got(s, g, id, 1));
	} else {
		assert(dc9_vb_disable(s, g, id));
	}
	assert(dc9_vb_put_begin(s, g, id, kind));
	assert(!dc9_vb_put_done(s, g + 1, id, kind, poison));
	assert(!dc9_vb_put_done(s, g, id + 1, kind, poison));
	assert(!dc9_vb_put_done(s, g, id, other, poison));
	assert(!s->domain->blocked && !s->put_fault.ticket);
	assert(dc9_vb_put_done(s, g, id, kind, r) == 1);
	assert(!dc9_vb_put_done(s, g, id, kind, poison));
	assert(!dc9_vb_put_begin(s, g, id, kind));
	if (kind == DC9_VB_WORKER) {
		assert(dc9_vb_exit(s, g, id));
		assert(!dc9_vb_exit(s, g, id));
	}
	if (kind == DC9_VB_TEMP) {
		assert(dc9_vb_busy(s));
		if (r.drop == DC9_DROP_CONSUMED)
			release_ref(s, g, id, DC9_VB_RETAINED);
		else
			assert(!dc9_vb_put_begin(s, g, id, DC9_VB_RETAINED));
	}
	assert(dc9_vb_busy(s) == (r.drop != DC9_DROP_CONSUMED));
}

/* End panel ownership first so neither the panel nor an outstanding
 * callback can accidentally make a broken teardown test pass.
 */
static void replay(enum dc9_vb_phase kind, struct dc9_put_result r, int withdraw)
{
	struct dc9_owner o = { 0 };
	struct dc9_scanout *s = &o.scan;
	struct dc9_mapping next = { 0 };
	token g = setup(&o, &next), id;
	int fault = r.drop != DC9_DROP_CONSUMED || r.status < 0;

	if (kind == DC9_VB_RESERVED) {
		id = dc9_get_begin(s, g, DC9_BE_ENABLE);
		backend(s, g, id, r);
	} else {
		id = queue(s, g);
		vblank(s, g, id, kind, r);
	}
	assert(s->pm_error.result.status == (r.status < 0 ? r.status : 0));
	assert(s->pm_error.ticket == (r.status < 0 ? id : 0));
	assert(o.blocked == fault && s->pipe.stopping == fault);
	assert(s->put_fault.ticket == (fault ? id : 0));
	if (fault) {
		enum dc9_drop expected = r.drop == DC9_DROP_CONSUMED ||
			r.drop == DC9_DROP_RESTORED ? r.drop : DC9_DROP_UNKNOWN;

		assert(s->put_fault.backend == (kind == DC9_VB_RESERVED ? DC9_BE_ENABLE : 0));
		assert(s->put_fault.vblank == kind);
		assert(s->put_fault.result.drop == expected);
		assert(s->put_fault.result.status == r.status);
		assert(!dc9_vb_queue(s, s->lease, g));
		assert(!dc9_get_begin(s, g, DC9_BE_ENABLE));
	}
	assert(dc9_owner_done(s, g, -ECANCELED) ==
	       (fault ? (r.status < 0 ? r.status : -EIO) : -ECANCELED));
	assert(s->pipe.stopping && !s->pipe.owner && !s->pipe.pinned);
	assert(next.pinned && s->pipe.scanout_hold);
	if (withdraw) {
		assert(dc9_withdraw(&o, o.binding, 0));
		if (fault)
			assert(!dc9_fence_begin(&o, o.binding, DC9_LINK));
		else
			fence_all(&o, o.binding);
	}
	assert(!!dc9_drain_begin(s, g) == !fault);
	assert(next.pinned && !s->cookie && !s->flip.event);
}

/* Both puts are already in flight when the first fault closes admission.
 * Preserve its disposition even when a later ticket supplies the first
 * negative PM status. An error on the second ticket cannot erase either.
 */
static void sibling(int status)
{
	struct dc9_owner o = { 0 };
	struct dc9_scanout *s = &o.scan;
	struct dc9_mapping next = { 0 };
	token g = setup(&o, &next), a = queue(s, g), b;
	struct dc9_put_result first = { DC9_DROP_UNKNOWN, status };
	struct dc9_put_result second = { DC9_DROP_CONSUMED, -ESTALE };

	assert(dc9_vb_start(s, g, a) && dc9_vb_got(s, g, a, 0));
	assert(dc9_vb_disable(s, g, a) && dc9_vb_put_begin(s, g, a, DC9_VB_WORKER));
	b = queue(s, g);
	assert(dc9_vb_start(s, g, b) && dc9_vb_got(s, g, b, 0));
	assert(dc9_vb_retain(s, g, b) && dc9_vb_exit(s, g, b));
	assert(dc9_vb_disable(s, g, b) && dc9_vb_put_begin(s, g, b, DC9_VB_RETAINED));
	assert(dc9_vb_put_done(s, g, a, DC9_VB_WORKER, first));
	assert(dc9_vb_exit(s, g, a) && o.blocked);
	assert(dc9_vb_put_done(s, g, b, DC9_VB_RETAINED, second));
	assert(!dc9_vb_put_done(s, g, b, DC9_VB_RETAINED, poison));
	assert(dc9_vb_find(s, g, a) && !dc9_vb_find(s, g, b));
	assert(s->put_fault.ticket == a && s->put_fault.result.status == status);
	assert(s->put_fault.result.drop == DC9_DROP_UNKNOWN);
	assert(s->pm_error.ticket == (status < 0 ? a : b));
	assert(s->pm_error.vblank == (status < 0 ? DC9_VB_WORKER : DC9_VB_RETAINED));
	assert(s->pm_error.result.status == (status < 0 ? status : -ESTALE));
}

/* Neither early owner exit nor callback retirement can erase a late fault. */
static void late(void)
{
	struct dc9_owner o = { 0 };
	struct dc9_scanout *s = &o.scan;
	struct dc9_mapping next = { 0 };
	token g = setup(&o, &next), a = dc9_vb_queue(s, s->lease, g);
	struct dc9_put_result consumed = { DC9_DROP_CONSUMED, -EINVAL };

	assert(a && dc9_vb_start(s, g, a) && dc9_vb_got(s, g, a, 0));
	assert(dc9_vb_retain(s, g, a) && dc9_vb_disable(s, g, a));
	assert(dc9_vb_put_begin(s, g, a, DC9_VB_RETAINED));
	assert(dc9_owner_done(s, g, -ECANCELED) == -ECANCELED);
	assert(dc9_vb_put_done(s, g, a, DC9_VB_RETAINED, consumed));
	assert(dc9_vb_exit(s, g, a) && dc9_vb_publish(s, g, a, 1));
	assert(!dc9_vb_busy(s) && !dc9_vb_put_done(s, g, a, DC9_VB_RETAINED, poison));
	assert(s->pm_error.ticket == a && s->put_fault.result.drop == DC9_DROP_CONSUMED);
	assert(s->pm_error.result.status == -EINVAL && next.pinned && !dc9_drain_begin(s, g));
}

int main(void)
{
	late();
	const enum dc9_vb_phase kinds[] = {
		DC9_VB_RESERVED, /* backend */
		DC9_VB_WORKER, DC9_VB_TEMP, DC9_VB_RETAINED
	};
	const enum dc9_drop drops[] = {
		DC9_DROP_CONSUMED, DC9_DROP_RESTORED, DC9_DROP_UNKNOWN, (enum dc9_drop)99
	};
	const int statuses[] = { 0, 1, -EAGAIN, -EINVAL, -ESTALE };

	for (unsigned int k = 0; k < sizeof(kinds) / sizeof(*kinds); k++)
		for (unsigned int d = 0; d < sizeof(drops) / sizeof(*drops); d++)
			for (unsigned int i = 0; i < sizeof(statuses) / sizeof(*statuses); i++)
				for (int withdraw = 0; withdraw < 2; withdraw++)
					replay(kinds[k], (struct dc9_put_result){ drops[d], statuses[i] },
					       withdraw);
	sibling(0);
	sibling(-EINVAL);
	return 0;
}
