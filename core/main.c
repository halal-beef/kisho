#include <drivers/acpm/acpm.h>
#include <arch/arch.h>
#include <core/blob.h>
#include <boot/boot.h>
#include <boot/cmu_dmc.h>
#include <drivers/dmc/dmc.h>
#include <boot/early.h>
#include <drivers/ect/ect.h>
#include <drivers/ect/ect_layout.h>
#include <drivers/mct/mct.h>
#include <drivers/pmu/pmu.h>
#include <drivers/dmc/retention.h>
#include <drivers/uart/uart.h>

volatile early_result_t g_early_result;

void bl2_main(void)
{
	ect_image_view_t ect;
	ect_header_t header;
	dmc_boot_result_t dram;
	dmc_status_t status;
	boot_device_t device;

	arch_install_vectors();
	g_early_result = boot_prepare_early_platform();
	if (g_early_result.status == EARLY_WARM_READY) {
		mct_start();

		if (ect_open_embedded(&ect) != 0 || boot_cmu_dmc_init(&dram, &ect) != DMC_STATUS_OK)
			arch_halt();

		boot_request_warmboot();
		arch_halt();
	}

	if (g_early_result.status != EARLY_COLD_READY)
		arch_halt();

	if (!blob_validate_all())
		arch_halt();

	if (ect_open_embedded(&ect) != 0 || ect_apply_boot_selection(&ect, (const uint8_t *)ECT_TEST_HEAD_BASE) != 0)
		arch_halt();

	if (ect_parse_header(&ect, &header) != 0 || header.header_count == 0)
		arch_halt();

	acpm_copy_debug_to_sram();

	if (acpm_test_binary() != 0 || acpm_stage_images() != 0 || acpm_verify_vectors() != 0)
		arch_halt();

	acpm_restore_debug_core_on_reset();
	dmc_check_training_data();

	status = boot_cmu_dmc_init(&dram, &ect);
	if (status != DMC_STATUS_OK) {
		uart_puts("Failed to initialise DRAM\n");
		arch_halt();
	}

	uart_init(133250000, 115200);
	mct_init();

	if (boot_publish_debug_log() != 0 || ect_publish_after_dram_init(&ect) != 0 || boot_stage_sleepgo() != 0)
		arch_halt();

	device = boot_detect_second_device();
	if (boot_load_next_stage(device) != 0)
		arch_halt();

	pmu_clear_sysip_dat3();
	boot_request_coldboot(device);
	arch_halt();
}
