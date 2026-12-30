/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef GRIZZLY_TEST_VBLANK_FIXTURE_H
#define GRIZZLY_TEST_VBLANK_FIXTURE_H

#include "test-dc9x00-fence.h"
#include "dc9x00-vblank-model.h"

#ifdef NDEBUG
#error "Vblank schedules require assertions"
#endif

typedef unsigned long long token;

static int trigger(void *data, token id)
{
	(void)data;
	(void)id;
	assert(0);
	return -EIO;
}

static void send(void *data, struct drm_pending_vblank_event *e, enum dc9_result result)
{
	(void)data;
	(void)e;
	(void)result;
	assert(0);
}

static const struct dc9_ops ops = { .trigger = trigger, .send = send };
static const struct dc9_prereqs proven = { 1, 1, 1, 1, 1, 1, 1 };

static token setup(struct dc9_owner *o, struct dc9_mapping *next)
{
	token b = dc9_bind(o, 1, 0), lease = dc9_join(o, b, 7);

	assert(b && lease);
	o->scan.flip.ops = &ops;
	next->mapped = 1;
	assert(!dc9_acquire(&o->scan, lease, DC9_COLD_ENABLE, &proven, 0, next));
	assert(!dc9_vb_busy(&o->scan));
	return o->scan.pipe.generation;
}

static inline token queue(struct dc9_scanout *s, token g)
{
	token id = dc9_vb_queue(s, s->lease, g);

	assert(id && dc9_vb_busy(s));
	assert(!dc9_vb_queue(s, s->lease, g));
	assert(dc9_vb_publish(s, g, id, 1));
	assert(!dc9_vb_publish(s, g, id, 1));
	return id;
}

static inline void release_ref(struct dc9_scanout *s, token g, token id, enum dc9_vb_phase kind)
{
	enum dc9_vb_phase other = kind == DC9_VB_WORKER ? DC9_VB_RETAINED : DC9_VB_WORKER;

	assert(!dc9_vb_put_begin(s, g, id, other));
	assert(!dc9_vb_put_done(s, g, id, kind, DC9_TEST_DROP));
	assert(dc9_vb_put_begin(s, g, id, kind));
	assert(!dc9_vb_put_begin(s, g, id, kind));
	assert(!dc9_vb_put_done(s, g, id, other, DC9_TEST_DROP));
	assert(!dc9_vb_put_done(s, g + 1, id, kind, DC9_TEST_DROP));
	assert(dc9_vb_put_done(s, g, id, kind, DC9_TEST_DROP));
	assert(!dc9_vb_put_done(s, g, id, kind, DC9_TEST_DROP));
	assert(!dc9_vb_put_begin(s, g, id, kind));
}

#endif
