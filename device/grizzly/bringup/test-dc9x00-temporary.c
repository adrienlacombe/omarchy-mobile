// SPDX-License-Identifier: GPL-2.0-only
/* Reuse the scanout fixture and stale/duplicate completion checks. */
#include "test-dc9x00-vblank-fixture.h"

static token retained(struct dc9_scanout *s, token g)
{
	token id = queue(s, g);

	assert(!dc9_vb_temp_begin(s, g, id));
	assert(dc9_vb_start(s, g, id));
	assert(!dc9_vb_temp_begin(s, g, id));
	assert(dc9_vb_got(s, g, id, 0));
	assert(!dc9_vb_temp_begin(s, g, id));
	assert(dc9_vb_retain(s, g, id));
	assert(dc9_vb_exit(s, g, id));
	return id;
}

static void result_path(int result)
{
	struct dc9_owner o = { 0 };
	struct dc9_mapping next = { 0 };
	struct dc9_scanout *s = &o.scan;
	token g = setup(&o, &next), a = retained(s, g);

	assert(!dc9_vb_temp_got(s, g, a, 1));
	assert(!dc9_vb_temp_begin(s, g + 1, a));
	assert(!dc9_vb_temp_begin(s, g, 0));
	assert(dc9_vb_temp_begin(s, g, a));
	assert(!dc9_vb_disable(s, g, a));
	assert(!dc9_vb_temp_begin(s, g, a));
	assert(!dc9_vb_put_begin(s, g, a, DC9_VB_TEMP));
	assert(!dc9_vb_put_begin(s, g, a, DC9_VB_RETAINED));
	assert(!dc9_vb_temp_got(s, g + 1, a, 1));
	assert(!dc9_vb_temp_got(s, g, 0, 1));
	assert(dc9_vb_temp_got(s, g, a, result));
	assert(!dc9_vb_temp_got(s, g, a, !result));
	assert(!dc9_vb_put_begin(s, g, a, DC9_VB_WORKER));
	if (result > 0) {
		assert(!dc9_vb_put_begin(s, g, a, DC9_VB_RETAINED));
		release_ref(s, g, a, DC9_VB_TEMP);
	}
	assert(dc9_vb_busy(s) && !dc9_vb_temp_begin(s, g, a));
	assert(!dc9_vb_put_begin(s, g, a, DC9_VB_TEMP));
	assert(dc9_vb_put_begin(s, g, a, DC9_VB_RETAINED));
	assert(!dc9_vb_put_done(s, g, a, DC9_VB_TEMP, DC9_TEST_DROP));
	assert(dc9_vb_put_done(s, g, a, DC9_VB_RETAINED, DC9_TEST_DROP));
	assert(!dc9_vb_busy(s) && next.pinned && !o.blocked);
	assert(!s->cookie && s->flip.phase == DC9_IDLE && !s->flip.event);

	a = retained(s, g);
	assert(dc9_vb_disable(s, g, a));
	assert(!dc9_vb_temp_begin(s, g, a));
	assert(!dc9_vb_put_begin(s, g, a, DC9_VB_TEMP));
	release_ref(s, g, a, DC9_VB_RETAINED);
}

/* Cut an older disable at every sleeping boundary. Its replacement
 * completes both releases first, or withdrawal closes the path.
 */
static void overlap(int cut, int withdraw)
{
	struct dc9_owner o = { 0 };
	struct dc9_mapping next = { 0 };
	struct dc9_scanout *s = &o.scan;
	token g = setup(&o, &next), a = retained(s, g);

	assert(dc9_vb_temp_begin(s, g, a));
	for (int step = 0; step < 5; step++) {
		if (step == cut) {
			if (withdraw) {
				assert(dc9_withdraw(&o, o.binding, 0));
				assert(dc9_owner_done(s, g, -ECANCELED) < 0);
				assert(!dc9_vb_queue(s, s->lease, g));
			} else {
				token b = retained(s, g);

				assert(a != b && !dc9_vb_temp_got(s, g, b, 1));
				assert(dc9_vb_temp_begin(s, g, b));
				assert(dc9_vb_temp_got(s, g, b, 1));
				release_ref(s, g, b, DC9_VB_TEMP);
				release_ref(s, g, b, DC9_VB_RETAINED);
				assert(!dc9_vb_temp_got(s, g, b, 1));
			}
		}
		assert(dc9_vb_busy(s) && next.pinned);
		if (withdraw && step >= cut)
			assert(!dc9_fence_begin(&o, o.binding, DC9_LINK));
		switch (step) {
		case 0:
			assert(dc9_vb_temp_got(s, g, a, 1));
			break;
		case 1:
			assert(dc9_vb_put_begin(s, g, a, DC9_VB_TEMP));
			break;
		case 2:
			assert(!dc9_vb_put_begin(s, g, a, DC9_VB_RETAINED));
			assert(!dc9_vb_put_done(s, g, a, DC9_VB_RETAINED, DC9_TEST_DROP));
			assert(dc9_vb_put_done(s, g, a, DC9_VB_TEMP, DC9_TEST_DROP));
			break;
		case 3:
			assert(dc9_vb_put_begin(s, g, a, DC9_VB_RETAINED));
			break;
		case 4:
			assert(dc9_vb_put_done(s, g, a, DC9_VB_RETAINED, DC9_TEST_DROP));
			break;
		}
	}
	assert(!dc9_vb_busy(s) && next.pinned);
	if (withdraw) {
		fence_all(&o, o.binding);
		assert(dc9_drain_begin(s, g));
	}
}

static void ambiguous(void)
{
	struct dc9_owner o = { 0 };
	struct dc9_mapping next = { 0 };
	struct dc9_scanout *s = &o.scan;
	token g = setup(&o, &next), a = retained(s, g);

	assert(dc9_vb_temp_begin(s, g, a));
	assert(dc9_vb_temp_got(s, g, a, 1));
	assert(dc9_vb_put_begin(s, g, a, DC9_VB_TEMP));
	assert(dc9_vb_put_done(s, g, a, DC9_VB_TEMP, DC9_TEST_UNKNOWN(-EIO)));
	assert(o.blocked && s->pipe.stopping && next.pinned);
	assert(!dc9_vb_put_begin(s, g, a, DC9_VB_TEMP));
	assert(!dc9_vb_put_done(s, g, a, DC9_VB_TEMP, DC9_TEST_DROP));
	assert(!dc9_vb_put_begin(s, g, a, DC9_VB_RETAINED));
	assert(!dc9_vb_queue(s, s->lease, g) && dc9_vb_busy(s));
	assert(dc9_owner_done(s, g, -ECANCELED) < 0);
	assert(!dc9_drain_begin(s, g));
}

/* Two outstanding disables. Enumerate all C(10,5) interleavings
 * of their get returns and two ordered begin/done pairs each.
 */
static void two_disables(void)
{
	int schedules = 0;

	for (unsigned int mask = 0; mask < 1024; mask++) {
		struct dc9_owner o = { 0 };
		struct dc9_mapping next = { 0 };
		struct dc9_scanout *s = &o.scan;
		token g, id[2];
		int step[2] = { 0 }, ones = 0;

		for (int i = 0; i < 10; i++)
			ones += (mask >> i) & 1;
		if (ones != 5)
			continue;
		schedules++;
		g = setup(&o, &next);
		for (int i = 0; i < 2; i++) {
			id[i] = retained(s, g);
			assert(dc9_vb_temp_begin(s, g, id[i]));
		}
		assert(!dc9_vb_queue(s, s->lease, g));
		for (int i = 0; i < 10; i++) {
			int k = (mask >> i) & 1;
			token a = id[k];

			switch (step[k]++) {
			case 0:
				assert(dc9_vb_temp_got(s, g, a, 1));
				break;
			case 1:
				assert(dc9_vb_put_begin(s, g, a, DC9_VB_TEMP));
				break;
			case 2:
				assert(dc9_vb_put_done(s, g, a, DC9_VB_TEMP, DC9_TEST_DROP));
				break;
			case 3:
				assert(dc9_vb_put_begin(s, g, a, DC9_VB_RETAINED));
				break;
			case 4:
				assert(dc9_vb_put_done(s, g, a, DC9_VB_RETAINED, DC9_TEST_DROP));
				break;
			}
			assert(dc9_vb_busy(s) == (i < 9));
			assert(next.pinned && !o.blocked);
		}
	}
	assert(schedules == 252);
}

/* Publication uncertainty must preserve both known obligations. */
static void late_publication(void)
{
	struct dc9_owner o = { 0 };
	struct dc9_mapping next = { 0 };
	struct dc9_scanout *s = &o.scan;
	token g = setup(&o, &next), a = dc9_vb_queue(s, s->lease, g);

	assert(a && dc9_vb_start(s, g, a) && dc9_vb_got(s, g, a, 0));
	assert(dc9_vb_retain(s, g, a) && dc9_vb_temp_begin(s, g, a));
	assert(!dc9_vb_publish(s, g, a, -1));
	assert(dc9_vb_temp_got(s, g, a, 1));
	assert(!dc9_vb_temp_enter(s, g, a));
	assert(!dc9_vb_put_begin(s, g, a, DC9_VB_RETAINED));
	release_ref(s, g, a, DC9_VB_TEMP);
	release_ref(s, g, a, DC9_VB_RETAINED);
	assert(dc9_vb_exit(s, g, a));
	assert(dc9_vb_busy(s) && o.blocked && next.pinned);
}

int main(void)
{
	two_disables();
	late_publication();
	result_path(-EIO);
	result_path(0);
	result_path(1);
	result_path(2);
	for (int cut = 0; cut < 5; cut++) {
		overlap(cut, 0);
		overlap(cut, 1);
	}
	ambiguous();
	return 0;
}
