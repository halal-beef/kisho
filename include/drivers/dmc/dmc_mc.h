#pragma once

#include <drivers/dmc/dmc_poll.h>
#include <drivers/dmc/dmc_timing.h>
#include <stddef.h>
#include <stdint.h>

int dmc_mc_ctrl_dram_clk(uint32_t channel, int clock_off);
int dmc_mc_ctrl_dram_reset(uint32_t channel, uint32_t reset_value);
int dmc_mc_ctrl_cke(uint32_t channel, uint32_t cke, int state);
int dmc_mc_command_mode_read(uint32_t channel, uint32_t rank, uint32_t mode_register);
int dmc_mc_command_mode_write(uint32_t channel, uint32_t rank, uint32_t mode_register, uint32_t value);

int dmc_mc_command_zq_calibrate(uint32_t channel, uint32_t rank_mask);
int dmc_mc_dfi_preset(uint32_t channel, uint32_t dfi_control);
int dmc_mc_dfi_init(uint32_t channel, const dmc_poll_service_t *service);
int dmc_mc_set_tz(const dmc_timing_selection_t *selection, uint64_t ect_key, uint64_t dram_size);
int dmc_mc_dram_sanity_check(volatile void *buffer);
int dmc_mc_init_done(uint32_t channel, uint32_t set);
int dmc_mc_enable_aref(uint32_t channel);
int dmc_mc_enable_low_power(uint32_t channel, uint64_t ect_key, uint32_t rank_mask);
int dmc_mc_postset(uint32_t channel, uint64_t ect_key, const dmc_timing_selection_t *selection);
int dmc_mc_set_timing_parameter(uint32_t channel, uint32_t timing_set, uint32_t soc_main_revision, const dmc_timing_selection_t *selection);
int dmc_mc_preset(uint32_t channel, uint32_t timing_set, uint32_t soc_main_revision, uint64_t ect_key, const dmc_timing_selection_t *selection);
int dmc_mc_command_wck2ck_sync(uint32_t channel, uint32_t requested_rank, uint32_t configured_rank_mask);
