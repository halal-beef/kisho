#pragma once

#include <drivers/dmc/dmc_timing.h>
#include <stddef.h>
#include <stdint.h>

#define DMC_DRAM_BASE 		   0x80000000
#define DMC_DRAM_MARKER 	   0x00abcdef
#define DMC_DRAM_MARKER_OFFSET 0x00000000

typedef enum {
	DMC_MRW_PROBE_MATCH = 0,
	DMC_MRW_PROBE_MISMATCH = 1,
	DMC_MRW_PROBE_INVALID = -1
} dmc_mrw_probe_status_t;

typedef struct {
	uint8_t mr5[4][2];
	uint8_t mr6[4][2];
	uint8_t mr7[4][2];
	uint8_t mr8[4][2];
	uint8_t mr31[4];
	uint8_t mr32[4];
	uint64_t ect_key[4];
	uint32_t rank_mask_by_channel[4];
	uint32_t rank_mask;
} dmc_dram_info_t;

int dmc_dram_examine_mrw(uint32_t mismatch_masks[4]);
uint32_t dmc_dram_lookup_mr(const dmc_timing_selection_t *selection, uint8_t mr_index);
int dmc_dram_preset(const dmc_timing_selection_t *selection, uint32_t fsp_op, uint32_t fsp_wr);
int dmc_dram_read_info(dmc_dram_info_t *info, uint32_t soc_main_revision);
int dmc_dram_read_info_live(dmc_dram_info_t *info);
int dmc_identify_dram(dmc_dram_info_t *info, uint64_t *size, uint32_t *mismatch);
int dmc_dram_verify_info(uint32_t rank_mask, uint32_t *mismatch_bitmap);
int dmc_dram_verify_info_live(uint32_t rank_mask, uint32_t *mismatch_bitmap);
uint64_t dmc_dram_calculate_size(const dmc_dram_info_t *info);
