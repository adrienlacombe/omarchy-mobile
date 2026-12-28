// SPDX-License-Identifier: GPL-2.0-only
/* Serialized model callbacks only, with no frame-start source. */
#include "dc9x00-scanout-model.h"
#include <assert.h>
#include <string.h>

#ifdef NDEBUG
#error "The scanout simulation requires assertions"
#endif

struct drm_pending_vblank_event {
	int deliveries;
	enum dc9_result result;
};

struct fixture {
	struct dc9_scanout s;
	struct dc9_mapping old, next;
	struct drm_pending_vblank_event e;
	int triggers, fail;
};

static const struct dc9_prereqs proven = { 1, 1, 1, 1, 1, 1, 1 };
static const struct dc9_quiet quiet = { 1, 1, 1, 1, 1 };

static int retire(struct dc9_scanout *s, unsigned long long gen,
		  unsigned long long latch, int drained)
{
	struct dc9_retirement r = { s->cookie, s->old, 1, drained };

	return dc9_retire(s, gen, latch, &r);
}

static struct dc9_shutdown evidence(unsigned long long ticket)
{
	return (struct dc9_shutdown){
		.freeze = { ticket, 1 }, .bus = { ticket, 2 },
		.backend = { ticket, 3 }, .power = { ticket, 4 },
		.issue_frozen = 1, .all_reads_drained = 1, .writes_drained = 1,
		.backend_idle = 1, .link_idle = 1, .panel_safe = 1,
		.work_drained = 1, .suppliers_exclusive = 1, .quiet = quiet
	};
}

static int release(struct dc9_scanout *s, unsigned long long gen,
		   unsigned long long ticket, const struct dc9_quiet *q, int stopped)
{
	struct dc9_shutdown p = evidence(ticket);

	p.quiet = *q;
	p.issue_frozen = stopped;
	return dc9_release(s, gen, ticket, &p);
}

static int drain(struct dc9_scanout *s, unsigned long long gen,
		 const struct dc9_quiet *q, int stopped)
{
	unsigned long long ticket = dc9_drain_begin(s, gen);

	return ticket && release(s, gen, ticket, q, stopped);
}

static void held(struct fixture *t)
{
	assert(t->s.pipe.powered && t->s.pipe.scanout_hold);
	assert(t->next.pinned && t->s.next == &t->next);
	if (t->s.old)
		assert(t->old.pinned && t->s.old == &t->old);
	assert(dc9_power_down(&t->s.pipe) == -EBUSY);
}

static int trigger(void *data, unsigned long long id)
{
	struct fixture *t = data;

	held(t);
	assert(t->s.flip.event == &t->e && id == t->s.flip.id);
	assert(t->s.flip.phase == DC9_PENDING);
	t->triggers++;
	return t->fail;
}

static void send(void *data, struct drm_pending_vblank_event *e,
		 enum dc9_result result)
{
	struct fixture *t = data;

	held(t);
	assert(!t->s.flip.event && e == &t->e && !e->deliveries);
	e->deliveries++;
	e->result = result;
}

static const struct dc9_ops ops = { .trigger = trigger, .send = send };

static void setup(struct fixture *t)
{
	*t = (struct fixture){
		.s.flip = { .ops = &ops, .data = t },
		.old.mapped = 1, .next.mapped = 1
	};
}

static unsigned long long start(struct fixture *t, enum dc9_update path)
{
	struct dc9_scanout *s = &t->s;
	struct drm_pending_vblank_event *event = &t->e;
	struct dc9_quiet dirty = quiet;
	unsigned long long gen, ticket;

	assert(!dc9_acquire(s, path, &proven, &t->old, &t->next));
	gen = s->pipe.generation;
	held(t);
	ticket = dc9_get_begin(s, gen, DC9_BE_ENABLE);
	assert(ticket && !dc9_get_done(s, gen, ticket, 0));
	assert(dc9_work_begin(s, gen, ticket, DC9_BE_ENABLE));
	assert(!dc9_start(s, gen, ticket, 1, &event, &quiet));
	if (path == DC9_COLD_ENABLE)
		s->pipe.panel.phase = DC9_AWAKE;
	assert(!dc9_publish(&s->pipe, path, 0, 0));
	dirty.overflow_clear = 0;
	assert(!dc9_start(s, gen, ticket, 1, &event, &dirty));
	assert(!dc9_start(s, gen, ticket, 0, &event, &quiet));
	assert(!dc9_start(s, gen - 1, ticket, 1, &event, &quiet));
	assert(dc9_no_observer(s, gen) < 0 && !t->triggers && event == &t->e);
	assert(dc9_start(s, gen, ticket, 1, &event, &quiet) && !event);
	event = &t->e;
	assert(!dc9_start(s, gen, ticket, 1, &event, &quiet) && event == &t->e);
	assert(t->triggers == 1);
	assert(dc9_put_begin(s, gen, ticket));
	assert(!dc9_put_done(s, gen, ticket, 0));
	assert(!dc9_get_begin(s, gen, DC9_BE_RESET));
	assert(!dc9_get_begin(s, gen, DC9_BE_ENABLE));
	assert(!dc9_get_begin(s, gen, DC9_BE_RECOVERY));
	held(t);
	return gen;
}

static void released(struct fixture *t)
{
	assert(!t->old.pinned && !t->next.pinned);
	assert(!t->s.pipe.powered && !t->s.pipe.scanout_hold);
	assert(!t->s.flip.event && t->s.flip.phase == DC9_IDLE);
	assert(!drain(&t->s, t->s.pipe.generation, &quiet, 1));
}

static void gates(void)
{
	struct fixture t;
	struct dc9_scanout *s = &t.s;
	struct dc9_prereqs p = proven;
	int *checks[] = { &p.timing, &p.completion, &p.fetch_retirement,
			  &p.backend_idle, &p.power_release, &p.supplier_authority,
			  &p.supplier_hold };
	struct drm_pending_vblank_event *e = &t.e;

	setup(&t);
	for (unsigned i = 0; i < sizeof(checks) / sizeof(checks[0]); i++) {
		for (int bad = -1; bad <= 2; bad++) {
			if (bad == 1)
				continue;
			*checks[i] = bad;
			assert(dc9_acquire(s, DC9_COLD_ENABLE, &p, 0, &t.next) == -ENODEV);
		}
		*checks[i] = 1;
	}
	assert(dc9_acquire(s, DC9_ADOPT, &p, 0, &t.next) == -EINVAL);
	assert(dc9_acquire(s, DC9_COLD_ENABLE, &p, &t.next, &t.next) == -EINVAL);
	t.next.mapped = 0;
	assert(dc9_acquire(s, DC9_COLD_ENABLE, &p, &t.old, &t.next) == -EINVAL);
	assert(!t.old.pinned && !t.next.pinned && !s->pipe.powered);
	t.next.mapped = 1;
	assert(!dc9_acquire(s, DC9_COLD_ENABLE, &p, 0, &t.next));
	assert(dc9_stop(s, 1, DC9_DISABLED));
	assert(!dc9_get_begin(s, 1, DC9_BE_ENABLE));
	assert(!dc9_get_begin(s, 1, DC9_BE_RESET));
	assert(!dc9_get_begin(s, 1, DC9_BE_RECOVERY));
	assert(!dc9_start(s, 1, 0, 1, &e, &quiet) && e == &t.e);
	assert(!drain(s, 1, &quiet, 1));
	assert(dc9_owner_done(s, 1, 0) == -ECANCELED);
	assert(!drain(s, 1, &quiet, 0));
	held(&t);
	assert(drain(s, 1, &quiet, 1));
	assert(!t.triggers && !t.e.deliveries);
	released(&t);
	assert(!dc9_acquire(s, DC9_COLD_ENABLE, &p, &t.old, &t.next));
	assert(dc9_publish(&s->pipe, DC9_COLD_ENABLE, -EIO, 0) == -EIO);
	assert(!dc9_get_begin(s, 2, DC9_BE_ENABLE));
	assert(!dc9_start(s, 2, 0, 1, &e, &quiet));
	assert(dc9_owner_done(s, 2, 0) == -EIO);
	assert(drain(s, 2, &quiet, 1));
	released(&t);
}

static void failed_trigger(void)
{
	struct fixture t;
	struct dc9_quiet q = quiet;
	int *checks[] = { &q.masked, &q.irq_drained, &q.source_off,
			  &q.pending_clear, &q.overflow_clear };

	setup(&t);
	t.fail = -EIO;
	start(&t, DC9_ADOPT);
	assert(t.s.flip.phase == DC9_DRAINING);
	assert(dc9_owner_done(&t.s, 1, 0) == -ECANCELED);
	for (int i = 0; i < 5; i++) {
		*checks[i] = 0;
		assert(!drain(&t.s, 1, &q, 1));
		*checks[i] = 1;
	}
	assert(!drain(&t.s, 1, &q, -1));
	assert(!retire(&t.s, 1, 1, 1));
	assert(!t.e.deliveries && t.old.pinned);
	held(&t);
	assert(drain(&t.s, 1, &q, 1));
	assert(t.e.result == DC9_TRIGGER_FAILED && t.e.deliveries == 1);
	released(&t);
}

static void stale_stop(void)
{
	struct fixture t;
	unsigned long long first, retry;

	setup(&t);
	start(&t, DC9_COLD_ENABLE);
	assert(!dc9_drain_begin(&t.s, 1));
	assert(dc9_stop(&t.s, 1, DC9_TIMED_OUT));
	assert(!dc9_drain_begin(&t.s, 1));
	assert(dc9_owner_done(&t.s, 1, 0) == -ECANCELED);
	first = dc9_drain_begin(&t.s, 1);
	assert(first && !dc9_drain_begin(&t.s, 1));
	assert(!release(&t.s, 1, first, &quiet, 0));
	assert(!release(&t.s, 1, first, &quiet, 1));
	retry = dc9_drain_begin(&t.s, 1);
	assert(retry > first && !release(&t.s, 1, first, &quiet, 1));
	assert(!release(&t.s, 2, retry, &quiet, 1));
	assert(!t.e.deliveries && t.old.pinned);
	held(&t);
	assert(release(&t.s, 1, retry, &quiet, 1));
	assert(!release(&t.s, 1, retry, &quiet, 1));
	assert(t.e.deliveries == 1 && t.e.result == DC9_TIMED_OUT);
	released(&t);
}

static void waiter(int cancel, int edge)
{
	struct fixture t;
	struct dc9_pipeline *d = &t.s.pipe;
	unsigned long long base;

	setup(&t);
	start(&t, DC9_COLD_ENABLE);
	assert(dc9_claim(d, DC9_COLD_ENABLE, 1, 1, 1, 1) == 1);
	d->panel.phase = DC9_WAITING;
	assert(!dc9_pin(d));
	base = dc9_sample(d);
	if (edge)
		assert(dc9_dispatch(d, dc9_stamp(d, 0, 1, 1)));
	if (cancel)
		assert(dc9_stop(&t.s, 1, DC9_DISABLED));
	assert(dc9_no_observer(&t.s, 1) < 0);
	assert(dc9_owner_done(&t.s, 1, 0) == -EBUSY);
	assert(!drain(&t.s, 1, &quiet, 1));
	assert(dc9_poll_te(d, base, 1) ==
	       (cancel ? -ECANCELED : edge ? 0 : -ETIMEDOUT));
	dc9_unpin(d);
	d->panel.phase = cancel ? DC9_FAILED : edge ? DC9_TE_SEEN : DC9_TE_MISSED;
	assert(dc9_owner_done(&t.s, 1, 0) == (cancel ? -ECANCELED : 0));
	assert(!t.e.deliveries && t.old.pinned);
	if (!cancel)
		assert(dc9_stop(&t.s, 1, DC9_TIMED_OUT));
	held(&t);
	assert(drain(&t.s, 1, &quiet, 1));
	assert(t.e.result == (cancel ? DC9_DISABLED : DC9_TIMED_OUT));
	released(&t);
}

static void reuse(void)
{
	struct fixture t;
	struct dc9_scanout *s = &t.s;

	setup(&t);
	start(&t, DC9_ADOPT);
	assert(s->pipe.panel.phase == DC9_INHERITED && !s->pipe.consumed);
	assert(dc9_no_observer(s, 1) < 0);
	assert(!dc9_owner_done(s, 1, 0));
	assert(retire(s, 1, 1, 1));
	assert(!t.old.pinned && t.e.result == DC9_PRESENTED);
	held(&t);
	assert(!dc9_stop(s, 1, DC9_TIMED_OUT));
	assert(dc9_stop(s, 1, DC9_DISABLED));
	assert(drain(s, 1, &quiet, 1));
	released(&t);

	t.triggers = 0;
	t.e = (struct drm_pending_vblank_event){ 0 };
	assert(start(&t, DC9_COLD_ENABLE) == 2);
	assert(!dc9_stop(s, 1, DC9_DISABLED));
	assert(!retire(s, 1, 2, 1));
	assert(!retire(s, 2, 1, 1));
	assert(dc9_owner_done(s, 1, 0) == -EBUSY);
	assert(!dc9_no_observer(s, 2));
	assert(dc9_no_observer(s, 2) < 0);
	assert(!dc9_owner_done(s, 2, 0));
	assert(dc9_stop(s, 2, DC9_TIMED_OUT));
	assert(!drain(s, 1, &quiet, 1));
	held(&t);
	assert(!t.e.deliveries && t.old.pinned);
	assert(drain(s, 2, &quiet, 1));
	assert(t.e.result == DC9_TIMED_OUT && t.e.deliveries == 1);
	released(&t);
}

/* Enumerate interleavings. Only the first qualified terminal action wins. */
static void race(unsigned int order)
{
	struct fixture t;
	struct dc9_scanout *s = &t.s;
	int winner = -1, done = 0;

	setup(&t);
	start(&t, DC9_COLD_ENABLE);
	assert(!dc9_no_observer(s, 1));
	assert(!dc9_owner_done(s, 1, 0));
	assert(s->pipe.panel.phase == DC9_TE_UNAVAILABLE);
	for (int i = 0; i < 5; i++, order /= 8) {
		int op = order % 8;

		if (winner < 0 && op < 3)
			winner = op == 0 ? DC9_PRESENTED :
				 op == 1 ? DC9_TIMED_OUT : DC9_DISABLED;
		switch (op) {
		case 0: retire(s, 1, 1, 1); break;
		case 1: dc9_stop(s, 1, DC9_TIMED_OUT); break;
		case 2: dc9_stop(s, 1, DC9_DISABLED); break;
		case 3: done += drain(s, 1, &quiet, 1); break;
		case 4: assert(!drain(s, 1, &quiet, 0)); break;
		case 5: assert(!retire(s, 1, 0, 1)); break;
		case 6: assert(!retire(s, 1, 1, 0)); break;
		case 7: assert(!retire(s, 1, 1, -1)); break;
		}
		assert(done <= 1);
		if (!done) {
			held(&t);
			assert(t.old.pinned == (winner != DC9_PRESENTED));
			assert(dc9_acquire(s, DC9_ADOPT, &proven, &t.old, &t.next) == -EBUSY);
		}
		assert(t.e.deliveries == (done || winner == DC9_PRESENTED));
		if (t.e.deliveries)
			assert((int)t.e.result == winner);
	}
	if (winner < 0)
		winner = DC9_DISABLED;
	dc9_stop(s, 1, DC9_DISABLED);
	done += drain(s, 1, &quiet, 1);
	assert(done == 1 && t.e.deliveries == 1 && (int)t.e.result == winner);
	released(&t);
}

static void independent_proofs(void)
{
	struct fixture t;
	struct dc9_scanout *s = &t.s;
	struct dc9_retirement r = { 1, &t.old, 1, 1 };
	struct dc9_shutdown p;
	unsigned long long ticket;

	setup(&t);
	start(&t, DC9_ADOPT);
	assert(!dc9_owner_done(s, 1, 0));
	assert(!dc9_retire(s, 1, 1, 0));
	r.prior = &t.next;
	assert(!dc9_retire(s, 1, 1, &r));
	r.prior = &t.old;
	r.cookie = 2;
	assert(!dc9_retire(s, 1, 1, &r));
	r.cookie = 1;
	r.unreachable = 0;
	assert(!dc9_retire(s, 1, 1, &r));
	assert(!t.e.deliveries && t.old.pinned);
	held(&t);
	r.unreachable = 1;
	assert(dc9_retire(s, 1, 1, &r));
	assert(!t.old.pinned && t.e.deliveries == 1);
	assert(dc9_stop(s, 1, DC9_DISABLED));
	ticket = dc9_drain_begin(s, 1);
	p = evidence(ticket);
	p.backend_idle = 0;
	assert(!dc9_release(s, 1, ticket, &p));
	held(&t);
	assert(drain(s, 1, &quiet, 1));
	assert(t.e.deliveries == 1 && t.e.result == DC9_PRESENTED);
	released(&t);
}

static void shutdown_matrix(void)
{
	struct fixture t;
	struct dc9_scanout *s = &t.s;
	struct dc9_shutdown p;
	int *checks[] = { &p.issue_frozen, &p.all_reads_drained, &p.writes_drained,
			  &p.backend_idle, &p.link_idle, &p.panel_safe, &p.work_drained,
			  &p.suppliers_exclusive,
			  &p.quiet.masked, &p.quiet.irq_drained, &p.quiet.source_off,
			  &p.quiet.pending_clear, &p.quiet.overflow_clear };
	struct dc9_sample_id *samples[] = { &p.freeze, &p.bus, &p.backend, &p.power };
	unsigned long long ticket;

	setup(&t);
	start(&t, DC9_ADOPT);
	assert(!dc9_owner_done(s, 1, 0));
	assert(dc9_stop(s, 1, DC9_TIMED_OUT));
	ticket = dc9_drain_begin(s, 1);
	assert(ticket && !dc9_release(s, 1, ticket, 0));
	for (int i = 0; i < 4; i++) {
		for (int bad = 0; bad < 3; bad++) {
			ticket = dc9_drain_begin(s, 1);
			p = evidence(ticket);
			if (!bad)
				samples[i]->ticket--;
			else if (bad == 1)
				samples[i]->order--;
			else
				samples[i]->order = i ? 0 : 4;
			assert(ticket && !dc9_release(s, 1, ticket, &p));
			assert(!t.e.deliveries && t.old.pinned);
			held(&t);
		}
	}
	/* Every incomplete subset must preserve the timeout and both pins.
	 * Exercise negative and noncanonical positive inputs independently. */
	const unsigned int count = sizeof(checks) / sizeof(checks[0]);
	const unsigned int full = (1U << count) - 1;

	for (unsigned int mask = 0; mask <= full; mask++) {
		ticket = dc9_drain_begin(s, 1);
		assert(ticket);
		p = evidence(ticket);
		for (unsigned int i = 0; i < count; i++) {
			if (mask == full) {
				*checks[i] = -1;
				assert(!dc9_shutdown_ready(&p, ticket));
				*checks[i] = 2;
				assert(!dc9_shutdown_ready(&p, ticket));
				*checks[i] = 1;
			} else {
				*checks[i] = !!(mask & (1U << i));
			}
		}
		assert(dc9_release(s, 1, ticket, &p) == (mask == full));
		if (mask != full) {
			assert(!t.e.deliveries && t.old.pinned && s->flip.event == &t.e);
			held(&t);
		}
	}
	assert(t.e.deliveries == 1 && t.e.result == DC9_TIMED_OUT);
	released(&t);
}

/* v115 call order only. The mock counts caller references separately
 * from votes. The stock trace provides no independent put timestamps.
 */
static void supplier_paths(const char *paths)
{
	struct fixture t;
	struct dc9_scanout *s = &t.s;
	unsigned long long prior = 0, ticket;
	int gets = 0, votes = 0, puts = 0;

	assert(!strcmp(paths, "REeR"));

	setup(&t);
	assert(!dc9_get_begin(s, 0, DC9_BE_ENABLE));
	assert(!dc9_acquire(s, DC9_COLD_ENABLE, &proven, &t.old, &t.next));
	assert(!dc9_get_begin(s, 1, 0));
	s->pipe.panel.phase = DC9_AWAKE;
	assert(!dc9_publish(&s->pipe, DC9_COLD_ENABLE, 0, 0));
	for (int i = 0; i < 4; i++) {
		enum dc9_operation op = paths[i] == 'R' ? DC9_BE_RESET : DC9_BE_ENABLE;
		int vote = paths[i] != 'e';

		assert(!dc9_get_begin(s, 0, op));
		ticket = dc9_get_begin(s, 1, op);
		assert(ticket > prior);
		gets++;
		votes += vote;
		assert(!dc9_get_begin(s, 1, DC9_BE_RECOVERY));
		assert(!dc9_put_begin(s, 1, ticket));
		assert(dc9_get_done(s, 1, prior, 0) == -ESTALE);
		assert(dc9_get_done(s, 0, ticket, 0) == -ESTALE);
		assert(!dc9_get_done(s, 1, ticket, 0));
		assert(dc9_get_done(s, 1, ticket, -EIO) == -ESTALE);
		assert(!dc9_work_begin(s, 1, prior, op));
		assert(!dc9_work_begin(s, 1, ticket, DC9_BE_RECOVERY));
		assert(dc9_work_begin(s, 1, ticket, op));
		if (op == DC9_BE_RESET) {
			struct drm_pending_vblank_event *e = &t.e;

			assert(!dc9_start(s, 1, ticket, 1, &e, &quiet) && e == &t.e);
		}
		assert(!dc9_work_begin(s, 1, ticket, op));
		assert(!dc9_put_begin(s, 1, prior));
		assert(dc9_put_begin(s, 1, ticket));
		puts++;
		assert(!dc9_put_begin(s, 1, ticket));
		assert(dc9_put_done(s, 1, prior, 0) == -ESTALE);
		assert(!dc9_put_done(s, 1, ticket, 0));
		assert(dc9_put_done(s, 1, ticket, -EIO) == -ESTALE);
		held(&t);
		prior = ticket;
	}
	assert(gets == 4 && puts == 4 && votes == 3);
	assert(dc9_stop(s, 1, DC9_DISABLED));
	assert(dc9_owner_done(s, 1, 0) == -ECANCELED);
	assert(drain(s, 1, &quiet, 1));
	assert(!dc9_acquire(s, DC9_ADOPT, &proven, &t.old, &t.next));
	assert(!dc9_get_begin(s, 2, DC9_BE_RESET));
	assert(!dc9_get_begin(s, 2, DC9_BE_RECOVERY));
	ticket = dc9_get_begin(s, 2, DC9_BE_ENABLE);
	assert(ticket > prior && dc9_get_done(s, 1, prior, 0) == -ESTALE);
	assert(!dc9_get_done(s, 2, ticket, 0));
	assert(dc9_put_begin(s, 2, ticket));
	assert(!dc9_put_done(s, 2, ticket, 0));
	s->be.ticket = ~0ULL;
	assert(!dc9_get_begin(s, 2, DC9_BE_ENABLE));
}

/* Cut teardown into every sleeping phase. No late access, stale
 * completion or caller-supplied shutdown proof can skip a debt.
 */
static void supplier_stop(enum dc9_operation op, int cut)
{
	struct fixture t;
	struct dc9_scanout *s = &t.s;
	unsigned long long ticket;

	setup(&t);
	assert(!dc9_acquire(s, DC9_COLD_ENABLE, &proven, &t.old, &t.next));
	ticket = dc9_get_begin(s, 1, op);
	assert(ticket);
	if (cut >= 1)
		assert(!dc9_get_done(s, 1, ticket, 0));
	if (cut >= 2)
		assert(dc9_work_begin(s, 1, ticket, op));
	if (cut >= 3)
		assert(dc9_put_begin(s, 1, ticket));
	assert(dc9_stop(s, 1, DC9_DISABLED));
	assert(!dc9_work_begin(s, 1, ticket, op));
	assert(dc9_owner_done(s, 1, 0) == -ECANCELED);
	assert(!dc9_drain_begin(s, 1));
	if (!cut)
		assert(!dc9_get_done(s, 1, ticket, 0));
	assert(!dc9_work_begin(s, 1, ticket, op));
	assert(!dc9_drain_begin(s, 1));
	if (cut < 3)
		assert(dc9_put_begin(s, 1, ticket));
	assert(!dc9_drain_begin(s, 1));
	held(&t);
	assert(!dc9_put_done(s, 1, ticket, 0));
	assert(!dc9_get_begin(s, 1, op));
	assert(drain(s, 1, &quiet, 1));
	released(&t);
}

static void supplier_errors(void)
{
	struct fixture t;
	struct dc9_scanout *s = &t.s;
	struct drm_pending_vblank_event *e = &t.e;
	unsigned long long ticket;

	setup(&t);
	assert(!dc9_acquire(s, DC9_COLD_ENABLE, &proven, &t.old, &t.next));
	ticket = dc9_get_begin(s, 1, DC9_BE_RECOVERY);
	assert(dc9_get_done(s, 1, ticket, -EIO) == -EIO);
	assert(!dc9_put_begin(s, 1, ticket));
	assert(!dc9_get_begin(s, 1, DC9_BE_ENABLE));
	assert(dc9_owner_done(s, 1, 0) == -EIO && s->be.error == -EIO);
	assert(drain(s, 1, &quiet, 1));
	assert(!dc9_acquire(s, DC9_ADOPT, &proven, &t.old, &t.next));
	assert(!dc9_publish(&s->pipe, DC9_ADOPT, 0, 0));
	assert(!dc9_start(s, 2, ticket, 1, &e, &quiet));
	ticket = dc9_get_begin(s, 2, DC9_BE_ENABLE);
	assert(!dc9_get_done(s, 2, ticket, 0));
	assert(!dc9_start(s, 2, ticket, 1, &e, &quiet));
	assert(dc9_work_begin(s, 2, ticket, DC9_BE_ENABLE));
	assert(!dc9_start(s, 2, ticket - 1, 1, &e, &quiet));
	assert(dc9_start(s, 2, ticket, 1, &e, &quiet));
	assert(dc9_put_begin(s, 2, ticket));
	assert(dc9_put_done(s, 2, ticket, -EBUSY) == -EBUSY);
	assert(!dc9_put_begin(s, 2, ticket));
	assert(dc9_put_done(s, 2, ticket, 0) == -ESTALE);
	assert(dc9_owner_done(s, 2, 0) == -EBUSY);
	assert(!dc9_get_begin(s, 2, DC9_BE_RECOVERY));
	assert(!drain(s, 2, &quiet, 1));
	assert(!t.e.deliveries && t.old.pinned && s->be.error == -EBUSY);
	held(&t);
}

static void ambiguous_result(int at_put)
{
	struct fixture t;
	struct dc9_scanout *s = &t.s;
	unsigned long long ticket;

	setup(&t);
	assert(!dc9_acquire(s, DC9_COLD_ENABLE, &proven, 0, &t.next));
	ticket = dc9_get_begin(s, 1, DC9_BE_ENABLE);
	if (at_put) {
		assert(!dc9_get_done(s, 1, ticket, 0));
		assert(dc9_put_begin(s, 1, ticket));
		assert(dc9_put_done(s, 1, ticket, 2) == -EIO);
	} else {
		assert(dc9_get_done(s, 1, ticket, 1) == -EIO);
	}
	assert(dc9_owner_done(s, 1, 0) == -EIO);
	assert(!dc9_put_begin(s, 1, ticket));
	assert(!dc9_drain_begin(s, 1));
	held(&t);
}

int main(int argc, char **argv)
{
	assert(argc == 1 || argc == 2);
	supplier_paths(argc == 2 ? argv[1] : "REeR");
	ambiguous_result(0);
	ambiguous_result(1);
	supplier_errors();
	for (int op = DC9_BE_RESET; op <= DC9_BE_RECOVERY; op++)
		for (int cut = 0; cut < 4; cut++)
			supplier_stop(op, cut);
	gates();
	independent_proofs();
	shutdown_matrix();
	failed_trigger();
	stale_stop();
	reuse();
	for (int i = 0; i < 4; i++)
		waiter(i & 1, i >> 1);
	for (unsigned int i = 0; i < 32768; i++)
		race(i);
	return 0;
}
