// SPDX-License-Identifier: MIT
// D1 trace_pipe reader. The caller supplies a private tracefs instance as cwd.
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static int output, live, started, ended;
static unsigned leaf, sequence, rows;
static char batch[870], line[1024];
static size_t used, partial;

static int flush(const char *state)
{
    char msg[960];
    int n = snprintf(msg, sizeof(msg), "<6>UFS65 %u %s %u %s\n",
                     ++sequence, state, rows, batch);
    if (sequence > 9 || n < 0 || (size_t)n >= sizeof(msg) ||
        write(output, msg, n) != n)
        return -1;
    used = 0;
    batch[0] = 0;
    return 0;
}

// Only the named numeric fields in the private event definitions can escape.
// Omit the task prefix, kprobe location, raw symbols and device strings.
static int numeric(char *s)
{
    static const char *const keys[] = {
        "irq", "budget", "status", "enable", "pending", "handled",
        "cmd", "arg1", "arg2", "arg3", "ret", NULL
    };
    for (char *p = s; *p;) {
        char *eq = strchr(p, '=');
        if (!eq) return 0;
        unsigned i = 0;
        while (keys[i] && (strlen(keys[i]) != (size_t)(eq-p) ||
               strncmp(keys[i], p, eq-p))) i++;
        if (!keys[i]) return 0;
        p = eq + 1;
        const char *digits = "0123456789";
        if (!strncmp(p, "0x", 2)) {
            p += 2;
            digits = "0123456789abcdefABCDEF";
        } else if (*p == '-') p++;
        size_t n = strspn(p, digits);
        if (!n || n > 10) return 0;
        p += n;
        if (*p && *p++ != ' ') return 0;
    }
    return 1;
}

static int record(char *s)
{
    static const char *const events[] = {
        "wl_begin", "wl_end", "power_call", "power_join", "suspend_call",
        "suspend_ret", "uic_dispatch", "uic_sent", "uic_expired",
        "uic_wait_lock", "uic_clear", "uic_cleared", "uic_read_result",
        "uic_enter", "uic_before_is", "uic_first_is", "uic_irq",
        "uic_before_ack", "uic_after_ack", "uic_lock", "uic_locked",
        "uic_present", "uic_absent", "uic_reply", "uic_exit", NULL
    };
    unsigned cpu, sec, us, irq, hw;
    char name[32], clean[64], row[192];
    int offset = 0;
    char *start = strstr(s, " [");
    if (start) start++;
    if (strstr(s, "LOST EVENTS") || !start ||
        sscanf(start, "[%3u] %*s %u.%6u: %31[a-z_]: %n",
               &cpu, &sec, &us, name, &offset) != 4 || !offset)
        return -1;
    char *body = start + offset;
    if (!strcmp(name, "tracing_mark_write")) {
        if (live || strcmp(body, "grizzly65")) return -1;
        live = 1;
        snprintf(clean, sizeof(clean), "irq=%u", leaf);
        body = clean;
    } else {
        if (!strcmp(name, "wl_begin")) {
            if (!live || started) return -1;
            started = 1;
        }
        if (!started) return 0;
        if (!strcmp(name, "gia_irq_handler_entry") || !strcmp(name, "gia_irq_handler_exit")) {
            char *v = strstr(body, "virq="), *h = strstr(body, "hwirq=");
            if (!v || !h || !strstr(body, "3c272040") ||
                sscanf(v, "virq=%u", &irq) != 1 || !irq ||
                sscanf(h, "hwirq=%u", &hw) != 1 || hw != 410) return -1;
            snprintf(clean, sizeof(clean), "virq=%u", irq);
            body = clean;
        } else if (!strcmp(name, "irq_handler_entry")) {
            if (sscanf(body, "irq=%u", &irq) != 1 || irq != leaf ||
                !strstr(body, " name=ufshcd")) return -1;
            snprintf(clean, sizeof(clean), "irq=%u", irq);
            body = clean;
        } else {
            unsigned i = 0;
            while (events[i] && strcmp(events[i], name)) i++;
            if (!events[i] || *body != '(' || !(body = strchr(body, ')'))) return -1;
            body++;
            while (*body == ' ') body++;
            if (!numeric(body) || (!*body && strncmp(name, "wl_", 3))) return -1;
            if (!strcmp(name, "wl_end")) ended = 1;
        }
    }
    int n = snprintf(row, sizeof(row), "%u.%06u/%u %s %s|", sec, us, cpu, name, body);
    if (n <= 0 || (size_t)n >= sizeof(row)) return -1;
    if (used + n >= sizeof(batch) && flush("data")) return -1;
    memcpy(batch + used, row, n + 1);
    used += n;
    rows++;
    if (!started) return flush("live");
    if (!strcmp(name, "uic_expired") || !strcmp(name, "wl_end") ||
        (!strcmp(name, "uic_sent") && strstr(body, "arg1=0xd0850000")))
        return flush("data");
    return 0;
}

static int consume(const char *buf, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        if (!buf[i] || partial == sizeof(line)-1) return -1;
        if (buf[i] == '\n') {
            line[partial] = 0;
            partial = 0;
            if (record(line)) return -1;
        } else line[partial++] = buf[i];
    }
    return 0;
}

#ifndef REPLAY
// Startup probes have already been removed. A missing profile or missed
// kprobe makes the terminal record inconclusive even with an intact pipe.
static int check_profile(int fd)
{
    char data[8192], name[80];
    ssize_t n = read(fd, data, sizeof(data)-1);
    if (n <= 0 || (size_t)n == sizeof(data)-1) return -1;
    data[n] = 0;
    unsigned count = 0, hits, missed;
    for (char *p = strtok(data, "\n"); p; p = strtok(NULL, "\n")) {
        if (sscanf(p, "%79s %u %u", name, &hits, &missed) != 3 || missed) return -1;
        count++;
    }
    return count == 25 ? 0 : -1;
}

static int collect(void)
{
    struct pollfd pipe = { .fd = open("trace_pipe", O_RDONLY | O_NONBLOCK), .events = POLLIN };
    int profile = open("../../kprobe_profile", O_RDONLY);
    int marker = open("trace_marker", O_WRONLY);
    if (profile < 0 || pipe.fd < 0 || marker < 0 || write(marker, "grizzly65", 9) != 9) return -1;
    close(marker);
    for (;;) {
        struct timespec now;
        if (clock_gettime(CLOCK_BOOTTIME, &now) || now.tv_sec >= 123 ||
            (!live && now.tv_sec >= 120)) return -1;
        int ready = poll(&pipe, 1, ended ? 2 : 20);
        if (ready < 0 && errno == EINTR) continue;
        if (ready < 0 || (pipe.revents & (POLLERR | POLLHUP | POLLNVAL))) return -1;
        if (!ready) {
            if (ended) return partial ? -1 : check_profile(profile);
            continue;
        }
        char buf[4096];
        ssize_t n = read(pipe.fd, buf, sizeof(buf));
        if (n < 0 && (errno == EAGAIN || errno == EINTR)) continue;
        if (n <= 0 || consume(buf, n)) return -1;
    }
}
#endif

int main(int argc, char **argv)
{
    if (argc != 2 || sscanf(argv[1], "%u", &leaf) != 1 || !leaf) return 1;
#ifdef REPLAY
    output = STDOUT_FILENO;
    char buf[37];
    ssize_t n;
    while ((n = read(STDIN_FILENO, buf, sizeof(buf))) > 0)
        if (consume(buf, n)) break;
    int bad = n || partial || !ended;
#else
    output = open("/dev/kmsg", O_WRONLY | O_NONBLOCK);
    if (output < 0) return 1;
    int bad = collect();
#endif
    // "end" is a transport boundary only. Check the event chain separately.
    return flush(bad ? "incomplete" : "end") || bad;
}
