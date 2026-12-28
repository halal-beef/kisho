#pragma once

#include <stddef.h>
#include <stdint.h>

extern const uint8_t _binary_blobs_acpm_framework_bin_start[];
extern const uint8_t _binary_blobs_acpm_framework_bin_end[];
extern const uint8_t _binary_blobs_acpm_plugins_bin_start[];
extern const uint8_t _binary_blobs_acpm_plugins_bin_end[];
extern const uint8_t _binary_blobs_ect_bin_start[];
extern const uint8_t _binary_blobs_ect_bin_end[];
extern const uint8_t _binary_blobs_acpm_debug_core_bin_start[];
extern const uint8_t _binary_blobs_acpm_debug_core_bin_end[];

uint64_t blob_framework_size(void);
uint64_t blob_plugins_size(void);
uint64_t blob_ect_size(void);
uint64_t blob_acpm_debug_core_size(void);
int blob_validate_all(void);
