#pragma once

#include <drivers/ect/ect.h>
#include <stddef.h>
#include <stdint.h>

#define DMC_ECT_NEWTIME_RECORD_KEY ECT_NEWTIME_LINKER_KEY
#define DMC_ECT_LINK_KEY 		   ((uint64_t)0xcafe)

typedef enum {
	DMC_ECT_MODULE_MC_REFRESH = 0,
	DMC_ECT_MODULE_MC_TZ = 1,
	DMC_ECT_MODULE_MC_TIMING = 2,
	DMC_ECT_MODULE_MC_TIMING_ALT = 3,
	DMC_ECT_MODULE_PHY_TIMING = 4,
	DMC_ECT_MODULE_PHY_TIMING_ALT = 5,
	DMC_ECT_MODULE_DRAM_MR = 6,
	DMC_ECT_MODULE_DRAM_MR_ALT = 7,
	DMC_ECT_MODULE_TMRS = 8,
	DMC_ECT_MODULE_TRAINING_POLICY = 9,
	DMC_ECT_MODULE_QOS = 10,
	DMC_ECT_MODULE_VOLTAGE_MARGIN = 11,
	DMC_ECT_MODULE_PATTERNS = 12,
	DMC_ECT_MODULE_TRAINING_LEVELS = 13
} dmc_ect_module_index_t;

/* Exynos990 NEWTIME module order recovered from mif_dfs_preset. */
typedef struct {
	const ect_timing_entry_t *mc_refresh;
	const ect_timing_entry_t *mc_tz;
	const ect_timing_entry_t *mc_timing;
	const ect_timing_entry_t *phy_timing;
	const ect_timing_entry_t *dram_mr;
	const ect_timing_entry_t *tmrs;
	const ect_timing_entry_t *training_policy;
	const ect_timing_entry_t *qos;
	const ect_timing_entry_t *voltage_margin;
	const ect_timing_entry_t *patterns;
	const ect_timing_entry_t *training_levels;
	uint32_t ect_level_count;
	uint32_t mr_count;
	uint32_t tmrs_level_count;
	uint32_t rank_mask;
	uint32_t alternate_selected;
	uint32_t ect_level;
	ect_timing_entry_t adjusted_mc;
	ect_timing_entry_t adjusted_phy;
	ect_timing_entry_t adjusted_mr;
	ect_timing_entry_t adjusted_refresh;
} dmc_timing_selection_t;

const ect_timing_set_t *dmc_timing_set(void);
const dmc_timing_selection_t *dmc_timing_selection(void);
int dmc_select_timing_modules(const ect_timing_set_t *set, uint32_t target_level, uint32_t alternate_requested, dmc_timing_selection_t *selection);
