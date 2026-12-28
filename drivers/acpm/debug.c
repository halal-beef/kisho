#include <drivers/acpm/acpm.h>
#include <drivers/acpm/acpm_layout.h>
#include <core/blob.h>
#include <core/memory.h>
#include <arch/mmio.h>
#include <drivers/pmu/pmu_regs.h>

void acpm_copy_debug_to_sram(void)
{
	memcpy((void *)ACPM_DEBUG_SRAM_BASE, (const void *)ACPM_DEBUG_SOURCE_BASE, ACPM_DEBUG_COPY_SIZE);
	dsb(sy);
	isb();
}

void acpm_restore_debug_core_on_reset(void)
{
	uint32_t reset_status = readl(PMU_RESET_STATUS);

	if ((reset_status & ACPM_DEBUG_CORE_RESET_MASK) == 0)
		return;

	if (blob_acpm_debug_core_size() != ACPM_DEBUG_CORE_SIZE)
		return;

	memcpy((void *)ACPM_DEBUG_CORE_SRAM, _binary_blobs_acpm_debug_core_bin_start, ACPM_DEBUG_CORE_SIZE);
	dsb(sy);
	isb();
}
