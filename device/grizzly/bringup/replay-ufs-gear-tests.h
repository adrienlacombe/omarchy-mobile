// SPDX-License-Identifier: GPL-2.0-only
/* Simulate completion and mode requests. Never access a controller. */
static int ufshcd_send_uic_cmd(struct ufs_hba *h, struct uic_command *cmd)
{
    enum attr a;
    switch (cmd->argument1 >> 16) {
    case PA_CONNECTEDRXDATALANES: a = RX; break;
    case PA_CONNECTEDTXDATALANES: a = TX; break;
    case PA_MAXRXHSGEAR: a = HS; break;
    case PA_MAXRXPWMGEAR: a = PWM; break;
    default: assert(false);
    }
    int peer = cmd->command == UIC_CMD_DME_PEER_GET;
    struct response *r = &sim.read[peer][a];
    int rc = ++r->count <= r->failures ? r->status : 0;
    sim.sends++;
    if (rc < 0 && rc != -ETIMEDOUT)
        return rc;
    /* Model dispatch warning and IRQ result accumulation on reused commands. */
#ifdef REVIEW
    assert(!(cmd->argument2 & MASK_UIC_COMMAND_RESULT));
#endif
    if (cmd->argument2 & MASK_UIC_COMMAND_RESULT)
        sim.warnings++;
    sim.completed = rc != -ETIMEDOUT;
    cmd->cmd_active = !sim.completed && !sim.race;
    if (!cmd->cmd_active) {
        cmd->argument2 |= sim.completed ? rc & MASK_UIC_COMMAND_RESULT : 0;
        cmd->argument3 = r->value;
    }
    return ufshcd_wait_for_uic_cmd(h, cmd);
}

static int ufshcd_vops_negotiate_pwr_mode(struct ufs_hba *h,
                                           struct ufs_pa_layer_attr *p,
                                           struct ufs_pa_layer_attr *out)
{
    const struct ufs_host_params host = {
        .desired_working_mode = UFS_HS_MODE, .hs_rx_gear = 5, .hs_tx_gear = 5,
        .rx_pwr_hs = FAST_MODE, .tx_lanes = 2, .rx_lanes = 2, .hs_rate = PA_HS_MODE_B
    };
    return sim.negotiate ? ufshcd_negotiate_pwr_params(&host, p, out) : -ENOTSUPP;
}

static struct ufs_hba fresh(void)
{
    memset(&sim, 0, sizeof(sim));
    sim.read[0][RX].value = sim.read[0][TX].value = 2;
    sim.read[0][HS].value = sim.read[1][HS].value = 5;
    sim.read[0][PWM].value = sim.read[1][PWM].value = 1;
    return (struct ufs_hba){ .lsdb_sup = true, .is_irq_enabled = true, .is_powered = true };
}

static void inject(int peer, enum attr a, int rc, int failures)
{
    struct response *r = &sim.read[peer][a];
    r->status = rc;
    r->failures = failures;
    if (!rc)
        r->value = 0;
}

static int mode(struct ufs_pa_layer_attr p)
{
    return (p.pwr_rx << 4) | p.pwr_tx;
}

static void scan(struct ufs_hba *h)
{
    assert(sim.queued == 1 && sim.pm == 1);
#ifdef QUEUE_PORT
    assert(sim.holds == 1 && !sim.releases);
#endif
    sim.queued--;
    ufshcd_async_scan(h, 0);
#ifdef QUEUE_PORT
    assert(sim.releases == 1);
#endif
    assert(!sim.pm);
}

static void boot(struct ufs_hba *h)
{
    assert(!cold(h));
    scan(h);
    assert(sim.added == 1 && h->ufshcd_state == UFSHCD_STATE_OPERATIONAL);
}

#ifdef FIXED
#include "replay-ufs-gear-fixed.h"
#else
int main(void)
{
    struct ufs_hba h = fresh();
    boot(&h);
    assert(sim.sends == 4 && mode(sim.last) == 0x11 && sim.last.gear_rx == 5);
    puts("PASS HS control 0x11");
    int codes[] = { 0, -ETIMEDOUT, 2 };
    for (int peer = 0; peer <= 1; peer++) {
        for (int i = 0; i < 3; i++) {
            int rc = codes[i], attempts = peer && rc ? 3 : 1;
            h = fresh();
            inject(peer, HS, rc, 3);
            u32 value = 99;
            assert(ufshcd_dme_get_attr(&h, UIC_ARG_MIB(PA_MAXRXHSGEAR), &value, peer) == rc);
            assert(!value && sim.sends == attempts);
            for (int negotiate = 0; negotiate <= 1; negotiate++) {
                h = fresh();
                sim.negotiate = negotiate;
                inject(peer, HS, rc, 3);
                boot(&h);
                assert(sim.read[peer][HS].count == attempts && sim.read[peer][PWM].count == 1);
                int raw = peer ? 0x12 : 0x21;
                assert(h.max_pwr_info.is_valid && mode(h.max_pwr_info.info) == raw);
                int final = peer && negotiate ? 0x11 : raw;
                assert(mode(sim.last) == final && sim.changes == 1);
                if (peer && negotiate)
                    assert(sim.last.gear_rx == 1 && sim.last.gear_tx == 1);
                int before = sim.sends;
                sim.read[peer][HS].value = 5;
                sim.read[peer][HS].failures = 0;
                assert(!ufshcd_get_max_pwr_mode(&h));
                assert(!ufshcd_reset_and_restore(&h));
                assert(sim.sends == before && sim.changes == 2 && mode(sim.last) == final);
                printf("PASS peer=%d HS_rc=%d attempts=%d negotiate=%d cache=%02x request=%02x reset=%02x rereads=0\n",
                       peer, rc, attempts, negotiate, raw, final, mode(sim.last));
            }
            h = fresh();
            inject(peer, HS, 0, 0);
            inject(peer, PWM, rc, 3);
            assert(ufshcd_get_max_pwr_mode(&h) == -EINVAL);
            assert(sim.read[peer][PWM].count == attempts);
            h = fresh();
            inject(peer, HS, 0, 0);
            inject(peer, PWM, rc, 3);
            boot(&h);
            int before = sim.sends;
            assert(!h.max_pwr_info.is_valid && !sim.changes && mode(h.pwr_info) == 0x55);
            sim.read[peer][HS].value = 5;
            assert(!ufshcd_reset_and_restore(&h));
            assert(!h.max_pwr_info.is_valid && !sim.changes && before == sim.sends);
        }
    }
    puts("PASS invalid PWM on either side skips gear change through scan and reset");
    for (int peer = 0; peer <= 1; peer++) {
        h = fresh();
        inject(peer, HS, -ETIMEDOUT, 3);
        inject(peer, PWM, -ETIMEDOUT, 3);
        boot(&h);
        assert(!sim.changes && !h.max_pwr_info.is_valid);
        sim.read[peer][HS].failures = 0;
        assert(!ufshcd_host_reset_and_restore(&h));
        assert(!sim.changes && !h.max_pwr_info.is_valid);
        /* Explicit rediscovery control, not part of the ordinary reset path. */
        assert(!ufshcd_get_max_pwr_mode(&h));
        assert(mode(h.max_pwr_info.info) == 0x11 && h.max_pwr_info.is_valid);
    }
    h = fresh();
    inject(0, HS, 0, 0);
    inject(1, HS, 0, 0);
    boot(&h);
    assert(mode(sim.last) == 0x22);
    puts("PASS double timeout vs explicit rediscovery and dual valid zero");
    h = fresh();
    inject(1, HS, -ETIMEDOUT, 1);
    boot(&h);
    assert(sim.read[1][HS].count == 2 && mode(sim.last) == 0x11);
    h = fresh();
    inject(1, HS, 2, 1);
    boot(&h);
    assert(sim.read[1][HS].count == 3 && sim.warnings == 2 && mode(sim.last) == 0x12);
    h = fresh();
    sim.race = true;
    inject(0, HS, -ETIMEDOUT, 1);
    boot(&h);
    assert(!sim.read[0][PWM].count && mode(sim.last) == 0x11);
    h = fresh();
    h.quirks = UFSHCD_QUIRK_DME_PEER_ACCESS_AUTO_MODE;
    h.pwr_info.pwr_tx = FAST_MODE;
    sim.failures = 1;
    sim.change_error = -EIO;
    u32 old = 7;
    assert(ufshcd_dme_peer_get(&h, UIC_ARG_MIB(PA_MAXRXHSGEAR), &old) == -EIO);
    assert(old == 7 && !sim.sends);
    puts("PASS peer retry, accumulated UIC error, completed-at-expiry and pre-switch failure");
    h = fresh();
    sim.read[0][RX].value = 1;
    assert(ufshcd_get_max_pwr_mode(&h) == -EINVAL && sim.sends == 2);
    h = fresh();
    h.quirks = UFSHCD_QUIRK_REINIT_AFTER_MAX_GEAR_SWITCH;
    inject(0, HS, 0, 0);
    inject(0, PWM, -ETIMEDOUT, 1);
    assert(!cold(&h) && !h.max_pwr_info.is_valid);
    sim.read[0][HS].value = 5;
    scan(&h);
    assert(h.max_pwr_info.is_valid && sim.added && sim.read[0][HS].count == 2);
    h = fresh();
    h.quirks = UFSHCD_QUIRK_REINIT_AFTER_MAX_GEAR_SWITCH;
    inject(0, HS, -ETIMEDOUT, 1);
    assert(!cold(&h));
    sim.failures = 2;
    sim.change_error = -ETIMEDOUT;
    scan(&h);
    assert(!sim.added && sim.read[0][HS].count == 1 && h.ufshcd_state == UFSHCD_STATE_ERROR);
    puts("PASS lane guard and async reinit with invalid vs valid cache");
    for (int i = 1; i < 3; i++) {
        h = fresh();
        inject(0, HS, -ETIMEDOUT, 1);
        sim.failures = 1;
        sim.change_error = codes[i];
        assert(cold(&h) == (i == 1 ? -ETIMEDOUT : -EIO));
        assert(mode(sim.last) == 0x21 && sim.exits == 1 && !h.is_irq_enabled && !h.is_powered);
        assert(!sim.queued && !sim.resets && sim.pm == 1);
    }
    for (int persistent = 0; persistent <= 1; persistent++) {
        h = fresh();
        inject(0, HS, -ETIMEDOUT, 1);
        boot(&h);
        int before = sim.sends;
        h.saved_err = 4;
        h.saved_uic_err = 8;
        sim.failures = persistent ? 6 : 2;
        sim.change_error = -ETIMEDOUT;
        assert(ufshcd_reset_and_restore(&h) == (persistent ? -ETIMEDOUT : 0));
        assert(sim.resets == (persistent ? 5 : 2) && sim.changes == sim.resets + 1);
        assert(sim.sends == before && mode(sim.last) == 0x21);
        assert(h.saved_err == (persistent ? 4 : 0) && h.saved_uic_err == (persistent ? 8 : 0));
        assert(h.ufshcd_state == (persistent ? UFSHCD_STATE_ERROR : UFSHCD_STATE_OPERATIONAL));
    }
    puts("PASS cold failure exits, later recovery succeeds on 2 or restores errors after 5");
}
#endif
