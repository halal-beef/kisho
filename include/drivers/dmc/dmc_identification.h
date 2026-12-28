#pragma once

#include <drivers/dmc/dmc_phy.h>
#include <drivers/dmc/dmc_poll.h>
#include <drivers/dmc/dmc_timing.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
	const dmc_timing_selection_t *timing;
	dmc_phy_config_t *phy;
	const dmc_poll_service_t *poll;
	uint64_t dram_size;
	uint32_t soc_main_revision;
	uint32_t dfi_control;
} dmc_identification_config_t;

int dmc_preset_for_identification(const dmc_identification_config_t *config, uint8_t *using_zq_fuses, uint32_t *target_result);
