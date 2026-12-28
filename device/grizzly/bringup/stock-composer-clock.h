// SPDX-License-Identifier: MIT
#pragma once
#include <fcntl.h>
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

/* D1 frame instance only. One normal record per ring entry, including
 * stack headers but excluding their continuation lines. Never retain
 * payloads or print raw lines. No error here upgrades the normal join. */
enum { CLOCK114_LIMIT = 8192, CLOCK114_NAMES = 256 };
static struct {
    unsigned used, names;
    bool valid;
    const char *failure;
    struct {
        unsigned long long ns;
        unsigned us, name;
        int tid, cpu;
    } rows[CLOCK114_LIMIT];
    struct {
        char event[40];
        unsigned id;
    } types[CLOCK114_NAMES];
} ledger114;

static void clock114_reset(void)
{
    ledger114.used = ledger114.names = 0;
    ledger114.valid = false;
    ledger114.failure = NULL;
}

static void clock114_note(const struct record *r, bool stack)
{
    if (ledger114.failure)
        return;
    ledger114.valid = false;
    const char *name = stack ? "kernel_stack" : r->event;
    unsigned i = 0;
    while (i < ledger114.names && strcmp(ledger114.types[i].event, name))
        ++i;
    if (ledger114.used >= CLOCK114_LIMIT || i >= CLOCK114_NAMES) {
        ledger114.failure = "limit";
        return;
    }
    if (i == ledger114.names) {
        strcpy(ledger114.types[i].event, name);
        ledger114.names++;
    }
    typeof(ledger114.rows[0]) *row = &ledger114.rows[ledger114.used++];
    row->us = (unsigned)(r->time * 1000000 + 0.5);
    row->tid = r->tid;
    row->cpu = r->cpu;
    row->name = i;
}

/* Ordinals are one based. Do not expose a verified prefix of a bad read. */
static unsigned long long clock114_ns(unsigned ordinal)
{
    return ledger114.valid && ordinal && ordinal <= ledger114.used ?
           ledger114.rows[ordinal - 1].ns : 0;
}

#ifdef FRAME_REPLAY
static const char *clock114_read(void)
{
#ifdef CLOCK114_SYNTHETIC
    if (ledger114.failure)
        return ledger114.failure;
    for (unsigned i = 0; i < ledger114.used; ++i)
        ledger114.rows[i].ns = 1000ULL * ledger114.rows[i].us;
    ledger114.valid = true;
    return NULL;
#else
    return "replay";
#endif
}
#else
/* kernel/trace/trace_events.c exposes format even for ftrace/kernel_stack,
 * whose class has no reg callback and therefore no separate id file. */
static const char *clock114_group(const char *event)
{
    if (!strcmp(event, "kernel_stack"))
        return "ftrace";
    if (!strcmp(event, "irq_handler_entry") || !strcmp(event, "irq_handler_exit"))
        return "irq";
    if (!strcmp(event, "regmap_reg_read"))
        return "regmap";
    if (!strcmp(event, "dma_fence_signaled") || !strcmp(event, "dma_fence_init"))
        return "dma_fence";
    if (!strcmp(event, "rpm_resume") || !strcmp(event, "rpm_status") ||
        !strcmp(event, "rpm_return_int"))
        return "rpm";
    if (!strcmp(event, "send_mail_mbfs") || !strcmp(event, "recv_result_mbfs"))
        return "power_controller";
    if (!strcmp(event, "hal_init") || !strcmp(event, "client_create") ||
        !strcmp(event, "client_ok") || !strcmp(event, "client_error_a") ||
        !strcmp(event, "client_error_b"))
        return "grizzly_binder";
    if (!strcmp(event, "mode") || !strcmp(event, "submit") ||
        !strcmp(event, "returned") || !strncmp(event, "grc_", 4) ||
        !strncmp(event, "gte_", 4))
        return "grizzly_frame";
    return NULL;
}

static bool clock114_id(unsigned i)
{
    char path[256], line[96], want[96];
    const char *event = ledger114.types[i].event, *group = clock114_group(event);
    if (!group || event[strspn(event, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_0123456789")])
        return false;
    int n = snprintf(path, sizeof(path), RING "/events/%s/%s/format", group, event);
    if (n < 0 || (size_t)n >= sizeof(path))
        return false;
    FILE *f = fopen(path, "r");
    if (!f)
        return false;
    snprintf(want, sizeof(want), "name: %s\n", event);
    unsigned id = 0;
    bool ok = fgets(line, sizeof(line), f) && !strcmp(line, want) &&
              fgets(line, sizeof(line), f) && sscanf(line, "ID: %5u", &id) == 1;
    fclose(f);
    snprintf(want, sizeof(want), "ID: %u\n", id);
    if (!ok || !id || id > 65535 || strcmp(line, want))
        return false;
    for (unsigned j = 0; j < i; ++j)
        if (ledger114.types[j].id == id)
            return false;
    ledger114.types[i].id = id;
    return true;
}

static bool clock114_setting(const char *path, char expected)
{
    char data[3];
    int fd = open(path, O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
    if (fd < 0)
        return false;
    bool ok = read(fd, data, sizeof(data)) == 2 &&
              data[0] == expected && data[1] == '\n';
    close(fd);
    return ok;
}

static bool clock114_options(char raw)
{
    return clock114_setting(RING "/tracing_on", '0') &&
           clock114_setting(RING "/options/context-info", '1') &&
           clock114_setting(RING "/options/raw", raw);
}

static bool clock114_toggle(char raw)
{
    char value[2] = {raw, '\n'};
    int fd = open(RING "/options/raw", O_WRONLY | O_CLOEXEC | O_NOFOLLOW);
    if (fd < 0)
        return false;
    ssize_t n = write(fd, value, sizeof(value));
    return !close(fd) && n == 2 && clock114_options(raw);
}

/* Linux print_raw_fmt with context-info and trace_nop_print. Require
 * canonical decimal fields and a complete header. No payload fallback. */
static const char *clock114_parse(FILE *f)
{
    unsigned count = 0, headers = 0;
    unsigned long long last = 0;
    char line[256];
    for (unsigned n = 0; fgets(line, sizeof(line), f); ++n) {
        if (n >= CLOCK114_LIMIT + 64 || !strchr(line, '\n') || strstr(line, "LOST"))
            return "raw-line";
        if (!strncmp(line, "# entries-in-buffer/entries-written:", 36)) {
            unsigned have, written;
            if (count || ++headers != 1 ||
                sscanf(line, "# entries-in-buffer/entries-written: %8u/%8u", &have, &written) != 2 ||
                have != ledger114.used || written != have)
                return "raw-header";
        }
        if (*line == '#' || *line == '\n')
            continue;
        if (!headers || count >= ledger114.used)
            return "raw-count";
        typeof(ledger114.rows[0]) *row = &ledger114.rows[count++];
        unsigned tid, cpu, id;
        unsigned long long ns;
        char want[96];
        if (sscanf(line, "%9u %3u %12llu type: %5u", &tid, &cpu, &ns, &id) != 4)
            return "raw-format";
        snprintf(want, sizeof(want), "%u %u %llu type: %u\n", tid, cpu, ns, id);
        if (strcmp(line, want) || tid != (unsigned)row->tid || cpu != (unsigned)row->cpu ||
            id != ledger114.types[row->name].id)
            return "raw-event";
        if (!ns || ns >= 120000000000ULL || (ns + 500) / 1000 != row->us ||
            ns <= last)
            return "raw-time";
        row->ns = last = ns;
    }
    return !ferror(f) && headers == 1 && count == ledger114.used ? NULL : "raw-count";
}

static const char *clock114_read(void)
{
    ledger114.valid = false;
    if (ledger114.failure)
        return ledger114.failure;
    if (!ledger114.used || !clock114_options('0'))
        return "options";
    for (unsigned i = 0; i < ledger114.names; ++i)
        if (!clock114_id(i))
            return "format";
    const char *failure = "raw-enable";
    if (clock114_toggle('1')) {
        FILE *f = fopen(RING "/trace", "r");
        failure = f ? clock114_parse(f) : "raw-open";
        if (f && fclose(f))
            failure = "raw-close";
    }
    /* Restore even after short writes, failed readback or malformed rows. */
    if (!clock114_toggle('0'))
        return "raw-restore";
    ledger114.valid = !failure;
    return failure;
}
#endif
