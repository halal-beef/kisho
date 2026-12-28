#pragma once

#include <drivers/dmc/dmc_diagnostics.h>
#include <drivers/dmc/dmc_phy.h>
#include <drivers/dmc/dmc_poll.h>
#include <drivers/dmc/dmc_timing.h>
#include <drivers/ect/ect.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
	const ect_timing_set_t *timings;
	dmc_timing_selection_t *selection;
	dmc_phy_timing_t *phy;
	dmc_phy_policy_t *policy;
	uint64_t *ect_key;
	dmc_diagnostics_t *diagnostics;
	uint32_t max_level;
	uint32_t boot_level;
	uint32_t reset_status;
} dmc_training_config_t;

int dmc_high_frequency_prepare(uint16_t initial_dll_lock[4], const dmc_poll_service_t *poll);
int dmc_phy_enable_training(uint32_t channel, const dmc_phy_timing_t *boot);
int dmc_training_begin(const dmc_phy_timing_t *boot, int32_t dq_offset);
int dmc_training_get_vref_info(const dmc_training_config_t *config);
int dmc_training_restore_cached(const dmc_training_config_t *config, uint32_t from_sram);
int64_t dmc_training_poll_status(const dmc_training_config_t *config, uint32_t channel, uint32_t rank, uint32_t training_type);
int dmc_training_store_data(const dmc_training_config_t *config, const char *name, const void *data, uint32_t size);
int64_t dmc_training_status_check(const dmc_training_config_t *config, uint32_t channel, uint32_t rank, uint32_t training_type, uint32_t boot_step, uint32_t timing_set);
int dmc_training_set_dq_training(const dmc_training_config_t *config, uint32_t training_type, uint32_t timing_set);
int64_t dmc_training_run_read_pattern(const dmc_training_config_t *config, uint32_t channel, uint32_t rank, uint32_t boot_step, uint32_t timing_set, uint32_t status_mode);
int dmc_training_start_advanced_read(const dmc_training_config_t *config, uint32_t max_level);
int64_t dmc_training_run_write_pattern(const dmc_training_config_t *config, uint32_t channel, uint32_t rank, uint32_t boot_step, uint32_t timing_set, uint32_t status_mode);
int dmc_training_start_advanced_write(const dmc_training_config_t *config, uint32_t max_level);
typedef int (*dmc_training_row_action_t)(void *context);
uint8_t dmc_training_convert_dca(uint64_t key, int8_t value);
void dmc_training_choose_dca(volatile uint8_t *data, dmc_diagnostics_t *diagnostics);
int dmc_training_apply_dca_all(const dmc_training_config_t *config);
int dmc_training_dca(const dmc_training_config_t *config);
__attribute__((noinline)) int dmc_training_save_base(const dmc_training_config_t *config);
__attribute__((noinline)) int dmc_training_all_level_read(const dmc_training_config_t *config);
__attribute__((noinline)) int dmc_training_all_level_write(const dmc_training_config_t *config);
int dmc_training_all_levels(const dmc_training_config_t *config);
int dmc_training_poll_prbs(const dmc_training_config_t *config, uint32_t channel, uint32_t training_type);
__attribute__((noinline)) int dmc_training_all_level_prbs(const dmc_training_config_t *config);
int dmc_set_vdd2l_margin(const dmc_timing_selection_t *selection, uint32_t base_voltage);
__attribute__((noinline)) int dmc_training_wck2dqi(const dmc_training_config_t *config);
__attribute__((noinline)) int dmc_training_finish(const dmc_training_config_t *config);
int dmc_training_with_modified_rows(uint32_t training_type, uint8_t *mc_timing, uint8_t *mc_backup_source, uint32_t mc_size, uint8_t *phy_timing, uint8_t *phy_backup_source, uint32_t phy_size, uint8_t *dram_mr, uint32_t mr_count, uint64_t ect_key, dmc_training_row_action_t action, void *context);
int dmc_training_dfs_with_modified_ect(const dmc_training_config_t *config, uint32_t training_type, uint32_t target_level, uint32_t alternate_requested);
