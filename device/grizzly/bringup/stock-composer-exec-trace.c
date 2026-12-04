// SPDX-License-Identifier: MIT
#define _GNU_SOURCE
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <linux/magic.h>
#include <sched.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/sysmacros.h>
#include <sys/wait.h>
#include <sys/vfs.h>
#include <sys/xattr.h>
#include <time.h>
#include <unistd.h>

#define COLLECTOR "/grizzly-composer/trace-collector"
#define INSTANCE "/grizzly-composer/tracefs/instances/grizzly_composer"
#define SELINUX_ENFORCE "/grizzly-composer-root/sys/fs/selinux/enforce"
#define RAM_ROOT "/grizzly-composer-root"
#define LATE_USB_MARKER "/grizzly-inventory/ram-composer-late-usb"
/* Only the v19-observed complete scan of two current-namespace FDs permits
 * this read-only fallback. It never guesses that a missing FD is default. */
#define PID1_CURRENT_ONLY (-2)
#define EXPORT_DEADLINE 42
#define LATE_USB_EXPORT_DEADLINE 114
#define MAX_LINES 262144
#define MAX_ATTEMPTS 64
#define MAX_TARGET_ATTEMPTS 64
#define MAX_AVC_CALLS 16
#define MAX_PARENT_QUERIES 4
#define MAX_SETNS_EVENTS 64

struct stage_result {
    unsigned int count;
    long first_result;
};

struct avc_call {
    unsigned int ssid, tsid, tclass, requested;
    long result;
    bool returned;
};

struct transition_args {
    unsigned int ssid, tsid, tclass;
};

struct sidtab_sample {
    unsigned int sid, count, user, role, type, len;
    int tid;
    bool conflict, tid_conflict;
};

struct setns_event {
    int tid;
    unsigned int fd, nstype, before, after;
    unsigned int switch_count, switch_seen;
    long result;
    unsigned int record;
    bool returned;
};

struct parent_query {
    struct transition_args args;
    char source[96], target[96];
};

struct attempt {
    int tid;
    unsigned int enter_record;
    char path[192];
    long result;
    bool returned;
    char main_path[192];
    long main_result;
    unsigned int main_opens;
    bool main_pending;
    bool main_returned;
    struct stage_result creds;
    unsigned int file_samples, file_dev;
    unsigned long long file_ino, file_magic, file_size;
    bool file_conflict;
    unsigned int mount_samples, mount_id, mount_ns;
    bool mount_conflict, mount_invalid;
    struct stage_result selinux;
    struct stage_result transition;
    struct transition_args kernel_transition;
    unsigned int kernel_transition_count;
    struct parent_query parent_queries[MAX_PARENT_QUERIES];
    unsigned int parent_query_count;
    struct stage_result nnp;
    struct stage_result avc;
    struct avc_call avc_calls[MAX_AVC_CALLS];
    unsigned int avc_call_count;
    bool avc_overflow, avc_unpaired;
    struct stage_result check;
    struct stage_result file_creds;
    char interpreter[192];
    long interpreter_result;
    unsigned int interpreter_opens;
    bool interpreter_pending;
    bool interpreter_returned;
};

static bool stock_init_path(const char *path)
{
    const char suffix[] = "/system/bin/init";
    size_t length = strlen(path), suffix_length = sizeof(suffix) - 1;
    return length >= suffix_length &&
           !strcmp(path + length - suffix_length, suffix);
}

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
    return strcmp(comm, "init") == 0 || !strcmp(event, "sid_context") ||
           !strcmp(event, "sidtab_context");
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
    if (errno || data == end || (*end && !isspace((unsigned char)*end)))
        return false;
    *result = value;
    return true;
}

static bool parse_uint_field(const char *data, const char *name, unsigned int *value)
{
    const char *field = strstr(data, name);
    char *end;
    unsigned long parsed;
    if (!field)
        return false;
    field += strlen(name);
    errno = 0;
    parsed = strtoul(field, &end, 0);
    if (errno || field == end || parsed > UINT_MAX ||
        (*end && !isspace((unsigned char)*end)))
        return false;
    *value = (unsigned int)parsed;
    return true;
}

static bool parse_ull_field(const char *data, const char *name,
                            unsigned long long *value)
{
    const char *field = strstr(data, name);
    char *end;
    if (!field)
        return false;
    field += strlen(name);
    errno = 0;
    unsigned long long parsed = strtoull(field, &end, 0);
    if (errno || field == end || (*end && !isspace((unsigned char)*end)))
        return false;
    *value = parsed;
    return true;
}

static bool parse_context(const char *data, char context[96])
{
    const char *field = strstr(data, "context="), *start, *end;
    if (!field || !(start = strchr(field, '"')) ||
        !(end = strchr(++start, '"')) || start == end ||
        (size_t)(end - start) >= 96 || strncmp(start, "u:", 2))
        return false;
    for (const char *ch = start; ch < end; ch++)
        if (!(isalnum((unsigned char)*ch) || *ch == ':' || *ch == '_'))
            return false;
    memcpy(context, start, (size_t)(end - start));
    context[end - start] = '\0';
    return true;
}

static bool capture(FILE *trace)
{
    struct attempt attempts[MAX_ATTEMPTS] = { 0 };
    struct attempt target[MAX_TARGET_ATTEMPTS] = { 0 };
    struct parent_query parent_queries[MAX_PARENT_QUERIES] = { 0 };
    char parent_contexts[2][96] = { 0 };
    char sid29_context[96] = { 0 };
    unsigned int parent_context_count = 0;
    unsigned int parent_query_count = 0;
    unsigned int sid29_count = 0;
    bool sid29_conflict = false;
    struct sidtab_sample sidtab[] = { { .sid = 29 }, { .sid = 618 } };
    struct setns_event setns_events[MAX_SETNS_EVENTS] = { 0 };
    unsigned int setns_count = 0;
    char line[1024], report[320];
    unsigned int present = 0, written = 0, headers = 0, records = 0;
    int count = 0, failed = -1, target_count = 0, target_failed = -1;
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
        if (!strcmp(event, "setns_enter")) {
            unsigned int fd, nstype;
            if (!parse_uint_field(data, "fd=", &fd) ||
                !parse_uint_field(data, "nstype=", &nstype) ||
                fd > INT_MAX || setns_count == MAX_SETNS_EVENTS)
                goto fail;
            setns_events[setns_count++] = (struct setns_event) {
                .tid = tid, .fd = fd, .nstype = nstype,
                .record = records
            };
        } else if (!strcmp(event, "ns_switch_seen")) {
            for (int j = (int)setns_count - 1; j >= 0; j--) {
                struct setns_event *entry = &setns_events[j];
                if (entry->tid == tid && !entry->returned) {
                    entry->switch_seen++;
                    break;
                }
            }
        } else if (!strcmp(event, "ns_switch")) {
            unsigned int before, after;
            if (!parse_uint_field(data, "before=", &before) ||
                !parse_uint_field(data, "after=", &after))
                goto fail;
            /* The same kernel helper also runs outside setns. Attribute
             * only a call inside this TID's open syscall interval. */
            for (int j = (int)setns_count - 1; j >= 0; j--) {
                struct setns_event *entry = &setns_events[j];
                if (entry->tid != tid || entry->returned)
                    continue;
                if (!entry->switch_count) {
                    entry->before = before;
                    entry->after = after;
                }
                entry->switch_count++;
                break;
            }
        } else if (!strcmp(event, "setns_result")) {
            long result;
            if (!parse_result(data, &result))
                goto fail;
            int open = -1;
            for (int j = (int)setns_count - 1; j >= 0; j--)
                if (setns_events[j].tid == tid && !setns_events[j].returned) {
                    open = j;
                    break;
                }
            if (open < 0)
                goto fail;
            setns_events[open].result = result;
            setns_events[open].returned = true;
        } else if (!strcmp(event, "sid_context")) {
            char context[96];
            unsigned int sid;
            long result;
            if (!parse_uint_field(data, "sid=", &sid) || sid != 29 ||
                !parse_result(data, &result) || result ||
                !parse_context(data, context))
                goto fail;
            if (!sid29_count)
                strcpy(sid29_context, context);
            else if (strcmp(sid29_context, context))
                sid29_conflict = true;
            sid29_count++;
        } else if (!strcmp(event, "sidtab_context")) {
            unsigned int user, role, type, len, sid;
            long result;
            if (!parse_uint_field(data, "user=", &user) ||
                !parse_uint_field(data, "role=", &role) ||
                !parse_uint_field(data, "type=", &type) ||
                !parse_uint_field(data, "len=", &len) ||
                !parse_uint_field(data, "sid=", &sid) ||
                (sid != 29 && sid != 618) ||
                !parse_result(data, &result) || result)
                goto fail;
            struct sidtab_sample *sample = &sidtab[sid == 29 ? 0 : 1];
            if (!sample->count) {
                sample->user = user;
                sample->role = role;
                sample->type = type;
                sample->len = len;
                sample->tid = tid;
            } else {
                if (sample->user != user || sample->role != role ||
                    sample->type != type || sample->len != len)
                    sample->conflict = true;
                if (sample->tid != tid)
                    sample->tid_conflict = true;
            }
            sample->count++;
        } else if (!strcmp(event, "parent_context")) {
            char context[96];
            if (tid != 1)
                continue;
            if (!parse_context(data, context))
                goto fail;
            if (parent_context_count == 2) {
                memcpy(parent_contexts[0], parent_contexts[1], sizeof(parent_contexts[0]));
                parent_context_count--;
            }
            strcpy(parent_contexts[parent_context_count++], context);
        } else if (!strcmp(event, "parent_transition")) {
            struct transition_args query;
            if (!parse_uint_field(data, "ssid=", &query.ssid) ||
                !parse_uint_field(data, "tsid=", &query.tsid) ||
                !parse_uint_field(data, "tclass=", &query.tclass) ||
                !query.ssid || !query.tsid || !query.tclass ||
                query.tclass > 0xffff)
                goto fail;
            /* PID 1 computes the service context before forking. Other
             * init children must not be mistaken for that parent query. */
            if (tid == 1) {
                if (parent_query_count == MAX_PARENT_QUERIES) {
                    memmove(parent_queries, parent_queries + 1,
                            sizeof(parent_queries[0]) * (MAX_PARENT_QUERIES - 1));
                    parent_query_count--;
                }
                struct parent_query *entry = &parent_queries[parent_query_count++];
                memset(entry, 0, sizeof(*entry));
                entry->args = query;
                if (parent_context_count == 2) {
                    strcpy(entry->source, parent_contexts[0]);
                    strcpy(entry->target, parent_contexts[1]);
                }
                parent_context_count = 0;
            }
        } else if (!strcmp(event, "enter")) {
            char path[192];
            if (!parse_path(data, path))
                goto fail;
            if (count < MAX_ATTEMPTS) {
                struct attempt *entry = &attempts[count];
                strcpy(entry->path, path);
                entry->tid = tid;
                entry->enter_record = records;
                memcpy(entry->parent_queries, parent_queries, sizeof(parent_queries));
                entry->parent_query_count = parent_query_count;
                count++;
            }
            if (stock_init_path(path) && target_count < MAX_TARGET_ATTEMPTS) {
                struct attempt *entry = &target[target_count++];
                strcpy(entry->path, path);
                entry->tid = tid;
            }
        } else if (!strcmp(event, "exit")) {
            long result;
            if (!parse_result(data, &result))
                goto fail;
            for (int j = count - 1; j >= 0; j--) {
                struct attempt *entry = &attempts[j];
                if (entry->tid != tid || entry->returned)
                    continue;
                entry->result = result;
                entry->returned = true;
                if (entry->result < 0 && failed < 0)
                    failed = j;
                break;
            }
            for (int j = target_count - 1; j >= 0; j--) {
                struct attempt *entry = &target[j];
                if (entry->tid != tid || entry->returned)
                    continue;
                entry->result = result;
                entry->returned = true;
                if (result < 0 && target_failed < 0)
                    target_failed = j;
                break;
            }
        } else if (!strcmp(event, "main_enter")) {
            for (int j = count - 1; j >= 0; j--) {
                struct attempt *entry = &attempts[j];
                if (entry->tid != tid || entry->returned)
                    continue;
                entry->main_opens++;
                if (entry->main_opens == 1) {
                    if (!parse_path(data, entry->main_path))
                        goto fail;
                    entry->main_pending = true;
                }
                break;
            }
        } else if (!strcmp(event, "main_exit")) {
            for (int j = count - 1; j >= 0; j--) {
                struct attempt *entry = &attempts[j];
                if (entry->tid != tid || entry->returned || !entry->main_pending)
                    continue;
                if (!parse_result(data, &entry->main_result))
                    goto fail;
                entry->main_pending = false;
                entry->main_returned = true;
                break;
            }
        } else if (!strcmp(event, "creds_file")) {
            unsigned int dev;
            unsigned long long ino, magic, size;
            if (!parse_uint_field(data, "dev=", &dev) ||
                !parse_ull_field(data, "ino=", &ino) || !ino ||
                !parse_ull_field(data, "magic=", &magic) || !magic ||
                !parse_ull_field(data, "size=", &size) || !size)
                goto fail;
            for (int j = count - 1; j >= 0; j--) {
                struct attempt *entry = &attempts[j];
                if (entry->tid != tid || entry->returned)
                    continue;
                if (!entry->file_samples) {
                    entry->file_dev = dev;
                    entry->file_ino = ino;
                    entry->file_magic = magic;
                    entry->file_size = size;
                } else if (entry->file_dev != dev ||
                           entry->file_ino != ino || entry->file_magic != magic ||
                           entry->file_size != size) {
                    entry->file_conflict = true;
                }
                entry->file_samples++;
                break;
            }
        } else if (!strcmp(event, "creds_mount")) {
            unsigned int id, ns;
            bool valid = parse_uint_field(data, "id=", &id) && id &&
                         parse_uint_field(data, "ns=", &ns) && ns;
            for (int j = count - 1; j >= 0; j--) {
                struct attempt *entry = &attempts[j];
                if (entry->tid != tid || entry->returned)
                    continue;
                if (!valid)
                    entry->mount_invalid = true;
                else if (!entry->mount_samples) {
                    entry->mount_id = id;
                    entry->mount_ns = ns;
                } else if (entry->mount_id != id || entry->mount_ns != ns) {
                    entry->mount_conflict = true;
                }
                entry->mount_samples++;
                break;
            }
        } else if (!strcmp(event, "kernel_transition")) {
            struct transition_args query;
            if (!parse_uint_field(data, "ssid=", &query.ssid) ||
                !parse_uint_field(data, "tsid=", &query.tsid) ||
                !parse_uint_field(data, "tclass=", &query.tclass) ||
                !query.ssid || !query.tsid || !query.tclass ||
                query.tclass > 0xffff)
                goto fail;
            for (int j = count - 1; j >= 0; j--) {
                struct attempt *entry = &attempts[j];
                if (entry->tid != tid || entry->returned)
                    continue;
                if (!entry->kernel_transition_count)
                    entry->kernel_transition = query;
                entry->kernel_transition_count++;
                break;
            }
        } else if (!strcmp(event, "avc_args")) {
            for (int j = count - 1; j >= 0; j--) {
                struct attempt *entry = &attempts[j];
                if (entry->tid != tid || entry->returned)
                    continue;
                if (entry->avc_call_count == MAX_AVC_CALLS) {
                    entry->avc_overflow = true;
                    break;
                }
                struct avc_call *call = &entry->avc_calls[entry->avc_call_count++];
                if (!parse_uint_field(data, "ssid=", &call->ssid) ||
                    !parse_uint_field(data, "tsid=", &call->tsid) ||
                    !parse_uint_field(data, "tclass=", &call->tclass) ||
                    !parse_uint_field(data, "requested=", &call->requested) ||
                    !call->ssid || !call->tsid ||
                    !call->tclass || call->tclass > 0xffff || !call->requested)
                    goto fail;
                break;
            }
        } else if (!strcmp(event, "creds_result") ||
                   !strcmp(event, "selinux_result") ||
                   !strcmp(event, "transition_result") ||
                   !strcmp(event, "nnp_result") ||
                   !strcmp(event, "avc_result") ||
                   !strcmp(event, "check_result") ||
                   !strcmp(event, "file_creds_result")) {
            long result;
            if (!parse_result(data, &result))
                goto fail;
            for (int j = count - 1; j >= 0; j--) {
                struct attempt *entry = &attempts[j];
                struct stage_result *stage;
                if (entry->tid != tid || entry->returned)
                    continue;
                stage = !strcmp(event, "creds_result") ? &entry->creds :
                        !strcmp(event, "selinux_result") ? &entry->selinux :
                        !strcmp(event, "transition_result") ? &entry->transition :
                        !strcmp(event, "nnp_result") ? &entry->nnp :
                        !strcmp(event, "avc_result") ? &entry->avc :
                        !strcmp(event, "check_result") ? &entry->check :
                        &entry->file_creds;
                if (!stage->count)
                    stage->first_result = result;
                stage->count++;
                if (result < 0)
                    stage->first_result = result;
                if (!strcmp(event, "avc_result")) {
                    bool paired = false;
                    for (int k = (int)entry->avc_call_count - 1; k >= 0; k--) {
                        if (entry->avc_calls[k].returned)
                            continue;
                        entry->avc_calls[k].result = result;
                        entry->avc_calls[k].returned = true;
                        paired = true;
                        break;
                    }
                    if (!paired)
                        entry->avc_unpaired = true;
                }
                break;
            }
        } else if (!strcmp(event, "interpreter_enter")) {
            for (int j = count - 1; j >= 0; j--) {
                struct attempt *entry = &attempts[j];
                if (entry->tid != tid || entry->returned)
                    continue;
                entry->interpreter_opens++;
                if (entry->interpreter_opens == 1) {
                    if (!parse_path(data, entry->interpreter))
                        goto fail;
                    entry->interpreter_pending = true;
                }
                break;
            }
            for (int j = target_count - 1; j >= 0; j--) {
                struct attempt *entry = &target[j];
                if (entry->tid != tid || entry->returned)
                    continue;
                entry->interpreter_opens++;
                if (entry->interpreter_opens == 1) {
                    if (!parse_path(data, entry->interpreter))
                        goto fail;
                    entry->interpreter_pending = true;
                }
                break;
            }
        } else if (!strcmp(event, "interpreter_exit")) {
            for (int j = count - 1; j >= 0; j--) {
                struct attempt *entry = &attempts[j];
                if (entry->tid != tid || entry->returned || !entry->interpreter_pending)
                    continue;
                if (!parse_result(data, &entry->interpreter_result))
                    goto fail;
                entry->interpreter_pending = false;
                entry->interpreter_returned = true;
                break;
            }
            for (int j = target_count - 1; j >= 0; j--) {
                struct attempt *entry = &target[j];
                if (entry->tid != tid || entry->returned || !entry->interpreter_pending)
                    continue;
                if (!parse_result(data, &entry->interpreter_result))
                    goto fail;
                entry->interpreter_pending = false;
                entry->interpreter_returned = true;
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
    for (unsigned int i = 0; i < sizeof(sidtab) / sizeof(sidtab[0]); i++) {
        const struct sidtab_sample *sample = &sidtab[i];
        bool valid = sample->count && !sample->conflict && !sample->len &&
                     sample->user && sample->role && sample->type;
        bool single_tid = sample->count && !sample->tid_conflict;
        snprintf(report, sizeof(report),
                 "SID %u sidtab count=%u user=%u role=%u type=%u len=%u consistent=%d tid=%d single_tid=%d first_failed_tid_match=%d",
                 sample->sid, sample->count, valid ? sample->user : 0,
                 valid ? sample->role : 0, valid ? sample->type : 0,
                 sample->count ? sample->len : 0, !sample->conflict,
                 single_tid ? sample->tid : 0, single_tid,
                 failed >= 0 && single_tid && sample->tid == attempts[failed].tid);
        trace_log(report);
    }
    snprintf(report, sizeof(report),
             "SID 29 conversion count=%u context=%s consistent=%d",
             sid29_count,
             sid29_count && !sid29_conflict ? sid29_context : "unavailable",
             !sid29_conflict);
    trace_log(report);
    if (failed < 0) {
        trace_log("no failed init exec in capture window");
    } else {
        struct attempt *entry = &attempts[failed];
        snprintf(report, sizeof(report), "first failed init exec tid=%d path=%s ret=%ld",
                 entry->tid, entry->path, entry->result);
        trace_log(report);
        unsigned int matching_setns = 0;
        long first_setns_result = 0;
        unsigned int first_setns_fd = 0, first_setns_type = 0;
        unsigned int first_ns_before = 0, first_ns_after = 0, first_switch_count = 0;
        unsigned int first_switch_seen = 0;
        bool mount_switch = false;
        for (unsigned int i = 0; i < setns_count; i++) {
            if (setns_events[i].tid != entry->tid ||
                setns_events[i].record >= entry->enter_record ||
                !setns_events[i].returned)
                continue;
            if (!matching_setns) {
                first_setns_result = setns_events[i].result;
                first_setns_fd = setns_events[i].fd;
                first_setns_type = setns_events[i].nstype;
                first_ns_before = setns_events[i].before;
                first_ns_after = setns_events[i].after;
                first_switch_count = setns_events[i].switch_count;
                first_switch_seen = setns_events[i].switch_seen;
            }
            if (!setns_events[i].result && setns_events[i].nstype == CLONE_NEWNS)
                mount_switch = true;
            matching_setns++;
        }
        snprintf(report, sizeof(report),
                 "first failed init pre-exec setns calls=%u first_fd=%u first_nstype=0x%x first_result=%ld mount_switch=%d",
                 matching_setns, first_setns_fd, first_setns_type,
                 first_setns_result, mount_switch);
        trace_log(report);
        snprintf(report, sizeof(report),
                 "first failed init namespace before=%u after=%u switch_count=%u switch_seen=%u available=%d changed=%d",
                 first_ns_before, first_ns_after, first_switch_count, first_switch_seen,
                 matching_setns && !first_setns_result && first_switch_count == 1 &&
                 first_ns_before && first_ns_after,
                 matching_setns && !first_setns_result && first_switch_count == 1 && first_ns_before &&
                 first_ns_after && first_ns_before != first_ns_after);
        trace_log(report);
        snprintf(report, sizeof(report),
                 "first failed init executable identity samples=%u consistent=%d dev=0x%x ino=%llu fs_magic=0x%llx size=%llu",
                 entry->file_samples, !entry->file_conflict,
                 entry->file_samples && !entry->file_conflict ? entry->file_dev : 0,
                 entry->file_samples && !entry->file_conflict ? entry->file_ino : 0ULL,
                 entry->file_samples && !entry->file_conflict ? entry->file_magic : 0ULL,
                 entry->file_samples && !entry->file_conflict ? entry->file_size : 0ULL);
        trace_log(report);
        bool mount_available = entry->mount_samples && !entry->mount_conflict &&
                               !entry->mount_invalid && entry->mount_id && entry->mount_ns;
        snprintf(report, sizeof(report),
                 "first failed init executable mount samples=%u available=%d id=%u namespace=%u",
                 entry->mount_samples, mount_available,
                 mount_available ? entry->mount_id : 0,
                 mount_available ? entry->mount_ns : 0);
        trace_log(report);
        snprintf(report, sizeof(report),
                 "first failed init default transition count=%u ssid=%u tsid=%u tclass=%u paired=%d",
                 entry->kernel_transition_count,
                 entry->kernel_transition.ssid, entry->kernel_transition.tsid,
                 entry->kernel_transition.tclass,
                 entry->kernel_transition_count == 1 && entry->transition.count == 1);
        trace_log(report);
        snprintf(report, sizeof(report),
                 "first failed init preceding PID1 transition queries=%u (newest last; service association unproven)",
                 entry->parent_query_count);
        trace_log(report);
        for (unsigned int i = 0; i < entry->parent_query_count; i++) {
            const struct parent_query *query = &entry->parent_queries[i];
            snprintf(report, sizeof(report),
                     "first failed init preceding PID1 query %u ssid=%u tsid=%u tclass=%u",
                     i + 1, query->args.ssid, query->args.tsid, query->args.tclass);
            trace_log(report);
            snprintf(report, sizeof(report),
                     "first failed init preceding PID1 context %u source=%s target=%s",
                     i + 1, query->source[0] ? query->source : "unavailable",
                     query->target[0] ? query->target : "unavailable");
            trace_log(report);
        }
        if (entry->main_returned) {
            if (entry->main_result >= -4095 && entry->main_result < 0)
                snprintf(report, sizeof(report), "first failed init executable open path=%s errno=%ld",
                         entry->main_path, entry->main_result);
            else
                snprintf(report, sizeof(report), "first failed init executable open path=%s result=%s",
                         entry->main_path, entry->main_result ? "bprm" : "null");
        } else {
            snprintf(report, sizeof(report), "first failed init executable open count=%u complete=%d",
                     entry->main_opens, entry->main_returned);
        }
        trace_log(report);
        snprintf(report, sizeof(report),
                 "first failed init security returns creds_for_exec=%u/%ld check=%u/%ld creds_from_file=%u/%ld",
                 entry->creds.count, entry->creds.first_result,
                 entry->check.count, entry->check.first_result,
                 entry->file_creds.count, entry->file_creds.first_result);
        trace_log(report);
        snprintf(report, sizeof(report),
                 "first failed init SELinux returns hook=%u/%ld transition=%u/%ld nnp_nosuid=%u/%ld avc=%u/%ld",
                 entry->selinux.count, entry->selinux.first_result,
                 entry->transition.count, entry->transition.first_result,
                 entry->nnp.count, entry->nnp.first_result,
                 entry->avc.count, entry->avc.first_result);
        trace_log(report);
        bool avc_complete = entry->avc_call_count > 0 &&
                            !entry->avc_overflow && !entry->avc_unpaired &&
                            entry->avc_call_count == entry->avc.count;
        for (unsigned int i = 0; i < entry->avc_call_count; i++)
            avc_complete = avc_complete && entry->avc_calls[i].returned;
        snprintf(report, sizeof(report),
                 "first failed init AVC calls=%u complete=%d overflow=%d",
                 entry->avc_call_count, avc_complete, entry->avc_overflow);
        trace_log(report);
        if (avc_complete) {
            for (unsigned int i = 0; i < entry->avc_call_count; i++) {
                const struct avc_call *call = &entry->avc_calls[i];
                snprintf(report, sizeof(report),
                         "first failed init AVC %u ssid=%u tsid=%u tclass=%u requested=0x%08x result=%ld",
                         i + 1, call->ssid, call->tsid, call->tclass,
                         call->requested, call->result);
                trace_log(report);
            }
        }
        if (entry->interpreter_opens == 1 && entry->interpreter_returned) {
            if (entry->interpreter_result >= -4095 && entry->interpreter_result < 0)
                snprintf(report, sizeof(report), "first failed init interpreter open path=%s errno=%ld",
                         entry->interpreter, entry->interpreter_result);
            else
                snprintf(report, sizeof(report), "first failed init interpreter open path=%s result=%s",
                         entry->interpreter, entry->interpreter_result ? "file" : "null");
        } else {
            snprintf(report, sizeof(report), "first failed init interpreter open count=%u complete=%d",
                     entry->interpreter_opens, entry->interpreter_returned);
        }
        trace_log(report);
    }
    if (target_failed >= 0) {
        struct attempt *entry = &target[target_failed];
        snprintf(report, sizeof(report), "first failed stock-init exec tid=%d path=%s ret=%ld",
                 entry->tid, entry->path, entry->result);
        trace_log(report);
        if (entry->interpreter_opens == 1 && entry->interpreter_returned) {
            if (entry->interpreter_result >= -4095 && entry->interpreter_result < 0)
                snprintf(report, sizeof(report), "stock-init interpreter open path=%s errno=%ld",
                         entry->interpreter, entry->interpreter_result);
            else
                snprintf(report, sizeof(report), "stock-init interpreter open path=%s result=%s",
                         entry->interpreter, entry->interpreter_result ? "file" : "null");
        } else {
            snprintf(report, sizeof(report), "stock-init interpreter open count=%u complete=%d",
                     entry->interpreter_opens, entry->interpreter_returned);
        }
        trace_log(report);
    } else {
        trace_log("no failed stock-init exec in capture window");
    }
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

/* AOSP init opens both mount namespace fds before starting vendor_init. The
 * collector remains outside the chroot, so it can find the one held by PID 1
 * that differs from PID 1's bootstrap namespace. A child performs all later
 * checks and dies before the independent return timer. No mount is changed. */
static bool read_ns_name(const char *path, char *name, size_t length)
{
    ssize_t size = readlink(path, name, length - 1);
    if (size < 0)
        return false;
    if (size < 7 || size >= (ssize_t)length - 1) {
        errno = EINVAL;
        return false;
    }
    name[size] = '\0';
    if (strncmp(name, "mnt:[", 5) || name[size - 1] != ']') {
        errno = EINVAL;
        return false;
    }
    for (ssize_t i = 5; i < size - 1; i++)
        if (!isdigit((unsigned char)name[i])) {
            errno = EINVAL;
            return false;
        }
    return true;
}

static int find_default_ns(void)
{
    char bootstrap[64], inner[64], candidate[64] = { 0 }, name[64], path[96];
    char report[160];
    struct dirent *entry;
    int selected = -1;
    unsigned int inspected = 0, namespace_fds = 0, other_fds = 0;
    unsigned int read_errors = 0, alternates = 0;
    DIR *fds;

    if (!read_ns_name("/proc/1/ns/mnt", bootstrap, sizeof(bootstrap))) {
        snprintf(report, sizeof(report), "default-ns pid1 current unreadable errno=%d", errno);
        trace_log(report);
        return -1;
    }
    if (!read_ns_name(RAM_ROOT "/proc/1/ns/mnt", inner, sizeof(inner))) {
        snprintf(report, sizeof(report), "default-ns private proc unreadable errno=%d", errno);
        trace_log(report);
    } else if (strcmp(bootstrap, inner)) {
        trace_log("default-ns pid1 current differs across proc views");
        return -1;
    }
    fds = opendir("/proc/1/fd");
    if (!fds) {
        snprintf(report, sizeof(report), "default-ns pid1 fd directory unavailable errno=%d", errno);
        trace_log(report);
        return -1;
    }
    while ((entry = readdir(fds))) {
        const char *digit = entry->d_name;
        if (!*digit)
            continue;
        while (isdigit((unsigned char)*digit))
            digit++;
        if (*digit)
            continue;
        if (++inspected > 4096) {
            trace_log("default-ns pid1 fd scan exceeded bound");
            if (selected >= 0) close(selected);
            selected = -1;
            break;
        }
        if (snprintf(path, sizeof(path), "/proc/1/fd/%s", entry->d_name) >=
            (int)sizeof(path)) {
            read_errors++;
            continue;
        }
        errno = 0;
        if (!read_ns_name(path, name, sizeof(name))) {
            if (errno == EINVAL)
                other_fds++;
            else
                read_errors++;
            continue;
        }
        namespace_fds++;
        if (!strcmp(name, bootstrap))
            continue;
        alternates++;
        if (candidate[0] && strcmp(candidate, name)) {
            trace_log("default-ns multiple distinct alternate mount namespaces");
            if (selected >= 0) close(selected);
            selected = -1;
            break;
        }
        if (selected < 0) {
            selected = open(path, O_RDONLY | O_CLOEXEC);
            if (selected < 0) {
                snprintf(report, sizeof(report), "default-ns alternate fd open failed errno=%d", errno);
                trace_log(report);
                break;
            }
            strcpy(candidate, name);
        }
    }
    closedir(fds);
    snprintf(report, sizeof(report),
             "default-ns fd scan inspected=%u namespace=%u other=%u errors=%u alternate=%u selected=%d",
             inspected, namespace_fds, other_fds, read_errors, alternates, selected >= 0);
    trace_log(report);
    if (selected < 0 && inspected <= 4096 && namespace_fds == 2 &&
        alternates == 0 && read_errors == 0 && inspected == namespace_fds + other_fds)
        return PID1_CURRENT_ONLY;
    return selected;
}

static void report_path(const char *label, const char *path)
{
    char report[320];
    struct stat st;
    int result = stat(path, &st), failure = result < 0 ? errno : 0;
    snprintf(report, sizeof(report), "default-ns %s stat=%d errno=%d dev=%llu ino=%llu",
             label, result, failure, result < 0 ? 0ULL : (unsigned long long)st.st_dev,
             result < 0 ? 0ULL : (unsigned long long)st.st_ino);
    trace_log(report);
}

/* Measure the exact, fixed files considered for an outer-root label repair.
 * This is passive: no bind mount, relabel, or file content read occurs here.
 * A missing or unreadable xattr is evidence to retain, not a reason to guess
 * a label from the pathname. */
static void report_context(const char *name, const char *path)
{
    char context[80], report[224];
    ssize_t length;
    int failure;

    errno = 0;
    length = lgetxattr(path, "security.selinux", context, sizeof(context) - 1);
    failure = length < 0 ? errno : 0;
    if (length > 0 && length < (ssize_t)sizeof(context)) {
        bool valid = true;
        for (ssize_t i = 0; i < length; i++) {
            unsigned char c = (unsigned char)context[i];
            if (c == '\0' && i == length - 1)
                continue;
            if (!isalnum(c) && c != ':' && c != '_') {
                valid = false;
                break;
            }
        }
        if (valid) {
            context[length - (context[length - 1] == '\0')] = '\0';
            snprintf(report, sizeof(report), "default-ns context %s=%s", name, context);
            trace_log(report);
            return;
        }
    }
    snprintf(report, sizeof(report), "default-ns context %s unavailable errno=%d length=%ld",
             name, failure, (long)length);
    trace_log(report);
}

/* A late read of the PID 1 namespace mount, not a claim about its flags at
 * the earlier exec. It can expose an unexpected remount without changing it. */
static void report_mount(const char *name, const char *path)
{
    struct statvfs flags;
    struct statfs fs;
    char report[224];

    if (statvfs(path, &flags) < 0 || statfs(path, &fs) < 0) {
        snprintf(report, sizeof(report), "default-ns mount %s unavailable errno=%d", name, errno);
    } else {
        snprintf(report, sizeof(report),
                 "default-ns mount %s erofs=%d ro=%d nosuid=%d noexec=%d",
                 name, fs.f_type == EROFS_SUPER_MAGIC_V1,
                 !!(flags.f_flag & ST_RDONLY), !!(flags.f_flag & ST_NOSUID),
                 !!(flags.f_flag & ST_NOEXEC));
    }
    trace_log(report);
}

static void inspect_default_ns(void)
{
    int namespace_fd = find_default_ns();
    pid_t child;
    int status;

    /* Compare the exact paths seen in vendor_init AVCs against the original
     * RAM root and PID 1's current root. Only stat known files; do not enter
     * another process's root in the collector or touch a device register. */
    report_path("outer-linkerconfig", "/linkerconfig/ld.config.txt");
    report_path("outer-system-linkerconfig", "/system/etc/ld.config.txt");
    report_path("outer-system-libbase", "/system/lib64/libbase.so");
    report_context("outer-linkerconfig", "/linkerconfig/ld.config.txt");
    report_context("outer-system-linkerconfig", "/system/etc/ld.config.txt");
    report_context("outer-system-libbase", "/system/lib64/libbase.so");
    report_path("source-linkerconfig", RAM_ROOT "/system/etc/grizzly-composer/linkerconfig-root/ld.config.txt");
    report_path("source-system-linkerconfig", RAM_ROOT "/system/etc/grizzly-composer/ld.config.txt");
    report_path("source-system-libbase", RAM_ROOT "/system/lib64/libbase.so");
    report_context("source-linkerconfig", RAM_ROOT "/system/etc/grizzly-composer/linkerconfig-root/ld.config.txt");
    report_context("source-system-linkerconfig", RAM_ROOT "/system/etc/grizzly-composer/ld.config.txt");
    report_context("source-system-libbase", RAM_ROOT "/system/lib64/libbase.so");

    if (namespace_fd < 0 && namespace_fd != PID1_CURRENT_ONLY) {
        trace_log("default-ns fd unavailable or ambiguous");
        return;
    }
    child = fork();
    if (child == 0) {
        char name[64];
        alarm(2);
        if (namespace_fd == PID1_CURRENT_ONLY) {
            /* Join PID 1's current view and use its root so the absolute
             * subcontext alias resolves as it does for init. Child only;
             * no mounts, paths, or device state are changed. */
            int fd = open("/proc/1/ns/mnt", O_RDONLY | O_CLOEXEC);
            char report[96];
            if (fd < 0 || setns(fd, CLONE_NEWNS) < 0) {
                snprintf(report, sizeof(report), "default-ns pid1 current join failed errno=%d", errno);
                trace_log(report);
                _exit(1);
            }
            close(fd);
            if (chroot("/proc/1/root") < 0 || chdir("/") < 0) {
                snprintf(report, sizeof(report), "default-ns pid1 root chroot failed errno=%d", errno);
                trace_log(report);
                _exit(1);
            }
            trace_log("default-ns two PID1 fds match current; checking PID1 root");
            report_path("pid1-current-init", "/system/bin/init");
            report_path("pid1-current-alias", "/grizzly-composer-root/system/bin/init");
            report_path("pid1-current-bootstrap-linker", "/system/bin/bootstrap/linker64");
            report_path("pid1-current-servicemanager", "/system/bin/servicemanager");
            report_context("pid1-current-servicemanager", "/system/bin/servicemanager");
            report_mount("pid1-current-servicemanager", "/system/bin/servicemanager");
            report_path("pid1-current-runtime-linker", "/apex/com.android.runtime/bin/linker64");
            report_path("pid1-current-linkerconfig", "/linkerconfig/ld.config.txt");
            report_path("pid1-current-system-linkerconfig", "/system/etc/ld.config.txt");
            report_path("pid1-current-system-libbase", "/system/lib64/libbase.so");
            report_path("pid1-current-recovery", "/system/bin/recovery");
            _exit(0);
        }
        if (chroot(RAM_ROOT) < 0 || chdir("/") < 0) {
            trace_log("default-ns child chroot failed");
            _exit(1);
        }
        report_path("bootstrap-init", "/system/bin/init");
        report_path("bootstrap-alias", RAM_ROOT "/system/bin/init");
        report_path("bootstrap-linker", "/system/bin/bootstrap/linker64");
        if (setns(namespace_fd, CLONE_NEWNS) < 0) {
            char report[96];
            snprintf(report, sizeof(report), "default-ns setns failed errno=%d", errno);
            trace_log(report);
            _exit(1);
        }
        if (read_ns_name("/proc/self/ns/mnt", name, sizeof(name))) {
            char report[96];
            snprintf(report, sizeof(report), "default-ns entered %s", name);
            trace_log(report);
        }
        report_path("init", "/system/bin/init");
        report_path("alias", RAM_ROOT "/system/bin/init");
        report_path("bootstrap-linker", "/system/bin/bootstrap/linker64");
        report_path("runtime-linker", "/apex/com.android.runtime/bin/linker64");
        _exit(0);
    }
    if (namespace_fd >= 0)
        close(namespace_fd);
    if (child < 0) {
        trace_log("default-ns child fork failed");
        return;
    }
    if (waitpid(child, &status, 0) != child || !WIFEXITED(status) || WEXITSTATUS(status))
        trace_log("default-ns check incomplete");
}

static int export_deadline(void)
{
    struct stat st;
    if (lstat(LATE_USB_MARKER, &st) == 0)
        return S_ISREG(st.st_mode) && st.st_uid == 0 ? LATE_USB_EXPORT_DEADLINE : -1;
    return errno == ENOENT ? EXPORT_DEADLINE : -1;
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
        bool intact = export_trace();
        inspect_default_ns();
        return intact ? EXIT_SUCCESS : EXIT_FAILURE;
    }
    if (argc != 2 || strcmp(argv[1], "start") ||
        lstat(COLLECTOR, &st) < 0 || !S_ISREG(st.st_mode) || st.st_uid != 0 ||
        (st.st_mode & (S_IWGRP | S_IWOTH)))
        return EXIT_FAILURE;
    int selected_deadline = export_deadline();
    struct timespec now, deadline = { .tv_sec = selected_deadline };
    if (selected_deadline < 0 || clock_gettime(CLOCK_BOOTTIME, &now) < 0 ||
        now.tv_sec >= selected_deadline - 2)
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
