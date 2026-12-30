// SPDX-License-Identifier: GPL-2.0-only
/* Expectations for the status-aware discovery and probe unwind series. */
static void failed_probe(struct ufs_hba *h, int error)
{
    assert(cold(h) == error);
    assert(sim.exits == 1 && !h->is_powered && !h->is_irq_enabled);
    assert(!sim.queued && !sim.added && !sim.pm && !h->scsi_host_added);
#ifdef REVIEW
    assert(!h->mcq_esi_enabled && !sim.fw_put);
#ifdef QUEUE_PORT
    assert(sim.holds == 1 && sim.releases == 1);
    if (sim.fail_at >= 10) {
        assert(!sim.partial && !sim.cq && !sim.sends);
        assert(sim.step == (sim.fail_at == 10 ? 0 : 4));
        return;
    }
#endif
    if (sim.fail_at == 1 || sim.fail_at >= 7) {
        assert(sim.step == 4 && !sim.cq);
        assert(sim.partial == (sim.fail_at == 1 ? 0 : sim.fail_at == 7 ? 8 :
                               sim.fail_at == 8 ? 78 : 5678));
        return;
    }
#endif
    if (sim.fail_at == 1) {
        assert(!sim.step);
    } else {
        assert(sim.step == 9 && h->ufshcd_state == UFSHCD_STATE_ERROR);
    }
}

static void failed_read(int peer, enum attr a, int rc)
{
    struct ufs_hba h = fresh();
    struct ufs_pa_layer_attr sentinel = { .gear_rx = 9, .gear_tx = 8, .lane_tx = 7 };
    h.max_pwr_info.info = sentinel;
    if (a == PWM)
        inject(peer, HS, 0, 0);
    inject(peer, a, rc, 3);
    failed_probe(&h, rc > 0 ? -EIO : rc);
    assert(!h.max_pwr_info.is_valid && !sim.eq && !sim.changes);
    assert(!memcmp(&sentinel, &h.max_pwr_info.info, sizeof(sentinel)));
    int prior = a == RX ? 0 : a == TX ? 1 : 2 + peer + (a == PWM);
    assert(sim.sends == prior + (peer ? 3 : 1));
    assert(sim.read[peer][a].count == (peer ? 3 : 1));
    if (a == HS)
        assert(!sim.read[peer][PWM].count);
}

int main(void)
{
    int codes[] = { -ETIMEDOUT, -EBUSY, 2 };
    for (unsigned i = 0; i < sizeof(codes) / sizeof(codes[0]); i++) {
        failed_read(0, RX, codes[i]);
        failed_read(0, TX, codes[i]);
        for (int peer = 0; peer <= 1; peer++) {
            failed_read(peer, HS, codes[i]);
            failed_read(peer, PWM, codes[i]);
        }
    }
    puts("PASS 18 terminal lane/gear failures, errno, no partial cache or scan");

    struct ufs_hba h;
    for (int mask = 0; mask < 4; mask++) {
        for (int negotiate = 0; negotiate <= 1; negotiate++) {
            h = fresh();
            sim.negotiate = negotiate;
            if (mask & 1)
                inject(0, HS, 0, 0);
            if (mask & 2)
                inject(1, HS, 0, 0);
            boot(&h);
            int raw = 0x11 + ((mask & 1) ? 0x10 : 0) + ((mask & 2) ? 1 : 0);
            int requested = mask == 2 && negotiate ? 0x11 : raw;
            assert(h.max_pwr_info.is_valid && mode(h.max_pwr_info.info) == raw);
            assert(sim.changes == 1 && mode(sim.last) == requested && sim.eq == 1);
            assert(sim.read[0][PWM].count == !!(mask & 1));
            assert(sim.read[1][PWM].count == !!(mask & 2));
            assert(sim.read[1][HS].count == 1 && !sim.step && h.scsi_host_added);
            int before = sim.sends;
            assert(!ufshcd_reset_and_restore(&h));
            assert(sim.sends == before && sim.changes == 2 && mode(sim.last) == requested);
        }
    }
    puts("PASS 8 HS/PWM negotiation cases, valid cache preserved through reset");
    for (int peer = 0; peer <= 1; peer++) {
        h = fresh();
        inject(peer, HS, 0, 0);
        inject(peer, PWM, 0, 0);
        failed_probe(&h, -EINVAL);
        assert(!h.max_pwr_info.is_valid && !sim.changes);
    }
    for (int lanes = 0; lanes < 4; lanes++) {
        if (lanes == 2)
            continue;
        h = fresh();
        sim.read[0][RX].value = lanes;
        failed_probe(&h, -EINVAL);
        assert(sim.sends == 2 && !sim.eq);
    }
    h = fresh();
    h.quirks = UFSHCD_QUIRK_DME_PEER_ACCESS_AUTO_MODE;
    h.pwr_info.pwr_tx = FAST_MODE;
    h.max_pwr_info.info.gear_tx = 7;
    sim.failures = 1;
    sim.change_error = -EIO;
    assert(ufshcd_get_max_pwr_mode(&h) == -EIO);
    assert(h.max_pwr_info.info.gear_tx == 7 && !h.max_pwr_info.is_valid && sim.sends == 3);
    h = fresh();
    h.quirks = UFSHCD_QUIRK_HIBERN_FASTAUTO;
    boot(&h);
    assert(mode(sim.last) == 0x44);
    h = fresh();
    h.quirks = UFSHCD_QUIRK_SKIP_PH_CONFIGURATION;
    boot(&h);
    assert(!sim.sends && !sim.changes && !sim.step);
    puts("PASS invalid PWM, invalid lanes, stale peer output, FASTAUTO and skip quirks");

    h = fresh();
    inject(1, HS, -ETIMEDOUT, 1);
    boot(&h);
    assert(sim.read[1][HS].count == 2 && mode(sim.last) == 0x11);
    h = fresh();
    inject(1, HS, 2, 1);
#ifdef REVIEW
    boot(&h);
    assert(!sim.warnings && sim.read[1][HS].count == 2 && !sim.read[1][PWM].count);
    h = fresh();
    inject(1, HS, 0, 0);
    inject(1, PWM, 2, 2);
    boot(&h);
    assert(!sim.warnings && sim.read[1][PWM].count == 3 && mode(sim.last) == 0x12);
#else
    failed_probe(&h, -EIO);
    assert(sim.warnings == 2 && !sim.read[1][PWM].count);
#endif
    h = fresh();
    sim.race = true;
    inject(0, HS, -ETIMEDOUT, 1);
    boot(&h);
    assert(!sim.read[0][PWM].count && mode(sim.last) == 0x11);
#ifdef REVIEW
    puts("PASS clean HS and PWM peer retries, timeout retry and completion at expiry");
#ifdef QUEUE_PORT
    h = fresh();
    h.is_irq_enabled = false;
    sim.fail_at = 10;
    failed_probe(&h, -EBUSY);
    h = fresh();
    h.is_irq_enabled = false;
    sim.fail_at = 11;
    failed_probe(&h, -EIO);
    puts("PASS queue IRQ and HCE failures, single clock release on errors and async scan");
#endif
    for (int stage = 7; stage <= 9; stage++) {
        h = fresh();
        sim.fail_at = stage;
        failed_probe(&h, -ENOMEM);
    }
    h = fresh();
    h.mcq_enabled = true;
    h.nr_hw_queues = 4;
    sim.fail_at = 2;
    failed_probe(&h, -EIO);
    assert(!sim.cq);
    assert(!ufshcd_is_user_access_allowed(&h));
    ufs_hwmon_probe(&h, 1);
    ufs_hwmon_probe(&h, 1);
    assert(sim.hwmon_registrations == 1 && h.hwmon_device == &monitor);
    h.ufs_device_wlun = (void *)-1;
    assert(!ufshcd_is_user_access_allowed(&h));
    h.ufs_device_wlun = &h;
    assert(ufshcd_is_user_access_allowed(&h));
    h.shutting_down = true;
    assert(!ufshcd_is_user_access_allowed(&h));
    for (int instance = 0; instance < 2; instance++) {
        h = fresh();
        struct ufs_qcom_host host = {};
        h.variant = &host;
        assert(!ufs_qcom_fw_managed_device_reset(&h));
        ufs_qcom_fw_managed_exit(&h);
        assert(!sim.fw_get && !sim.fw_put);
        sim.fw_enabled = true;
        assert(!ufs_qcom_fw_managed_device_reset(&h));
        assert(sim.fw_get == 1 && sim.fw_put == 1);
        ufs_qcom_fw_managed_exit(&h);
        assert(sim.fw_put == 2);
    }
    puts("PASS partial SCSI registration, pre-MCQ failure, WLUN gate and per-host firmware PM");
#else
    puts("PASS existing peer retry, accumulated UIC error and completed-at-expiry behavior");
#endif

    for (int stage = 1; stage <= 6; stage++) {
        h = fresh();
        sim.fail_at = stage;
        failed_probe(&h, stage == 1 ? -ENOMEM : -EIO);
        assert(!sim.sends);
    }
    h = fresh();
    sim.failures = 1;
    sim.change_error = -ETIMEDOUT;
    failed_probe(&h, -ETIMEDOUT);
    assert(sim.changes == 1 && !sim.resets);
    h = fresh();
    h.quirks = UFSHCD_QUIRK_REINIT_AFTER_MAX_GEAR_SWITCH;
    assert(!cold(&h));
    /* Synthetic invalidation forces rediscovery inside async reinit. */
    h.max_pwr_info.is_valid = false;
    inject(0, HS, -ETIMEDOUT, 2);
    scan(&h);
    assert(h.ufshcd_state == UFSHCD_STATE_ERROR && !sim.added && !sim.step);
    assert(h.scsi_host_added && !sim.exits && sim.changes == 1 && sim.eq == 1);
    puts("PASS partial host, cold failure unwind and async failure ownership");

    /* Pre-stage the variant registrations normally reached via config_mcq. */
    const struct variant_ops qops = { ufs_qcom_abort_esi };
    const struct variant_ops mops = { ufs_mtk_abort_esi };
    for (int qcom = 0; qcom <= 1; qcom++) {
        for (fail_irq = -1; fail_irq < 4; fail_irq++) {
            struct ufs_qcom_host q = {};
            struct ufs_mtk_host m = { .mcq_nr_intr = 4 };
            for (int i = 0; i < 4; i++)
                m.mcq_intr_info[i].irq = i;
            h = fresh();
            h.mcq_enabled = true;
            h.nr_hw_queues = 4;
            h.variant = qcom ? (void *)&q : (void *)&m;
            h.vops = qcom ? &qops : &mops;
            int rc = qcom ? ufs_qcom_config_esi(&h) : ufs_mtk_config_mcq_irq(&h);
            assert(rc == (fail_irq < 0 ? 0 : -EBUSY));
#ifdef REVIEW
            h.mcq_esi_enabled = !rc;
#ifdef QUEUE_PORT
            if (qcom && !rc) {
                assert(sim.enables == 1 && !sim.esi_restores);
                assert(!ufs_qcom_config_esi(&h));
                assert(sim.enables == 2 && sim.esi_restores == 1 && msi_live == 1);
                assert(q.esi_irqs == qi_storage && q.nr_esi_irqs == 4);
                for (int i = 0; i < 4; i++)
                    assert(handlers[i] == &qi_storage[i]);
            }
            if (!qcom) {
                typeof(*h.host) scsi = {};
                h.host = &scsi;
                struct blk_mq_queue_map *map = &scsi.tag_set.map[0];
                map->nr_queues = 4;
                for (int i = 0; i < 4; i++)
                    map->mq_map[i] = i;
                h.mcq_esi_enabled = false;
                affinity(&h);
                assert(!sim.affinity_count);
                h.mcq_esi_enabled = !rc;
                affinity(&h);
                assert(sim.affinity_count == (rc ? 0 : 4));
                map->mq_map[0] = m.mcq_irqs_requested;
                map->nr_queues = 5;
                assert(ufs_mtk_mcq_get_irq(&h, 0) == MTK_MCQ_INVALID_IRQ);
                h.host = NULL;
            }
#endif
            if (!qcom) {
                ufs_mtk_mcq_disable_irq(&h);
                ufs_mtk_mcq_disable_irq(&h);
                ufs_mtk_mcq_enable_irq(&h);
                assert(sim.toggles == (rc ? 0 : 8));
            }
            h.nr_queues[HCTX_TYPE_POLL] = 1;
#endif
            inject(0, HS, -ETIMEDOUT, 1);
            failed_probe(&h, -ETIMEDOUT);
#ifdef REVIEW
            assert(sim.cq == 3 && !q.esi_irqs && !q.nr_esi_irqs && m.mcq_nr_intr == 4);
            if (!qcom) {
                ufs_mtk_mcq_disable_irq(&h);
                ufs_mtk_mcq_enable_irq(&h);
                assert(sim.toggles == (rc ? 0 : 8));
            }
#endif
            assert(!msi_live && !q.esi_enabled && !m.mcq_irqs_requested);
            for (int i = 0; i < 4; i++)
                assert(!handlers[i]);
        }
    }
#ifdef QUEUE_PORT
    for (int bad = 0; bad < 4; bad++) {
        struct ufs_mtk_host m = { .mcq_nr_intr = 4 };
        h = fresh();
        h.mcq_enabled = true;
        h.nr_hw_queues = 4;
        h.variant = &m;
        h.vops = &mops;
        for (int i = 0; i < 4; i++)
            m.mcq_intr_info[i].irq = i;
        fail_irq = bad;
        assert(ufs_mtk_config_esi(&h) == -EBUSY);
        assert(!m.mcq_irqs_requested && !m.mcq_set_intr);
        assert(!ufs_mtk_config_mcq(&h, false));
        assert(!m.mcq_irqs_requested && !m.mcq_set_intr);
        fail_irq = -1;
        assert(!ufs_mtk_config_esi(&h));
        h.mcq_esi_enabled = true;
        assert(m.mcq_irqs_requested == 4 && m.mcq_set_intr);
        assert(!ufs_mtk_config_mcq(&h, false));
        assert(m.mcq_irqs_requested == 4 && m.mcq_set_intr);
        inject(0, HS, -ETIMEDOUT, 1);
        failed_probe(&h, -ETIMEDOUT);
        assert(!m.mcq_irqs_requested && !m.mcq_set_intr);
        for (int i = 0; i < 4; i++)
            assert(!handlers[i]);
    }
    puts("PASS MediaTek non-request configuration and retries after each failed IRQ");
    puts("PASS Qcom and SA8255p hooks, repeated ESI enable, MediaTek affinity ownership");
#endif
    puts("PASS 10 full or partial Qualcomm and MediaTek IRQ setups unwound");

    for (int persistent = 0; persistent <= 1; persistent++) {
        h = fresh();
        inject(0, HS, 0, 0);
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
    puts("PASS legitimate PWM reset recovery on attempt 2 and error restoration after 5");
}
