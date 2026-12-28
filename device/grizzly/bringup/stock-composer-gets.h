// SPDX-License-Identifier: MIT
/* Included by stock-composer-frame.c after the window definition. */
#pragma once

/* Independent of the bounded PH tail. A missing callback, nested window
 * or duplicate boundary must never shift another get's RM range. */
static void get_boundary(struct window *w, const struct record *r, int probe)
{
    bool open = probe == TE_pm_get || probe == TE_rp_sync;
    bool close = probe == TE_pm_got || probe == TE_rp_syncret;
    if (open) {
        if (w->get_count == COUNT(w->gets) || w->rm_tid || !r->tid) {
            w->get_bad = true;
            return;
        }
        w->gets[w->get_count++] = (struct get_note){
            .tid = r->tid, .first = w->rm_samples + 1,
            .kind = probe == TE_pm_get ? 'E' : 'R',
        };
    } else if (!w->rm_tid || (!close && probe != TE_pm_begin && probe != TE_pm_end)) {
        return;
    }
    if (!w->get_count || w->get_bad)
        return;
    struct get_note *g = &w->gets[w->get_count - 1];
    unsigned index = open ? 0 : close ? 3 : probe == TE_pm_begin ? 1 : 2;
    if (g->tid != r->tid || index != g->seen) {
        w->get_bad = true;
        return;
    }
    if (index >= 2) {
        /* te_event already checked the return field. */
        const char *p = strstr(r->data, " a=");
        if (!p) {
            w->get_bad = true;
            return;
        }
        g->rc[index - 2] = (unsigned)strtoul(p + 3, NULL, 16);
    }
    g->ordinal[index] = w->events + 1;
    g->us[index] = (unsigned)(r->time * 1000000 + 0.5);
    g->seen++;
    if (close)
        g->count = w->rm_samples + 1 - g->first;
}

#if !defined(FRAME_REPLAY) || defined(FRAME_DETAIL)
#include "stock-composer-clock.h"

static bool residual(char *dest, unsigned ordinal, unsigned us)
{
    unsigned long long ns = clock114_ns(ordinal);
    if (!ns || (ns + 500) / 1000 != us)
        return false;
    snprintf(dest, 4, "%03x", (unsigned)((ns + 500) % 1000));
    return true;
}

/* Validate all joins before emitting any residual. RM samples in flattened
 * order, followed by DSI0 PV entries in final (possibly compacted) order. */
static const char *get_times(struct window *w, char *times)
{
    if (w->vote_count > COUNT(w->votes))
        return "votes";
    const char *why = clock114_read();
    if (why)
        return why;
    for (unsigned i = 0; i < w->get_count; ++i) {
        struct get_note *g = &w->gets[i];
        for (unsigned j = 0; j < 4; ++j)
            if (!residual(g->ns + j * 3, g->ordinal[j], g->us[j]))
                return "boundary";
    }
    for (unsigned i = 0; i < w->rm_count; ++i) {
        const struct rpm_row *row = &w->rm[i];
        for (unsigned j = 0; j < row->count; ++j) {
            const struct rpm_sample *v = &row->samples[j];
            if (!residual(times, v->ordinal, v->us))
                return "runtime";
            times += 3;
        }
    }
    for (unsigned i = 0; i < w->vote_count; ++i) {
        const struct vote_note *v = &w->votes[i];
        if (v->resource == 0x203) {
            if (!residual(times, v->ordinal, v->us))
                return "vote";
            times += 3;
        }
    }
    return NULL;
}

/* Direct diagnostics only. A complete raw rendering must already have
 * validated the stack headers as counted entries alongside the RM rows. */
static void report_entries(const struct window *w, void (*emit)(const char *))
{
    if (!ledger114.valid || w->entry_bad || w->op_bad || w->get_bad ||
        w->rm_bad || w->rm_tid || !w->get_count ||
        w->vote_count > COUNT(w->votes))
        goto unavailable;
    for (unsigned i = 0; i < w->get_count; ++i) {
        const struct get_note *g = &w->gets[i];
        if (g->seen != 4 || g->entry.matched != 3 ||
            g->entry.rm < g->first || g->entry.rm >= g->first + g->count)
            goto unavailable;
    }
    for (unsigned i = 0; i < w->get_count; ++i) {
        const struct get_note *g = &w->gets[i];
        char line[96];
        snprintf(line, sizeof(line), "RS %u/%u tid=%d rm=%u hops=ESP",
                 i + 1, w->get_count, g->tid, g->entry.rm);
        emit(line);
    }
    return;
unavailable:
    emit("RS unavailable");
}

static void report_gets(struct window *w, void (*emit)(const char *))
{
    if (!w->rm_seen)
        return;
    if (w->rm_bad || w->rm_tid || !w->get_count || w->get_bad) {
        emit("GT unavailable");
        return;
    }
    for (unsigned i = 0; i < w->get_count; ++i)
        if (w->gets[i].seen != 4 || !w->gets[i].count) {
            emit("GT unavailable");
            return;
        }
    char times[3 * (COUNT(w->rm) * COUNT(w->rm[0].samples) + COUNT(w->votes)) + 1] = {0};
    char line[232];
    const char *why = get_times(w, times);
    for (unsigned i = 0; i < w->get_count; ++i) {
        const struct get_note *g = &w->gets[i];
        snprintf(line, sizeof(line),
                 "GT %u/%u kind=%c tid=%d rm=%u,%u us=%u,%u,%u,%u rc=%u,%u ns=%s",
                 i + 1, w->get_count, g->kind, g->tid, g->first, g->count,
                 g->us[0], g->us[1], g->us[2], g->us[3], g->rc[0], g->rc[1],
                 why ? "-" : g->ns);
        emit(line);
    }
    if (why) {
        w->entry_bad = true;
        snprintf(line, sizeof(line), "NT unavailable reason=%s", why);
        emit(line);
        return;
    }
    unsigned rows = (strlen(times) + 95) / 96;
    for (unsigned i = 0; i < rows; ++i) {
        snprintf(line, sizeof(line), "NT %u/%u ns=%.96s", i + 1, rows, times + 96 * i);
        emit(line);
    }
}
#endif
