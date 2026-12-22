// SPDX-License-Identifier: MIT
/* Stock D1 only. One independent, non-overwriting mono ring includes
 * HAL worker threads, mode commits and output-0 interrupt boundaries. */
#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <math.h>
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

struct attempt {
    int tid, blobs, fences, submit_order, irq_order, signal_order;
    unsigned flags;
    double mode, submit, created, returned, enter, pending, signal, exit;
    struct fence fence;
    int cpu;
    unsigned overflow, overflow_us;
    unsigned bits;
};

struct window {
    struct sample samples[1024];
    unsigned used, hits[sizeof(SITES) - 1];
    int lost;
    int pid, client, result, irq, events, calls, pending_reads;
    double start, finish, first_pending;
    unsigned first_bits;
    struct { int tid; char path; } callbacks[MAX_THREADS];
    struct attempt threads[MAX_THREADS], first;
    struct {
        int tid, order;
        unsigned bits, overflow, overflow_us;
        enum { ST_ENTER, ST_ISR, ST_PENDING, ST_ACK, ST_OVERFLOW, ST_SIGNAL, ST_INVALID } stage;
        double enter, pending;
    } cpu[MAX_CPUS];
};

static bool same(const struct fence *a, const struct fence *b)
{
    return a->context == b->context && a->sequence == b->sequence &&
           !strcmp(a->timeline, b->timeline);
}

static bool interrupt(struct window *w, struct record *r)
{
    typeof(w->cpu[0]) *cpu = &w->cpu[r->cpu];
    int irq;
    char field[80];
    if (!strcmp(r->event, "irq_handler_entry")) {
        if (cpu->enter || sscanf(r->data, "irq=%d name=%79s", &irq, field) != 2 ||
            irq != w->irq || strcmp(field, DISPLAY_IRQ_NAME))
            return false;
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
            if (a->signal)
                return false;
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
        if (sscanf(r->data, "irq=%d ret=%79s", &irq, field) != 2 || irq != w->irq)
            return false;
        if (!cpu->enter)
            return true; /* Already in flight when tracing started. */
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
    if (!r->tid)
        return false;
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

static bool consume(struct window *w, struct record *r)
{
    const char *e = r->event, *field;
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

static bool intact(FILE *trace, FILE *profile, struct window *w)
{
    char line[1024], name[80];
    unsigned have = 0, written = 0, headers = 0, seen = 0;
    unsigned long hits, missed;
    double last = 0;
    for (unsigned n = 0; fgets(line, sizeof(line), trace); n++) {
        struct record r;
        if (n >= MAX_LINES || !strchr(line, '\n') || strstr(line, "LOST EVENTS"))
            return false;
        if (*line == '#') {
            if (sscanf(line, "# entries-in-buffer/entries-written: %u/%u", &have, &written) == 2)
                headers++;
            continue;
        }
        if (*line == '\n')
            continue;
        if (!parse_record(line, &r) || !isfinite(r.time) || r.time <= 0 ||
            r.time < last || r.time >= 120 || !consume(w, &r))
            return false;
        last = r.time;
        w->events++;
    }
    while (fgets(line, sizeof(line), profile)) {
        if (!strchr(line, '\n') || sscanf(line, "%79s", name) != 1)
            return false;
        unsigned bit = !strcmp(name, "grc_pending") ? 1 : !strcmp(name, "grc_mode") ? 2 : 0;
        int index = site(name);
        if (index >= 0)
            bit = 4U << index;
        if (bit) {
            if ((seen & bit) || sscanf(line, "%*s %lu %lu", &hits, &missed) != 2 || missed ||
                (index >= 0 && hits < w->hits[index]) ||
                (bit == 1 && hits < (unsigned)w->pending_reads))
                return false;
            seen |= bit;
        }
    }
    return !ferror(trace) && !ferror(profile) && seen == (4U << COUNT(w->hits)) - 1 && headers == 1 &&
           have == written && have == (unsigned)w->events && w->pid;
}

static bool report(FILE *trace, FILE *profile, int irq, void (*emit)(const char *))
{
    struct window w = { .irq = irq };
    char line[232];
    if (!trace || !profile || irq <= 0 || !intact(trace, profile, &w))
        return false;
    struct attempt *a = &w.first;
    bool joined = a->blobs == 1 && a->fences == 1 && a->exit;
    /* An earlier in-flight modeset could still succeed. Keep the
     * diagnostic rows but withhold the first-mode match in that case. */
    for (size_t i = 0; i < COUNT(w.threads); i++)
        if (candidate(&w.threads[i]) && w.threads[i].submit_order < a->submit_order)
            joined = false;
    snprintf(line, sizeof(line), "frame client pid=%d tid=%d start=%.6f end=%.6f path=%d",
             w.pid, w.client, w.start, w.finish, w.result);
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
    snprintf(line, sizeof(line), "frame irq number=%d cpu=%d enter=%.6f pending=%.6f bits=%u signal=%.6f exit=%.6f ov=%s",
             irq, a->cpu, a->enter, a->pending, a->bits, a->signal, a->exit, ov);
    emit(line);
    report_ops(&w, a, emit, summary);
    snprintf(line, sizeof(line), "frame end events=%d calls=%d reads=%d first=%.6f bits=%u joined=%d%s",
             w.events, w.calls, w.pending_reads, w.first_pending, w.first_bits, joined, summary);
    emit(line);
    return true;
}

/* A full non-overwriting ring can discard new events without an overrun. */
static bool stats_ok(FILE *stats)
{
    char line[160];
    unsigned seen = 0;
    while (fgets(line, sizeof(line), stats)) {
        unsigned long count;
        unsigned bit = sscanf(line, "overrun: %lu", &count) == 1 ? 1 :
                       sscanf(line, "commit overrun: %lu", &count) == 1 ? 2 :
                       sscanf(line, "dropped events: %lu", &count) == 1 ? 4 : 0;
        if (bit && (count || (seen & bit)))
            return false;
        seen |= bit;
    }
    return seen == 7 && !ferror(stats);
}

#ifdef FRAME_REPLAY
static void print_line(const char *s) { puts(s); }
int main(void)
{
    FILE *profile = tmpfile();
    char line[256];
    if (!profile)
        return 1;
    while (fgets(line, sizeof(line), stdin) && strcmp(line, "--\n"))
        fputs(line, profile);
    rewind(profile);
    if (!stats_ok(profile))
        return 1;
    rewind(profile);
    return !report(stdin, profile, 439, print_line);
}
#else
static bool buffers_ok(void)
{
    DIR *dir = opendir(RING "/per_cpu");
    if (!dir)
        return false;
    bool ok = true;
    unsigned seen = 0;
    for (;;) {
        errno = 0;
        struct dirent *item = readdir(dir);
        if (!item) {
            ok = !errno;
            break;
        }
        if (strncmp(item->d_name, "cpu", 3))
            continue;
        char path[64];
        if (++seen > MAX_CPUS || strlen(item->d_name) > 8) {
            ok = false;
            break;
        }
        snprintf(path, sizeof(path), "%.8s/stats", item->d_name);
        int fd = openat(dirfd(dir), path, O_RDONLY | O_CLOEXEC);
        FILE *stats = fd >= 0 ? fdopen(fd, "r") : NULL;
        ok = stats && stats_ok(stats);
        if (stats) fclose(stats);
        else if (fd >= 0) close(fd);
        if (!ok)
            break;
    }
    closedir(dir);
    return ok && seen;
}

void collect_frame(int irq, void (*emit)(const char *))
{
    int fd = open(RING "/tracing_on", O_WRONLY | O_CLOEXEC);
    bool stopped = fd >= 0 && write(fd, "0\n", 2) == 2;
    if (fd >= 0) close(fd);
    FILE *trace = stopped && buffers_ok() ? fopen(RING "/trace", "r") : NULL;
    FILE *profile = fopen(FS "/kprobe_profile", "r");
    if (!report(trace, profile, irq, emit))
        emit("frame unavailable");
    if (trace) fclose(trace);
    if (profile) fclose(profile);
}
#endif
