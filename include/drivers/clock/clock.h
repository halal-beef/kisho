#pragma once

#include <stddef.h>
#include <stdint.h>

void clock_prepare_pre_dmc(void);
void clock_hsi0_init(void);
void clock_init_post_dmc(void);
void clock_init_sleepgo(void);
void clock_top_dmc_pll_set(uint32_t selection);
int clock_mif_init_frequency(const void *fvmap, uint32_t fvmap_size);
