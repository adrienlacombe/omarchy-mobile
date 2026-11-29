// SPDX-License-Identifier: MIT
#define _GNU_SOURCE
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <linux/magic.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <sys/vfs.h>
#include <sys/xattr.h>
#include <time.h>
#include <unistd.h>

#define COLLECTOR "/grizzly-composer/trace-collector"
#define INSTANCE "/grizzly-composer/tracefs/instances/grizzly_composer"
#define SELINUX_ENFORCE "/grizzly-composer-root/sys/fs/selinux/enforce"
#define EXPORT_DEADLINE 42
#define MAX_LINES 65536
#define MAX_ATTEMPTS 64

struct attempt {
    int tid;
    char path[192];
    long result;
    bool returned;
};

static int log_fd = -1;

static void trace_log(const char *message)
{
    char line[320];
    int count = snprintf(line, sizeof(line), "<6>grizzly-composer-exec: %s\n", message);
    if (log_fd >= 0 && count > 0 && count < (int)sizeof(line))
        (void)write(log_fd, line, (size_t)count);
}

static bool parse_record(char *line, int *tid, char event[40], char **data)
{
    char *cpu = strstr(line, " ["), *dash, *end;
    int offset = 0;
    double timestamp;

    if (!cpu || sscanf(cpu, " [%*d] %*s %lf: %39[^:]: %n",
                       &timestamp, event, &offset) != 2 || !offset)
        return false;
    *data = cpu + offset;
    *cpu = '\0';
    end = strrchr(line, ')');
    if (end)
        *end = '\0';
    dash = strrchr(line, '-');
    if (!dash)
        return false;
    errno = 0;
    long parsed = strtol(dash + 1, &end, 10);
    if (errno || parsed < 1 || parsed > INT_MAX || (*end && !isspace((unsigned char)*end)))
        return false;
    *tid = (int)parsed;
    *dash = '\0';
    char *comm = line;
    while (isspace((unsigned char)*comm))
        comm++;
    end = comm + strlen(comm);
    while (end > comm && isspace((unsigned char)end[-1]))
        *--end = '\0';
    return strcmp(comm, "init") == 0;
}

static bool parse_path(const char *data, char path[192])
{
    const char *field = strstr(data, "filename="), *start, *end;
    if (!field || !(start = strchr(field, '"')) || !(end = strchr(++start, '"')) ||
        start == end || *start != '/' || (size_t)(end - start) >= 192)
        return false;
    const char suffix[] = " (deleted)";
    const char *base_end = end;
    if ((size_t)(end - start) >= sizeof(suffix) - 1 &&
        !memcmp(end - (sizeof(suffix) - 1), suffix, sizeof(suffix) - 1))
        base_end -= sizeof(suffix) - 1;
    for (const char *ch = start; ch < base_end; ch++)
        if (!(isalnum((unsigned char)*ch) || strchr("/_-.+@", *ch)))
            return false;
    if (base_end != end && base_end == start)
        return false;
    memcpy(path, start, (size_t)(end - start));
    path[end - start] = '\0';
    return true;
}

static bool parse_result(const char *data, long *result)
{
    char *end;
    data = strstr(data, "result=");
    if (!data)
        return false;
    data += 7;
    while (isspace((unsigned char)*data))
        data++;
    errno = 0;
    long value;
    if (*data == '-')
        value = strtol(data, &end, 0);
    else
        value = (long)strtoull(data, &end, 0);
    if (errno || data == end || (end[0] && end[0] != '\n'))
        return false;
    *result = value;
    return true;
}

static bool capture(FILE *trace)
{
    struct attempt attempts[MAX_ATTEMPTS] = { 0 };
    char line[1024], report[320];
    unsigned int present = 0, written = 0, headers = 0, records = 0;
    int count = 0, failed = -1;
    for (unsigned int i = 0; fgets(line, sizeof(line), trace); i++) {
        int tid;
        char event[40], *data;
        if (i == MAX_LINES || !strchr(line, '\n') || strstr(line, "LOST EVENTS"))
            goto fail;
        if (line[0] == '#') {
            if (sscanf(line, "# entries-in-buffer/entries-written: %u/%u",
                       &present, &written) == 2)
                headers++;
            continue;
        }
        if (line[0] == '\n')
            continue;
        records++;
        if (!parse_record(line, &tid, event, &data))
            continue;
        if (!strcmp(event, "enter")) {
            if (count < MAX_ATTEMPTS) {
                struct attempt *entry = &attempts[count];
                if (!parse_path(data, entry->path))
                    goto fail;
                entry->tid = tid;
                count++;
            }
        } else if (!strcmp(event, "exit")) {
            for (int j = count - 1; j >= 0; j--) {
                struct attempt *entry = &attempts[j];
                if (entry->tid != tid || entry->returned)
                    continue;
                if (!parse_result(data, &entry->result))
                    goto fail;
                entry->returned = true;
                if (entry->result < 0 && failed < 0)
                    failed = j;
                break;
            }
        } else {
            goto fail;
        }
    }
    if (ferror(trace) || headers != 1 || present != written || records != present)
        goto fail;
    snprintf(report, sizeof(report), "trace intact records=%u init_execs=%d", records, count);
    trace_log(report);
    if (failed < 0) {
        trace_log("no failed init exec in capture window");
        return true;
    }
    snprintf(report, sizeof(report), "first failed init exec tid=%d path=%s ret=%ld",
             attempts[failed].tid, attempts[failed].path, attempts[failed].result);
    trace_log(report);
    return true;
fail:
    return false;
}

static bool export_trace(void)
{
    char domain[64] = { 0 }, enforce;
    struct statfs mount_state;
    int fd = open("/proc/self/attr/current", O_RDONLY | O_CLOEXEC);
    if (fd < 0 || read(fd, domain, sizeof(domain) - 1) < 0) {
        if (fd >= 0) close(fd);
        trace_log("enforcing-context check unavailable");
        return false;
    }
    close(fd);
    if (strcmp(domain, "u:r:init:s0")) {
        trace_log("collector did not enter init context");
        return false;
    }
    /* The collector keeps the pre-chroot root. Stock init's selinuxfs lives
     * under the private RAM root in that view of the mount namespace. */
    fd = open(SELINUX_ENFORCE, O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
    if (fd < 0) {
        trace_log("private SELinux enforcing path unavailable");
        return false;
    }
    if (fstatfs(fd, &mount_state) < 0 || mount_state.f_type != SELINUX_MAGIC ||
        read(fd, &enforce, 1) != 1 || enforce != '1') {
        close(fd);
        trace_log("private SELinux enforcing check failed");
        return false;
    }
    close(fd);
    fd = open(INSTANCE "/tracing_on", O_WRONLY | O_CLOEXEC);
    if (fd < 0 || write(fd, "0\n", 2) != 2) {
        if (fd >= 0) close(fd);
        trace_log("trace stop failed");
        return false;
    }
    close(fd);
    FILE *trace = fopen(INSTANCE "/trace", "r");
    bool intact = trace && capture(trace);
    if (trace)
        fclose(trace);
    if (!intact) {
        trace_log("trace capture lost events or could not parse init exec");
        return false;
    }
    return true;
}

int main(int argc, char **argv)
{
    struct stat st;
#ifdef TRACE_REPLAY
    if (argc == 3 && !strcmp(argv[1], "replay")) {
        FILE *source = fopen(argv[2], "r");
        log_fd = STDOUT_FILENO;
        bool intact = source && capture(source);
        if (source)
            fclose(source);
        return intact ? EXIT_SUCCESS : EXIT_FAILURE;
    }
#endif
    if (argc == 3 && !strcmp(argv[1], "export")) {
        char *end;
        errno = 0;
        long fd = strtol(argv[2], &end, 10);
        if (errno || *end || fd < 3 || fd > INT_MAX ||
            fstat((int)fd, &st) < 0 || !S_ISCHR(st.st_mode) ||
            major(st.st_rdev) != 1 || minor(st.st_rdev) != 11)
            return EXIT_FAILURE;
        log_fd = (int)fd;
        return export_trace() ? EXIT_SUCCESS : EXIT_FAILURE;
    }
    if (argc != 2 || strcmp(argv[1], "start") ||
        lstat(COLLECTOR, &st) < 0 || !S_ISREG(st.st_mode) || st.st_uid != 0 ||
        (st.st_mode & (S_IWGRP | S_IWOTH)))
        return EXIT_FAILURE;
    struct timespec now, deadline = { .tv_sec = EXPORT_DEADLINE };
    if (clock_gettime(CLOCK_BOOTTIME, &now) < 0 || now.tv_sec >= EXPORT_DEADLINE - 2)
        return EXIT_FAILURE;
    log_fd = open("/dev/kmsg", O_WRONLY | O_NOFOLLOW);
    if (log_fd < 3)
        return EXIT_FAILURE;
    pid_t child = fork();
    if (child < 0)
        return EXIT_FAILURE;
    if (child > 0)
        return EXIT_SUCCESS;
    if (setsid() < 0 || clock_nanosleep(CLOCK_BOOTTIME, TIMER_ABSTIME, &deadline, NULL)) {
        trace_log("collector deadline could not be reached");
        return EXIT_FAILURE;
    }
    static const char init_label[] = "u:object_r:init_exec:s0";
    if (lsetxattr(COLLECTOR, "security.selinux", init_label, sizeof(init_label), 0) < 0) {
        trace_log("collector transition preparation failed");
        return EXIT_FAILURE;
    }
    char fd_string[32];
    snprintf(fd_string, sizeof(fd_string), "%d", log_fd);
    char *const export_argv[] = { COLLECTOR, "export", fd_string, NULL };
    execv(COLLECTOR, export_argv);
    trace_log("collector transition exec failed");
    return EXIT_FAILURE;
}
