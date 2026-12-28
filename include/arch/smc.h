#pragma once

#include <stddef.h>
#include <stdint.h>

typedef struct {
	uint64_t x1;
	uint64_t x2;
	uint64_t x3;
	uint64_t reserved;
} smc_result_t;

uint64_t smc_call(uint64_t function_id, uint64_t x1, uint64_t x2, uint64_t x3, smc_result_t *result);
