#pragma once

#include <drivers/dmc/dmc_poll.h>
#include <drivers/dmc/dmc_timing.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
	uint32_t gnr_con;
	uint32_t lp_con;
	uint32_t cal_con0;
	uint32_t cal_con1;
	uint32_t cal_con4;
	uint32_t cal_con5;
	uint32_t dvfs_con;
	uint32_t prbs_con0;
} dmc_phy_settings_t;

typedef struct {
	uint32_t enable_cbt;
	uint32_t enable_write_leveling;
	uint32_t enable_soc_vref_trn;
	uint32_t enable_memory_vref_trn;
	uint32_t enable_all_lv_read_trn;
	uint32_t enable_all_lv_write_trn;
	uint32_t unknown_18;
	uint32_t enable_dca_trn;
	uint32_t enable_storage_saving;
	uint32_t upd_range_ext;
	uint32_t upd_range;
	uint32_t lock_average_en;
	uint32_t average_window_size;
	uint32_t glitch_removal_length;
	uint32_t vref_trn_save_dq;
	uint32_t unknown_3c;
	uint32_t enable_wck2dqi_trn;
	uint32_t enable_wr_cycle_trn;
} dmc_phy_policy_t;

typedef struct {
	uint32_t con[7];
	uint32_t clkmode;
	uint32_t wck2cksync[2];
	uint32_t schd_time[4];
	uint32_t rdlvl_incr_adj;
	uint32_t wrtrn_para;
} dmc_phy_timing_t;

typedef struct {
	const dmc_phy_settings_t *settings;
	const dmc_phy_policy_t *policy;
	dmc_phy_timing_t *boot;
	dmc_phy_timing_t *target;
	uint64_t ect_key;
	uint32_t frequency_mhz;
	uint32_t rank_mask;
	uint32_t mr3;
} dmc_phy_config_t;

const dmc_phy_settings_t *dmc_phy_default_settings(void);
int dmc_phy_capture_read_deskew(uint32_t channel, uint32_t rank, uint8_t pattern_run[0x6c], uint8_t *training_data, const dmc_phy_policy_t *policy, const dmc_phy_timing_t *boot);
int dmc_phy_restore_read_code(uint32_t channel, uint32_t rank, uint32_t level, uint8_t *training_data, const uint8_t *channel0_data, const dmc_phy_policy_t *policy, uint32_t cycle_disable);
int dmc_phy_capture_write_deskew(uint32_t channel, uint32_t rank, uint8_t pattern_run[0x6c], uint8_t *training_data, const dmc_phy_policy_t *policy, const dmc_phy_timing_t *boot);
int dmc_phy_restore_write_code(uint32_t channel, uint32_t rank, uint32_t level, uint8_t *training_data, const uint8_t *channel0_data, const dmc_phy_policy_t *policy, uint32_t cycle_disable);
int dmc_phy_training_slot(const dmc_phy_policy_t *policy, const uint8_t *channel0_data, uint32_t level);
int dmc_phy_save_training(uint32_t channel, uint32_t rank, uint32_t mask, int16_t level_offset, uint32_t level, uint8_t *training_base, const dmc_phy_policy_t *policy, const dmc_phy_timing_t *boot);
int dmc_phy_restore_rw(uint32_t channel, uint32_t rank, uint32_t mask, uint32_t level, uint8_t *training_base, const dmc_phy_policy_t *policy, uint32_t cycle_disable);
int dmc_phy_restore_training(uint32_t channel, uint32_t rank, uint32_t level, uint8_t *training_base, const dmc_phy_policy_t *policy, const dmc_phy_timing_t *boot, uint32_t cycle_disable);
uint32_t dmc_phy_per_dvfs_train_disable(uint32_t channel, uint32_t disable);
int dmc_phy_set_wr_cycle_mode(uint32_t channel, uint32_t enable, uint32_t mode, uint32_t threshold);
int dmc_phy_enable_prbs_training(uint32_t channel, uint32_t rank, uint32_t write_latency, uint32_t training);
int dmc_phy_disable_prbs_training(uint32_t channel, uint32_t training);
int dmc_phy_get_prbs_offset(uint32_t channel, uint32_t write, uint16_t offsets[2]);
int dmc_phy_clear_prbs_value(uint32_t channel);
int dmc_phy_read_parameters(const dmc_timing_selection_t *selection, dmc_phy_timing_t *timing, dmc_phy_policy_t *policy);
int dmc_phy_postset(uint32_t channel, uint32_t bank, dmc_phy_config_t *config);
int dmc_phy_ca_preset(uint32_t channel, const dmc_phy_config_t *config);
int dmc_phy_preset(uint32_t channel, uint32_t dvfs_mode, dmc_phy_config_t *config);
uint32_t dmc_phy_set_fsbst(uint32_t channel, uint32_t enable);
int dmc_phy_set_vref(uint32_t channel, uint32_t vref, uint32_t timing_set);
int dmc_phy_set_duty(uint32_t channel, int32_t duty);
int dmc_phy_set_duty_enable(uint32_t channel, uint32_t enable);
int dmc_phy_set_cal_vtc_en(uint32_t channel, uint32_t enable);
int dmc_phy_training_read_latency(uint32_t mr2, uint32_t mr19, uint32_t mr18, uint32_t dbi_enable, uint32_t *latency);
int dmc_phy_set_dbi_for_training(uint32_t channel, uint32_t training_type, uint32_t read_latency, uint32_t dbi_enable, uint32_t timing_set);
int dmc_phy_apply_training_timing(uint32_t training_type, uint8_t *mc_timing, uint8_t *phy_timing, uint8_t *dram_mr, uint32_t mr_count, uint64_t ect_key);
int dmc_phy_io_zq_cal(uint32_t channel, const dmc_poll_service_t *service);
int dmc_phy_io_zq_force(uint32_t channel, uint32_t pull_up, uint32_t pull_down, const dmc_poll_service_t *service);
int dmc_ap_zq_calibration(const dmc_poll_service_t *service, uint8_t *using_fuses);
int dmc_phy_dll_resync(uint32_t channel);
int dmc_phy_clkm_cg_enable(uint32_t channel, int enable);
int dmc_phy_dll_enable(uint32_t channel);
int dmc_phy_dll_disable(uint32_t channel, uint32_t force);
int dmc_phy_dll_check_locked(uint32_t channel, const dmc_poll_service_t *service);
int dmc_phy_dll_get_lock_value(uint32_t channel, int mode);
int dmc_phy_set_training_mode(uint32_t channel, int restore_saved_state);
int dmc_phy_run_training(uint32_t channel, uint32_t rank, uint32_t training, uint32_t configured_rank_mask);
int dmc_phy_set_read_training_pattern(uint32_t channel, const uint8_t pattern[2], const uint8_t invert[2]);
int dmc_phy_set_write_training_pattern(uint32_t channel, const uint8_t pattern[16], const uint8_t invert[16]);
int dmc_phy_set_offset(uint32_t channel, uint32_t type, uint32_t byte, int32_t offset);
