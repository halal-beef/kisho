#include <drivers/acpm/acpm.h>
#include <drivers/acpm/acpm_layout.h>
#include <drivers/acpm/acpm_mailbox.h>
#include <drivers/acpm/acpm_mailbox_regs.h>
#include <drivers/acpm/asv.h>
#include <boot/boot.h>
#include <drivers/acpm/debug_mailbox.h>
#include <drivers/acpm/dvfs.h>
#include <drivers/ect/ect.h>
#include <drivers/ect/ect_layout.h>
#include <arch/mmio.h>
#include <drivers/pmu/pmu.h>
#include <drivers/pmu/pmu_regs.h>

static uint32_t mif_frequency_mhz;
static uint32_t mif_max_level;
static uint32_t mif_boot_level;
static uint32_t mif_config_valid;

int acpm_get_mif_boot_config(uint32_t *frequency_mhz, uint32_t *max_level, uint32_t *boot_level)
{
	if (mif_config_valid == 0 || frequency_mhz == 0 || max_level == 0 || boot_level == 0)
		return -1;

	*frequency_mhz = mif_frequency_mhz;
	*max_level = mif_max_level;
	*boot_level = mif_boot_level;
	return 0;
}

int acpm_enable(const ect_image_view_t *ect, int is_evt1)
{
	fvmap_builder_t builder;
	asv_fuses_t fuses;
	uint8_t *parameter_arena;
	uint32_t parameter_offset;
	uint32_t selector;
	int usb_boot;

	mif_config_valid = 0;
	if (ect == 0)
		return -1;

	writel(0, ACPM_AP_ISSR0);
	writel(0, ACPM_AP_ISSR1);
	writel(0, ACPM_AP_ISSR2);
	writel(0, ACPM_AP_ISSR0);

	pmu_release_apm();
	pmu_release_dnc_cpu1();

	do {
		parameter_offset = readl(ACPM_AP_ISSR2);
	} while (parameter_offset == 0);
	parameter_offset = readl(ACPM_AP_ISSR2);

	if (parameter_offset >= ACPM_PARAMETER_WINDOW || ACPM_PARAMETER_TOTAL_SIZE > ACPM_PARAMETER_WINDOW - parameter_offset)
			return -1;

	acpm_set_parameter_window(APM_SRAM_BASE + parameter_offset, APM_SRAM_BASE + parameter_offset + ACPM_PARAMETER_SIZE);

	selector = boot_get_second_boot_selector();
	usb_boot = (selector & 0xff) == 0x41 || (selector & 0xfff) == 0x412;

	if (acpm_asv_read_fuses(&fuses) != 0)
		return -1;

	parameter_arena = (uint8_t *)(uintptr_t)(APM_SRAM_BASE + parameter_offset);
	if (acpm_fvmap_init(&builder, parameter_arena, ACPM_PARAMETER_SIZE) != 0)
		return -1;

	while (builder.next_domain < FVMAP_DOMAIN_COUNT) {
		int status = acpm_fvmap_append(&builder, ect, &fuses, usb_boot, is_evt1);
		if (status == FVMAP_UNAVAILABLE)
			return ACPM_PARAMETERS_UNAVAILABLE;

		if (status != 0)
			return -1;
	}
	
	if (acpm_fvmap_finish(&builder, parameter_arena + ACPM_PARAMETER_SIZE, ACPM_TRAILER_SIZE) != 0)
		return -1;

	if (usb_boot && acpm_apply_usb_mif_limits(ect, (uint8_t *)ECT_BASE) != 0)
		return -1;

	mif_frequency_mhz = builder.mif_max_frequency_mhz;
	mif_max_level = builder.mif_max_level;
	mif_boot_level = builder.mif_boot_level;
	mif_config_valid = 1;

	writel(0, ACPM_AP_ISSR2);
	return 0;
}

int acpm_wait_dvfs_ready(void)
{
	uint32_t remaining = 10000000;

	while (remaining != 0) {
		if (readl(ACPM_AP_ISSR3) == ACPM_READY_MAGIC)
			return 0;

		--remaining;
	}
	return -1;
}

void acpm_dbgcore_bootstrap(void)
{
	uint32_t count = 0;
	uint32_t status;

	writel(0, DBGCORE_ISSR0);
	writel(0, DBGCORE_ISSR1);
	writel(0, PMU_DEBUGCORE_OUT);
	setbits_32(PMU_DEBUGCORE_OUT, 1);
	setbits_32(PMU_DEBUGCORE_OUT, 2);

	do {
		++count;
		if (count == 4095)
			break;
		status = readl(DBGCORE_ISSR0);
	} while (status != DBGCORE_READY_MAGIC);

	writel(count, DBGCORE_ISSR1);
	if (readl(DBGCORE_ISSR0) != DBGCORE_READY_MAGIC)
		writel(DBGCORE_TIMEOUT_MAGIC, DBGCORE_ISSR0);
}
