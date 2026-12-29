// SPDX-License-Identifier: GPL-2.0-only
/* v121 worker order, then a hypothetical queued replacement B. Stock
 * returned active immediately for B. No histogram supplies a disposition.
 */
#include "test-dc9x00-vblank-fixture.h"

enum boundary {
	ABSENT, QUEUED, GETTING, HELD, RETAINED, EXITED, TEMP_GETTING, TEMP_HELD,
	TEMP_PUTTING, TEMP_DONE, RETAINED_PUTTING, DONE
};

/* Stop B at each boundary, report A's put, then finish B. The two
 * records share a generation but never a reference or a callback.
 */
static void replay(enum boundary cut, struct dc9_put_result r, int late_get, int late_exit)
{
	struct dc9_owner o = { 0 };
	struct dc9_mapping next = { 0 };
	struct dc9_scanout *s = &o.scan;
	token g = setup(&o, &next), a = queue(s, g), b = 0;
	int fault = r.drop != DC9_DROP_CONSUMED || r.status < 0;
	int unresolved = r.drop != DC9_DROP_CONSUMED;

	assert(dc9_vb_start(s, g, a));
	assert(dc9_vb_disable(s, g, a));
	assert(!dc9_vb_cancelled(s, g, a));
	assert(!dc9_vb_put_begin(s, g, a, DC9_VB_WORKER));
	assert(!dc9_vb_temp_begin(s, g, a));
	for (int step = ABSENT; step <= DONE; step++) {
		if (step == (late_get ? (int)cut : ABSENT)) {
			assert(dc9_vb_got(s, g, a, 0));
			assert(!dc9_vb_retain(s, g, a));
			assert(!dc9_vb_temp_begin(s, g, a));
			assert(!dc9_vb_put_begin(s, g, a, DC9_VB_RETAINED));
			assert(dc9_vb_put_begin(s, g, a, DC9_VB_WORKER));
			assert(!dc9_vb_exit(s, g, a));
		}
		if (step == (int)cut) {
			assert(!dc9_vb_put_done(s, g, b, DC9_VB_WORKER, r));
			assert(!dc9_vb_put_done(s, g, a, DC9_VB_RETAINED, r));
			assert(dc9_vb_put_done(s, g, a, DC9_VB_WORKER, r));
			assert(!dc9_vb_put_done(s, g, a, DC9_VB_WORKER, r));
			assert(!dc9_vb_put_begin(s, g, a, DC9_VB_WORKER));
			assert(o.blocked == fault && s->pipe.stopping == fault);
			assert(s->put_fault.ticket == (fault ? a : 0));
			assert(s->pm_error.ticket == (r.status < 0 ? a : 0));
			if (!late_exit)
				assert(dc9_vb_exit(s, g, a));
			if (fault) {
				assert(!dc9_vb_queue(s, s->lease, g));
				if (!b)
					break;
				if (cut == QUEUED) {
					assert(!dc9_vb_start(s, g, b));
					assert(dc9_vb_cancelled(s, g, b));
					break;
				}
			}
		}

		/* A fault closes admission. A started get can still succeed,
		 * and a retained or temporary debt still has to be balanced.
		 */
		if (step == HELD && o.blocked) {
			assert(!dc9_vb_retain(s, g, b));
			release_ref(s, g, b, DC9_VB_WORKER);
			assert(dc9_vb_exit(s, g, b));
			break;
		}
		if (step == EXITED && o.blocked) {
			assert(!dc9_vb_temp_begin(s, g, b));
			release_ref(s, g, b, DC9_VB_RETAINED);
			break;
		}
		switch (step) {
		case ABSENT:
			b = queue(s, g);
			assert(b != a);
			break;
		case QUEUED:
			assert(dc9_vb_start(s, g, b));
			break;
		case GETTING:
			assert(dc9_vb_got(s, g, b, 0));
			break;
		case HELD:
			assert(dc9_vb_retain(s, g, b));
			break;
		case RETAINED:
			assert(dc9_vb_exit(s, g, b));
			break;
		case EXITED:
			assert(dc9_vb_temp_begin(s, g, b));
			break;
		case TEMP_GETTING:
			assert(dc9_vb_temp_got(s, g, b, 1));
			break;
		case TEMP_HELD:
			if (o.blocked)
				assert(!dc9_vb_temp_enter(s, g, b));
			assert(dc9_vb_put_begin(s, g, b, DC9_VB_TEMP));
			break;
		case TEMP_PUTTING:
			assert(dc9_vb_put_done(s, g, b, DC9_VB_TEMP, DC9_TEST_DROP));
			break;
		case TEMP_DONE:
			assert(dc9_vb_put_begin(s, g, b, DC9_VB_RETAINED));
			break;
		case RETAINED_PUTTING:
			assert(dc9_vb_put_done(s, g, b, DC9_VB_RETAINED, DC9_TEST_DROP));
			break;
		}
	}
	assert(!dc9_vb_find(s, g, b));
	assert(dc9_vb_busy(s) == (late_exit || unresolved));
	assert(dc9_owner_done(s, g, -ECANCELED) ==
	       (fault ? (r.status < 0 ? r.status : -EIO) : -ECANCELED));
	if (late_exit) {
		assert(!dc9_drain_begin(s, g));
		assert(dc9_vb_exit(s, g, a));
	}
	assert(!dc9_vb_exit(s, g, a) && dc9_vb_busy(s) == unresolved);
	assert(dc9_withdraw(&o, o.binding, 0));
	if (fault)
		assert(!dc9_fence_begin(&o, o.binding, DC9_LINK));
	else
		fence_all(&o, o.binding);
	assert(!!dc9_drain_begin(s, g) == !fault);
	assert(next.pinned && s->pipe.scanout_hold && !s->cookie && !s->flip.event);
}

int main(void)
{
	const struct dc9_put_result results[] = {
		{ DC9_DROP_CONSUMED, 0 }, { DC9_DROP_UNKNOWN, 0 },
		{ DC9_DROP_CONSUMED, -EINVAL }, { DC9_DROP_RESTORED, -EINVAL }
	};

	for (enum boundary cut = ABSENT; cut <= DONE; cut++)
		for (unsigned i = 0; i < sizeof(results) / sizeof(*results); i++)
			for (int get = 0; get <= (cut != ABSENT); get++)
				for (int exit = 0; exit <= (cut != DONE); exit++)
					replay(cut, results[i], get, exit);
	return 0;
}
