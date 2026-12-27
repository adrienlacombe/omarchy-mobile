/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef GRIZZLY_DC9X00_PANEL_H
#define GRIZZLY_DC9X00_PANEL_H

#ifdef __KERNEL__
#include <linux/errno.h>
#else
#include <errno.h>
#endif

#define DC9_WAKE_MS 120U

enum dc9_panel_path {
	DC9_UNKNOWN,
	DC9_HANDOFF,
	DC9_RESET,
};

enum dc9_panel_phase {
	DC9_OFF,
	DC9_INITIALIZING,
	DC9_INHERITED,
	DC9_AWAKE,
	DC9_WAITING,
	DC9_TE_SEEN,
	DC9_TE_MISSED,
	DC9_TE_UNAVAILABLE,
	DC9_FAILED,
};

/*
 * One serialized, sleepable modeset. Hold runtime power throughout.
 * Never call under the flip/event lock. Zero-init only after full teardown.
 * handoff preserves the existing enable path, including any synchronization.
 * reset includes preparation. Each D1 write returns its raw host byte count.
 * sleep_ms must honor the minimum. finish completes normal panel init.
 */
struct dc9_panel_ops {
	int (*handoff)(void *ctx);
	int (*reset)(void *ctx);
	int (*enable_te)(void *ctx);
	int (*exit_sleep)(void *ctx);
	void (*sleep_ms)(void *ctx, unsigned int ms);
	int (*finish)(void *ctx);
};

/*
 * Supply only an active, TE-backed vblank source for this panel. get pins
 * it until put. count is monotonic while pinned. wait checks count against
 * the supplied baseline before sleeping and uses a bounded wait. Only wait
 * may report a missed edge via -ETIMEDOUT. No frame-start dependency.
 */
struct dc9_te_ops {
	int (*get)(void *ctx);
	unsigned long long (*count)(void *ctx);
	int (*wait)(void *ctx, unsigned long long baseline);
	void (*put)(void *ctx);
};

struct dc9_panel {
	enum dc9_panel_phase phase;
	void *ctx;
};

static inline int dc9_panel_write_result(int n)
{
	return n < 0 ? n : (n == 1 ? 0 : -EIO);
}

static inline int dc9_panel_enable(struct dc9_panel *p, enum dc9_panel_path path,
				   const struct dc9_panel_ops *ops)
{
	int ret;

	if (p->phase != DC9_OFF)
		return -EBUSY;
	if (!ops)
		return -EINVAL;
	if (path == DC9_HANDOFF && ops->handoff) {
		p->phase = DC9_INITIALIZING;
		ret = ops->handoff(p->ctx);
		p->phase = ret ? DC9_FAILED : DC9_INHERITED;
		return ret;
	}
	if (path != DC9_RESET || !ops->reset || !ops->enable_te ||
	    !ops->exit_sleep || !ops->sleep_ms || !ops->finish)
		return -EINVAL;

	p->phase = DC9_INITIALIZING;
	ret = ops->reset(p->ctx);
	if (!ret)
		ret = dc9_panel_write_result(ops->enable_te(p->ctx));
	if (!ret)
		ret = dc9_panel_write_result(ops->exit_sleep(p->ctx));
	if (!ret) {
		ops->sleep_ms(p->ctx, DC9_WAKE_MS);
		ret = ops->finish(p->ctx);
	}
	p->phase = ret ? DC9_FAILED : DC9_AWAKE;
	return ret;
}

/* Call after CRTC activation. A diagnostic timeout cannot complete a flip. */
static inline int dc9_panel_first_te(struct dc9_panel *p,
				     const struct dc9_te_ops *te)
{
	unsigned long long baseline;
	int ret;

	if (p->phase == DC9_INHERITED)
		return 0;
	if (p->phase != DC9_AWAKE)
		return -EBUSY;
	if (!te || !te->get || !te->put || !te->count || !te->wait)
		return -EINVAL;

	p->phase = DC9_WAITING;
	ret = te->get(p->ctx);
	if (ret) {
		p->phase = DC9_FAILED;
		return ret;
	}
	baseline = te->count(p->ctx);
	ret = te->wait(p->ctx, baseline);
	if (!ret && te->count(p->ctx) == baseline)
		ret = -EIO;
	te->put(p->ctx);
	if (ret == -ETIMEDOUT) {
		p->phase = DC9_TE_MISSED;
		return 0;
	}
	p->phase = ret ? DC9_FAILED : DC9_TE_SEEN;
	return ret;
}
#endif
