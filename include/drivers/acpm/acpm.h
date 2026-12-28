#pragma once

#include <drivers/ect/ect.h>
#include <stddef.h>
#include <stdint.h>

#define ACPM_PARAMETERS_UNAVAILABLE (-3)

int acpm_get_mif_boot_config(uint32_t *frequency_mhz, uint32_t *max_level, uint32_t *boot_level);
void acpm_copy_debug_to_sram(void);
void acpm_restore_debug_core_on_reset(void);
int acpm_stage_images(void);
int acpm_verify_vectors(void);
int acpm_load_test_image(uint32_t image, uint32_t mode);
int acpm_test_binary(void);
int acpm_enable(const ect_image_view_t *ect, int is_evt1);
int acpm_wait_dvfs_ready(void);
void acpm_dbgcore_bootstrap(void);
