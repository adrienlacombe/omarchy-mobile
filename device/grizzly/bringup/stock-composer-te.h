// SPDX-License-Identifier: MIT
/* Bounded D1 observations. The frame join never consumes TE state. */
#pragma once
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>

#define TE_SITES(X) \
    X(on, 0) \
    X(on_end, 0) \
    X(flush, 0) \
    X(flush_ret, 1) \
    X(tail, 0) \
    X(tail_ret, 1) \
    X(tail_put, 0) \
    X(panel, 0) \
    X(outer, 1) \
    X(wait, 0) \
    X(done, 0) \
    X(put, 0) \
    X(put_end, 0) \
    X(inner, 2) \
    X(base, 2) \
    X(compare, 2) \
    X(finish, 1) \
    X(drop, 1) \
    X(enable, 5) \
    X(clear, 2) \
    X(reset, 0) \
    X(check, 0) \
    X(other, 0) \
    X(read, 0) \
    X(dispatch, 0) \
    X(be, 0) \
    X(rise, 3) \
    X(fall, 3) \
    X(select_r, 1) \
    X(select_f, 1) \
    X(call_r, 1) \
    X(ret_r, 1) \
    X(call_f, 1) \
    X(ret_f, 1) \
    X(call_v, 1) \
    X(ret_v, 1) \
    X(update, 1) \
    X(wake, 1) \
    X(add, 2) \
    X(pm_begin, 0) \
    X(pm_iso, 0) \
    X(pm_end, 1) \
    X(pm_vote, 1) \
    X(pm_get, 0) \
    X(pm_got, 1) \
    X(pm_active, 1) \
    X(pm_queue, 0) \
    X(pm_worker, 0) \
    X(ph_pre, 1) \
    X(ph_prepare, 0) \
    X(ph_pre_end, 0) \
    X(ph_power, 0) \
    X(ph_power_ret, 1) \
    X(ph_reset, 0) \
    X(ph_reset_end, 0) \
    X(ph_prepared, 0) \
    X(ph_bridge, 1) \
    X(ph_keep, 1) \
    X(ph_change, 1) \
    X(ph_disabled, 0) \
    X(ph_enable, 0) \
    X(ph_init, 1) \
    X(ph_fast, 0) \
    X(ph_result, 1) \
    X(ph_state, 1) \
    X(ph_helper, 0) \
    X(ph_return, 1) \
    X(ph_gate, 1) \
    X(ph_wait, 0) \
    X(ph_wait_ret, 0) \
    X(ph_cmd, 0) \
    X(ph_cmd_end, 0) \
    X(ph_write_ms, 1) \
    X(ph_write_ret, 1) \
    X(ph_sleep, 1) \
    X(ph_awake, 0) \
    X(sd_begin, 0) \
    X(sd_layer, 3) \
    X(sd_result, 1) \
    X(sd_iso, 0) \
    X(sd_vote, 0) \
    X(sd_end, 0) \
    X(dx_close, 0) \
    X(dx_ioctl, 0) \
    X(dx_pm, 0) \
    X(dx_begin, 0) \
    X(dx_end, 0) \
    X(dx_poll, 0) \
    X(dx_limit, 0) \
    X(dx_read, 1) \
    X(dx_status, 1) \
    X(dx_off, 0) \
    X(dx_first, 1) \
    X(dx_second, 1) \
    X(dx_return, 1) \
    X(lp_state, 1) \
    X(lp_direct, 0) \
    X(lp_exitrc, 1) \
    X(lp_after, 0) \
    X(lp_end, 0) \
    X(lp_enter, 0) \
    X(lp_entered, 1) \
    X(lp_leave, 0) \
    X(lp_left, 1) \
    X(lp_hop, 1) \
    X(rp_be, 0) \
    X(rp_begot, 1) \
    X(rp_fe, 0) \
    X(rp_fegot, 1) \
    X(rp_sync, 0) \
    X(rp_syncret, 1) \
    X(rp_put, 1) \
    X(rp_raw, 1) \
    X(rp_norm, 1) \
    X(rp_rs, 1) \
    X(rp_re, 1) \
    X(rp_ds, 1) \
    X(rp_de, 1) \
    X(rp_os, 1) \
    X(rp_oe, 1) \
    X(pc_a, 1) \
    X(pc_b, 1) \
    X(pc_c, 1) \
    X(pc_d, 1) \
    X(pc_e, 1) \
    X(pc_f, 1) \
    X(pc_g, 1) \
    X(pc_h, 1) \
    X(pc_i, 1) \
    X(pc_j, 1) \
    X(pc_k, 1) \
    X(pc_l, 1) \
    X(pc_m, 1) \
    X(pc_n, 1) \
    X(pc_o, 1) \
    X(vo_dup, 1) \
    X(vo_queue, 1) \
    X(vo_get, 1) \
    X(vo_pending, 1) \
    X(vo_cancel, 1) \
    X(vo_enabled, 1) \
    X(vo_temp, 1) \
    X(vo_worker_ret, 1) \
    X(vo_final_ret, 1) \
    X(fs_flags, 1) \
    X(fs_skip, 1) \
    X(fs_arm, 0) \
    X(fs_move, 0) \
    X(fs_tail, 0) \
    X(fs_test, 1) \
    X(fs_fake, 0) \
    X(fs_fake_end, 0) \
    X(fs_frame, 0) \
    X(fs_frame_end, 0) \
    X(fs_timeout, 0) \
    X(fs_timeout_end, 0) \
    X(fs_disable, 0) \
    X(fs_disable_end, 0) \
    X(fs_off, 0) \
    X(fs_off_end, 0) \
    X(fs_plain, 0) \
    X(fs_plain_end, 0) \
    X(fs_stamp, 0) \
    X(fs_stamp_end, 0)

#define TE_ENUM(n, k) TE_##n,
enum te_site { TE_SITES(TE_ENUM) TE_COUNT };
#define TE_INFO(n, k) { "gte_" #n, k },
static const struct { const char *name; int fields; } te_sites[] = { TE_SITES(TE_INFO) };

static int te_index(const char *name)
{
    for (int i = 0; i < TE_COUNT; ++i)
        if (!strcmp(name, te_sites[i].name))
            return i;
    return -1;
}

/* Snapshot activity at the actual comparison, before finish_wait,
 * so a late IRQ cannot explain a timeout. No event supplies a pointer. */
struct te_counts {
    unsigned reads, irq_reads, outside, irq_bits, outside_bits, dispatch,
             rise, fall, calls, accepted, adds, wakes, clears, enables, first;
};

/* Direct console only. Keep the latest lead-in and the first subsequent
 * events separately so neither a probe-time burst nor teardown can evict
 * the preparation sequence. The first on is a delimiter, not attribution. */
struct panel_note {
    unsigned us, value;
    int cpu, tid, site;
};

/* Direct-console diagnostic only. A complete software sweep cannot
 * prove an issue freeze, bus drain or physical isolation. */
struct suspend_note {
    unsigned start, end, seen, zero, done, other, phase, result, disables;
    int tid;
};

struct suspend_log {
    struct suspend_note notes[6];
    unsigned count, disables;
    bool bad;
};

static void suspend_event(struct suspend_log *log, int i, int tid, unsigned us,
                          const unsigned long long *v)
{
    if (i == TE_fs_disable_end)
        log->disables++;
    if (log->bad || (i != TE_reset && (i < TE_sd_begin || i > TE_sd_end)))
        return;
    struct suspend_note *n = log->count ? &log->notes[log->count - 1] : NULL;
    if (i == TE_sd_begin) {
        if (tid <= 0 || (n && n->phase != 6) || log->count == COUNT(log->notes))
            goto bad;
        log->notes[log->count++] = (struct suspend_note){
            .start = us, .tid = tid, .phase = 1, .disables = log->disables
        };
        return;
    }
    if (!n || n->tid != tid || us < n->start || n->disables != log->disables)
        goto bad;
    if (i == TE_sd_layer && n->phase == 1) {
        if (v[0] >= 14 || v[0] == 6 || v[0] == 7 || n->other)
            goto bad;
        unsigned bit = 1u << v[0];
        if (n->seen != ((bit - 1) & 0x3f3fu))
            goto bad;
        n->seen |= bit;
        if (!v[1] && !v[2])
            n->zero |= bit;
        else if ((v[1] & 31u) == 24u)
            n->done |= bit;
        else
            n->other |= bit;
        return;
    }
    if (i == TE_sd_result && n->phase == 1) {
        if (v[0] > 1 || v[0] != !n->other || (v[0] && n->seen != 0x3f3f))
            goto bad;
        n->result = v[0];
    } else if (i == TE_sd_end && n->phase == 5) {
        n->end = us;
    } else if (!((i == TE_reset && n->phase == 2) ||
                 (i == TE_sd_iso && n->phase == 3) ||
                 (i == TE_sd_vote && n->phase == 4))) {
        goto bad;
    }
    n->phase++;
    return;
bad:
    log->bad = true;
}

/* Direct call branches only. The three existing PU starts share probes,
 * not ordinals, validity or selector payloads, with this diagnostic. */
enum { PC_NEW = 15, PC_SITES = PC_NEW + 3, PC_LIMIT = 96 };
_Static_assert(TE_pc_o - TE_pc_a + 1 == PC_NEW, "PC branch order");

static int pc_index(int site)
{
    if (site >= TE_pc_a && site <= TE_pc_o)
        return site - TE_pc_a;
    switch (site) {
    case TE_rp_rs: return PC_NEW;
    case TE_rp_ds: return PC_NEW + 1;
    case TE_rp_os: return PC_NEW + 2;
    default: return -1;
    }
}

/* The vblank log mirrors six existing sites without borrowing any
 * PH or PC capacity. Coverage is independent of observed activity. */
_Static_assert(TE_vo_final_ret - TE_vo_dup == 8 &&
               TE_pm_worker - TE_pm_active == 2 &&
               TE_pc_c - TE_pc_a == 2, "VO site ranges");

static int vo_index(int site)
{
    if (site >= TE_vo_dup && site <= TE_vo_final_ret)
        return site - TE_vo_dup;
    if (site >= TE_pm_active && site <= TE_pm_worker)
        return 9 + site - TE_pm_active;
    if (site >= TE_pc_a && site <= TE_pc_c)
        return 12 + site - TE_pc_a;
    return -1;
}

struct te_state {
    struct suspend_log suspend;
    /* Separate direct-console evidence. Never join these to a fence. */
    struct panel_note dx[32];
    unsigned dx_count;
    struct panel_note lp[32];
    unsigned lp_count;
    struct panel_note pu[96];
    unsigned pu_count;
    const char *pu_reason;
    unsigned pu_profile, pu_site, pu_flags, pu_us, pu_cpu;
    /* Diagnostic counts only. No task, callback or release ownership. */
    unsigned pz_total, pz_hits[3], pz_row;
    unsigned po[2][6]; /* raw and normalized, bounded by the PZ stream */
    const char *pz_reason;
    unsigned pc_total, pc_profile, pc_site;
    unsigned pc_idle[PC_SITES], pc_task[PC_SITES];
    const char *pc_reason;
    struct panel_note vo[64];
    unsigned vo_count, vo_profile, vo_site;
    const char *vo_reason;
    struct panel_note rp[32];
    unsigned rp_count;
    int rp_task;
    bool rp_bad;
    unsigned sender_value;
    struct panel_note before[16], after[32];
    unsigned pre_count, post_count;
    bool on_seen, in_cmd;
    unsigned hits[TE_COUNT];
    bool seen[TE_COUNT], invalid, queued, output_enable;
    int tid, phase;
    unsigned start, last, comparisons, result, flags;
    unsigned long long initial, current;
    struct te_counts running, snapshot;
    struct { int site, tid; bool update, wake, added; } call[MAX_CPUS];
    struct { unsigned word; int tid; } ack[MAX_CPUS];
    unsigned detail_count, boundary, last_activity;
    char detail[32][136];
};

static bool te_profile(struct te_state *t, int i, const char *line)
{
    unsigned long hit, miss;
    int pc = pc_index(i);
    int vo = vo_index(i);
    if (t->seen[i])
        return false;
    if (pc >= 0 || vo >= 0) {
        /* Do not let a signed or clipped count certify an inactive site. */
        const char *p = line + strspn(line, " \t");
        p += strcspn(p, " \t");
        unsigned long counts[2];
        for (unsigned n = 0; n < COUNT(counts); ++n) {
            char *end;
            if (*p != ' ' && *p != '\t')
                return false;
            p += strspn(p, " \t");
            if (*p < '0' || *p > '9')
                return false;
            errno = 0;
            counts[n] = strtoul(p, &end, 10);
            if (errno)
                return false;
            p = end;
        }
        if (strcmp(p + strspn(p, " \t"), "\n"))
            return false;
        hit = counts[0];
        miss = counts[1];
    } else if (sscanf(line, "%*s %lu %lu", &hit, &miss) != 2) {
        return false;
    }
    if (miss || hit < t->hits[i])
        return false;
    /* PC records coverage even at zero hits. PU tracks nonzero hits. */
    if (pc >= 0)
        t->pc_profile |= 1U << pc;
    if (vo >= 0)
        t->vo_profile |= 1U << vo;
    /* The profile can include hits outside the stopped ring. */
    if (i >= TE_rp_put && i <= TE_rp_oe && hit)
        t->pu_profile |= 1U << (i - TE_rp_put);
    t->seen[i] = true;
    return true;
}

/* Detail is direct-console only. The compact summary carries the clip flag. */
static void te_note(struct te_state *t, struct record *r, const char *name,
                    unsigned long long a, unsigned long long b)
{
    if (t->detail_count < COUNT(t->detail)) {
        char *s = t->detail[t->detail_count++];
        snprintf(s, sizeof(t->detail[0]), "TE %.6f cpu=%d tid=%d %s %llx %llx",
                 r->time, r->cpu, r->tid, name, a, b);
    } else {
        t->flags |= 128; /* Supplementary console detail clipped. */
    }
}

static void te_pending(struct te_state *t, struct record *r, bool irq)
{
    unsigned word, offset;
    int end = 0;
    const char *p = strstr(r->data, " value=");
    if (!p || sscanf(p, " value=%x bank=%x%n", &word, &offset, &end) != 2 ||
        strcmp(p + end, "\n") || offset != 0x80008) {
        t->invalid = true;
        return;
    }
    if (t->phase > 8) return;
    if (t->ack[r->cpu].word) t->invalid = true;
    t->ack[r->cpu].word = word;
    t->ack[r->cpu].tid = r->tid;
    te_note(t, r, irq ? "irq-Q" : "other-Q", word, offset);
    if (t->phase != 5) return;
    t->last_activity = (unsigned)(r->time * 1000000 + 0.5);
    if (t->last_activity == t->start || t->last_activity == t->last) t->flags |= 8;
    struct te_counts *c = &t->running;
    unsigned bits = (word >> 25) & 3;
    c->reads++;
    if (irq) {
        c->irq_reads++;
        c->irq_bits |= bits;
    } else {
        c->outside++;
        c->outside_bits |= bits;
    }
    if (bits && !c->first)
        c->first = (unsigned)(r->time * 1000000 + 0.5);
}

static void te_ack(struct te_state *t, struct record *r)
{
    if (t->phase > 8) return;
    const char *p = strstr(r->data, " arg=");
    unsigned offset, word;
    if (!p || sscanf(p, " arg=%x val=%x", &offset, &word) != 2 ||
        offset != 0x80008 || !word || t->ack[r->cpu].word != word ||
        t->ack[r->cpu].tid != r->tid)
        t->invalid = true;
    t->ack[r->cpu].word = 0;
}

/* The regmap event is not a kprobe. Keep it out of the site profile.
 * Record clock and four data bits for STOPSTATE and ULPSACTIVENOT. */
static void lp_note(struct te_state *t, const struct record *r, int site, unsigned value)
{
    if (t->lp_count < COUNT(t->lp))
        t->lp[t->lp_count] = (struct panel_note){
            .us = (unsigned)(r->time * 1000000 + 0.5), .value = value,
            .cpu = r->cpu, .tid = r->tid, .site = site};
    t->lp_count++;
}

static bool lp_sample(struct te_state *t, const struct record *r)
{
    static const char prefix[] = "f7d8000.dsi2host reg=108 val=";
    if (strncmp(r->data, prefix, sizeof(prefix) - 1))
        return false;
    const char *p = r->data + sizeof(prefix) - 1;
    size_t n = strspn(p, "0123456789abcdef");
    if (!n || n > 8 || strcmp(p + n, "\n"))
        return false;
    unsigned value = strtoul(p, NULL, 16);
    lp_note(t, r, -1, (value >> 8) & 0x1f1f);
    return true;
}

/* Observe the same bounded stream, including rows after PU froze.
 * The exact idle prefix is a format check, not an interrupt identity. */
static void zero_release_note(struct te_state *t, const struct record *r,
                              int site, unsigned us, unsigned value)
{
    _Static_assert(TE_rp_raw == TE_rp_put + 1 && TE_rp_norm == TE_rp_put + 2,
                   "PZ helper order");
    if (t->pz_reason)
        return;
    if (++t->pz_total > COUNT(t->pu))
        t->pz_reason = "limit";
    else if (!us || us >= 120000000)
        t->pz_reason = "time";
    else if (site == TE_rp_put && value != 4 && value != 5)
        t->pz_reason = "flags";
    else if (r->tid == 0) {
        if (!r->idle_prefix)
            t->pz_reason = "format";
        else if (site > TE_rp_norm)
            t->pz_reason = "caller";
        else
            t->pz_hits[site - TE_rp_put]++;
    }
    if (t->pz_reason) {
        t->pz_row = t->pz_total;
    } else if (site == TE_rp_raw || site == TE_rp_norm) {
        /* D1 Linux x32 values, independent of host errno numbering.
         * Count every context separately by site, never match calls. */
        unsigned *bins = t->po[site == TE_rp_norm];
        unsigned bucket = !value ? 1 : value <= INT32_MAX ? 2 :
                          value == (uint32_t)-11 ? 3 : value == (uint32_t)-22 ? 4 : 5;
        bins[0]++;
        bins[bucket]++;
    }
}

/* A hit proves execution at one D1 vs_drm.ko call instruction only.
 * Never map it to a helper, return, IRQ, or acquired reference. */
static void pc_note(struct te_state *t, const struct record *r, int site,
                    int pc, unsigned us, unsigned selector)
{
    bool async = site == TE_pc_a || site == TE_pc_b || site == TE_pc_c ||
                 site == TE_pc_h || site == TE_pc_i || site == TE_pc_j ||
                 site == TE_pc_k || site == TE_pc_m;

    if (t->pc_reason)
        return;
    if (++t->pc_total > PC_LIMIT)
        t->pc_reason = "limit";
    else if (!us || us >= 120000000)
        t->pc_reason = "time";
    else if (selector != (async ? 0U : 1U))
        t->pc_reason = "selector";
    else if (r->tid > 0)
        t->pc_task[pc]++;
    else if (r->idle_prefix)
        t->pc_idle[pc]++;
    else
        t->pc_reason = "format";
    if (t->pc_reason)
        t->pc_site = site;
}

/* Preserve ring order, including ties. An idle prefix describes only
 * interrupted context. Neither CPU nor proximity identifies an owner. */
static void vo_note(struct te_state *t, const struct record *r, int site,
                    unsigned us, unsigned value)
{
    if (t->vo_reason)
        return;
    /* Only the low bit of the queue result is tested at this D1 site. */
    if (site == TE_vo_queue)
        value &= 1U;
    bool flag = site == TE_vo_dup || site == TE_vo_pending ||
                site == TE_vo_cancel || site == TE_vo_enabled;
    if (t->vo_count == COUNT(t->vo))
        t->vo_reason = "limit";
    else if (!us || us >= 120000000)
        t->vo_reason = "time";
    else if (r->cpu > 7 || (!r->tid && !r->idle_prefix))
        t->vo_reason = "format";
    else if ((flag && value > 1) ||
             (site >= TE_pc_a && site <= TE_pc_c && value))
        t->vo_reason = "value";
    if (t->vo_reason)
        t->vo_site = site;
    else
        t->vo[t->vo_count++] = (struct panel_note){us, value, r->cpu, r->tid, site};
}

static bool te_event(struct te_state *t, struct record *r, int i)
{
    if (i == TE_on)
        t->on_seen = true;
    if (i < TE_pm_begin)
        t->output_enable = false;
    unsigned long long v[5] = {0};
    const char *p = strstr(r->data, " a=");
    t->hits[i]++;
    int pc = pc_index(i);
    int vo = vo_index(i);
    bool outcome = i == TE_rp_raw || i == TE_rp_norm;
    if (vo >= 0 || outcome) {
        const char *end = strchr(r->data, ')');
        if (r->data[0] != '(' || !end || end == r->data + 1 ||
            (te_sites[i].fields ? end + 1 != p : strcmp(end + 1, "\n")))
            return false;
    }
    if (outcome || pc >= 0 || (vo >= 0 && te_sites[i].fields)) {
        if (!p || p == r->data || p[-1] != ')')
            return false;
        const char *digits = p + 3;
        if (!strncmp(digits, "0x", 2))
            digits += 2;
        size_t n = strspn(digits, "0123456789abcdefABCDEF");
        if (!n || n > 8 || digits[n] != '\n')
            return false;
    }
    for (int k = 0; k < te_sites[i].fields; k++) {
        char key;
        int n = 0;
        if (!p || sscanf(p, " %c=%llx%n", &key, &v[k], &n) != 2 ||
            key != 'a' + k || (i != TE_base && i != TE_compare && v[k] > UINT32_MAX))
            return false;
        p += n;
    }
    if (p && strcmp(p, "\n"))
        return false;
    unsigned us = (unsigned)(r->time * 1000000 + 0.5);
    if (vo >= 0) {
        vo_note(t, r, i, us, (unsigned)v[0]);
        if (i >= TE_vo_dup && i <= TE_vo_final_ret)
            return true;
    }
    if (pc >= 0) {
        pc_note(t, r, i, pc, us, (unsigned)v[0]);
        if (pc < PC_NEW)
            return true;
        v[0] = 0;  /* Preserve the original value-less PU start. */
    }
    /* Direct release evidence. No truncation or attribution to a get.
     * Preserve the record order across task migration and tied clocks. */
    if (i >= TE_rp_put && i <= TE_rp_oe) {
        zero_release_note(t, r, i, us, (unsigned)v[0]);
        /* Freeze the first failure. hits[] still counts the entire ring. */
        if (t->pu_reason)
            return true;
        if (t->pu_count == COUNT(t->pu))
            t->pu_reason = "limit";
        else if (r->tid <= 0)
            t->pu_reason = "tid";
        else if (us >= 120000000)
            t->pu_reason = "time";
        else if (i == TE_rp_put && v[0] != 4 && v[0] != 5)
            t->pu_reason = "flags";
        if (t->pu_reason) {
            t->pu_site = i;
            t->pu_us = us;
            t->pu_cpu = r->cpu;
            if (i == TE_rp_put)
                t->pu_flags = (unsigned)v[0];
        } else
            t->pu[t->pu_count++] = (struct panel_note){us, (unsigned)v[0], r->cpu, r->tid, i};
        return true;
    }
    /* Mirror parent resume only on the reset caller. Keep the original
     * panel history untouched and ignore unrelated synchronous gets. */
    bool outer = i >= TE_rp_be && i <= TE_rp_fegot;
    bool sync = i == TE_rp_sync || i == TE_rp_syncret;
    bool parent = i == TE_pm_begin || i == TE_pm_end;
    if (i == TE_rp_be) {
        if (t->rp_task || !r->tid)
            t->rp_bad = true;
        t->rp_task = r->tid;
    }
    if (outer || ((sync || parent) && t->rp_task && t->rp_task == r->tid)) {
        if (!t->rp_task || t->rp_task != r->tid)
            t->rp_bad = true;
        if (t->rp_count < COUNT(t->rp))
            t->rp[t->rp_count] = (struct panel_note){us, (unsigned)v[0], r->cpu, r->tid, i};
        t->rp_count++;
        if (i == TE_rp_fegot)
            t->rp_task = 0;
    }
    if (outer || sync)
        return true;
    if (i >= TE_lp_state && i <= TE_lp_hop) {
        lp_note(t, r, i, i == TE_lp_hop ? (v[0] >> 1) & 1 : v[0]);
        return true;
    }
    if (i == TE_dx_poll || i == TE_dx_return)
        lp_note(t, r, i, v[0]);
    if (i >= TE_dx_close && i <= TE_dx_return) {
        if (t->dx_count < COUNT(t->dx))
            t->dx[t->dx_count] = (struct panel_note){
                .us = us, .value = v[0], .cpu = r->cpu, .tid = r->tid, .site = i};
        t->dx_count++;
        return true;
    }
    suspend_event(&t->suspend, i, r->tid, us, v);
    if (i >= TE_sd_begin && i <= TE_sd_end)
        return true;
    if (i >= TE_fs_flags) {
        t->sender_value = i == TE_fs_flags || i == TE_fs_test ? (v[0] >> 6) & 1 : v[0];
        return true;
    }
    if (i >= TE_pm_begin) {
        /* The shared sender also runs outside normal initialization.
         * Charge every hit to the profile, but only spend PH rows on
         * dispatch inside the bracket. Keep competing tasks visible. */
        if (i == TE_ph_cmd || i == TE_ph_cmd_end)
            t->in_cmd = i == TE_ph_cmd;
        if (i >= TE_ph_write_ms && i <= TE_ph_awake && !t->in_cmd)
            return true;
        struct panel_note note = {us, (unsigned)v[0], r->cpu, r->tid, i};
        if (!t->on_seen) {
            t->before[t->pre_count++ % COUNT(t->before)] = note;
        } else {
            if (t->post_count < COUNT(t->after))
                t->after[t->post_count] = note;
            t->post_count++;
        }
        return true;
    }
    unsigned a = v[0], b = v[1];
    if (t->phase == 5 && i >= TE_enable) {
        t->last_activity = us;
        if (us == t->last) t->flags |= 8;
    }
    if (i == TE_panel) {
        if (t->phase || !r->tid)
            return false;
        t->tid = r->tid;
        t->phase = 1;
    }
    if (i <= TE_tail_put || i == TE_enable || i == TE_clear || i == TE_reset ||
        (t->phase && t->phase <= 8 && i != TE_compare))
        te_note(t, r, te_sites[i].name + 4, v[0], v[1]);
    if (i == TE_panel)
        return true;
    if (i >= TE_outer && i <= TE_drop && r->tid != t->tid) {
        /* Unrelated core waits can occur on other tasks. */
        return i >= TE_inner;
    }
    switch (i) {
    case TE_outer:
        if (t->phase != 1) return false;
        t->phase = a ? 11 : 2;
        break;
    case TE_wait:
        if (t->phase != 2) return false;
        t->phase = 3;
        break;
    case TE_inner:
        if (t->phase != 3 || a) return false;
        t->phase = b ? 12 : 4;
        break;
    case TE_base:
    case TE_compare:
        if (i == TE_base) {
            if (t->phase != 4) return false;
            t->phase = 5;
            t->initial = v[0];
            t->start = us;
            t->boundary = t->flags & 7;
        } else {
            if (t->phase != 5 || v[0] != t->initial || t->current != t->initial)
                return false;
            t->queued = true;
        }
        t->current = v[1];
        t->last = us;
        t->comparisons++;
        if (t->last_activity == us) t->flags |= 8;
        t->snapshot = t->running;
        break;
    case TE_finish:
        if (t->phase != 5 || !t->queued || (!!a != (t->initial != t->current)))
            return false;
        t->phase = 6;
        t->result = a ? 2 : 1;
        break;
    case TE_drop:
        if (a) return false;
        if (t->phase == 5 && !t->queued && t->initial != t->current)
            t->result = 3;
        else if (t->phase != 6) return false;
        t->phase = 7;
        break;
    case TE_done:
        if (t->phase == 12) t->result = 5;
        else if (t->phase != 7) return false;
        t->phase = 8;
        break;
    case TE_put:
        if (t->phase != 8) return false;
        t->phase = 9;
        break;
    case TE_put_end:
        if (t->phase != 9) return false;
        t->phase = 10;
        break;
    }
    if (i == TE_enable && !v[3] && !v[4]) {
        if (a != 0x80004 || v[2] > 1 || ((b >> 25) & 3) != 3*v[2])
            return false;
        t->output_enable = v[2] != 0;
        t->flags = (t->flags & ~3u) | (v[2] ? 1 : 2);
    }
    if (i == TE_clear && (a != 0x80008 || b != 0x2000000)) return false;
    if (i == TE_reset) t->flags = (t->flags & ~3u) | 4;
    if (t->phase != 5) return true;
    if (i == TE_reset) t->flags |= 16;
    if (i == TE_check) t->flags |= 32;
    if (i == TE_other) t->flags |= 64;
    struct te_counts *c = &t->running;
    typeof(t->call[0]) *call = &t->call[r->cpu];
    if (i == TE_enable && !v[3] && !v[4]) c->enables++;
    if (i == TE_clear) c->clears++;
    if (i == TE_be || i == TE_dispatch) c->dispatch++;
    if (i == TE_rise && !a && b == 1 && (v[2] & 1)) c->rise++;
    if (i == TE_fall && !a && b == 1 && (v[2] & 1)) c->fall++;
    if (i == TE_call_r || i == TE_call_f || i == TE_call_v) {
        if (call->site || a) return false;
        call->site = i;
        call->tid = r->tid;
        c->calls++;
    } else if (i == TE_ret_r || i == TE_ret_f || i == TE_ret_v) {
        if (i == TE_ret_v && !call->site) return true; /* Shared branch target. */
        if (call->site != i-1 || call->tid != r->tid || a > 1 ||
            call->update != call->wake || call->wake != !!a) return false;
        c->accepted += a;
        memset(call, 0, sizeof(*call));
    } else if (call->site && (i == TE_update || i == TE_add || i == TE_wake)) {
        if (call->tid != r->tid || a) return false;
        if (i == TE_update) {
            if (call->update) return false;
            call->update = true;
        } else if (i == TE_add) {
            if (!call->update || call->wake || call->added || !b) return false;
            call->added = true;
            c->adds++;
        } else {
            if (!call->update || call->wake) return false;
            call->wake = true;
            c->wakes++;
        }
    }
    return true;
}

/* Exactly 30 bytes in unpadded base64url. Never let a diagnostic carry into another field. */
static void te_summary(struct te_state *t, char out[45])
{
    const struct te_counts *c = &t->snapshot;
    for (unsigned cpu = 0; cpu < MAX_CPUS; ++cpu)
        if (t->call[cpu].site || t->ack[cpu].word)
            t->invalid = true;
    unsigned fields[] = {
        t->phase == 11 ? 4 : t->result, t->boundary | (t->flags & ~7u), t->comparisons,
        c->reads, c->irq_reads, c->outside, c->irq_bits, c->outside_bits,
        c->dispatch, c->rise, c->fall, c->calls, c->accepted, c->adds,
        c->wakes, c->clears, c->enables, t->initial & 255
    };
    if (!t->phase) {
        out[0] = 0;
        return;
    }
    if (t->invalid || (t->phase != 10 && t->phase != 11)) {
        strcpy(out, " te=invalid");
        return;
    }
    static const char alphabet[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    unsigned times[] = {t->start, t->last, c->first};
    unsigned char data[30];
    _Static_assert(COUNT(times)*4 + COUNT(fields) == sizeof(data), "TE summary size");
    for (size_t i = 0; i < COUNT(times); ++i)
        for (unsigned j = 0; j < 4; ++j)
            data[4*i+j] = times[i] >> (24-8*j);
    for (size_t i = 0; i < COUNT(fields); ++i) {
        if (fields[i] > 255) {
            strcpy(out, " te=limit");
            return;
        }
        data[12+i] = fields[i];
    }
    memcpy(out, " te=", 4);
    for (unsigned i = 0; i < sizeof(data); i += 3) {
        unsigned value = data[i] << 16 | data[i+1] << 8 | data[i+2];
        for (unsigned j = 0; j < 4; ++j)
            out[4 + 4*(i/3) + j] = alphabet[(value >> (18-6*j)) & 63];
    }
    out[44] = 0;
}
