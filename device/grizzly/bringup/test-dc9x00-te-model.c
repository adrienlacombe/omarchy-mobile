// SPDX-License-Identifier: GPL-2.0-only
/* Deterministically interleave a sleepable enable owner with IRQ and teardown. */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "dc9x00-te-model.h"
#include "dc9x00-flip.h"

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); \
	abort(); } } while (0)

enum point {
	PREPARED = 1, READY, CLAIMED, PINNED, SAMPLED, ASLEEP, WOKEN, RELEASED
};

struct test {
	struct dc9_pipeline pipe;
	struct dc9_flip flip;
	pthread_mutex_t lock;
	pthread_cond_t changed;
	enum point pause, at;
	int proceed;
	int gets, puts, waits, resets, inherited, result;
	unsigned long long old;
};

static void lock(struct test *t) { CHECK(!pthread_mutex_lock(&t->lock)); }
static void unlock(struct test *t) { CHECK(!pthread_mutex_unlock(&t->lock)); }
static void wake(struct test *t) { CHECK(!pthread_cond_broadcast(&t->changed)); }
static void sleep_locked(struct test *t)
{
	CHECK(!pthread_cond_wait(&t->changed, &t->lock));
}

static void checkpoint(struct test *t, enum point p)
{
	if (t->pause != p)
		return;
	t->at = p;
	wake(t);
	while (!t->proceed)
		sleep_locked(t);
}

static int handoff(void *ctx) { ((struct test *)ctx)->inherited++; return 0; }
static int reset(void *ctx) { ((struct test *)ctx)->resets++; return 0; }
static int write_one(void *ctx) { (void)ctx; return 1; }
static int finish(void *ctx) { (void)ctx; return 0; }
static void settle(void *ctx, unsigned int ms) { (void)ctx; CHECK(ms == 120); }

static const struct dc9_panel_ops panel = {
	handoff, reset, write_one, write_one, settle, finish
};

static int pin(void *ctx)
{
	struct test *t = ctx;
	int ret;

	lock(t);
	ret = dc9_pin(&t->pipe);
	if (!ret) {
		t->gets++;
		checkpoint(t, PINNED);
	}
	unlock(t);
	return ret;
}

static unsigned long long sample(void *ctx)
{
	struct test *t = ctx;
	unsigned long long n;

	lock(t);
	n = dc9_sample(&t->pipe);
	if (!t->waits) {
		checkpoint(t, SAMPLED);
		if (t->pause == WOKEN || t->pause == RELEASED)
			CHECK(dc9_dispatch(&t->pipe, dc9_stamp(&t->pipe, 0, 1, 1)));
	}
	unlock(t);
	return n;
}

static int wait_edge(void *ctx, unsigned long long baseline)
{
	struct test *t = ctx;
	struct timespec deadline;
	int ret, expired = 0;

	lock(t);
	t->waits++;
	CHECK(!clock_gettime(CLOCK_REALTIME, &deadline));
	deadline.tv_sec++;
	while ((ret = dc9_poll_te(&t->pipe, baseline, expired)) == -EAGAIN) {
		if (t->pause == ASLEEP) {
			t->at = ASLEEP;
			wake(t);
		}
		ret = pthread_cond_timedwait(&t->changed, &t->lock, &deadline);
		CHECK(!ret || ret == ETIMEDOUT);
		expired = ret == ETIMEDOUT;
	}
	checkpoint(t, WOKEN);
	unlock(t);
	return ret;
}

static void unpin(void *ctx)
{
	struct test *t = ctx;

	lock(t);
	CHECK(t->pipe.powered && t->pipe.pinned);
	dc9_unpin(&t->pipe);
	t->puts++;
	checkpoint(t, RELEASED);
	unlock(t);
}

static const struct dc9_te_ops te = { pin, sample, wait_edge, unpin };

static void *enable(void *ctx)
{
	struct test *t = ctx;
	struct dc9_pipeline *d = &t->pipe;
	int ret, enabled = -ENODATA;

	lock(t);
	CHECK(!dc9_begin(d));
	unlock(t);
	ret = dc9_panel_enable(&d->panel, DC9_RESET, &panel);
	lock(t);
	checkpoint(t, PREPARED);
	if (!ret && !d->stopping)
		enabled = 0; /* Simulate successful video-dependent enable. */
	ret = dc9_publish(d, DC9_COLD_ENABLE, ret, enabled);
	if (!ret) {
		checkpoint(t, READY);
		ret = dc9_claim(d, DC9_COLD_ENABLE, d->generation, 1, 1, 1);
	}
	if (ret == 1) {
		checkpoint(t, CLAIMED);
		unlock(t);
		ret = dc9_panel_first_te(&d->panel, &te);
		lock(t);
	}
	t->result = dc9_end(d, ret);
	wake(t);
	unlock(t);
	return NULL;
}

static void race(struct test *t, enum point p, int cancel, int fresh)
{
	struct dc9_pipeline *d = &t->pipe;
	unsigned long long stamp, before = d->sequence;
	pthread_t owner;

	t->pause = p;
	t->at = t->proceed = t->gets = t->puts = t->waits = 0;
	CHECK(!pthread_create(&owner, NULL, enable, t));
	lock(t);
	while (t->at != p)
		sleep_locked(t);
	CHECK(d->owner && d->powered);
	CHECK(!dc9_dispatch(d, t->old));
	CHECK(!dc9_stamp(d, 1, 1, 1));
	CHECK(!dc9_stamp(d, 0, 0, 1));
	CHECK(!dc9_stamp(d, 0, 1, 0));
	stamp = dc9_stamp(d, 0, 1, 1);
	if (p < SAMPLED || p > ASLEEP)
		CHECK(!stamp);
	if (fresh) {
		CHECK(dc9_dispatch(d, stamp));
		CHECK(!dc9_dispatch(d, stamp));
		t->old = stamp;
	}
	if (cancel) {
		dc9_cancel(d);
		CHECK(!dc9_dispatch(d, stamp));
		CHECK(dc9_power_down(d) == -EBUSY);
		CHECK(dc9_begin(d) == -EBUSY);
	}
	t->proceed = 1;
	wake(t);
	unlock(t);
	CHECK(!pthread_join(owner, NULL));
	CHECK(t->result == (cancel ? -ECANCELED : 0));
	CHECK(!d->owner && !d->pinned && t->gets == t->puts);
	CHECK(t->waits == (p >= PINNED));
	CHECK(d->sequence == before + fresh + (p >= WOKEN));
	CHECK(d->panel.phase == (cancel ? DC9_FAILED :
				 fresh ? DC9_TE_SEEN : DC9_TE_MISSED));
	CHECK(!dc9_dispatch(d, stamp));
	CHECK(dc9_claim(d, DC9_COLD_ENABLE, d->generation, 1, 1, 1) < 0);
	CHECK(t->flip.phase == DC9_PENDING && t->flip.id == 42);
	dc9_cancel(d);
	CHECK(!dc9_power_down(d) && !d->powered);
}

static void gates(struct test *t)
{
	struct dc9_pipeline *d = &t->pipe;

	for (int skip = 0; skip < 2; skip++) {
		CHECK(!dc9_begin(d));
		if (!skip)
			CHECK(!dc9_panel_enable(&d->panel, DC9_HANDOFF, &panel));
		CHECK(!dc9_publish(d, DC9_ADOPT, 0, 0));
		CHECK(!dc9_claim(d, DC9_ADOPT, d->generation, 1, 1, 0));
		CHECK(!dc9_end(d, 0));
		dc9_cancel(d);
		CHECK(!dc9_power_down(d));
	}
	CHECK(!t->resets && t->inherited == 1 && !t->gets);
	for (int late = 0; late < 2; late++) {
		CHECK(!dc9_begin(d));
		if (late)
			CHECK(!dc9_panel_enable(&d->panel, DC9_RESET, &panel));
		CHECK(dc9_publish(d, DC9_COLD_ENABLE, late ? 0 : -EIO,
				  late ? -EIO : 0) == -EIO);
		CHECK(dc9_claim(d, DC9_COLD_ENABLE, d->generation, 1, 1, 1) == -EIO);
		CHECK(dc9_end(d, 0) == -EIO);
		dc9_cancel(d);
		CHECK(!dc9_power_down(d));
	}
	CHECK(!dc9_begin(d));
	CHECK(!dc9_panel_enable(&d->panel, DC9_RESET, &panel));
	CHECK(dc9_publish(d, DC9_COLD_ENABLE, 0, -ENODATA) == -ENODATA);
	CHECK(dc9_end(d, 0) == -ENODATA);
	dc9_cancel(d);
	CHECK(!dc9_power_down(d));

	CHECK(!dc9_begin(d));
	CHECK(dc9_publish(d, DC9_COLD_ENABLE, 0, 0) == -EINVAL);
	CHECK(dc9_end(d, 0) == -EINVAL);
	dc9_cancel(d);
	CHECK(!dc9_power_down(d));

	CHECK(!dc9_begin(d));
	CHECK(!dc9_panel_enable(&d->panel, DC9_RESET, &panel));
	CHECK(!dc9_publish(d, DC9_COLD_ENABLE, 0, 0));
	CHECK(!dc9_claim(d, DC9_SELF_REFRESH_EXIT, d->generation, 1, 1, 1));
	CHECK(!dc9_claim(d, DC9_PLANES_ONLY, d->generation, 1, 1, 1));
	CHECK(dc9_claim(d, DC9_COLD_ENABLE, d->generation - 1, 1, 1, 1) == -ECANCELED);
	CHECK(dc9_claim(d, DC9_COLD_ENABLE, d->generation, 0, 1, 1) == -EAGAIN);
	CHECK(dc9_claim(d, DC9_COLD_ENABLE, d->generation, 1, 0, 1) == -EAGAIN);
	CHECK(dc9_claim(d, DC9_COLD_ENABLE, d->generation, 1, 1, 0) == -ENODEV);
	CHECK(dc9_claim(d, DC9_COLD_ENABLE, d->generation, 1, 1, -1) == -ENODEV);
	CHECK(dc9_claim(d, DC9_COLD_ENABLE, d->generation, 1, 1, 1) == 1);
	CHECK(dc9_claim(d, DC9_COLD_ENABLE, d->generation, 1, 1, 1) < 0);
	CHECK(dc9_end(d, 0) == -EIO); /* Claimed, but never waited. */
	dc9_cancel(d);
	CHECK(!dc9_power_down(d) && !t->gets);
}

int main(void)
{
	struct test t = { .lock = PTHREAD_MUTEX_INITIALIZER,
			  .changed = PTHREAD_COND_INITIALIZER,
			  .flip = { .phase = DC9_PENDING, .id = 42 } };

	t.pipe.panel.ctx = &t;
	gates(&t);
	race(&t, SAMPLED, 0, 1);
	race(&t, ASLEEP, 0, 1);
	race(&t, ASLEEP, 0, 0);
	for (int i = PREPARED; i <= RELEASED; i++)
		race(&t, i, 1, 0);
	race(&t, ASLEEP, 1, 1);
	t.pipe.generation = ~0ULL;
	CHECK(dc9_begin(&t.pipe) == -EOVERFLOW);
	CHECK(!pthread_cond_destroy(&t.changed));
	CHECK(!pthread_mutex_destroy(&t.lock));
	return 0;
}
