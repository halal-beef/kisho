#pragma once

#include <drivers/dmc/dmc_timing.h>
#include <drivers/ect/ect.h>
#include <stddef.h>
#include <stdint.h>

#define DMC_TIMING_MODULE_OFFSET 0x1a0
#define DMC_TIMING_ARENA_SIZE    0x1c00

typedef struct {
	uint32_t key;
	uint32_t offset;
	uint32_t num_of_timing_param;
	uint32_t num_of_level;
} dmc_retained_timing_module_t;

int dmc_load_timing_state(const ect_image_view_t *ect, uint64_t key, ect_timing_set_t *set, uint64_t *config_key);
int dmc_prepare_timing_state(const ect_timing_set_t *set, uint32_t boot_level, uint32_t alternate_requested, uint32_t reset_status, dmc_timing_selection_t *selection, uint64_t *config_key);
int dmc_apply_voltage_margin(const dmc_timing_selection_t *selection, uint32_t max_level, uint32_t boot_level, void *fvmap, uint32_t fvmap_size);
