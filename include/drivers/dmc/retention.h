#pragma once

#include <stddef.h>
#include <stdint.h>

void dmc_check_training_data(void);
void dmc_training_cache_erase_header(void);
int dmc_training_cache_needs_update(uint32_t training_frequency_mhz);
int dmc_check_training_cache(volatile uint8_t *cache, uint32_t cache_size, volatile uint32_t *expected_checksum, volatile uint64_t *metadata_words);
