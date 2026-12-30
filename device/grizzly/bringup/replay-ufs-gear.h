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
struct ufs_hba {
    struct { struct ufs_pa_layer_attr info; bool is_valid; } max_pwr_info;
    struct ufs_pa_layer_attr pwr_info;
    struct { bool f_power_on_wp_en; } dev_info;
    int quirks, ufshcd_state, dev_ref_clk_freq, ee_usr_mask;
    u32 saved_err, saved_uic_err;
    bool is_powered, eh_wq, force_reset, mcq_enabled, pm_op_in_progress, silence_err_logs, is_irq_enabled;
    void *dme_qos_sysfs_handle, *active_uic_cmd;
};
enum attr { RX, TX, HS, PWM };
struct response { int status, failures, count; u32 value; };
static struct {
    struct response read[2][4];
    int sends, changes, change_error, failures, resets, exits, queued, added, pm, warnings;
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
