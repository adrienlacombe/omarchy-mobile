// SPDX-License-Identifier: MIT
#pragma once
#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>

/* D1 only. A bus alias and a devlink endpoint must identify the same
 * directory. Inodes compare observations, not kernel object lifetimes.
 * No paths, inode numbers or addresses are emitted. */
struct st_snapshot {
    dev_t fs;
    ino_t dc, be, supplier[4], link[4];
    unsigned structure;
    char flag[4];
};

static bool st_directory(int root, dev_t fs, const char *path, bool alias, ino_t *ino)
{
    struct stat s;
    if (alias && (fstatat(root, path, &s, AT_SYMLINK_NOFOLLOW) ||
                  s.st_dev != fs || !S_ISLNK(s.st_mode)))
        return false;
    if (fstatat(root, path, &s, 0) || s.st_dev != fs || !S_ISDIR(s.st_mode))
        return false;
    *ino = s.st_ino;
    return true;
}

/* This devlink attribute reports DL_FLAG_PM_RUNTIME. Never walk power/
 * or query a driver attribute. Refuse a nonregular or redirected leaf. */
static char st_runtime(int root, dev_t fs, const char *path)
{
    struct stat a, b;
    char data[3];
    if (fstatat(root, path, &a, AT_SYMLINK_NOFOLLOW) ||
        a.st_dev != fs || !S_ISREG(a.st_mode))
        return 'L';
    int fd = openat(root, path, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0)
        return (errno == EACCES || errno == EPERM) ? 'D' : 'O';
    bool ok = !fstat(fd, &b) && b.st_dev == fs && b.st_ino == a.st_ino &&
              S_ISREG(b.st_mode) && read(fd, data, sizeof(data)) == 2 &&
              (data[0] == '0' || data[0] == '1') && data[1] == '\n' &&
              read(fd, data + 2, 1) == 0;
    close(fd);
    return ok ? data[0] : 'R';
}

#define ST_DC "bus/platform/devices/f600000.dc9x00"
#define ST_BE ST_DC ":dpu_be@80000"

static struct st_snapshot st_capture(int root)
{
    struct st_snapshot s = {0};
    struct stat base;
    ino_t parent;
    if (fstat(root, &base) || !S_ISDIR(base.st_mode))
        return s;
    s.fs = base.st_dev;
    if (!st_directory(root, s.fs, ST_DC, true, &s.dc))
        return s;
    if (st_directory(root, s.fs, ST_BE, true, &s.be) &&
        st_directory(root, s.fs, ST_BE "/..", false, &parent) &&
        s.dc == parent && s.be != s.dc)
        s.structure |= 1;
    for (unsigned i = 0; i < 4; i++) {
        char supplier[96], link[128], path[192];
        ino_t other;
        snprintf(supplier, sizeof(supplier), "bus/genpd/devices/genpd:%u:f600000.dc9x00", i);
        snprintf(link, sizeof(link), ST_DC "/supplier:genpd:genpd:%u:f600000.dc9x00", i);
        if (!st_directory(root, s.fs, supplier, true, &s.supplier[i]) ||
            !st_directory(root, s.fs, link, true, &s.link[i]) ||
            s.supplier[i] == s.dc || s.supplier[i] == s.be ||
            s.link[i] == s.supplier[i] || s.link[i] == s.dc || s.link[i] == s.be)
            continue;
        snprintf(path, sizeof(path), "%s/consumer:platform:f600000.dc9x00", supplier);
        if (!st_directory(root, s.fs, path, true, &other) || other != s.link[i])
            continue;
        snprintf(path, sizeof(path), "%s/consumer", link);
        if (!st_directory(root, s.fs, path, true, &other) || other != s.dc)
            continue;
        snprintf(path, sizeof(path), "%s/supplier", link);
        if (!st_directory(root, s.fs, path, true, &other) || other != s.supplier[i])
            continue;
        snprintf(path, sizeof(path), "%s/runtime_pm", link);
        s.structure |= 2u << i;
        s.flag[i] = st_runtime(root, s.fs, path);
    }
    /* A duplicated endpoint makes the index mapping ambiguous. */
    for (unsigned i = 0; i < 4; i++)
        for (unsigned j = 0; j < i; j++)
            if ((s.supplier[i] && s.supplier[i] == s.supplier[j]) ||
                (s.link[i] && s.link[i] == s.link[j]))
                s.structure &= ~((2u << i) | (2u << j));
    return s;
}

static void st_report(struct st_snapshot a, struct st_snapshot b, void (*emit)(const char *))
{
    unsigned stable = a.structure & b.structure;
    if (a.fs != b.fs || a.dc != b.dc)
        stable = 0;
    if (a.be != b.be)
        stable &= ~1u;
    for (unsigned i = 0; i < 4; i++)
        if (a.supplier[i] != b.supplier[i] || a.link[i] != b.link[i])
            stable &= ~(2u << i);
    /* Keep ST strict. Unknown flags never qualify an endpoint, even
     * when the same structural link was present at both observations. */
    const struct st_snapshot *sample[] = {&a, &b};
    char status[2][5] = {0};
    unsigned readable[2] = {0}, enabled[2] = {0}, strict[2];
    for (unsigned j = 0; j < 2; j++) {
        for (unsigned i = 0; i < 4; i++) {
            unsigned bit = 2u << i;
            char flag = sample[j]->structure & bit ? sample[j]->flag[i] : 'S';
            status[j][i] = flag;
            if (flag == '0' || flag == '1')
                readable[j] |= bit;
            if (flag == '1')
                enabled[j] |= bit;
        }
        strict[j] = (sample[j]->structure & 1u) | enabled[j];
    }
    char line[128];
    snprintf(line, sizeof(line), "ST pre=%u post=%u stable=%u",
             strict[0], strict[1], stable & strict[0] & strict[1]);
    emit(line);
    snprintf(line, sizeof(line), "SL pre=%u post=%u stable=%u readable=%u,%u enabled=%u,%u",
             a.structure, b.structure, stable, readable[0], readable[1], enabled[0], enabled[1]);
    emit(line);
    snprintf(line, sizeof(line), "SF pre=%s post=%s", status[0], status[1]);
    emit(line);
}

#undef ST_DC
#undef ST_BE
