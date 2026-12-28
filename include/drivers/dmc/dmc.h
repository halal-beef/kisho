#pragma once

#include <stddef.h>
#include <stdint.h>

#define DMC_MAX_MIF_LEVEL  	   0
#define DMC_BOOT_MIF_LEVEL 	   0
#define DMC_BOOT_FREQUENCY_MHZ 50

typedef enum {
	DMC_STATUS_OK = 0,
	DMC_STATUS_INVALID_INPUT = -1,
	DMC_STATUS_ECT_UNSUPPORTED = -2,
	DMC_STATUS_NOT_IMPLEMENTED = -3,
	DMC_STATUS_HARDWARE_FAILURE = -4
} dmc_status_t;

typedef struct {
	uint64_t dram_size;
	uint32_t boot_frequency_mhz;
	uint32_t max_mif_level;
	uint32_t boot_mif_level;
	uint32_t reset_status;
	uint32_t wakeup_status;
	uint32_t evt1;
	uint32_t boot_device;
} dmc_boot_result_t;

typedef enum {
	DMC_PHASE_RESET_STATE = 0,
	DMC_PHASE_SOC_PRESET,
	DMC_PHASE_ECT_LOW_FREQUENCY,
	DMC_PHASE_IDENTIFICATION_PRESET,
	DMC_PHASE_MRW_PROBE,
	DMC_PHASE_DRAM_IDENTIFICATION,
	DMC_PHASE_ECT_TARGET_FREQUENCY,
	DMC_PHASE_LOW_FREQUENCY_INIT,
	DMC_PHASE_DVFS_TO_BOOT,
	DMC_PHASE_HIGH_FREQUENCY_TRAINING,
	DMC_PHASE_POSTSET,
	DMC_PHASE_SANITY_CHECK,
	DMC_PHASE_COMPLETE,
	DMC_PHASE_UNAVAILABLE
} dmc_phase_t;

typedef struct {
	dmc_phase_t phase;
	uint32_t reset_status;
	uint32_t failure_code;
	uint32_t training_data_valid;
	uint32_t dram_mrw_probe[4];
	uint64_t ect_link_key;
	uint32_t ect_level_count;
	uint32_t ect_timing_count;
	uint32_t ect_module_count;
	uint16_t initial_dll_lock[4];
	uint32_t training_update_required;
	uint32_t training_dq_offset;
} dmc_context_t;

dmc_status_t dmc_initialize(dmc_boot_result_t *result);
int dmc_soc_preset(void);
const dmc_context_t *dmc_context(void);
