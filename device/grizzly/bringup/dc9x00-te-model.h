/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef GRIZZLY_DC9X00_TE_MODEL_H
#define GRIZZLY_DC9X00_TE_MODEL_H

#include "dc9x00-panel.h"

/*
 * Offline model, one output. The modeset owner serializes panel operations.
 * Serialize the transitions below with the source lock, never holding it
 * across panel callbacks or sleep. The owner holds power from begin through
 * end. Teardown requests cancellation, wakes the waiter and waits for end.
 */
enum dc9_update {
	DC9_COLD_ENABLE = 1,
	DC9_ADOPT,
	DC9_SELF_REFRESH_EXIT,
	DC9_PLANES_ONLY,
};

struct dc9_pipeline {
	struct dc9_panel panel;
	unsigned long long generation;
	unsigned long long sequence;
	int powered;
	int scanout_hold; /* Only the shared owner may release this. */
	int owner;
	int stopping;
	int ready;
	int consumed;
	int pinned;
	int sampled;
	int sampling;
	int error;
};

static inline int dc9_begin(struct dc9_pipeline *d)
{
	if (d->powered || d->owner || d->stopping)
		return -EBUSY;
	if (d->generation == ~0ULL)
		return -EOVERFLOW;
	d->generation++;
	d->powered = 1;
	d->owner = 1;
	return 0;
}

/*
 * Only the modeset owner publishes. Initialize both cold callback results
 * to -ENODATA until observed. A confirmed adoption may skip both callbacks.
 * Preserve errors even when the bridge returns void.
 */
static inline int dc9_publish(struct dc9_pipeline *d, enum dc9_update update,
			      int prepare_err, int enable_err)
{
	if (!d->owner || d->stopping)
		return -ECANCELED;
	if (d->error || d->ready || d->consumed)
		return -EBUSY;
	if (prepare_err || enable_err)
		d->error = prepare_err ? prepare_err : enable_err;
	else if (update == DC9_ADOPT) {
		/* The core may skip both callbacks on confirmed adoption. */
		if (d->panel.phase != DC9_INHERITED && d->panel.phase != DC9_OFF)
			d->error = -EINVAL;
		else
			d->panel.phase = DC9_INHERITED;
	} else if (update != DC9_COLD_ENABLE || d->panel.phase != DC9_AWAKE) {
		d->error = -EINVAL;
	} else {
		d->ready = 1;
	}
	return d->error;
}

/* Positive means call dc9_panel_first_te outside the source lock. */
static inline int dc9_claim(struct dc9_pipeline *d, enum dc9_update update,
			    unsigned long long generation, int active,
			    int planes_submitted, int qualified_source)
{
	if (!d->powered || d->stopping || generation != d->generation)
		return -ECANCELED;
	if (d->error)
		return d->error;
	if (update == DC9_SELF_REFRESH_EXIT || update == DC9_PLANES_ONLY)
		return 0;
	if (update == DC9_ADOPT && d->panel.phase == DC9_INHERITED)
		return 0;
	if (update != DC9_COLD_ENABLE || !d->owner || !d->ready || d->consumed)
		return -EINVAL;
	if (active != 1 || planes_submitted != 1)
		return -EAGAIN;
	if (qualified_source != 1)
		return -ENODEV;
	d->ready = 0;
	d->consumed = 1;
	return 1;
}

static inline int dc9_pin(struct dc9_pipeline *d)
{
	if (d->stopping || !d->owner || !d->consumed)
		return -ECANCELED;
	if (d->pinned || d->panel.phase != DC9_WAITING)
		return -EBUSY;
	d->pinned = 1;
	return 0;
}

static inline unsigned long long dc9_sample(struct dc9_pipeline *d)
{
	if (d->pinned && !d->stopping && !d->sampled) {
		d->sampled = 1;
		d->sampling = 1;
	}
	return d->sequence;
}

/*
 * Stamp at qualified rising TE observation, never at delayed dispatch.
 * Zero means ineligible. A provider unable to exclude old pending work
 * must fail qualification before claim. Exactly one window per generation.
 */
static inline unsigned long long dc9_stamp(const struct dc9_pipeline *d,
					   int output, int rising, int fresh)
{
	if (output != 0 || rising != 1 || fresh != 1 || !d->sampling ||
	    !d->pinned || d->stopping)
		return 0;
	return d->generation;
}

/* Wake only on acceptance. Close the window on the first observation. */
static inline int dc9_dispatch(struct dc9_pipeline *d, unsigned long long stamp)
{
	if (!stamp || stamp != d->generation || !d->sampling ||
	    !d->pinned || d->stopping)
		return 0;
	d->sampling = 0;
	d->sequence++;
	return 1;
}

/* Check under the same lock before sleep, on wake and on expiry. */
static inline int dc9_poll_te(struct dc9_pipeline *d, unsigned long long baseline,
			      int expired)
{
	if (d->stopping || !d->pinned)
		return -ECANCELED;
	if (d->sequence != baseline)
		return 0;
	if (!expired)
		return -EAGAIN;
	d->sampling = 0;
	return -ETIMEDOUT;
}

static inline void dc9_unpin(struct dc9_pipeline *d)
{
	d->sampling = 0;
	d->pinned = 0;
}

static inline void dc9_cancel(struct dc9_pipeline *d)
{
	d->stopping = 1;
	d->ready = 0;
	d->sampling = 0;
}

static inline int dc9_end(struct dc9_pipeline *d, int result)
{
	if (!d->owner || d->pinned)
		return -EBUSY;
	d->owner = 0;
	d->ready = 0;
	if (d->stopping)
		result = -ECANCELED;
	if (!result && !d->error && d->panel.phase != DC9_INHERITED &&
	    (!d->consumed || (d->panel.phase != DC9_TE_SEEN &&
			      d->panel.phase != DC9_TE_MISSED &&
			      !(d->scanout_hold && d->panel.phase == DC9_TE_UNAVAILABLE))))
		result = -EIO;
	if (result)
		d->error = result;
	if (d->error)
		d->panel.phase = DC9_FAILED;
	return d->error;
}

/* Only after cancellation and owner drain. Keep the epoch across resets. */
static inline int dc9_power_down(struct dc9_pipeline *d)
{
	if (!d->stopping || d->owner || d->pinned || d->scanout_hold)
		return -EBUSY;
	*d = (struct dc9_pipeline){ .generation = d->generation,
				    .sequence = d->sequence, .panel.ctx = d->panel.ctx };
	return 0;
}
#endif
