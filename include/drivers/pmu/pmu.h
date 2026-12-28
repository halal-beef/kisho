#pragma once

#include <stddef.h>
#include <stdint.h>

uint32_t pmu_reset_status(void);
uint32_t pmu_inform1(void);
int pmu_is_warm_resume(void);
void pmu_clear_stale_inform1(void);
void pmu_prepare_coldboot(void);
void pmu_clear_drex_calibration7_low_nibble(void);
void pmu_xclkout0_init(void);
void pmu_set_xwrstbi(void);
void pmu_release_apm(void);
void pmu_release_dnc_cpu1(void);
void pmu_clear_sysip_dat3(void);
void pmu_set_sysip_dat3(uint32_t mask);
int pmu_dram_reset(int reset);
