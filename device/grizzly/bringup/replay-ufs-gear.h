// SPDX-License-Identifier: GPL-2.0-only
/* Host-only types and boundaries for the extracted functions. */
#include <assert.h>
#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* Linux arm64 timeout number, including on Darwin hosts. */
#undef ETIMEDOUT
#define ETIMEDOUT 110
#define UFS_PWM_G1 1
#define UFS_LANE_1 1
#define UFSHCD_QUIRK_SKIP_DEF_UNIPRO_TIMEOUT_SETTING 16
typedef uint32_t u32;
typedef uint8_t u8;
typedef int ktime_t, async_cookie_t;
enum ufshcd_pmc_policy { UFSHCD_PMC_POLICY_DONT_FORCE };
enum { DME_LOCAL, DME_PEER, UIC_CMD_DME_GET, UIC_CMD_DME_PEER_GET,
       UFSHCD_STATE_RESET, UFSHCD_STATE_ERROR, UFSHCD_STATE_OPERATIONAL,
       UFSHCD_STATE_EH_SCHEDULED_NON_FATAL, LS_MODE, UFS_HS_MODE };
enum { UFSHCD_QUIRK_DME_PEER_ACCESS_AUTO_MODE = 1, UFSHCD_QUIRK_HIBERN_FASTAUTO = 2,
       UFSHCD_QUIRK_SKIP_PH_CONFIGURATION = 4, UFSHCD_QUIRK_REINIT_AFTER_MAX_GEAR_SWITCH = 8 };
struct uic_command { u32 command, argument1, argument2, argument3; bool cmd_active; };
struct ufs_host_params {
    u32 desired_working_mode, hs_rx_gear, hs_tx_gear, pwm_rx_gear, pwm_tx_gear;
    u32 rx_pwr_hs, rx_pwr_pwm, tx_lanes, rx_lanes, hs_rate;
};
struct ufs_pa_layer_attr { u32 lane_rx, lane_tx, pwr_rx, pwr_tx, gear_rx, gear_tx, hs_rate; };
struct ufs_hba;
struct variant_ops { void (*abort_esi)(struct ufs_hba *); };
struct blk_mq_queue_map { unsigned nr_queues, mq_map[4]; };
struct blk_mq_tag_set { struct blk_mq_queue_map map[1]; int nr_hw_queues, queue_depth; void *ops; };
struct ufs_hba {
    bool lsdb_sup, mcq_esi_enabled, shutting_down;
    struct { struct blk_mq_tag_set tag_set; } *host;
    int ahit;
    int nutmrs, eh_work, eeh_work;
    struct blk_mq_tag_set tmf_tag_set;
    void *tmf_queue, *tmf_rqs, *ufs_device_wlun;
    struct device *dev, *hwmon_device;
    void *variant;
    const struct variant_ops *vops;
    int nr_hw_queues, nr_queues[1];
    struct { struct ufs_pa_layer_attr info; bool is_valid; } max_pwr_info;
    struct ufs_pa_layer_attr pwr_info;
    struct { bool f_power_on_wp_en; } dev_info;
    int quirks, ufshcd_state, dev_ref_clk_freq, ee_usr_mask;
    u32 saved_err, saved_uic_err;
    bool scsi_host_added, is_powered, eh_wq, force_reset, mcq_enabled, pm_op_in_progress, silence_err_logs, is_irq_enabled;
    void *dme_qos_sysfs_handle, *active_uic_cmd;
};
enum attr { RX, TX, HS, PWM };
struct response { int status, failures, count; u32 value; };
static struct {
    struct response read[2][4];
    int sends, changes, change_error, failures, resets, exits, queued, added, pm, warnings;
    int step, fail_at, eq, partial, masks, cq, toggles, fw_put, fw_get;
    bool fw_enabled;
    int hwmon_registrations;
    int holds, releases, esi_restores, enables, affinity_count;
    bool negotiate, completed, race;
    struct ufs_pa_layer_attr last;
} sim;

#define UIC_ARG_MIB(x) ((u32)(x) << 16)
#define ENOTSUPP 524
#define REF_CLK_FREQ_INVAL (-1)
#define min_t(t,a,b) ((t)(a) < (t)(b) ? (t)(a) : (t)(b))
#define wait_for_completion_timeout(...) sim.completed
#define ufshcd_dme_set(...) ((void)0)
#define ufshcd_vops_pwr_change_notify(...) ((void)0)
#define ufshcd_uic_change_pwr_mode(h,byte) change(pwr_mode, (byte))
static int change(const struct ufs_pa_layer_attr *p, u32 byte)
{
    assert(byte == ((p->pwr_rx << 4) | p->pwr_tx));
    sim.last = *p;
    return ++sim.changes <= sim.failures ? sim.change_error : 0;
}
static int ufshcd_send_uic_cmd(struct ufs_hba *, struct uic_command *);
static int ufshcd_vops_negotiate_pwr_mode(struct ufs_hba *,
                                           struct ufs_pa_layer_attr *,
                                           struct ufs_pa_layer_attr *);
#define pm_runtime_get_sync(...) (++sim.pm)
#define pm_runtime_put_sync(...) (--sim.pm)
#define async_schedule(...) (++sim.queued)
#define ufshcd_add_lus(...) (++sim.added, 0)
#define ufshcd_device_reset(...) (++sim.resets)
#define ufshcd_vops_exit(...) (++sim.exits)
#define ufshcd_query_flag_retry(...) 1
#define sysfs_get_dirent(...) NULL
#define ufshcd_config_tx_eq_settings(...) 0
#define ufshcd_device_geo_params_init(...) 0
#define ufs_get_device_desc(...) 0
#define ufshcd_get_op_mode(...) 0
#define ufshcd_verify_dev_init(...) 0
#define ufshcd_complete_dev_init(...) 0
#define ufshcd_link_startup(h) (ufshcd_init_pwr_info(h), 0)
#define ufshcd_hba_enable(...) 0
#define ktime_get() 0
#define is_mcq_supported(...) false
#define ufshcd_is_clkscaling_supported(...) false
#define ufshcd_is_clkgating_allowed(...) false
#define ufshcd_is_rpm_autosuspend_allowed(...) false
#define dev_err(...) ((void)0)
#define dev_dbg(...) ((void)0)
#define dev_warn(...) ((void)0)
#define pr_info(...) ((void)0)
#define lockdep_assert_held(...) ((void)0)
#define spin_lock_irqsave(...) ((void)0)
#define spin_unlock_irqrestore(...) ((void)0)
#define ufshcd_set_rtt(...) ((void)0)
#define ufshcd_get_ref_clk_gating_wait(...) ((void)0)
#define ufshcd_retrieve_tx_eq_settings(...) ((void)0)
#define ufshcd_tune_unipro_params(...) ((void)0)
#define ufshcd_set_ufs_dev_active(...) ((void)0)
#define atomic_set(...) ((void)0)
#define sysfs_notify_dirent(...) ((void)0)
#define ufshcd_force_reset_auto_bkops(...) ((void)0)
#define ufshcd_set_timestamp_attr(...) ((void)0)
#define ufshcd_set_dev_ref_clk(...) ((void)0)
#define WARN_ON_ONCE(...) ((void)0)
#define ufshcd_clear_dbg_ufs_stats(...) ((void)0)
#define ufshcd_set_link_active(...) ((void)0)
#define ufshcd_config_mcq(...) ((void)0)
#define ufshcd_mcq_enable(...) ((void)0)
#define ufs_put_device_desc(...) ((void)0)
#define ufshcd_hba_stop(...) ((void)0)
#define ufshcd_print_evt_hist(...) ((void)0)
#define ufshcd_print_host_state(...) ((void)0)
#define ufshcd_print_pwr_info(...) ((void)0)
#define ufshcd_set_active_icc_lvl(...) ((void)0)
#define ufshcd_configure_wb(...) ((void)0)
#define ufshcd_write_ee_control(...) ((void)0)
#define ufshcd_configure_auto_hibern8(...) ((void)0)
#define trace_ufshcd_init(...) ((void)0)
#define down(...) ((void)0)
#define up(...) ((void)0)
#define ufshcd_complete_requests(...) ((void)0)
#define ufshcd_scale_clks(...) ((void)0)
#define ufshcd_update_evt_hist(...) ((void)0)
#define scsi_report_bus_reset(...) ((void)0)
#define ufs_sysfs_add_nodes(...) ((void)0)
#define device_enable_async_suspend(...) ((void)0)
#define ufshcd_pm_qos_init(...) ((void)0)
#define ufshcd_pm_qos_exit(...) ((void)0)
#define ufshcd_exit_clk_scaling(...) ((void)0)
#define ufshcd_exit_clk_gating(...) ((void)0)
#define destroy_workqueue(...) ((void)0)
#define ufs_debugfs_hba_exit(...) ((void)0)
#define ufshcd_setup_vreg(...) ((void)0)
#define ufshcd_setup_clocks(...) ((void)0)
#define ufshcd_setup_hba_vreg(...) ((void)0)
#define sysfs_put(...) ((void)0)

#ifdef FIXED
/* A successful host add owns one full set of resources before the PM get. */
#ifndef REVIEW
static int add_host(struct ufs_hba *h)
{
    if (sim.fail_at == 1)
        return -ENOMEM;
    assert(!h->scsi_host_added);
    h->scsi_host_added = true;
    return 0;
}
#endif
static void unwind(int step)
{
#ifdef REVIEW
    if (!sim.pm && step >= 5) {
        sim.partial = 10 * sim.partial + step;
        return;
    }
    assert(sim.step + 1 == step && !sim.exits);
#else
    assert(sim.step + 1 == step && sim.pm == 1 && !sim.exits);
#endif
    sim.step = step;
}
#define ufshcd_add_scsi_host(h) add_host(h)
#define disable_work_sync(...) unwind(1)
#define ufs_hwmon_remove(...) unwind(2)
#define ENOPARAM 519
#define HCTX_TYPE_POLL 0
#define MTK_MCQ_INVALID_IRQ UINT32_MAX
struct ufs_qcom_irq { int irq, idx; struct ufs_hba *hba; };
struct ufs_qcom_host {
    bool esi_enabled, fw_initial_reset_done;
    int nr_esi_irqs, esi_msg;
    struct ufs_qcom_irq *esi_irqs;
    struct { int major; } hw_ver;
};
struct ufs_mtk_host {
    u32 mcq_irqs_requested, mcq_nr_intr;
    bool is_mcq_intr_enabled, mcq_set_intr;
    struct { u32 qid, irq; } mcq_intr_info[4];
};
static struct ufs_qcom_irq qi_storage[4];
static void *handlers[4];
static int fail_irq, msi_live;
static int request_handler(int irq, void *data)
{
    assert(irq >= 0 && irq < 4 && !handlers[irq]);
    if (irq == fail_irq)
        return -EBUSY;
    handlers[irq] = data;
    return 0;
}
static void release_handler(int n, void *data, struct ufs_hba *h)
{
    if (data == h) {
#ifdef REVIEW
        assert(sim.masks == 1);
#endif
        unwind(3);
        return;
    }
    assert(sim.step == 3 || (!sim.step && !sim.pm));
    assert(n >= 0 && n < 4 && handlers[n] == data);
    handlers[n] = NULL;
}
static void free_vectors(void)
{
    assert(msi_live == 1);
    for (int i = 0; i < 4; i++)
        assert(!handlers[i]);
    msi_live = 0;
}
#define ufshcd_get_variant(h) ((h)->variant)
#define platform_device_msi_init_and_alloc_irqs(...) (msi_live++, 0)
#define platform_device_msi_free_irqs_all(...) free_vectors()
#define devm_kcalloc(...) qi_storage
#define devm_kfree(...) ((void)0)
#define msi_get_virq(d,i) (i)
#define devm_request_irq(d,n,handler,flags,name,data) request_handler(n, data)
#define devm_free_irq(d,n,data) release_handler(n, data, hba)
#define ufshcd_rmwl(...) ((void)0)
#define ufshcd_mcq_enable_esi(...) ((void)0)
#define cancel_work_sync(...) unwind(4)
#define blk_mq_destroy_queue(...) unwind(5)
#define blk_put_queue(...) unwind(6)
#define blk_mq_free_tag_set(...) unwind(7)
#define scsi_remove_host(...) unwind(8)
#define pm_runtime_put_noidle(...) do { unwind(9); sim.pm--; } while (0)
#undef ufshcd_link_startup
#undef ufshcd_verify_dev_init
#undef ufshcd_complete_dev_init
#undef ufshcd_device_geo_params_init
#undef ufs_get_device_desc
#undef ufshcd_retrieve_tx_eq_settings
#define ufshcd_link_startup(h) (ufshcd_init_pwr_info(h), sim.fail_at == 2 ? -EIO : 0)
#define ufshcd_verify_dev_init(...) (sim.fail_at == 3 ? -EIO : 0)
#define ufshcd_complete_dev_init(...) (sim.fail_at == 4 ? -EIO : 0)
#define ufshcd_device_geo_params_init(...) (sim.fail_at == 5 ? -EIO : 0)
#define ufs_get_device_desc(...) (sim.fail_at == 6 ? -EIO : 0)
#define ufshcd_retrieve_tx_eq_settings(...) (++sim.eq)
#endif
#ifdef REVIEW
#undef ufshcd_add_scsi_host
#undef disable_work_sync
#undef devm_kcalloc
#define devm_kcalloc(d,n,s,g) ((void *)(sim.fail_at == 9 ? NULL : qi_storage))
static bool use_mcq_mode;
static int ufshcd_tmf_ops;
#define ufshcd_alloc_mcq(...) 0
#define ufshcd_mcq_disable(...) ((void)0)
#define scsi_add_host(...) (sim.fail_at == 1 ? -ENOMEM : 0)
#define blk_mq_alloc_tag_set(...) (sim.fail_at == 7 ? -ENOMEM : 0)
#define blk_mq_alloc_queue(...) (sim.fail_at == 8 ? (void *)-1 : (void *)1)
#define IS_ERR(p) ((p) == (void *)-1)
#define IS_ERR_OR_NULL(p) (!(p) || IS_ERR(p))
#define PTR_ERR(p) (-ENOMEM)
#define READ_ONCE(p) (p)
#define disable_work_sync(w) unwind((w) == &hba->eeh_work ? 1 : 4)
#define REG_CQIE 0
#define mcq_opr_base(h,k,i) (i)
#define writel(v,n) do { assert(!(v) && (n) == sim.cq && !sim.masks); sim.cq++; } while (0)
#define ufshcd_writel(h,v,r) do { assert(!(v) && sim.step == 2); sim.masks++; } while (0)
#define enable_irq(i) do { assert(handlers[i]); sim.toggles++; } while (0)
#define disable_irq(i) enable_irq(i)
struct device { int id; };
static struct device monitor;
static struct ufs_hwmon_data { struct ufs_hba *hba; u8 mask; } hwmon_data;
#define kzalloc_obj(x) (&hwmon_data)
#define kfree(x) ((void)0)
#define hwmon_device_register_with_info(...) (++sim.hwmon_registrations, &monitor)
#define pm_runtime_enabled(d) sim.fw_enabled
#undef pm_runtime_put_sync
#define pm_runtime_put_sync(d) do { if (sim.pm) sim.pm--; else sim.fw_put++; } while (0)
#define pm_runtime_resume_and_get(d) (++sim.fw_get, 0)
#endif

#ifdef QUEUE_PORT
/* Replay from the probe clock hold, with no controller or IRQ access. */
#define ufshcd_hold(h) do { assert(!sim.holds); sim.holds++; } while (0)
static void ufshcd_release(struct ufs_hba *hba)
{
    assert(sim.holds == 1 && !sim.releases && !sim.exits);
    sim.releases++;
}
#define ufshcd_init_clk_scaling(...) ((void)0)
#define ufshcd_init_crypto(...) ((void)0)
#define INIT_DELAYED_WORK(...) ((void)0)
#define ufshcd_is_auto_hibern8_supported(...) false
#define FIELD_PREP(...) 0
#define ufs_debugfs_hba_init(...) ((void)0)
#define ufs_fault_inject_hba_init(...) ((void)0)
#define ufshcd_readl(...) ((u32)0)
#define REG_INTERRUPT_STATUS 1
#define REG_INTERRUPT_ENABLE 2
#undef ufshcd_writel
static void ufshcd_writel(struct ufs_hba *hba, u32 value, u32 reg)
{
    if (sim.step) {
        assert(!value && reg == REG_INTERRUPT_ENABLE && sim.step == 2);
        sim.masks++;
    }
}
#undef devm_request_irq
#define devm_request_irq(d,n,handler,flags,name,data) \
    ((void *)(data) == hba ? (sim.fail_at == 10 ? -EBUSY : 0) : request_handler(n, data))
/* The cold slice includes the initial reset. Count recovery resets separately. */
#undef ufshcd_device_reset
#define ufshcd_device_reset(h) do { if (sim.releases || sim.pm) sim.resets++; } while (0)
#undef ufshcd_hba_enable
#define ufshcd_hba_enable(...) (sim.fail_at == 11 ? -EIO : 0)
#undef ufshcd_mcq_enable_esi
#define ufshcd_mcq_enable_esi(...) (++sim.enables)
static void ufshcd_mcq_config_esi(struct ufs_hba *hba, int *msg)
{
    struct ufs_qcom_host *host = hba->variant;
    assert(msg == &host->esi_msg && msi_live == 1);
    sim.esi_restores++;
}
#define HCTX_TYPE_DEFAULT 0
#define nr_cpu_ids 4
#define cpumask_of(cpu) (cpu)
#define dev_info(...) ((void)0)
static int irq_set_affinity(unsigned irq, unsigned cpu)
{
    assert(irq < 4 && handlers[irq] && cpu < 4);
    sim.affinity_count++;
    return 0;
}
#endif
