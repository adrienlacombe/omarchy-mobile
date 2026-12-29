/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef GRIZZLY_TEST_DC9X00_FENCE_H
#define GRIZZLY_TEST_DC9X00_FENCE_H

#include "dc9x00-owner-model.h"
#include <assert.h>

#define DC9_TEST_DROP ((struct dc9_put_result){ DC9_DROP_CONSUMED, 0 })
#define DC9_TEST_UNKNOWN(rc) ((struct dc9_put_result){ DC9_DROP_UNKNOWN, (rc) })

/* Simulate successful external acknowledgments in dependency order. */
static inline void fence_all(struct dc9_owner *o, unsigned long long b)
{
	for (enum dc9_source src = DC9_LINK; src < DC9_SOURCE_COUNT; src++) {
		unsigned long long id = dc9_fence_begin(o, b, src);

		assert(id && !dc9_seal(o, b));
		assert(dc9_fence_done(o, b, src, id, 0));
	}
	assert(dc9_seal(o, b));
}
#endif
