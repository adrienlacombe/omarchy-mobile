// SPDX-License-Identifier: GPL-2.0-only
/* Replay a projected v128 worker window. Bindings, tickets, worker exit
 * and consumption receipts are model inputs, never inferred from trace IDs.
 */
#include "test-dc9x00-vblank-fixture.h"
#include <string.h>

static void waiting(struct dc9_scanout *s, token g, token id)
{
	struct dc9_vblank *v = dc9_vb_find(s, g, id);

	assert(v && v->phase == DC9_VB_GETTING && v->disabled);
	assert(!dc9_vb_cancelled(s, g, id));
	assert(!dc9_vb_retain(s, g, id) && !dc9_vb_temp_begin(s, g, id));
	assert(!dc9_vb_put_begin(s, g, id, DC9_VB_TEMP));
	assert(!dc9_vb_put_begin(s, g, id, DC9_VB_RETAINED));
	assert(!dc9_vb_put_begin(s, g, id, DC9_VB_WORKER));
	assert(!dc9_vb_exit(s, g, id));
}

/* The next enable uses a positive inline get. Its two receipts are
 * independently injected. Neither can settle the old worker's put.
 */
static void replacement(struct dc9_scanout *s, token g, token old)
{
	token id = dc9_vb_active_begin(s, s->lease, g);

	assert(id && id != old);
	assert(dc9_vb_active_done(s, g, id, 1) == DC9_ACTIVE_RETAIN);
	assert(!dc9_vb_start(s, g, id));
	assert(dc9_vb_exit(s, g, id));
	assert(dc9_vb_temp_begin(s, g, id));
	assert(dc9_vb_temp_got(s, g, id, 1));
	assert(!dc9_vb_put_done(s, g, old, DC9_VB_WORKER, DC9_TEST_DROP));
	release_ref(s, g, id, DC9_VB_TEMP);
	release_ref(s, g, id, DC9_VB_RETAINED);
	assert(!dc9_vb_find(s, g, id));
}

static void replay(const char *events, int receipt, int late_exit)
{
	struct dc9_owner o = { 0 };
	struct dc9_mapping next = { 0 };
	struct dc9_scanout *s = &o.scan;
	token g = setup(&o, &next), id = dc9_vb_active_begin(s, s->lease, g);

	assert(id && dc9_vb_active_done(s, g, id, 0) == DC9_ACTIVE_QUEUE);
	assert(dc9_vb_publish(s, g, id, 1));
	assert(!strcmp(events, "BWCEPGNUR") || !strcmp(events, "BWCEDGNUR"));
	for (; *events; events++) {
		switch (*events) {
		case 'B': /* suspend begins */
			assert(dc9_vb_find(s, g, id)->phase == DC9_VB_RESERVED);
			break;
		case 'W':
			assert(dc9_vb_start(s, g, id));
			break;
		case 'C':
			assert(dc9_vb_disable(s, g, id));
			waiting(s, g, id);
			break;
		case 'E': /* sweep ends */
		case 'P': /* suspended, same numeric ID as sweep */
		case 'D': /* suspended, different ID */
			waiting(s, g, id);
			break;
		case 'G':
			assert(!dc9_vb_got(s, g + 1, id, 0));
			assert(dc9_vb_got(s, g, id, 0));
			assert(!dc9_vb_got(s, g, id, 0));
			break;
		case 'N': /* pending clear */
			assert(!dc9_vb_retain(s, g, id));
			assert(!dc9_vb_temp_begin(s, g, id));
			assert(!dc9_vb_put_begin(s, g, id, DC9_VB_RETAINED));
			break;
		case 'U':
			assert(dc9_vb_put_begin(s, g, id, DC9_VB_WORKER));
			assert(!dc9_vb_exit(s, g, id));
			break;
		case 'R': /* normalized zero, with or without a separate receipt */
			assert(!dc9_vb_put_done(s, g + 1, id, DC9_VB_WORKER, DC9_TEST_DROP));
			assert(!dc9_vb_put_done(s, g, id, DC9_VB_RETAINED, DC9_TEST_DROP));
			assert(dc9_vb_put_done(s, g, id, DC9_VB_WORKER,
					       receipt ? DC9_TEST_DROP : DC9_TEST_UNKNOWN(0)));
			assert(!dc9_vb_put_done(s, g, id, DC9_VB_WORKER, DC9_TEST_DROP));
			assert(!dc9_vb_put_begin(s, g, id, DC9_VB_WORKER));
			break;
		}
		assert(dc9_vb_busy(s) && next.pinned && s->pipe.scanout_hold);
		assert(!s->cookie && !s->flip.event);
	}
	if (!late_exit)
		assert(dc9_vb_exit(s, g, id));
	if (receipt) {
		assert(!o.blocked);
		replacement(s, g, id);
	} else {
		assert(o.blocked && !s->pm_error.ticket && s->put_fault.ticket == id);
		assert(s->put_fault.vblank == DC9_VB_WORKER);
		assert(!dc9_vb_active_begin(s, s->lease, g));
	}
	assert(dc9_owner_done(s, g, -ECANCELED) == (receipt ? -ECANCELED : -EIO));
	if (late_exit) {
		assert(!dc9_drain_begin(s, g));
		assert(dc9_vb_exit(s, g, id));
	}
	assert(!dc9_vb_exit(s, g, id));
	assert(dc9_vb_busy(s) == !receipt);
	assert(!!dc9_drain_begin(s, g) == receipt);
	assert(next.pinned && s->pipe.scanout_hold);
}

int main(int argc, char **argv)
{
	assert(argc == 2);
	for (int receipt = 0; receipt <= 1; receipt++)
		for (int late = 0; late <= 1; late++)
			replay(argv[1], receipt, late);
	return 0;
}
