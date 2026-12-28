#include <drivers/acpm/acpm_layout.h>
#include <boot/boot.h>
#include <boot/boot_layout.h>
#include <core/memory.h>
#include <arch/mmio.h>
#include <drivers/pmu/pmu_regs.h>

extern const uint8_t sg_image[];
extern const uint8_t sg_image_end[];

int boot_publish_debug_log(void)
{
	uint32_t destination_marker = readl(ACPM_DEBUG_DRAM_BASE);

	if (destination_marker == 0xe800 && (readl(PMU_RESET_STATUS) & 0x20000000) != 0 && (((readl(PMU_INFORM1 + 4) >> 4) & 15) - 8) <= 1)
		return 0;

	memcpy((void *)ACPM_DEBUG_DRAM_BASE, (const void *)ACPM_DEBUG_SRAM_BASE, ACPM_DEBUG_COPY_SIZE);
	dsb(sy);
	isb();

	return 0;
}

int boot_stage_sleepgo(void)
{
	if ((uintptr_t)sg_image_end - (uintptr_t)sg_image != SLEEPGO_SIZE)
		return -1;

	memcpy((void *)SLEEPGO_BASE, sg_image, SLEEPGO_SIZE);
	dsb(sy);
	isb();

	return 0;
}
