// SPDX-License-Identifier: GPL-2.0-only
#include "dc9x00-panel.h"

#define CHECK(x) do { if (!(x)) __builtin_trap(); } while (0)

struct sim {
	struct dc9_panel p;
	const char *expected;
	char fail;
	int error;
	unsigned int ms;
	unsigned long long count;
	int refs;
	int fresh;
};

static int step(void *ctx, char op, int ok)
{
	struct sim *s = ctx;

	CHECK(*s->expected++ == op);
	return s->fail == op ? s->error : ok;
}

static int handoff(void *ctx) { return step(ctx, 'H', 0); }
static int reset(void *ctx) { return step(ctx, 'R', 0); }
static int enable_te(void *ctx) { return step(ctx, 'T', 1); }
static int exit_sleep(void *ctx) { return step(ctx, 'X', 1); }
static int finish(void *ctx) { return step(ctx, 'F', 0); }

static void settle(void *ctx, unsigned int ms)
{
	struct sim *s = ctx;

	CHECK(ms == 120);
	step(ctx, 'D', 0);
	s->ms += ms;
	s->count++; /* An early edge cannot satisfy the later wait. */
}

static int get(void *ctx)
{
	struct sim *s = ctx;
	int ret = step(ctx, 'G', 0);

	CHECK(s->ms >= 120 && s->refs == 0);
	if (!ret) {
		s->refs++;
		s->count++; /* Edge during acquisition. */
	}
	return ret;
}

static unsigned long long count(void *ctx)
{
	struct sim *s = ctx;

	CHECK(s->refs == 1);
	step(ctx, 'C', 0);
	return s->count;
}

static const struct dc9_te_ops te;

static int wait_te(void *ctx, unsigned long long baseline)
{
	struct sim *s = ctx;

	CHECK(s->refs == 1 && baseline == 9 && baseline == s->count);
	CHECK(dc9_panel_first_te(&s->p, &te) == -EBUSY);
	s->count += s->fresh;
	return step(ctx, 'W', 0);
}

static void put(void *ctx)
{
	struct sim *s = ctx;

	CHECK(s->refs == 1);
	s->refs--;
	step(ctx, 'P', 0);
}

static const struct dc9_te_ops te = { get, count, wait_te, put };
static const struct dc9_panel_ops ops = {
	handoff, reset, enable_te, exit_sleep, settle, finish
};

static void run(const char *seq, char fail, int err, int fresh,
		int expected, enum dc9_panel_phase phase)
{
	struct sim s = { .expected = seq, .fail = fail, .error = err,
			 .fresh = fresh, .count = 7 };
	int ret;

	s.p.ctx = &s;
	CHECK(dc9_panel_first_te(&s.p, &te) == -EBUSY);
	ret = dc9_panel_enable(&s.p, DC9_RESET, &ops);
	if (!ret) {
		CHECK(s.p.phase == DC9_AWAKE && !s.refs);
		ret = dc9_panel_first_te(&s.p, &te);
	}
	CHECK(ret == expected && s.p.phase == phase);
	CHECK(dc9_panel_first_te(&s.p, &te) == -EBUSY);
	CHECK(dc9_panel_enable(&s.p, DC9_RESET, &ops) == -EBUSY);
	CHECK(!*s.expected && !s.refs);
}

int main(void)
{
	struct sim s = { .expected = "H" };
	struct dc9_panel_ops partial = { .handoff = handoff };

	s.p.ctx = &s;
	CHECK(dc9_panel_enable(&s.p, DC9_UNKNOWN, &ops) == -EINVAL);
	CHECK(dc9_panel_enable(&s.p, DC9_RESET, &partial) == -EINVAL);
	CHECK(!dc9_panel_enable(&s.p, DC9_HANDOFF, &partial));
	CHECK(!dc9_panel_first_te(&s.p, &te));
	CHECK(s.p.phase == DC9_INHERITED && !*s.expected && !s.ms);
	s = (struct sim){ .expected = "H", .fail = 'H', .error = -EIO };
	s.p.ctx = &s;
	CHECK(dc9_panel_enable(&s.p, DC9_HANDOFF, &ops) == -EIO);
	CHECK(s.p.phase == DC9_FAILED && !*s.expected);
	CHECK(dc9_panel_first_te(&s.p, &te) == -EBUSY);

	run("R", 'R', -EIO, 0, -EIO, DC9_FAILED);
	run("RT", 'T', 0, 0, -EIO, DC9_FAILED);
	run("RT", 'T', -ETIMEDOUT, 0, -ETIMEDOUT, DC9_FAILED);
	run("RTX", 'X', 2, 0, -EIO, DC9_FAILED);
	run("RTX", 'X', -EIO, 0, -EIO, DC9_FAILED);
	run("RTXDF", 'F', -EIO, 0, -EIO, DC9_FAILED);
	run("RTXDFG", 'G', -ETIMEDOUT, 0, -ETIMEDOUT, DC9_FAILED);
	run("RTXDFGCWP", 'W', -EINTR, 0, -EINTR, DC9_FAILED);
	run("RTXDFGCWP", 'W', -ETIMEDOUT, 0, 0, DC9_TE_MISSED);
	run("RTXDFGCWCP", 0, 0, 0, -EIO, DC9_FAILED);
	run("RTXDFGCWCP", 0, 0, 1, 0, DC9_TE_SEEN);
	return 0;
}
