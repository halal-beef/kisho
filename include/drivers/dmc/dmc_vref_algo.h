#pragma once

#include <stddef.h>
#include <stdint.h>

typedef struct {
	uint8_t vref;
	uint8_t reserved_01[3];
	uint32_t average_vwm;
	uint8_t left;
	uint8_t right;
} dmc_vref_rank_result_t;

/* VREF info uses type at +0 and sweep count at +0xc. */
int dmc_vref_cal_average(uint32_t ch, uint32_t rank_count, const uint8_t *sweep_data, const uint8_t *vref_info, dmc_vref_rank_result_t *rank_results);
int dmc_vref_find_best(uint32_t ch, uint32_t rank_count, uint32_t rank_mask, const uint8_t *sweep_data, const uint8_t *vref_info, dmc_vref_rank_result_t *rank_results);
void dmc_vref_find_window_intersection(const uint8_t *pattern_runs, uint8_t *intersection, uint32_t run_count);
int dmc_vref_fill_window(uint32_t ch, uint32_t rank, uint32_t step, int32_t save_dq, uint8_t *sweep_data, uint8_t *intersection);
