// SPDX-License-Identifier: MIT
/* Offline regression on v103's complete direct FS sequence. Feed the frame IRQ row and
 * grizzly-composer-exec FS lines with the console prefix stripped.
 * No raw ring, global IRQ epochs or extra fence identities survived.
 * This checks bracket shapes, never upgrades a later signal to a match. */
#define FRAME_REPLAY
#define FRAME_DETAIL
#define main frame_replay_main
#include "stock-composer-frame.c"
#undef main

int main(void)
{
    struct window w = {0};
    struct attempt a = {0};
    char line[256], name[64];
    unsigned total, seconds, micros;
    if (!fgets(line, sizeof(line), stdin) ||
        sscanf(line, "frame irq number=%u cpu=%*d enter=%*s pending=%*s bits=%*s signal=%u.%6u",
               &a.observed.irq, &seconds, &micros) != 3 || a.observed.irq != 387)
        return 1;
    if (!fgets(line, sizeof(line), stdin) ||
        sscanf(line, "FS path=frame order=%d cpu=%d tid=%d be=%u total=%u cut=0",
               &a.sender_order, &a.sender_cpu, &a.sender_tid, &a.observed.invocation,
               &total) != 5 || !strstr(line, " cut=0\n") || total != 45)
        return 1;
    const char *paths[] = {"frame", "disable", "fake"};
    unsigned signals = 0;
    while (fgets(line, sizeof(line), stdin)) {
        if (w.send_count >= total)
            return 1;
        typeof(w.sends[0]) *n = &w.sends[w.send_count];
        int end = 0;
        if (sscanf(line, "FS %d us=%u cpu=%d tid=%d be=%u %48s %x%n",
                   &n->order, &n->us, &n->cpu, &n->tid, &n->invocation,
                   name + 7, &n->value, &end) != 7 || strcmp(line + end, "\n") ||
            (w.send_count && n->order <= n[-1].order))
            return 1;
        memcpy(name, "gte_fs_", 7);
        n->site = te_index(name);
        if (!strcmp(name, "gte_fs_signal"))
            signals++;
        else if (n->site < TE_fs_flags)
            return 1;
        w.send_count++;
    }
    if (ferror(stdin) || w.send_count != total || signals != COUNT(paths))
        return 1;
    if (strcmp(sender(&w, &a), paths[0]))
        return 1;
    unsigned matched = 0;
    for (unsigned i = 0; i < total;) {
        if (w.sends[i].site < TE_fs_fake) {
            if (w.sends[i].site < 0)
                return 1;
            i++;
            continue;
        }
        unsigned len = send_length(&w, i);
        if (!len)
            return 1;
        if (len > 2) {
            if (matched >= COUNT(paths) ||
                strcmp(te_sites[w.sends[i].site].name + 7, paths[matched]) ||
                (!matched && (w.sends[i + 2].order != a.sender_order ||
                              w.sends[i + 2].us != seconds * 1000000U + micros)))
                return 1;
            matched++;
        }
        i += len;
    }
    if (matched != COUNT(paths))
        return 1;
    puts("45 FS rows, frame selected, later disable and fake brackets, no new fence matches");
    return 0;
}
