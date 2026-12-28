#pragma once

#include <drivers/dmc/dmc.h>
#include <drivers/ect/ect.h>

dmc_status_t boot_cmu_dmc_init(dmc_boot_result_t *dram, const ect_image_view_t *ect);
