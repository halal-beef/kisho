#pragma once

#include <drivers/dmc/dmc_training.h>
#include <stddef.h>
#include <stdint.h>

uint32_t dmc_training_checksum(const volatile void *data, uint32_t size);
int dmc_soc_postset(const dmc_training_config_t *config, uint64_t dram_size);
int dmc_training_save_result(const dmc_training_config_t *config);
int dmc_training_load_result(const dmc_training_config_t *config);
