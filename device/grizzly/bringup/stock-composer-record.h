// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#define DISPLAY_IRQ_NAME "f600000.dc9x00:dpu_be@80000"
#define MAX_LINES 131072
#define MAX_CPUS 128
#define MAX_THREADS 64
#define MAX_MODES 128
#define FRAME_START 1
#define ATOMIC_TEST_ONLY 0x100
#define ATOMIC_ALLOW_MODESET 0x400

struct record {
    int cpu, tid, tgid;
    bool idle_prefix, exact_tid;
    double time;
    char event[40];
    const char *data;
};

struct fence {
    unsigned long long context, sequence;
    char timeline[56];
};

static bool parse_record(char *line, struct record *r)
{
    char *cpu = strstr(line, " ["), *tgid_end, *tgid, *tid, event[40];
    int payload = 0;

    if (!cpu || sscanf(cpu, " [%3d] %*s %lf: %39[^:]: %n",
                       &r->cpu, &r->time, event, &payload) != 3 || !payload ||
        r->cpu < 0 || r->cpu >= MAX_CPUS)
        return false;
    strcpy(r->event, event);
    r->data = cpu + payload;
    *cpu = '\0';
    /* Match the complete ftrace task fields before splitting them. A
     * numeric prefix or a failed TGID conversion cannot establish idle. */
    r->idle_prefix = !strcmp(line, "          <idle>-0       (-------)");
    tgid_end = strrchr(line, ')');
    tgid = strrchr(line, '(');
    if (!tgid || !tgid_end || tgid >= tgid_end)
        return false;
    r->tgid = 0;
    (void)sscanf(tgid + 1, "%d", &r->tgid);
    *tgid = '\0';
    tid = strrchr(line, '-');
    if (!tid || sscanf(tid + 1, "%d", &r->tid) != 1 || r->tid < 0)
        return false;
    /* Extra requirement for comparing numeric IDs across event families.
     * Keep the existing record acceptance and idle checks independent. */
    const char *number = tid + 1;
    size_t n = strspn(number, "0123456789");
    r->exact_tid = n && (n == 1 || *number != '0') &&
                   (n < 10 || (n == 10 && strncmp(number, "2147483647", 10) <= 0)) &&
                   number + n + strspn(number + n, " ") == tgid;
    return true;
}

static bool parse_fence(const char *data, struct fence *fence)
{
    char driver[24];
    int bytes = 0;
    int crtc;

    return sscanf(data, "driver=%23s timeline=%55s context=%llu seqno=%llu",
                  driver, fence->timeline, &fence->context, &fence->sequence) == 4 &&
           !strcmp(driver, "vs-drm") &&
           sscanf(fence->timeline, "CRTC:%d-Out_ctrl0%n", &crtc, &bytes) == 1 &&
           bytes > 0 && !fence->timeline[bytes] && crtc >= 0;
}
