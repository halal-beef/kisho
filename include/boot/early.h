#pragma once

#include <stddef.h>
#include <stdint.h>

typedef enum {
	STAGE_RESET = 0,
	STAGE_WARM_CMU,
	STAGE_COLD_POWER,
	STAGE_PMIC,
	STAGE_ECT_SELECT
} early_stage_t;

typedef enum {
	EARLY_COLD_READY = 0,
	EARLY_WARM_READY = 1,
	EARLY_PMIC_FAILURE = -1
} early_status_t;

typedef struct {
	early_stage_t stage;
	early_status_t status;
} early_result_t;

/* After vectors/cache setup; no UART, MCT reset, ACPM or DMC side effects. */
early_result_t boot_prepare_early_platform(void);
