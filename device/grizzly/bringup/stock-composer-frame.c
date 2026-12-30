// SPDX-License-Identifier: MIT
/* Stock D1 only. One independent, non-overwriting mono ring includes
 * HAL worker threads, mode commits and output-0 interrupt boundaries. */
#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <unistd.h>
#include "stock-composer-record.h"

#define FS "/grizzly-composer/tracefs"
#define RING FS "/instances/grizzly_frame"
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

/* Each write probe sits on the caller's BL. Never retain a kernel pointer.
 * Keep enough history to select by submission order after the commit returns. */
#define SITES "ECHLDBSPAMNORTXFWGVIZ"
struct sample {
    int order, tid, irq_order;
    unsigned us, arg, bit;
    char code;
};

static int site(const char *event)
{
    if (strncmp(event, "grc_", 4) || !event[4] || event[5])
        return -1;
    const char *names = SITES, *p = strchr(names, event[4]);
    return p ? (int)(p - names) : -1;
}

/* Diagnostic observations never supply evidence to the frame join. */
struct observation {
    unsigned irq, route, invocation, us;
};

struct attempt {
    struct observation observed;
    int sender_order, sender_cpu, sender_tid;
    int tid, blobs, fences, submit_order, irq_order, signal_order;
    unsigned flags;
    double mode, submit, created, returned, enter, pending, signal, exit;
    struct fence fence;
    int cpu;
    unsigned overflow, overflow_us;
    unsigned bits;
};

#include "stock-composer-te.h"

/* Four 12-bit intervals. A mask records entry, even without a read.
 * Open stage at the boundary is independent of when the handler entered. */
enum { BE_REPEAT = 16, BE_OVERLAP = 32, BE_TIE = 64,
       BE_MISSING = 30 << 7, BE_INVALID = 31 << 7 };
enum { BE_ENTRY = 1, BE_HELPER, BE_READ, BE_ACK, BE_DISPATCH };
struct progress {
    unsigned part[4], current, tail;
    enum { BEFORE_PANEL, BEFORE_CLEAR, BEFORE_BASE, IN_WAIT, REENABLED } phase;
    unsigned stamp, cpu, boundary[4];
    bool bad;
};

struct vote_note {
    unsigned us, resource, ordinal;
    int tid, cpu, result;
    bool reply, on;
    unsigned depth, codes;
    char path[33];
    unsigned hop_count;
    char hops[4];
};

/* Historical replay fixtures predate the second trigger. */
#if !defined(FRAME_REPLAY) || defined(FRAME_RESUME_ENTRY)
#define ENTRY_STACKS 1
#else
#define ENTRY_STACKS 0
#endif

struct entry_stack {
    unsigned rm, depth, matched;
};

struct get_note {
    struct entry_stack entry;
    int tid;
    char kind, ns[13];
    unsigned first, count, seen, ordinal[4], us[4], rc[2];
};

struct rpm_sample {
    unsigned us, ordinal;
    int value;
    char role, kind;
};

struct rpm_row {
    int tid;
    unsigned count;
    struct rpm_sample samples[8];
};

/* A single direct-only worker bracket, separate from the reset/enable
 * ledger. Keep every selected sibling until the nesting check succeeds. */
struct worker_conflict {
    bool seen, idle;
    unsigned us, cpu, prior;
    int tid;
    char role, op;
};

/* WF describes selected records excluded from the worker ledger. Record
 * only relative identity, never a new task ID or a raw return value. */
enum { WF_FOREIGN = 16, WF_SKIPPED = 8, WF_WIDTH = 5 };
struct worker_exclusions {
    unsigned used, skipped;
    bool limit, format, damage, inexact;
    char events[(WF_FOREIGN + WF_SKIPPED) * WF_WIDTH + 1];
};

struct worker_resume {
    struct worker_exclusions wf;
    struct worker_conflict conflict;
    struct entry_stack entry;
    struct rpm_sample samples[8 + 7 * 4]; /* backend, parent and seven supplier groups */
    int tid;
    unsigned start, end, count;
    bool seen, open, inexact_sweep;
    /* Independent WX exclusions. Never erase or replace the WR veto. */
    unsigned foreign_count, begin_ord, end_ord, conflict_ord, stack_ord;
    bool inexact, damaged;
    const char *reason;
};

/* The first observed worker error survives later damage. The counts
 * describe the final bounded capture, not the position of that error. */
static void wr_fail(struct worker_resume *wr, const char *reason)
{
    /* Repeated foreign records still damage WX. Keep distinct WF
     * damage so that they cannot hide a separate worker failure. */
    if (strcmp(reason, "rpm-task"))
        wr->wf.damage = true;
    if (!wr->reason)
        wr->reason = reason;
    else
        wr->damaged = true;
}

struct window {
    struct worker_resume wr;
    /* Independent display-parent status timeline, never a PM ledger. */
    struct rpm_sample parent_status[20];
    unsigned parent_count;
    bool parent_bad;
    struct rpm_row rm[64];
    struct get_note gets[8];
    unsigned get_count, rm_samples;
    bool get_bad, entry_bad;
    struct {
        int tid;
        struct entry_stack *target;
    } pending_entry[MAX_CPUS];
    unsigned rm_count;
    int rm_tid, rm_end;
    bool rm_seen, rm_bad, rm_exact;
    unsigned rm_get;
    char rm_kind;
    char rd[128];
    struct vote_note votes[64];
    unsigned vote_count, vote_total;
    bool op_pending[MAX_CPUS], op_bad;
    unsigned domain_events[7]; /* wrapper, BE, FE0, FE1, DSI0, DSI1, DP0 */
    /* Direct console only. Keep the filtered signals too, including
     * unrelated timelines, so a second signal breaks the bracket. */
    struct {
        int site, cpu, tid, order;
        unsigned us, invocation, epoch, value;
    } sends[64];
    unsigned send_count;
    struct progress progress;
    struct te_state te;
    int routes[22];
    unsigned invocations;
    struct observation edge;
    struct {
        unsigned irq, route, invocation, step;
        int tid;
        bool isr, ack;
    } be[MAX_CPUS];
    struct sample samples[1024];
    unsigned used, hits[sizeof(SITES) - 1];
    int lost;
    int pid, client, result, irq, events, calls, pending_reads;
    double start, finish, first_pending;
    unsigned first_bits, idle_closes;
    struct { int tid; char path; } callbacks[MAX_THREADS];
    struct attempt threads[MAX_THREADS], first;
    struct {
        int tid, order;
        unsigned bits, overflow, overflow_us;
        enum { ST_ENTER, ST_ISR, ST_PENDING, ST_ACK, ST_OVERFLOW, ST_SIGNAL, ST_INVALID } stage;
        double enter, pending;
    } cpu[MAX_CPUS];
};

#include "stock-composer-gets.h"

static unsigned checkpoint(const struct window *w, unsigned flags)
{
    unsigned stage = 0;
    for (size_t i = 0; i < MAX_CPUS; ++i) {
        const typeof(w->be[0]) *b = &w->be[i];
        if (!b->irq)
            continue;
        if (!b->step)
            return BE_INVALID;
        if (stage)
            return flags | BE_OVERLAP | (21u << 7);
        stage = (b->route - 2) * 5 + b->step;
    }
    return flags | (stage << 7);
}

/* Called after a validated event. Never use these diagnostics in the join.
 * Until the final comparison is known, maintain both the entire wait and
 * the speculative tail since the most recent comparison. */
static void track(struct window *w, const struct record *r)
{
    struct progress *p = &w->progress;
    typeof(w->be[0]) *b = &w->be[r->cpu];
    const char *e = r->event;
    bool entry = !strcmp(e, "irq_handler_entry");
    bool change = entry || !strcmp(e, "irq_handler_exit");
    if (entry) {
        b->step = BE_ENTRY;
    } else if (b->irq) {
        unsigned next = !strcmp(e, "grc_I") ? BE_HELPER :
                        !strcmp(e, "grc_pending") ? BE_READ :
                        !strcmp(e, "grc_A") ? BE_ACK :
                        !strcmp(e, "gte_be") ? BE_DISPATCH : 0;
        if (next) {
            if (next != b->step + 1 && !(next == BE_DISPATCH && b->step == BE_READ))
                b->step = 0;
            else if (b->step)
                b->step = next;
            change = true;
        }
    }
    int probe = te_index(e);
    if (probe >= TE_fs_flags || !strcmp(e, "dma_fence_signaled")) {
        unsigned n = w->send_count++;
        if (n < COUNT(w->sends))
            w->sends[n] = (typeof(w->sends[0])){
                probe, r->cpu, r->tid, w->events + 1,
                (unsigned)(r->time * 1000000 + 0.5), b->invocation, w->invocations,
                probe < 0 ? 0 : w->te.sender_value};
    }
    bool waiter = w->te.tid == r->tid;
    bool panel = probe == TE_panel;
    bool clear = probe == TE_clear && waiter && w->te.phase == 1;
    bool base = probe == TE_base && waiter;
    bool compare = probe == TE_compare && waiter;
    bool enable = probe == TE_enable && w->te.output_enable && w->te.phase >= 6;
    if (!change && !panel && !clear && !base && !compare && !enable)
        return;

    unsigned us = (unsigned)(r->time * 1000000 + 0.5);
    bool tie = p->stamp && p->stamp == us && p->cpu != (unsigned)r->cpu;
    p->stamp = us;
    p->cpu = r->cpu;
    if (panel) {
        p->phase = BEFORE_CLEAR;
        p->current = 0;
        for (size_t i = 0; i < MAX_CPUS; i++)
            if (w->be[i].irq) {
                p->current |= BE_OVERLAP;
                if (!w->be[i].step)
                    p->bad = true;
            }
    }
    if (tie)
        for (size_t i = 0; i < COUNT(p->part); ++i)
            if (p->boundary[i] == us && p->part[i] != BE_MISSING)
                p->part[i] |= BE_TIE;
    if (p->phase == BEFORE_PANEL || p->phase == REENABLED)
        return;
    if (tie) {
        p->current |= BE_TIE;
        p->tail |= BE_TIE;
    }
    if (change && b->irq && !b->step)
        p->bad = true;
    if (entry) {
        unsigned bit = 1u << (b->route - 2);
        unsigned flags = checkpoint(w, 0) & BE_OVERLAP;
        p->current |= bit | flags | ((p->current & bit) ? BE_REPEAT : 0);
        p->tail |= bit | flags | ((p->tail & bit) ? BE_REPEAT : 0);
    }
    if (clear) {
        if (p->phase != BEFORE_CLEAR)
            p->bad = true;
        p->boundary[0] = us;
        p->part[0] = checkpoint(w, p->current);
        p->phase = BEFORE_BASE;
        p->current = tie ? BE_TIE : 0;
    }
    if (base) {
        p->boundary[1] = us;
        if (p->phase == BEFORE_BASE)
            p->part[1] = checkpoint(w, p->current);
        p->phase = IN_WAIT;
        p->current = tie ? BE_TIE : 0;
    }
    if (base || compare) {
        p->boundary[2] = us;
        p->part[2] = checkpoint(w, p->current);
        p->tail = tie ? BE_TIE : 0;
    }
    if (enable && p->phase == IN_WAIT) {
        p->boundary[3] = us;
        p->part[3] = checkpoint(w, p->tail);
        p->phase = REENABLED;
    }
}

/* Preserve the nine original BE bytes. Six additional bytes fit in
 * 20 base64url characters total without padding or another relay row. */
static void pack_progress(const struct window *w, struct observation q,
                          struct observation f, char out[21])
{
    static const char alphabet[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    unsigned char data[15] = {
        q.irq >> 8, q.irq, (q.route << 4) | (f.irq >> 12), f.irq >> 4,
        (f.irq << 4) | f.route, f.us >> 24, f.us >> 16, f.us >> 8, f.us
    };
    for (int i = 0; i < 4; i += 2) {
        unsigned a = w->progress.part[i], b = w->progress.part[i+1];
        if (w->progress.phase != BEFORE_PANEL && (w->progress.bad || w->te.invalid))
            a = b = BE_INVALID;
        int j = 9 + i * 3 / 2;
        data[j] = a >> 4;
        data[j+1] = (a << 4) | (b >> 8);
        data[j+2] = b;
    }
    for (int i = 0; i < 15; i += 3) {
        unsigned word = (data[i] << 16) | (data[i+1] << 8) | data[i+2];
        for (int j = 0; j < 4; ++j)
            *out++ = alphabet[(word >> (18 - 6*j)) & 63];
    }
    *out = 0;
}

static bool same(const struct fence *a, const struct fence *b)
{
    return a->context == b->context && a->sequence == b->sequence &&
           !strcmp(a->timeline, b->timeline);
}

static bool parse_map(const char *map, int *routes)
{
    size_t n = 0;
    while (*map) {
        char *end;
        long id = strtol(map, &end, 10);
        if (n == 22 || *map < '1' || *map > '9' || id < 1 || id > 65535)
            return false;
        for (size_t i = 0; i < n; ++i)
            if (routes[i] == id)
                return false;
        routes[n++] = (int)id;
        if (!*end)
            break;
        if (*end != ',' || !end[1])
            return false;
        map = end + 1;
    }
    return n >= 3;
}

bool valid_frame_map(const char *map)
{
    int routes[22];
    return parse_map(map, routes);
}

static unsigned route(const struct window *w, int irq)
{
    for (size_t i = 0; irq > 0 && i < COUNT(w->routes); ++i)
        if (w->routes[i] == irq)
            return i < 3 ? (unsigned)i + 2 : 5;
    return 0;
}

static struct observation observe(const struct window *w, const struct record *r)
{
    const typeof(w->be[0]) *b = &w->be[r->cpu];
    return (struct observation){b->irq, b->irq ? b->route : 1, b->invocation,
                               (unsigned)(r->time * 1000000 + 0.5)};
}

static bool interrupt(struct window *w, struct record *r)
{
    typeof(w->cpu[0]) *cpu = &w->cpu[r->cpu];
    typeof(w->be[0]) *b = &w->be[r->cpu];
    int irq;
    char field[80];
    if (!strcmp(r->event, "irq_handler_entry")) {
        if (cpu->enter || sscanf(r->data, "irq=%d name=%79s", &irq, field) != 2 ||
            b->irq || !route(w, irq) || strcmp(field, DISPLAY_IRQ_NAME))
            return false;
        b->irq = irq;
        b->tid = r->tid;
        b->route = route(w, irq);
        b->invocation = ++w->invocations;
        if (irq != w->irq)
            return true;
        cpu->enter = r->time;
        cpu->tid = r->tid;
        cpu->order = ++w->calls;
    } else if (!strcmp(r->event, "grc_pending")) {
        const char *value = strstr(r->data, " value=");
        w->pending_reads++;
        if (cpu->enter) {
            if (r->tid != cpu->tid || cpu->pending || !value ||
                sscanf(value, " value=%x", &cpu->bits) != 1)
                return false;
            cpu->stage = cpu->stage == ST_ISR ? ST_PENDING : ST_INVALID;
            cpu->pending = r->time;
            if (!w->first_pending && (cpu->bits & FRAME_START)) {
                w->first_pending = r->time;
                w->first_bits = cpu->bits;
            }
        }
    } else if (!strcmp(r->event, "dma_fence_signaled")) {
        struct fence f;
        if (!parse_fence(r->data, &f))
            return true;
        /* A blocking commit can signal before its userspace return. */
        for (size_t i = 0; i <= COUNT(w->threads); i++) {
            struct attempt *a = i ? &w->threads[i-1] : &w->first;
            if (a->fences != 1 || !same(&a->fence, &f))
                continue;
            if (a->observed.route)
                return false;
            a->observed = observe(w, r);
            a->sender_order = w->events + 1;
            a->sender_cpu = r->cpu;
            a->sender_tid = r->tid;
            if (cpu->tid == r->tid && cpu->pending && (cpu->bits & FRAME_START) &&
                a->created <= cpu->enter) {
                a->irq_order = cpu->order;
                a->enter = cpu->enter;
                a->cpu = r->cpu;
                a->bits = cpu->bits;
                a->pending = cpu->pending;
                cpu->stage = cpu->stage == ST_OVERFLOW ? ST_SIGNAL : ST_INVALID;
                a->signal = r->time;
                a->signal_order = w->events + 1;
            }
        }
    } else {
        if (sscanf(r->data, "irq=%d ret=%79s", &irq, field) != 2 || !route(w, irq))
            return false;
        if (b->irq != (unsigned)irq || b->tid != r->tid || strcmp(field, "handled"))
            return false;
        memset(b, 0, sizeof(*b));
        if (!cpu->enter)
            return true; /* Another registered BE leaf. */
        if (cpu->tid != r->tid)
            return false;
        for (size_t i = 0; i <= COUNT(w->threads); i++) {
            struct attempt *a = i ? &w->threads[i-1] : &w->first;
            if (a->signal && !a->exit && a->cpu == r->cpu && a->irq_order == cpu->order &&
                !strcmp(field, "handled")) {
                a->exit = r->time;
                if (cpu->stage == ST_SIGNAL) {
                    a->overflow = cpu->overflow;
                    a->overflow_us = cpu->overflow_us;
                }
            }
        }
        memset(cpu, 0, sizeof(*cpu));
    }
    return true;
}

/* The same helper also runs outside the frame IRQ. Never borrow its result.
 * w25 alone aliases other destinations. Check both route flags and saved Q. */
static bool irq_probe(struct window *w, struct record *r, char code)
{
    typeof(w->cpu[0]) *cpu = &w->cpu[r->cpu];
    if (code == 'I') {
        if (cpu->enter)
            cpu->stage = cpu->stage == ST_ENTER && cpu->tid == r->tid ? ST_ISR : ST_INVALID;
        return true;
    }
    const char *p = strstr(r->data, " word=");
    unsigned word, status, offset, one, two;
    int end = 0;
    if (!p || sscanf(p, " word=%10x status=%10x offset=%10x one=%10x two=%10x%n",
                     &word, &status, &offset, &one, &two, &end) != 5 || strcmp(p + end, "\n"))
        return false;
    if (cpu->enter) {
        cpu->stage = cpu->stage == ST_ACK && cpu->tid == r->tid && status == cpu->bits &&
                     offset == 0x80014 && !one && !two ? ST_OVERFLOW : ST_INVALID;
        cpu->overflow = word;
        cpu->overflow_us = (unsigned)(r->time * 1000000 + 0.5);
    }
    return true;
}

/* Follow either enable callback by TID across migration. A disable also
 * reaches G. V without a known caller remains visible as unattributed. */
static bool vblank(struct window *w, struct record *r, char *code)
{
    if (!r->tid) {
        /* Zero is also the free-slot sentinel. An idle close must never
         * touch a slot, even on a different CPU from the opener. */
        if (*code != 'G' || !r->idle_prefix)
            return false;
        for (size_t i = 0; i < COUNT(w->callbacks); ++i)
            if (w->callbacks[i].tid)
                return false;
        w->idle_closes++;
        return true;
    }
    int free_slot = -1;
    for (size_t i = 0; i < COUNT(w->callbacks); i++) {
        if (!w->callbacks[i].tid)
            free_slot = (int)i;
        if (w->callbacks[i].tid != r->tid)
            continue;
        if (*code == 'G')
            w->callbacks[i].tid = 0;
        else if (*code == 'V')
            *code = w->callbacks[i].path;
        else
            return false;
        return true;
    }
    if (*code == 'G' || *code == 'V')
        return true;
    if (free_slot < 0)
        return false;
    w->callbacks[free_slot].tid = r->tid;
    w->callbacks[free_slot].path = *code;
    return true;
}

/* Trace order separates events printed in the same microsecond. */
static bool candidate(const struct attempt *a)
{
    return a->mode && a->submit && !(a->flags & ATOMIC_TEST_ONLY) &&
           (a->flags & ATOMIC_ALLOW_MODESET);
}

static bool sample(struct window *w, struct record *r, char code)
{
    unsigned arg = 0, val = 0;
    int end = 0;
    if (code == 'I' || code == 'Z')
        return irq_probe(w, r, code);
    if (strchr("FWG", code))
        return vblank(w, r, &code);
    if (code != 'Q') {
        const char *p = strstr(r->data, " arg=");
        if (!p)
            return false;
        if (code == 'E' || code == 'C') {
            if (sscanf(p, " arg=%x%n", &arg, &end) != 1)
                return false;
        } else if (sscanf(p, " arg=%x val=%x%n", &arg, &val, &end) != 2) {
            return false;
        }
        if (strcmp(p + end, "\n") || arg > 0xfffff ||
            (strchr("ECH", code) && arg > 5) || (code == 'H' && val > 1))
            return false;
    } else {
        val = w->cpu[r->cpu].bits;
    }
    if (code == 'V' && (arg != 0xb6000 || val != 1 || !vblank(w, r, &code)))
        return false;
    if (code == 'A') {
        typeof(w->cpu[0]) *cpu = &w->cpu[r->cpu];
        if (cpu->enter)
            cpu->stage = cpu->stage == ST_PENDING && cpu->tid == r->tid &&
                         arg == 0x80008 && val == cpu->bits ? ST_ACK : ST_INVALID;
    }
    if (w->used == COUNT(w->samples)) {
        if (!w->lost)
            w->lost = w->events + 1;
        return true;
    }
    w->samples[w->used++] = (struct sample){
        w->events + 1, r->tid, w->cpu[r->cpu].order,
        (unsigned)(r->time * 1000000 + 0.5), arg, val & 1, code
    };
    return true;
}

/* First 20 and last 10 before the matched signal. A clipped window is
 * diagnostic only. A complete window still cannot prove hardware latch. */
static void report_ops(const struct window *w, const struct attempt *a,
                       void (*emit)(const char *), char summary[64])
{
    unsigned first = 0, prior = 0;
    int limit = a->signal_order ? a->signal_order : w->events + 1;
    while (first < w->used && w->samples[first].order < a->submit_order) {
        if (strchr("EC", w->samples[first].code))
            prior++;
        first++;
    }
    unsigned stop = first;
    while (stop < w->used && w->samples[stop].order < limit)
        stop++;
    unsigned n = stop - first;
    unsigned before[3] = {0}, during[3] = {0}, last = 0;
    char path = '-';
    const char *paths = "FWV";
    for (unsigned i = 0; i < stop; i++) {
        const struct sample *s = &w->samples[i];
        const char *at = strchr(paths, s->code);
        if (!at)
            continue;
        if (i < first) {
            before[at - paths]++;
            last = s->us;
            path = s->code;
        } else {
            during[at - paths]++;
        }
    }
    bool clipped = !a->signal_order || n > 30 || (w->lost && w->lost < limit);
    for (unsigned row = 0; row < 3; row++) {
        char line[208];
        int len = snprintf(line, sizeof(line), "frame ops%u", row);
        if (!row)
            len += snprintf(line + len, sizeof(line) - len, " prior=%u cut=%d", prior, clipped);
        for (unsigned i = row * 10; i < (row + 1) * 10 && i < n; i++) {
            const struct sample *s = &w->samples[first + i + (i >= 20 && n > 30 ? n - 30 : 0)];
            char owner = s->irq_order ? (s->irq_order == a->irq_order ? 'i' : 'x') :
                         s->tid == a->tid ? 's' : 'x';
            len += snprintf(line + len, sizeof(line) - len, " %c%c%08x%05x%u",
                            s->code, owner, s->us, s->arg, s->bit);
        }
        emit(line);
    }
    snprintf(summary, 64, " vb=%u,%u,%u/%u,%u,%u last=%c%08x",
             before[0], before[1], before[2], during[0], during[1], during[2], path, last);
}

/* Do not forward the free-form resource name or infer physical state. */
static bool vote_note(struct window *w, const struct record *r, bool reply)
{
    const char *p = r->data;
    if (strncmp(p, "0x", 2))
        return false;
    p += 2;
    size_t n = strspn(p, "0123456789abcdef");
    if (!n || n > 8 || p[n] != ':')
        return false;
    unsigned resource = strtoul(p, NULL, 16);
    if (resource != 8 && (resource < 512 || resource > 517))
        return false;
    p += n + 1;
    n = strcspn(p, " \t\r\n");
    if (!n || !strspn(p + n, " \t"))
        return false;
    p += n;
    p += strspn(p, " \t");
    if (strncmp(p, "en:", 3) || (p[3] != '0' && p[3] != '1'))
        return false;
    bool on = p[3] == '1';
    p += 4;
    long result = 0;
    if (reply) {
        n = strspn(p, " \t");
        if (!n || strncmp(p + n, "(res:", 5))
            return false;
        p += n + 5;
        const char *digits = p + (*p == '-');
        n = strspn(digits, "0123456789");
        if (!n || n > 10 || digits[n] != ')')
            return false;
        result = strtol(p, NULL, 10);
        if (result < -2147483648L || result > 2147483647L)
            return false;
        p = digits + n + 1;
    }
    if (strcmp(p, "\n"))
        return false;
    /* MAX_LINES bounds all counts. On the first excess event compact
     * in place before considering the new row, even if it is a reply.
     * Never roll the DSI0 sequence or discard a late ON. */
    if (!reply && resource == 0x203)
        w->op_pending[r->cpu] = true;
    w->domain_events[resource == 8 ? 0 : resource - 0x200 + 1]++;
    if (++w->vote_total == COUNT(w->votes) + 1) {
        w->vote_count = 0;
        for (unsigned i = 0; i < COUNT(w->votes); i++)
            if (w->votes[i].resource == 0x203)
                w->votes[w->vote_count++] = w->votes[i];
    }
    if (w->vote_total > COUNT(w->votes) && resource != 0x203)
        return true;
    if (w->vote_count < COUNT(w->votes))
        w->votes[w->vote_count] = (struct vote_note){
            .us = (unsigned)(r->time * 1000000 + 0.5), .resource = resource,
            .ordinal = w->events + 1,
            .cpu = r->cpu, .tid = r->tid, .reply = reply, .on = on, .result = (int)result};
    w->vote_count++;
    return true;
}

static bool rpm_parse(const struct record *, struct rpm_sample *, bool);

/* First rejection only. Never admit a rejected sample or export raw text.
 * The get number counts observed opens, including malformed ones. */
static void rm_detail(struct window *w, const char *reason, const struct record *r)
{
    if (w->rd[0])
        return;
    const char *task = "unknown";
    struct rpm_sample sample = { .role = '?', .kind = '?' };
    if (r) {
        if (r->idle_prefix)
            task = "idle";
        else if (w->rm_exact && r->exact_tid && r->tid && w->rm_tid)
            task = r->tid == w->rm_tid ? "same" : "other";
        /* The wider status vocabulary is diagnostic only. */
        if (!strncmp(r->event, "rpm_", 4))
            rpm_parse(r, &sample, true);
    }
    snprintf(w->rd, sizeof(w->rd),
             "RD reason=%s get=%u kind=%c rows=%u samples=%u task=%s event=%c%c end",
             reason, w->rm_get, w->rm_kind ? w->rm_kind : '-',
             w->rm_count, w->rm_samples, task, sample.role, sample.kind);
}

static void rm_reject(struct window *w, const char *reason, const struct record *r)
{
    w->rm_bad = true;
    rm_detail(w, reason, r);
}

/* Limit direct diagnostics to reset and atomic enable gets. A nested
 * synchronous get in atomic enable must not open another bracket. */
static void rpm_boundary(struct window *w, const struct record *r, int probe)
{
    if (probe == TE_rp_sync || probe == TE_rp_syncret) {
        if (!w->te.rp_task || w->te.rp_task != r->tid)
            return;
    }
    struct worker_resume *wr = &w->wr;
    /* Do not splice a trigger and its stack header across a WF boundary. */
    if (probe == TE_pm_worker || probe == TE_vo_get)
        for (unsigned i = 0; i < COUNT(w->pending_entry); i++)
            if (w->pending_entry[i].tid)
                wr->wf.damage = true;
    if (probe == TE_pm_worker) {
        if (wr->seen)
            wr_fail(wr, "repeated");
        else if (!r->tid)
            wr_fail(wr, "start-task");
        else if (w->rm_tid)
            wr_fail(wr, "overlap");
        wr->seen = wr->open = true;
        wr->tid = r->tid;
        wr->begin_ord = w->events + 1;
        wr->start = (unsigned)(r->time * 1000000 + 0.5);
    } else if (probe == TE_vo_get) {
        if (!wr->open)
            wr_fail(wr, "orphan");
        else if (wr->tid != r->tid)
            wr_fail(wr, "return-task");
        else if (w->te.vo_reason || !w->te.vo_count)
            wr_fail(wr, "vo");
        else if (w->te.vo[w->te.vo_count - 1].value)
            wr_fail(wr, "get-error");
        wr->seen = true;
        wr->open = false;
        wr->end_ord = w->events + 1;
        wr->end = (unsigned)(r->time * 1000000 + 0.5);
    }
    get_boundary(w, r, probe);
    if (probe != TE_pm_get && probe != TE_pm_got &&
        probe != TE_rp_sync && probe != TE_rp_syncret)
        return;
    if (wr->open) {
        wr->damaged = true;
        wr->wf.damage = true;
    }
    if (probe == TE_pm_get || probe == TE_rp_sync) {
        if (wr->open)
            wr_fail(wr, "overlap");
        if (w->rm_tid)
            rm_reject(w, "nested", r);
        w->rm_get++;
        w->rm_kind = probe == TE_pm_get ? 'E' : 'R';
        if (!r->tid)
            rm_reject(w, "start-task", r);
        w->rm_exact = r->exact_tid;
        w->rm_tid = r->tid;
        w->rm_end = probe == TE_pm_get ? TE_pm_got : TE_rp_syncret;
    } else {
        if (!w->rm_tid)
            rm_reject(w, "orphan", r);
        else if (w->rm_tid != r->tid)
            rm_reject(w, "end-task", r);
        else if (w->rm_end != probe)
            rm_reject(w, "end-kind", r);
        w->rm_tid = 0;
    }
}

static bool rpm_number(const char **cursor, int base, int *out)
{
    const char *p = *cursor;
    if (base == 10 && *p == '-')
        p++;
    size_t n = strspn(p, base == 10 ? "0123456789" : "0123456789abcdef");
    if (!n || n > (base == 10 ? 10 : 8))
        return false;
    char *end;
    errno = 0;
    long v = strtol(*cursor, &end, base);
    if (errno || end != p + n || v < INT_MIN || v > INT_MAX)
        return false;
    *cursor = end;
    *out = (int)v;
    return true;
}

/* Match the exact return site before the first colon. Device names
 * themselves contain colons. Never copy a symbol or address to the log. */
static bool rpm_return_site(const char **cursor, bool *resume)
{
    const char *p = *cursor;
    if ((*resume = !strncmp(p, "rpm_resume", 10)))
        p += 10;
    else if (!strncmp(p, "rpm_idle", 8))
        p += 8;
    else if (!strncmp(p, "rpm_suspend", 11))
        p += 11;
    else
        return false;
    if (!strncmp(p, ".cold", 5))
        p += 5;
    if (*p == '+') {
        for (unsigned i = 0; i < 2; i++) {
            if (strncmp(p, i ? "/0x" : "+0x", 3))
                return false;
            p += 3;
            size_t digits = strspn(p, "0123456789abcdef");
            if (!digits || digits > 16)
                return false;
            p += digits;
        }
    }
    if (*p != ':')
        return false;
    *cursor = p + 1;
    return true;
}

static bool rpm_parse(const struct record *r, struct rpm_sample *out, bool conflict)
{
    static const char *const names[] = {
        DISPLAY_IRQ_NAME, "f600000.dc9x00", "genpd:0:f600000.dc9x00",
        "genpd:1:f600000.dc9x00", "genpd:2:f600000.dc9x00",
        "genpd:3:f600000.dc9x00", "f7d8000.dsi2host",
        "f7c0000.dw_mipi_cdphy", "f190000.disp_smmu",
    };
    const char *p = r->data;
    bool returning = !strcmp(r->event, "rpm_return_int"), resume = false;
    if (returning && !rpm_return_site(&p, &resume))
        return false;
    size_t len = strcspn(p, " "), i;
    for (i = 0; i < COUNT(names); i++)
        if (strlen(names[i]) == len && !strncmp(names[i], p, len))
            break;
    if (i == COUNT(names) || p[len] != ' ')
        return false;
    p += len + 1;
    struct rpm_sample sample = {
        .us = (unsigned)(r->time * 1000000 + 0.5), .role = "BD0123HYM"[i],
    };
    if (returning) {
        if (strncmp(p, "ret=", 4))
            return false;
        p += 4;
        if (!rpm_number(&p, 10, &sample.value) || strcmp(p, "\n"))
            return false;
        sample.kind = resume ? 'X' : !strncmp(r->data, "rpm_idle", 8) ? 'I' : 'S';
    } else if (!strcmp(r->event, "rpm_resume")) {
        static const char *const keys[] = {
            "flags-", "cnt-", "dep-", "auto-", "p-", "irq-", "child-",
        };
        for (unsigned j = 0; j < COUNT(keys); j++) {
            size_t n = strlen(keys[j]);
            if (j && *p != ' ')
                return false;
            p += strspn(p, " ");
            if (strncmp(p, keys[j], n))
                return false;
            p += n;
            int value;
            if (!rpm_number(&p, j ? 10 : 16, &value))
                return false;
            if (!j)
                sample.value = value;
            if (j >= 3 && j <= 5 && value != 0 && value != 1)
                return false;
        }
        if (strcmp(p, "\n"))
            return false;
        sample.kind = 'E';
    } else if (!strcmp(r->event, "rpm_status")) {
        if (!strcmp(p, "status=RPM_RESUMING\n"))
            sample.kind = 'R';
        else if (!strcmp(p, "status=RPM_ACTIVE\n"))
            sample.kind = 'A';
        else if (conflict && !strcmp(p, "status=RPM_SUSPENDING\n"))
            sample.kind = 'P';
        else if (conflict && !strcmp(p, "status=RPM_SUSPENDED\n"))
            sample.kind = 'D';
        else
            return false;
    } else {
        return false;
    }
    *out = sample;
    return true;
}

/* A foreign return vetoes the worker even if a same-task idle or
 * suspend return would be ignored. Never add it to either ledger. */
static void wr_conflict(struct worker_resume *wr, const struct record *r)
{
    struct worker_conflict *c = &wr->conflict;
    if (c->seen)
        return;
    c->seen = true;
    if ((!r->tid && !r->idle_prefix) || r->cpu > 7)
        return;
    c->us = (unsigned)(r->time * 1000000 + 0.5);
    c->cpu = r->cpu;
    c->idle = r->idle_prefix;
    c->prior = wr->count;
    c->tid = r->exact_tid ? r->tid : 0;
    struct rpm_sample sample;
    if (rpm_parse(r, &sample, true)) {
        c->role = sample.role;
        c->op = sample.kind;
    } else {
        c->role = c->op = '?';
    }
}

/* Keep parent transitions outside the worker get as well. A suspend
 * may have started before the worker or after a later disable. */
static void parent_note(struct window *w, const struct record *r)
{
    struct rpm_sample sample;
    if (w->parent_bad || strcmp(r->event, "rpm_status"))
        return;
    if (!rpm_parse(r, &sample, true)) {
        w->parent_bad = true;
        return;
    }
    if (sample.role != 'D')
        return;
    unsigned n = w->parent_count;
    if (n == COUNT(w->parent_status) || !sample.us || sample.us >= 120000000 ||
        (n && sample.us <= w->parent_status[n - 1].us)) {
        w->parent_bad = true;
        return;
    }
    w->parent_status[w->parent_count++] = sample;
}

static void wf_note(struct worker_resume *wr, const struct record *r,
                    const struct rpm_sample *s)
{
    static const char prior[] = "0123456789abcdefghijklmnopqrstuvwxyz_";
    struct worker_exclusions *wf = &wr->wf;
    bool local = r->tid == wr->tid;
    if ((local && ++wf->skipped > WF_SKIPPED) || wr->foreign_count > WF_FOREIGN ||
        wf->used >= WF_FOREIGN + WF_SKIPPED || wr->count >= sizeof(prior) - 1) {
        wf->limit = true;
        return;
    }
    char *e = wf->events + WF_WIDTH * wf->used++;
    e[0] = local ? 'L' : r->tid == wr->conflict.tid ? 'F' : 'O';
    e[1] = s->role;
    e[2] = s->kind;
    e[3] = !strchr("XIS", s->kind) ? '.' :
           s->value < 0 ? '-' : s->value > 1 ? '+' : '0' + s->value;
    e[4] = prior[wr->count];
}

static bool rpm_note(struct window *w, const struct record *r)
{
    if (ENTRY_STACKS)
        parent_note(w, r);
    bool worker = !w->rm_tid && w->wr.open;
    if (w->wr.open) {
        struct worker_resume *wr = &w->wr;
        if (!r->exact_tid || !r->tid || r->cpu > 7)
            wr->inexact = true;
        if (r->tid != wr->tid) {
            if (!wr->foreign_count)
                wr->conflict_ord = w->events + 1;
            if (wr->foreign_count < 255)
                wr->foreign_count++;
        }
    }
    if (!w->rm_tid && !worker)
        return true;
    if (r->tid != (worker ? w->wr.tid : w->rm_tid)) {
        if (worker) {
            struct rpm_sample foreign;
            wr_conflict(&w->wr, r);
            if (rpm_parse(r, &foreign, true))
                wf_note(&w->wr, r, &foreign);
            else
                w->wr.wf.format = true;
        } else
            rm_reject(w, "task", r);
        return false;
    }
    struct rpm_sample sample;
    if (!rpm_parse(r, &sample, false)) {
        if (worker)
            w->wr.wf.format = true;
        else
            rm_reject(w, "format", r);
        return false;
    }
    if (sample.kind == 'I' || sample.kind == 'S') {
        if (worker) {
            w->wr.damaged = true;
            wf_note(&w->wr, r, &sample);
        }
        return true;
    }
    if (worker) {
        if (w->wr.count == COUNT(w->wr.samples)) {
            wr_fail(&w->wr, "limit");
            return false;
        }
        sample.ordinal = w->events + 1;
        w->wr.samples[w->wr.count++] = sample;
        return true;
    }
    struct rpm_row *row = w->rm_count ? &w->rm[w->rm_count - 1] : NULL;
    if (!row || row->tid != r->tid || row->count == COUNT(row->samples)) {
        if (w->rm_count == COUNT(w->rm)) {
            rm_reject(w, "limit", r);
            return false;
        }
        row = &w->rm[w->rm_count++];
        row->tid = r->tid;
    }
    if (sample.role == '0' && sample.kind == 'E' && sample.value != 4)
        w->entry_bad = true;
    sample.ordinal = w->events + 1;
    row->samples[row->count++] = sample;
    w->rm_samples++;
    return true;
}

#if !defined(FRAME_REPLAY) || defined(FRAME_DETAIL)
static bool wr_match(const struct worker_resume *wr, unsigned i, char role, const char *path)
{
    while (*path) {
        if (i >= wr->count || wr->samples[i].role != role ||
            wr->samples[i].kind != path[0] || wr->samples[i].value != path[1] - '0')
            return false;
        i++;
        path += 2;
    }
    return true;
}

/* Classify only complete projected shapes. A parent or backend
 * shortcut is still a rejection, never evidence of a supplier get.
 * Check worker-local failures before the shared stack veto, except
 * that shortcuts require intact shared evidence too.
 */
static const char *wr_shape(const struct window *w)
{
    const struct worker_resume *wr = &w->wr;
    if (wr->open)
        return "open";
    if (w->te.vo_reason || w->te.vo_profile != 0x7fff)
        return "vo";
    if (wr->start >= wr->end)
        return "time";
    if (!wr->count)
        return "empty";
    if (!wr->entry.rm && !wr->entry.matched && !w->entry_bad) {
        if (wr->count == 2 && wr_match(wr, 0, 'B', "E4X1"))
            return "backend-active";
        if (wr->count == 6 && wr_match(wr, 0, 'B', "E4") &&
            wr_match(wr, 1, 'D', "E0X1") && wr_match(wr, 3, 'B', "R0A0X0"))
            return "parent-active";
    }
    if (!wr_match(wr, 0, 'B', "E4"))
        return "backend";
    if (!wr_match(wr, 1, 'D', "E0R0"))
        return "parent";
    unsigned i = 3;
    bool seen[128] = {0};
    while (i < wr->count && strchr("0123HYM", wr->samples[i].role)) {
        unsigned char role = wr->samples[i].role;
        if (seen[role])
            return "duplicate-role";
        if (role == '0' && wr->entry.rm != i + 1)
            return "entry-index";
        seen[role] = true;
        if (wr_match(wr, i, role, "E4R0A0X0"))
            i += 4;
        else if (wr_match(wr, i, role, "E4X1"))
            i += 2;
        else
            return "sibling";
    }
    if (!seen['0'])
        return "no-index";
    if (i + 5 != wr->count || !wr_match(wr, i, 'D', "A0X0") ||
        !wr_match(wr, i + 2, 'B', "R0A0X0"))
        return "outer";
    if (wr->entry.matched != 3)
        return "stack-short";
    return w->entry_bad ? "shared" : NULL;
}

static const char *wr_reason(const struct window *w)
{
    return w->wr.reason ? w->wr.reason : wr_shape(w);
}

/* Only supplement the exact rejected shortcut. No task IDs or inferred
 * supplier edges. A damaged stream cannot yield a partial sequence. */
static void report_parent(const struct window *w, void (*emit)(const char *))
{
    if (!w->wr.seen)
        return;
    const char *reason = wr_reason(w);
    if (!reason || strcmp(reason, "parent-active"))
        return;
    if (w->parent_bad || !w->parent_count) {
        emit("WM unavailable");
        return;
    }
    char seq[9 * COUNT(w->parent_status) + 1], line[sizeof(seq) + 32];
    for (unsigned i = 0; i < w->parent_count; i++) {
        const struct rpm_sample *s = &w->parent_status[i];
        snprintf(seq + 9 * i, 10, "%08x%c", s->us, s->kind);
    }
    snprintf(line, sizeof(line), "WM n=%u seq=%s end", w->parent_count, seq);
    emit(line);
}

/* The shared raw join checks ordinal, task, CPU, event ID and rounded
 * time. Require strict nanosecond ordering even in synthetic replays.
 * The foreign status is checked between the two parent samples only,
 * never inserted into the worker ledger. */
static bool wx_order(const struct worker_resume *wr)
{
    unsigned long long last = clock114_ns(wr->begin_ord);
    if (!last || wr->conflict.prior != 2)
        return false;
    for (unsigned i = 0; i < wr->count; i++) {
        if (i == 2) {
            unsigned long long status = clock114_ns(wr->conflict_ord);
            if (status <= last)
                return false;
            last = status;
        }
        unsigned long long ns = clock114_ns(wr->samples[i].ordinal);
        if (ns <= last)
            return false;
        last = ns;
        if (i + 1 == wr->entry.rm) {
            unsigned long long stack = clock114_ns(wr->stack_ord);
            if (stack <= last)
                return false;
            last = stack;
        }
    }
    return clock114_ns(wr->end_ord) > last;
}

/* Only called after a complete WS. Report worker-local tokens, never
 * a successful WR, a power transition or a consumed reference. */
static void report_worker_tokens(const struct window *w, void (*emit)(const char *))
{
    const struct worker_resume *wr = &w->wr;
    const char *reason = NULL;
    if (wr->foreign_count != 1)
        reason = "foreign";
    else if (wr->inexact)
        reason = "task";
    else if (wr->damaged)
        reason = "damage";
    else if (!wx_order(wr))
        reason = "order";
    else if (wr_shape(w))
        reason = "shape";

    char line[80];
    if (reason) {
        snprintf(line, sizeof(line), "WX unavailable reason=%s foreign=%u end",
                 reason, wr->foreign_count);
    } else {
        static const char roles[] = "0123HYM";
        unsigned mask = 0;
        for (unsigned i = 3; i < wr->count - 5; i++)
            mask |= 1U << (strchr(roles, wr->samples[i].role) - roles);
        const char *tokens = wr_match(wr, wr->entry.rm - 1, '0', "E4X1") ?
                             "E4X1" : "E4R0A0X0";
        snprintf(line, sizeof(line), "WX entry=%u roles=%02x tokens=%s end",
                 wr->entry.rm, mask, tokens);
    }
    emit(line);
}

/* The shared raw join must cover the entire bracket. Check every
 * ordinal, including skipped returns, stacks and both boundaries. */
static bool wf_order(const struct worker_resume *wr)
{
    unsigned long long last = clock114_ns(wr->begin_ord);
    if (!last || wr->end_ord <= wr->begin_ord)
        return false;
    for (unsigned i = wr->begin_ord + 1; i <= wr->end_ord; i++) {
        unsigned long long ns = clock114_ns(i);
        if (ns <= last)
            return false;
        last = ns;
    }
    return true;
}

/* Direct only, after the complete WS and the WX multiple-record veto.
 * Never emit a partial history or feed an exclusion back into WR. */
static void report_worker_exclusions(const struct worker_resume *wr, void (*emit)(const char *))
{
    const struct worker_exclusions *wf = &wr->wf;
    const char *reason = NULL;
    if (wr->foreign_count <= 1)
        return;
    if (wr->foreign_count > WF_FOREIGN || wf->limit)
        reason = "limit";
    else if (wr->inexact || wf->inexact)
        reason = "task";
    else if (wf->format)
        reason = "format";
    else if (wf->damage || wf->used != wr->foreign_count + wf->skipped ||
             (wr->entry.rm && wr->entry.matched != 3))
        reason = "damage";
    else if (!wf_order(wr))
        reason = "order";

    char line[160];
    _Static_assert(sizeof("WF events= end") + sizeof(wf->events) - 1 <= sizeof(line),
                   "WF output bound");
    if (reason)
        snprintf(line, sizeof(line), "WF unavailable reason=%s end", reason);
    else
        snprintf(line, sizeof(line), "WF events=%s end", wf->events);
    emit(line);
}

/* Compare only numeric task IDs in the v124 overlap. The original
 * rejection remains final. Never print the foreign ID or infer ownership. */
static void report_worker_sweep(const struct window *w, void (*emit)(const char *))
{
    const struct worker_resume *wr = &w->wr;
    const struct worker_conflict *c = &wr->conflict;
    const struct te_state *t = &w->te;
    const struct suspend_log *log = &t->suspend;
    if (!wr->reason || strcmp(wr->reason, "rpm-task") || wr->open ||
        wr->inexact_sweep || w->entry_bad || t->vo_reason || t->vo_profile != 0x7fff ||
        c->role != 'D' || c->op != 'D' || !c->tid || c->tid == wr->tid ||
        !wr->tid || !(wr->start < c->us && c->us < wr->end) || log->bad)
        return;

    unsigned selected = 0;
    for (unsigned i = 0; i < log->count; i++) {
        const struct suspend_note *n = &log->notes[i];
        if (n->phase != 6 || !n->start || n->start >= n->end ||
            (i && log->notes[i-1].end >= n->start) ||
            n->start == c->us || n->end == c->us)
            return;
        if (n->start < c->us)
            selected = i + 1;
    }
    if (!selected)
        return;
    const struct suspend_note *n = &log->notes[selected-1];
    if (!n->result || n->seen != 0x3f3f || n->other || (n->zero & n->done) ||
        (n->zero | n->done) != n->seen || n->tid <= 0 || n->tid == wr->tid ||
        !(n->start < wr->start && wr->start < n->end && n->end < c->us))
        return;

    /* An earlier rpm-task reason can hide a later duplicate or failed get. */
    const int sites[] = {TE_pm_worker, TE_vo_get, TE_vo_pending};
    unsigned k = 0;
    for (unsigned i = 0; i < t->vo_count; i++) {
        const struct panel_note *v = &t->vo[i];
        if (!v->us || v->us >= 120000000 || v->us == c->us ||
            (i && t->vo[i-1].us >= v->us))
            return;
        for (unsigned j = 0; j < log->count; j++)
            if (v->us == log->notes[j].start || v->us == log->notes[j].end)
                return;
        if (v->site != TE_pm_worker && v->site != TE_vo_get && v->site != TE_vo_pending)
            continue;
        if (k == COUNT(sites) || v->site != sites[k++] || v->tid != wr->tid ||
            (v->site == TE_vo_get && v->value))
            return;
    }
    if (k != COUNT(sites))
        return;
    char line[96];
    snprintf(line, sizeof(line), "WS sweep=%u/%u gap_us=%u task=%s end",
             selected, log->count, c->us - n->end, c->tid == n->tid ? "same" : "different");
    emit(line);
    report_worker_tokens(w, emit);
    report_worker_exclusions(wr, emit);
}

static void report_worker(const struct window *w, void (*emit)(const char *))
{
    const struct worker_resume *wr = &w->wr;
    if (!wr->seen)
        return;
    const char *reason = wr_reason(w);
    if (reason) {
        char note[136];
        snprintf(note, sizeof(note), "WR unavailable reason=%s n=%u stack=%u shared=%u end",
                 reason, wr->count, wr->entry.matched, (unsigned)w->entry_bad);
        emit(note);
        const struct worker_conflict *c = &wr->conflict;
        if (!strcmp(reason, "rpm-task") && c->role) {
            snprintf(note, sizeof(note), "WC us=%u cpu=%u task=%s role=%c op=%c prior=%u end",
                     c->us, c->cpu, c->idle ? "idle" : "other", c->role, c->op, c->prior);
            emit(note);
        }
        return;
    }
    char seq[12 * 4 + 1] = {0}, line[136];
    unsigned n = 0;
    for (unsigned i = 0; i < wr->count; i++) {
        const struct rpm_sample *s = &wr->samples[i];
        if (strchr("BD0", s->role))
            n += snprintf(seq + n, sizeof(seq) - n, "%s%c%c%d",
                          n ? "," : "", s->role, s->kind, s->value);
    }
    snprintf(line, sizeof(line), "WR tid=%d us=%u,%u hops=ESP seq=%s end",
             wr->tid, wr->start, wr->end, seq);
    emit(line);
}
#endif

static bool consume(struct window *w, struct record *r)
{
    const char *e = r->event, *field;
    typeof(w->be[0]) *b = &w->be[r->cpu];
    if (b->irq && b->tid != r->tid)
        return false;
    if (!strncmp(e, "rpm_", 4)) {
        w->rm_seen = true;
        if (!rpm_note(w, r)) {
            if (w->wr.open)
                wr_fail(&w->wr, r->tid == w->wr.tid ? "rpm-format" : "rpm-task");
        }
        return true;
    }
    if (!strcmp(e, "send_mail_mbfs") || !strcmp(e, "recv_result_mbfs"))
        return vote_note(w, r, *e == 'r');
    if (!strcmp(e, "regmap_reg_read"))
        return !b->irq && lp_sample(&w->te, r);
    if (b->irq && !strcmp(e, "grc_I"))
        b->isr = true;
    if (b->irq && !strcmp(e, "gte_be") && b->ack &&
        b->invocation == w->edge.invocation)
        w->edge.route |= 8;
    int probe = te_index(e);
    if (probe >= 0) {
        if (!te_event(&w->te, r, probe)) {
            if (probe >= TE_pm_begin)
                return false;
            w->te.invalid = true;
        }
        if (!r->exact_tid && (probe == TE_reset ||
            (probe >= TE_sd_begin && probe <= TE_sd_end) ||
            probe == TE_pm_worker || probe == TE_vo_get || probe == TE_vo_pending))
            w->wr.inexact_sweep = true;
        rpm_boundary(w, r, probe);
        return true;
    }
    if (!strcmp(e, "grc_pending")) {
        if (w->cpu[r->cpu].enter && w->cpu[r->cpu].stage != ST_ISR)
            w->te.invalid = true;
        unsigned prior = w->te.running.first;
        te_pending(&w->te, r, w->cpu[r->cpu].enter != 0);
        if (!prior && w->te.running.first) {
            w->edge = observe(w, r);
            if (b->irq && !b->isr)
                w->te.invalid = true;
        }
    }
    if (!strcmp(e, "grc_A")) {
        te_ack(&w->te, r);
        if (b->irq && b->invocation == w->edge.invocation)
            b->ack = true;
    }
    int index = site(e);
    if (index >= 0) {
        w->hits[index]++;
        return sample(w, r, e[4]);
    }
    if (!strcmp(e, "grc_pending"))
        return interrupt(w, r) && (!w->cpu[r->cpu].enter || sample(w, r, 'Q'));
    if (!strcmp(e, "irq_handler_entry") || !strcmp(e, "irq_handler_exit") ||
        !strcmp(e, "dma_fence_signaled"))
        return interrupt(w, r);
    if (!strcmp(e, "hal_init")) {
        if (w->pid || r->tid <= 0 || r->tid != r->tgid)
            return false;
        w->pid = r->tgid;
        return true;
    }
    if (!strcmp(e, "dma_fence_init") || !strcmp(e, "grc_mode")) {
        if (!w->pid || r->tgid != w->pid)
            return true;
    }
    if (!w->pid || r->tgid != w->pid || r->tid <= 0)
        return false;
    if (!strcmp(e, "client_create")) {
        if (!w->client) {
            w->client = r->tid;
            w->start = r->time;
        } else if (!w->finish && w->client == r->tid) {
            return false;
        }
        return true;
    }
    if (!strcmp(e, "client_ok") || !strcmp(e, "client_error_a") || !strcmp(e, "client_error_b")) {
        if (w->client == r->tid && !w->finish) {
            w->finish = r->time;
            w->result = !strcmp(e, "client_ok") ? 1 : !strcmp(e, "client_error_a") ? 2 : 3;
        }
        return true;
    }
    struct attempt *a = NULL;
    for (size_t i = 0; i < COUNT(w->threads); i++)
        if (!w->threads[i].tid || w->threads[i].tid == r->tid) {
            a = &w->threads[i];
            a->tid = r->tid;
            break;
        }
    if (!a)
        return false;
    if (!strcmp(e, "mode")) {
        unsigned id;
        field = strstr(r->data, " id=");
        if (a->submit || !field || sscanf(field, " id=%u", &id) != 1)
            return false;
        a->mode = id ? r->time : 0;
    } else if (!strcmp(e, "submit")) {
        field = strstr(r->data, " flags=");
        if (a->submit || !field || sscanf(field, " flags=%x", &a->flags) != 1)
            return false;
        a->submit_order = w->events + 1;
        a->submit = r->time;
    } else if (!strcmp(e, "grc_mode")) {
        if (a->submit)
            a->blobs++; /* filtered to non-null in tracefs */
    } else if (!strcmp(e, "dma_fence_init")) {
        struct fence f;
        if (a->submit && parse_fence(r->data, &f)) {
            a->fence = f;
            a->created = r->time;
            a->fences++;
        }
    } else if (!strcmp(e, "returned")) {
        int rc;
        field = strstr(r->data, " rc=");
        if (!a->submit || !field || sscanf(field, " rc=%d", &rc) != 1)
            return false;
        if (!rc && candidate(a) &&
            (!w->first.submit || a->submit_order < w->first.submit_order)) {
            a->returned = r->time;
            w->first = *a; /* Never substitute a later matching fence. */
        }
        *a = (struct attempt){ .tid = r->tid };
    } else {
        return false;
    }
    return true;
}

/* Return the first failed check. Only fixed tokens reach the recovery log.
 * A site suffix comes from the compiled table, never from the trace text. */
static const char *event_failure(const struct record *r)
{
    if (!r->tid && !strcmp(r->event, "grc_G"))
        return r->idle_prefix ? "idle-active" : "idle-format";
    int index = site(r->event);
    if (index >= 0) {
        static char token[8];
        snprintf(token, sizeof(token), "event-%c", SITES[index]);
        return token;
    }
    if (!strcmp(r->event, "grc_pending"))
        return "pending";
    if (!strcmp(r->event, "irq_handler_entry") || !strcmp(r->event, "irq_handler_exit"))
        return "interrupt";
    if (!strcmp(r->event, "dma_fence_signaled"))
        return "signal";
    return "event";
}

/* Tracefs prints one counted stack entry followed by uncounted continuation
 * lines. Preserve only exact recognized frame names as fixed codes in unwind
 * order. A missing code is not evidence that the kernel did not visit a site. */
static char caller_code(const char *text)
{
    static const struct { const char *symbol; char code; } sites[] = {
        {"genpd_runtime_resume", 'G'}, {"genpd_power_on", 'P'},
        {"__rpm_callback", 'C'}, {"rpm_callback", 'c'},
        {"rpm_resume", 'R'}, {"__pm_runtime_resume", 'U'},
        {"rpm_get_suppliers", 'S'}, {"dc_be_power_get", 'B'},
        {"dc_fe_power_get", 'F'}, {"vs_dc_sw_reset", 'X'},
        {"vs_drm_postclose", 'D'}, {"vs_sw_reset_ioctl", 'I'},
        {"vs_crtc_atomic_enable", 'A'}, {"vs_dc_pm_runtime_resume", 'M'},
        {"dc_be_pm_runtime_resume", 'H'}, {"device_link_add", 'L'},
        {"pm_runtime_work", 'W'}, {"drm_atomic_commit", 'T'},
        {"drm_atomic_helper_commit_modeset_enables", 'E'},
        {"phy_power_on", 'V'}, {"phy_init", 'N'},
    };
    size_t n = strcspn(text, "+ \n");
    const char *p = text + n;
    if (*p == '+') {
        for (unsigned i = 0; i < 2; i++) {
            if (strncmp(p, i ? "/0x" : "+0x", 3))
                return 0;
            p += 3;
            size_t digits = strspn(p, "0123456789abcdef");
            if (!digits || digits > 16)
                return 0;
            p += digits;
        }
    }
    if (!strncmp(p, " [", 2)) {
        p += 2;
        size_t m = strspn(p, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-");
        if (!m || p[m] != ']')
            return 0;
        p += m + 1;
    }
    if (strcmp(p, "\n"))
        return 0;
    for (unsigned i = 0; i < COUNT(sites); i++)
        if (strlen(sites[i].symbol) == n && !strncmp(sites[i].symbol, text, n))
            return sites[i].code;
    return 0;
}

/* D1 Image only. Classify saved return PCs, not call instructions or
 * device identities. Check raw adjacency before filtering symbol names.
 * A gap, extra resume or unsupported rendering poisons this stack only. */
static void resume_frame(struct vote_note *v, const char *text)
{
    unsigned n = v->hop_count;
    if (n > 3)
        return;
    if (!n && !strcmp(text, "rpm_resume+0x1e8/0x7e0\n"))
        v->hops[v->hop_count++] = 'C';
    else if (n && n < 3 && !strcmp(text, "rpm_resume+0x328/0x7e0\n"))
        v->hops[v->hop_count++] = 'P';
    else if (n && n < 3 && !strcmp(text, "rpm_resume+0x728/0x7e0\n"))
        v->hops[v->hop_count++] = 'S';
    else if ((n && n < 3) || strstr(text, "rpm_resume"))
        v->hop_count = 4;
}

/* The second trigger also fires outside backend gets. Consume its header
 * and enforce depth there, without attributing it to a get or vote.
 * A pending target points into gets[], which is never compacted. */
static void expect_entry(struct window *w, const struct record *r)
{
    static const char name[] = "genpd:0:f600000.dc9x00 ";
    if (!ENTRY_STACKS || strcmp(r->event, "rpm_resume") ||
        strncmp(r->data, name, sizeof(name) - 1))
        return;
    typeof(w->pending_entry[0]) *p = &w->pending_entry[r->cpu];
    p->tid = r->tid;
    p->target = NULL;
    if (!r->tid)
        w->entry_bad = true;
    if (!w->rm_tid && w->wr.open) {
        if (w->wr.entry.rm || w->wr.tid != r->tid || !r->tid)
            wr_fail(&w->wr, w->wr.tid != r->tid || !r->tid ? "rpm-task" : "duplicate-entry");
        else {
            p->target = &w->wr.entry;
            w->wr.entry.rm = w->wr.count + 1;
        }
        return;
    }
    if (!w->rm_tid || !w->get_count)
        return;
    struct get_note *g = &w->gets[w->get_count - 1];
    if (g->entry.rm || g->tid != r->tid || g->seen != 1) {
        w->entry_bad = true;
        return;
    }
    p->target = &g->entry;
    g->entry.rm = w->rm_samples + 1;
}

/* D1 entry trace has its own outlined return site. Match consecutive raw
 * continuations before any symbol filtering. Never reuse the ON callback. */
static void entry_frame(struct window *w, struct entry_stack *entry, const char *text)
{
    static const char *const frames[] = {
        "rpm_resume.cold+0x20/0x2b0\n",
        "rpm_resume+0x728/0x7e0\n",
        "rpm_resume+0x328/0x7e0\n",
    };
    if (!strcmp(text, "\n") || ++entry->depth > 128) {
        if (entry == &w->wr.entry)
            wr_fail(&w->wr, "stack-depth");
        w->entry_bad = true;
    }
    if (!entry->rm)
        return;
    unsigned n = entry->matched;
    if (n < COUNT(frames) && !strcmp(text, frames[n]))
        entry->matched++;
    /* __traceiter_rpm_resume may precede the outlined entry. */
    else if ((n && n < COUNT(frames)) || !strncmp(text, "rpm_resume", 10)) {
        if (entry == &w->wr.entry)
            wr_fail(&w->wr, "stack-symbol");
        else
            w->entry_bad = true;
    }
}

/* Compaction may move earlier votes. Resolve against the live array only
 * after recognizing the stack header. Nothing can move the row until the
 * next real event, when the continuation pointer is dropped. */
static struct vote_note *stack_vote(struct window *w, const struct record *r)
{
    if (w->op_pending[r->cpu] && r->tid && w->vote_count <= COUNT(w->votes))
        for (unsigned i = w->vote_count; i; i--) {
            struct vote_note *v = &w->votes[i - 1];
            if (v->cpu == r->cpu && v->resource == 0x203 && !v->reply) {
                if (v->tid == r->tid)
                    return v;
                break;
            }
        }
    w->op_bad = true;
    return NULL;
}

static const char *trace_failure(FILE *trace, FILE *profile, struct window *w)
{
    char line[1024], name[80];
    unsigned have = 0, written = 0, headers = 0, seen = 0;
    unsigned long hits, missed;
    double last = 0;
    bool stack = false;
    struct vote_note *vote = NULL;
    struct entry_stack outside, *entry = NULL;
    for (unsigned n = 0; fgets(line, sizeof(line), trace); n++) {
        struct record r;
        if (n >= MAX_LINES)
            return "limit";
        if (!strchr(line, '\n'))
            return "short-line";
        if (strstr(line, "LOST EVENTS"))
            return "lost";
        if (stack && !strncmp(line, " => ", 4)) {
            if (entry)
                entry_frame(w, entry, line + 4);
            else if (vote) {
                char code = caller_code(line + 4);
                if (!strcmp(line + 4, "\n") || ++vote->depth > 128 ||
                    (code && vote->codes >= sizeof(vote->path) - 1))
                    w->op_bad = true;
                else {
                    resume_frame(vote, line + 4);
                    if (code)
                        vote->path[vote->codes++] = code;
                }
            }
            continue;
        }
        if (entry && !entry->depth) {
            if (entry == &w->wr.entry)
                wr_fail(&w->wr, "stack-depth");
            w->entry_bad = true;
        }
        entry = NULL;
        stack = false;
        vote = NULL;
        if (*line == '#') {
            if (sscanf(line, "# entries-in-buffer/entries-written: %u/%u", &have, &written) == 2 &&
                ++headers != 1)
                return "header";
            continue;
        }
        if (*line == '\n')
            continue;
        /* Normalize the D1 bare marker to a short event with a payload
         * for parse_record, without accepting a forged short event. */
        char *marker = strstr(line, ": <stack trace>\n");
        if (marker && marker == strchr(strstr(line, " [") ?: line, ':')) {
            strcpy(marker, ": s: x\n");
            stack = true;
        }
        if (!parse_record(line, &r))
            return "parse";
        if (!isfinite(r.time) || r.time <= 0 || r.time < last || r.time >= 120)
            return "time";
        if (!strcmp(r.event, "kernel_stack") && !strcmp(r.data, "<stack trace>\n"))
            stack = true;
#if !defined(FRAME_REPLAY) || defined(FRAME_DETAIL)
        clock114_note(&r, stack);
#endif
        typeof(w->pending_entry[0]) *pending = &w->pending_entry[r.cpu];
        if (stack) {
            if (pending->tid) {
                if (w->wr.open && (!r.exact_tid || !r.tid || r.cpu > 7))
                    w->wr.wf.inexact = true;
                if (pending->tid != r.tid || w->op_pending[r.cpu]) {
                    if (pending->target == &w->wr.entry)
                        wr_fail(&w->wr, "stack-header");
                    w->entry_bad = true;
                }
                outside = (struct entry_stack){0};
                entry = pending->target ?: &outside;
                if (entry == &w->wr.entry) {
                    if (!r.exact_tid || !r.tid || r.cpu > 7)
                        w->wr.inexact = true;
                    w->wr.stack_ord = w->events + 1;
                }
                pending->tid = 0;
            } else {
                vote = stack_vote(w, &r);
            }
            w->op_pending[r.cpu] = false;
        } else {
            if (pending->tid) {
                if (pending->target == &w->wr.entry)
                    wr_fail(&w->wr, "stack-header");
                w->entry_bad = true;
                pending->tid = 0;
            }
            expect_entry(w, &r);
            if (w->op_pending[r.cpu]) {
                w->op_bad = true;
                w->op_pending[r.cpu] = false;
            }
            if (!consume(w, &r))
                return event_failure(&r);
            track(w, &r);
        }
        last = r.time;
        w->events++;
    }
    if (entry && !entry->depth)
        w->entry_bad = true;
    for (unsigned cpu = 0; cpu < MAX_CPUS; ++cpu)
        if (w->pending_entry[cpu].tid || w->op_pending[cpu])
            w->entry_bad = true;
    if (ferror(trace))
        return "trace-read";
    if (headers != 1)
        return "header";
    if (have != written || have != (unsigned)w->events)
        return "entries";
    if (!w->pid)
        return "hal";
    while (fgets(line, sizeof(line), profile)) {
        if (!strchr(line, '\n') || sscanf(line, "%79s", name) != 1)
            return "profile-line";
        int probe = te_index(name);
        if (probe >= 0) {
            if (!te_profile(&w->te, probe, line))
                return "profile-te";
            continue;
        }
        unsigned bit = !strcmp(name, "grc_pending") ? 1 : !strcmp(name, "grc_mode") ? 2 : 0;
        int index = site(name);
        if (index >= 0)
            bit = 4U << index;
        if (bit) {
            if (seen & bit)
                return "profile-duplicate";
            if (sscanf(line, "%*s %lu %lu", &hits, &missed) != 2)
                return "profile-fields";
            if (missed)
                return "profile-miss";
            if ((index >= 0 && hits < w->hits[index]) ||
                (bit == 1 && hits < (unsigned)w->pending_reads))
                return "profile-hits";
            seen |= bit;
        }
    }
    if (ferror(profile))
        return "profile-read";
    for (int i = 0; i < TE_COUNT; ++i)
        if (!w->te.seen[i])
            return "profile-missing";
    return seen == (4U << COUNT(w->hits)) - 1 ? NULL : "profile-missing";
}

#if !defined(FRAME_REPLAY) || defined(FRAME_DETAIL)
/* Parse a complete bracket, including preceding sends to other fences.
 * D1 plain_end is a shared continuation after either fence call. An
 * outer pair alone is balanced but cannot identify a signal. */
static unsigned send_length(const struct window *w, unsigned start)
{
    const typeof(w->sends[0]) *n = w->sends + start;
    unsigned left = w->send_count - start;
    int outer = n->site;
    if (left < 2 || (outer != TE_fs_fake && outer != TE_fs_frame &&
                     outer != TE_fs_timeout && outer != TE_fs_disable && outer != TE_fs_off))
        return 0;
    unsigned len = 2;
    if (n[1].site != outer + 1) {
        bool stamp = n[1].site == TE_fs_stamp;
        if (stamp ? (outer == TE_fs_frame || outer == TE_fs_timeout) : n[1].site != TE_fs_plain)
            return 0;
        len = stamp ? 6 : 5;
        if (left < len || n[2].site != -1 || (stamp && n[3].site != TE_fs_stamp_end) ||
            n[len - 2].site != TE_fs_plain_end || n[len - 1].site != outer + 1)
            return 0;
    }
    for (unsigned j = 1; j < len; j++)
        if (n[j].cpu != n->cpu || n[j].tid != n->tid ||
            n[j].invocation != n->invocation || n[j].epoch != n->epoch)
            return 0;
    return len;
}

static const char *sender(const struct window *w, const struct attempt *a)
{
    if (!a->sender_order)
        return "absent";
    if (w->send_count > COUNT(w->sends) || (!a->sender_tid && !a->observed.irq))
        return "unknown";
    for (unsigned i = 0; i < w->send_count;) {
        const typeof(w->sends[0]) *n = w->sends + i;
        if (n->order >= a->sender_order)
            break;
        if (n->site < TE_fs_fake) {
            i++;
            continue;
        }
        unsigned len = send_length(w, i);
        if (!len)
            return "unknown";
        if (len > 2 && n[2].order == a->sender_order) {
            if (n->cpu != a->sender_cpu || n->tid != a->sender_tid ||
                n->invocation != a->observed.invocation)
                return "unknown";
            return te_sites[n->site].name + 7;
        }
        i += len;
    }
    return "unknown";
}
#endif

static const char *report(FILE **source, FILE *profile, const char *map, void (*emit)(const char *))
{
    FILE *trace = *source;
    struct window w = {0};
    for (size_t i = 0; i < COUNT(w.progress.part); ++i)
        w.progress.part[i] = BE_MISSING;
    char line[232];
    if (!trace)
        return "trace-open";
    if (!profile)
        return "profile-open";
    if (!parse_map(map, w.routes))
        return "irq";
    int irq = w.irq = w.routes[0];
#if !defined(FRAME_REPLAY) || defined(FRAME_DETAIL)
    clock114_reset();
#endif
    const char *failure = trace_failure(trace, profile, &w);
#ifndef FRAME_REPLAY
    /* Close the normal iterator before changing private rendering options. */
    *source = NULL;
    if (fclose(trace) && !failure)
        failure = "trace-read";
#endif
    if (failure)
        return failure;
    for (size_t i = 0; i < MAX_CPUS; ++i)
        if (w.be[i].irq)
            return "interrupt";
    struct attempt *a = &w.first;
    bool unique = a->blobs == 1 && a->fences == 1;
    /* An earlier in-flight modeset could still succeed. Keep the
     * diagnostic rows but withhold the first-mode match in that case. */
    for (size_t i = 0; i < COUNT(w.threads); i++)
        if (candidate(&w.threads[i]) && w.threads[i].submit_order < a->submit_order)
            unique = false;
    bool joined = unique && a->exit;
    char te[45];
    te_summary(&w.te, te);
    snprintf(line, sizeof(line), "frame client pid=%d tid=%d start=%.6f end=%.6f path=%d%s",
             w.pid, w.client, w.start, w.finish, w.result, te);
    emit(line);
    snprintf(line, sizeof(line), "frame mode tid=%d mode=%.6f submit=%.6f flags=%u returned=%.6f blobs=%d fences=%d",
             a->tid, a->mode, a->submit, a->flags, a->returned, a->blobs, a->fences);
    emit(line);
    snprintf(line, sizeof(line), "frame fence timeline=%s context=%llu seqno=%llu init=%.6f",
             a->fences == 1 ? a->fence.timeline : "none", a->fence.context, a->fence.sequence, a->created);
    emit(line);
    char ov[18] = "unknown", summary[64];
    if (joined && a->overflow_us)
        snprintf(ov, sizeof(ov), "%08x@%08x", a->overflow, a->overflow_us);
    struct observation q = w.edge, f = a->observed;
    if (strlen(te) != 44 || !w.te.snapshot.first || q.us != w.te.snapshot.first)
        q = (struct observation){0};
    if (a->fences != 1)
        f = (struct observation){0};
    /* High bits distinguish dispatch after ACK and the very same
     * invocation, even if a later entry reuses the IRQ, CPU and TID. */
    if (f.invocation && f.invocation == q.invocation)
        f.route |= 8;
    char progress[21];
    pack_progress(&w, q, f, progress);
    snprintf(line, sizeof(line), "frame irq number=%d cpu=%d enter=%.6f pending=%.6f bits=%u signal=%.6f exit=%.6f ov=%s p=%s",
             irq, a->cpu, a->enter, a->pending, a->bits, a->signal, a->exit, ov, progress);
    emit(line);
    report_ops(&w, a, emit, summary);
    char idle[24] = "";
    if (w.idle_closes)
        snprintf(idle, sizeof(idle), " idleG=%u", w.idle_closes);
    snprintf(line, sizeof(line), "frame end events=%d calls=%d reads=%d first=%.6f bits=%u joined=%d%s%s",
             w.events, w.calls, w.pending_reads, w.first_pending, w.first_bits, joined, summary, idle);
    emit(line);
/* Supplemental detail trails the summary so the frame rows stay contiguous.
 * FRAME_DETAIL exposes them to the replay tests without changing the
 * eight-row replay frames they already expect. */
#if !defined(FRAME_REPLAY) || defined(FRAME_DETAIL)
    for (unsigned i = 0; i < w.te.detail_count; ++i)
        emit(w.te.detail[i]);
    snprintf(line, sizeof(line), "FS path=%s order=%d cpu=%d tid=%d be=%u total=%u cut=%d",
             unique ? sender(&w, a) : "unknown", unique ? a->sender_order : 0,
             unique ? a->sender_cpu : 0, unique ? a->sender_tid : 0,
             unique ? f.invocation : 0, w.send_count, w.send_count > COUNT(w.sends));
    emit(line);
    for (unsigned i = 0; i < w.send_count && i < COUNT(w.sends); i++) {
        const typeof(w.sends[0]) *n = &w.sends[i];
        snprintf(line, sizeof(line), "FS %d us=%u cpu=%d tid=%d be=%u %s %x",
                 n->order, n->us, n->cpu, n->tid, n->invocation,
                 n->site < 0 ? "signal" : te_sites[n->site].name + 7, n->value);
        emit(line);
    }
    const struct te_state *t = &w.te;
    unsigned skip = t->pre_count > COUNT(t->before) ? t->pre_count - COUNT(t->before) : 0;
    unsigned end = t->post_count > COUNT(t->after) ? COUNT(t->after) : t->post_count;
    snprintf(line, sizeof(line), "PH on=%d pre=%u post=%u lost=%u/%u",
             t->on_seen, t->pre_count, t->post_count, skip, t->post_count - end);
    emit(line);
    for (unsigned i = skip; i < t->pre_count + end; i++) {
        const struct panel_note *n = i < t->pre_count ?
            &t->before[i % COUNT(t->before)] : &t->after[i - t->pre_count];
        snprintf(line, sizeof(line), "PH %u us=%u cpu=%d tid=%d %s %x", i,
                 n->us, n->cpu, n->tid, te_sites[n->site].name + 4, n->value);
        emit(line);
    }
    unsigned count = 0, index = 0;
    for (unsigned i = 0; i < w.vote_count && i < COUNT(w.votes); i++) {
        const struct vote_note *v = &w.votes[i];
        if (v->resource == 0x203 && !v->reply) {
            count += v->on;
            if (!v->depth)
                w.op_bad = true;
        }
    }
    if (w.op_bad || count > 16 || w.vote_count > COUNT(w.votes)) {
        w.entry_bad = true;
        emit("OP unavailable");
    } else {
        for (unsigned i = 0; i < w.vote_count; i++) {
            const struct vote_note *v = &w.votes[i];
            if (v->resource != 0x203 || v->reply || !v->on)
                continue;
            snprintf(line, sizeof(line), "OP %u/%u pv=%u us=%u cpu=%d tid=%d depth=%u path=%s hops=%s",
                     ++index, count, i + 1, v->us, v->cpu, v->tid, v->depth,
                     v->codes ? v->path : "-", v->hop_count == 3 ? v->hops : "-");
            emit(line);
        }
    }
    if (w.vote_count > COUNT(w.votes)) {
        snprintf(line, sizeof(line), "PV unavailable dsi0=%u total=%u",
                 w.vote_count, w.vote_total);
        emit(line);
    } else {
        if (w.vote_total > COUNT(w.votes)) {
            const unsigned *d = w.domain_events;
            snprintf(line, sizeof(line), "PV dsi0=%u total=%u events=%u,%u,%u,%u,%u,%u,%u",
                     w.vote_count, w.vote_total, d[0], d[1], d[2], d[3], d[4], d[5], d[6]);
        } else {
            snprintf(line, sizeof(line), "PV count=%u", w.vote_count);
        }
        emit(line);
        for (unsigned i = 0; i < w.vote_count; i++) {
            const struct vote_note *v = &w.votes[i];
            snprintf(line, sizeof(line), "PV %u us=%u cpu=%d tid=%d %s %x %u %d",
                     i + 1, v->us, v->cpu, v->tid, v->reply ? "reply" : "send",
                     v->resource, (unsigned)v->on, v->result);
            emit(line);
        }
    }
    if (w.rm_seen && (w.rm_bad || w.rm_tid || !w.rm_count)) {
        emit("RM unavailable");
        /* A terminal diagnostic must not change the GT or RS veto. */
        if (!w.rm_bad)
            rm_detail(&w, w.rm_tid ? "open" : "empty", NULL);
        emit(w.rd);
    } else {
        for (unsigned i = 0; i < w.rm_count; i++) {
            const struct rpm_row *row = &w.rm[i];
            size_t used = snprintf(line, sizeof(line), "RM %u/%u tid=%d events=",
                                   i + 1, w.rm_count, row->tid);
            /* At most eight tokens, each <= 22 bytes including comma. */
            for (unsigned j = 0; j < row->count; j++) {
                const struct rpm_sample *v = &row->samples[j];
                used += snprintf(line + used, sizeof(line) - used, "%s%08x%c%c%d",
                                 j ? "," : "", v->us, v->role, v->kind, v->value);
            }
            emit(line);
        }
    }
    report_gets(&w, emit);
    if (ENTRY_STACKS)
        report_entries(&w, emit);
    if (t->lp_count > COUNT(t->lp)) {
        emit("LP unavailable");
    } else {
        for (unsigned i = 0; i < t->lp_count; ++i) {
            const struct panel_note *n = &t->lp[i];
            snprintf(line, sizeof(line), "LP %u/%u us=%u cpu=%d tid=%d %s %x",
                     i + 1, t->lp_count, n->us, n->cpu, n->tid,
                     n->site < 0 ? "sample" : te_sites[n->site].name + 7, n->value);
            emit(line);
        }
    }
    if (t->pu_reason || !t->pu_count) {
        _Static_assert(TE_rp_oe - TE_rp_put == 8, "PU diagnostic order");
        /* Bound direct detail to 135 bytes. 99 means at least 99. */
        unsigned h[9];
        for (unsigned i = 0; i < COUNT(h); ++i) {
            unsigned n = t->hits[TE_rp_put + i];
            h[i] = n < 99 ? n : 99;
        }
        snprintf(line, sizeof(line),
                 "PU unavailable reason=%s row=%u site=%s cpu=%u us=%u flags=%x profile=%03x "
                 "hits=%u,%u,%u,%u,%u,%u,%u,%u,%u",
                 t->pu_reason ?: "empty", t->pu_reason ? t->pu_count + 1 : 0,
                 t->pu_reason ? te_sites[t->pu_site].name + 4 : "-",
                 t->pu_cpu, t->pu_us, t->pu_flags, t->pu_profile,
                 h[0], h[1], h[2], h[3], h[4], h[5], h[6], h[7], h[8]);
        emit(line);
        /* PU stays unavailable. Never emit a filtered task stream. */
        if (t->pu_reason && !strcmp(t->pu_reason, "tid")) {
            if (t->pz_reason)
                snprintf(line, sizeof(line), "PZ unavailable reason=%s row=%u end",
                         t->pz_reason, t->pz_row);
            else
                snprintf(line, sizeof(line), "PZ total=%u hits=%u,%u,%u end",
                         t->pz_total, t->pz_hits[0], t->pz_hits[1], t->pz_hits[2]);
            emit(line);
        }
    } else {
        for (unsigned i = 0; i < t->pu_count; ++i) {
            const struct panel_note *n = &t->pu[i];
            snprintf(line, sizeof(line), "PU %u/%u us=%u cpu=%d tid=%d %s %x",
                     i + 1, t->pu_count, n->us, n->cpu, n->tid,
                     te_sites[n->site].name + 4, n->value);
            emit(line);
        }
    }
    if (t->pc_reason) {
        snprintf(line, sizeof(line), "PC unavailable reason=%s row=%u site=%s end",
                 t->pc_reason, t->pc_total, te_sites[t->pc_site].name + 4);
    } else {
        /* Each count is at most two digits. Include every zero bucket. */
        _Static_assert(PC_LIMIT < 100 && PC_SITES == 18, "PC summary bounds");
        char idle_counts[3 * PC_SITES], task_counts[3 * PC_SITES];
        unsigned a = 0, b = 0;
        for (unsigned i = 0; i < PC_SITES; ++i) {
            a += snprintf(idle_counts + a, sizeof(idle_counts) - a, "%s%u",
                          i ? "," : "", t->pc_idle[i]);
            b += snprintf(task_counts + b, sizeof(task_counts) - b, "%s%u",
                          i ? "," : "", t->pc_task[i]);
        }
        snprintf(line, sizeof(line), "PC total=%u profile=%05x idle=%s task=%s end",
                 t->pc_total, t->pc_profile, idle_counts, task_counts);
    }
    emit(line);
    if (t->vo_reason) {
        snprintf(line, sizeof(line), "VO unavailable reason=%s row=%u site=%s end",
                 t->vo_reason, t->vo_count + 1, te_sites[t->vo_site].name + 4);
    } else {
        for (unsigned i = 0; i < t->vo_count; ++i) {
            const struct panel_note *n = &t->vo[i];
            snprintf(line, sizeof(line), "VO %u/%u us=%u cpu=%d tid=%d %s %x",
                     i + 1, t->vo_count, n->us, n->cpu, n->tid,
                     te_sites[n->site].name + 4, n->value);
            emit(line);
        }
        snprintf(line, sizeof(line), "VO total=%u profile=%04x end",
                 t->vo_count, t->vo_profile);
    }
    emit(line);
    /* Keep PC and VO adjacent. Only supplement a valid idle summary. */
    if (t->pu_reason && !strcmp(t->pu_reason, "tid") && !t->pz_reason) {
        const unsigned *a = t->po[0], *b = t->po[1];
        snprintf(line, sizeof(line),
                 "PO raw=%u,%u,%u,%u,%u,%u norm=%u,%u,%u,%u,%u,%u end",
                 a[0], a[1], a[2], a[3], a[4], a[5],
                 b[0], b[1], b[2], b[3], b[4], b[5]);
        emit(line);
    }
    if (ENTRY_STACKS)
        report_worker(&w, emit);
    if (t->rp_bad || t->rp_task || t->rp_count > COUNT(t->rp)) {
        emit("RP unavailable");
    } else {
        for (unsigned i = 0; i < t->rp_count; ++i) {
            const struct panel_note *n = &t->rp[i];
            snprintf(line, sizeof(line), "RP %u/%u us=%u cpu=%d tid=%d %s %x",
                     i + 1, t->rp_count, n->us, n->cpu, n->tid,
                     te_sites[n->site].name + 4, n->value);
            emit(line);
        }
    }
    if (t->dx_count > COUNT(t->dx)) {
        emit("DX unavailable");
    } else {
        for (unsigned i = 0; i < t->dx_count; ++i) {
            const struct panel_note *n = &t->dx[i];
            snprintf(line, sizeof(line), "DX %u/%u us=%u cpu=%d tid=%d %s %x",
                     i + 1, t->dx_count, n->us, n->cpu, n->tid,
                     te_sites[n->site].name + 7, n->value);
            emit(line);
        }
    }
    const struct suspend_log *log = &t->suspend;
    if (!log->count && !log->bad)
        return NULL;
    if (log->bad || log->notes[log->count - 1].phase != 6) {
        emit("SD unavailable");
    } else {
        for (unsigned i = 0; i < log->count; i++) {
            const struct suspend_note *n = &log->notes[i];
            snprintf(line, sizeof(line),
                     "SD %u/%u tid=%d us=%u-%u disables=%u seen=%x zero=%x done=%x other=%x result=%u",
                     i+1, log->count, n->tid, n->start, n->end, n->disables,
                     n->seen, n->zero, n->done, n->other, n->result);
            emit(line);
        }
        if (ENTRY_STACKS) {
            report_worker_sweep(&w, emit);
            report_parent(&w, emit);
        }
    }
#endif
    return NULL;
}

/* A full non-overwriting ring can discard new events without an overrun. */
static const char *stats_failure(FILE *stats)
{
    char line[160];
    unsigned seen = 0;
    while (fgets(line, sizeof(line), stats)) {
        unsigned long count;
        unsigned bit = sscanf(line, "overrun: %lu", &count) == 1 ? 1 :
                       sscanf(line, "commit overrun: %lu", &count) == 1 ? 2 :
                       sscanf(line, "dropped events: %lu", &count) == 1 ? 4 : 0;
        if (bit && (seen & bit))
            return "stats-duplicate";
        if (bit && count)
            return bit == 1 ? "overrun" : bit == 2 ? "commit-overrun" : "dropped";
        seen |= bit;
    }
    if (ferror(stats))
        return "stats-read";
    return seen == 7 ? NULL : "stats-missing";
}

#ifdef FRAME_REPLAY
static void print_line(const char *s) { puts(s); }
int main(void)
{
    FILE *input = stdin;
    FILE *profile = tmpfile();
    char line[256];
    if (!profile)
        return 1;
    while (fgets(line, sizeof(line), stdin) && strcmp(line, "--\n"))
        fputs(line, profile);
    rewind(profile);
    const char *failure = stats_failure(profile);
    rewind(profile);
    if (!failure)
        failure = report(&input, profile, "439,440,441,442", print_line);
    if (failure)
        fprintf(stderr, "frame unavailable reason=%s\n", failure);
    return failure != NULL;
}
#else
static const char *buffer_failure(void)
{
    DIR *dir = opendir(RING "/per_cpu");
    if (!dir)
        return "cpu-open";
    const char *failure = NULL;
    unsigned seen = 0;
    for (;;) {
        errno = 0;
        struct dirent *item = readdir(dir);
        if (!item) {
            if (errno)
                failure = "cpu-read";
            break;
        }
        if (strncmp(item->d_name, "cpu", 3))
            continue;
        char path[64];
        if (++seen > MAX_CPUS || strlen(item->d_name) > 8) {
            failure = "cpu-range";
            break;
        }
        snprintf(path, sizeof(path), "%.8s/stats", item->d_name);
        int fd = openat(dirfd(dir), path, O_RDONLY | O_CLOEXEC);
        FILE *stats = fd >= 0 ? fdopen(fd, "r") : NULL;
        failure = stats ? stats_failure(stats) : "stats-open";
        if (stats) fclose(stats);
        else if (fd >= 0) close(fd);
        if (failure)
            break;
    }
    closedir(dir);
    return failure ? failure : seen ? NULL : "cpu-empty";
}

void collect_frame(const char *map, void (*emit)(const char *))
{
    int fd = open(RING "/tracing_on", O_WRONLY | O_CLOEXEC);
    const char *failure = NULL;
    if (fd < 0)
        failure = "stop-open";
    else {
        if (write(fd, "0\n", 2) != 2)
            failure = "stop-write";
        close(fd);
    }
    if (!failure)
        failure = buffer_failure();
    if (!failure) {
        FILE *trace = fopen(RING "/trace", "r");
        FILE *profile = fopen(FS "/kprobe_profile", "r");
        failure = report(&trace, profile, map, emit);
        if (trace) fclose(trace);
        if (profile) fclose(profile);
    }
    if (failure) {
        char line[64];
        snprintf(line, sizeof(line), "frame unavailable reason=%s", failure);
        emit(line);
    }
}
#endif
