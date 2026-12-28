#pragma once

#include <stddef.h>
#include <stdint.h>

typedef struct {
	uint32_t channel;
	uintptr_t address;
	uint32_t expected;
	uint32_t mask;
	uint32_t shift;
	uint32_t failure_code;
	const char *file;
	const char *function;
	uint32_t line;
} dmc_poll_request_t;

typedef struct {
	int (*poll)(const dmc_poll_request_t *request, void *context);
	void *context;
} dmc_poll_service_t;

typedef struct {
	const dmc_poll_request_t *request;
	uintptr_t address;
	uint32_t channel;
	uint32_t sample;
	uint32_t observed;
	uint32_t expected;
	uint8_t detail;
} dmc_poll_failure_t;

typedef struct {
	uint32_t mct_available;
	void (*timeout)(const dmc_poll_failure_t *failure, void *context);
	void *context;
} dmc_poll_runtime_t;

int dmc_poll_register(const dmc_poll_request_t *request, void *context);
