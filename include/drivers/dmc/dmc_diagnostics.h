#pragma once

#include <drivers/dmc/dmc_dram.h>
#include <drivers/dmc/dmc_log.h>
#include <drivers/dmc/dmc_poll.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
	dmc_training_log_t *log;
	uint32_t uart_available;
	uint8_t usb_used;
	uint8_t usb_buffer[264];
} dmc_diagnostics_t;

extern volatile uint8_t g_dmc_debug_control;

void dmc_usb_dram_report(dmc_diagnostics_t *diagnostics, const dmc_dram_info_t *info, uint64_t size_bytes);
void dmc_error_halt(uint32_t error_code, dmc_diagnostics_t *diagnostics);
void dmc_poll_timeout(const dmc_poll_failure_t *failure, void *context);
