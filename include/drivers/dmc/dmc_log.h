#pragma once

#include <stddef.h>
#include <stdint.h>

typedef struct {
	uint32_t type;
	uint16_t frequency;
	uint8_t channel;
	uint8_t detail;
	uint8_t sample0;
	uint8_t unknown_09;
	uint16_t fail0[2];
	uint8_t sample1;
	uint8_t unknown_0f;
	uint16_t fail1[2];
	uint8_t boot_step;
	uint8_t unknown_15[3];
} dmc_training_log_entry_t;

typedef struct {
	uint8_t cursor;
	uint8_t unknown_01[3];
	dmc_training_log_entry_t entry[20];
} dmc_training_log_t;

void dmc_training_log_init(dmc_training_log_t *log);
int dmc_training_log_add(dmc_training_log_t *log, uint32_t type, uint8_t channel, uint8_t detail, uint32_t boot_step, uint32_t timing_set);
const dmc_training_log_t *dmc_training_log(void);
