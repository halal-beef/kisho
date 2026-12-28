#include <drivers/chipid/chipid.h>
#include <drivers/acpm/acpm.h>
#include <drivers/acpm/acpm_mailbox.h>
#include <drivers/acpm/acpm_mailbox_regs.h>
#include <drivers/clock/clock.h>
#include <boot/cmu_dmc.h>
#include <drivers/acpm/debug_mailbox.h>
#include <drivers/dmc/dmc.h>
#include <drivers/ect/ect.h>
#include <drivers/gpio/gpio.h>
#include <arch/mmio.h>
#include <drivers/pmu/pmu_regs.h>
#include <drivers/uart/uart.h>

dmc_status_t boot_cmu_dmc_init(dmc_boot_result_t *dram, const ect_image_view_t *ect)
{
	dmc_status_t status;

	if (dram == 0)
		return DMC_STATUS_INVALID_INPUT;

    gpio_configure_uart();

    dram->evt1 = chipid_latch_evt1();
	clock_prepare_pre_dmc();

    uart_puts("\n[BL2] ");

    status = (dmc_status_t)acpm_enable(ect, (int)dram->evt1);
	if (status == DMC_STATUS_NOT_IMPLEMENTED)
		return status;

	if (status != DMC_STATUS_OK || acpm_wait_dvfs_ready() != 0)
		return DMC_STATUS_HARDWARE_FAILURE;

	acpm_dbgcore_bootstrap();
	if (acpm_init_mailbox() != 0)
		return DMC_STATUS_HARDWARE_FAILURE;

	clock_hsi0_init();

	writel(0xa0001000, PMU_DREX_CALIBRATION0);

	status = dmc_initialize(dram);
	if (status != DMC_STATUS_OK)
		return status;

	writeq(dram->dram_size, 0x02038848);
	writel(0, ACPM_AP_ISSR1);
	clock_init_post_dmc();

	writel(0x00408204, DMC_CMU_INIT_CONFIG);
	writel(1, DMC_CMU_INIT_CONTROL);
	return DMC_STATUS_OK;
}
