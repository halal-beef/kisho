#pragma once

#include <drivers/dmc/dmc_phy.h>
#include <drivers/dmc/dmc_timing.h>
#include <stddef.h>
#include <stdint.h>

int dmc_dram_tmrs_preset(const dmc_timing_selection_t *selection, uint32_t rank_mask);
int dmc_low_frequency_init(const dmc_timing_selection_t *selection, dmc_phy_config_t *phy, uint32_t revision, uint64_t dram_size);
int dmc_dvfs_to_boot_frequency(const void *fvmap, uint32_t fvmap_size, uint32_t rank_mask);
