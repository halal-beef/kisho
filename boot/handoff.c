#include <boot/boot.h>
#include <boot/boot_layout.h>
#include <arch/mmio.h>
#include <arch/smc.h>
#include <boot/smc_ids.h>

static const uint8_t second_boot_map[4] = { 0x20, 0x14, 0x00, 0x40 };

uint32_t boot_get_second_boot_selector(void)
{
	smc_result_t result = { 0 };

	smc_call(SMC_CHECK_SECOND_BOOT, 0, 0, 0, &result);
	return (uint32_t)result.x2;
}

boot_device_t boot_detect_second_device(void)
{
	uint32_t index;

	uint32_t selector = boot_get_second_boot_selector();

	index = (selector >> ((selector & 7) << 2)) & 0xf;

    if (index == 0 || index > 4)
		return BOOT_SDMMC_CH2;

	return (boot_device_t)second_boot_map[index - 1];
}

int boot_load_next_stage(boot_device_t device)
{
	volatile image_descriptor_t *descriptor = (volatile image_descriptor_t *)SMC_DESCRIPTOR_BASE;

	descriptor->image_base_addr = LK_BASE;
	descriptor->image_size = LK_SIZE;
	descriptor->secure_context_base = SECURE_CONTEXT_BASE;
	descriptor->signature_size = 0;
	descriptor->physical_block_offset = 0;
	descriptor->block_count = 0;
	descriptor->load_address = 0;

	if (device == BOOT_SDMMC_CH2) {
		descriptor->physical_block_offset = 0x6d9;
		descriptor->block_count = 0x1400;
		descriptor->load_address = LK_BASE;
	} else if (device == BOOT_EMMC) {
		descriptor->emmc.block_count = 0x1400;
		descriptor->emmc.load_address = LK_BASE;
	} else if (device == BOOT_UFS) {
		descriptor->physical_block_offset = 0xdb;
		descriptor->block_count = 0x280;
		descriptor->load_address = LK_BASE;
	}

	dsb(sy);

	return (int)smc_call(SMC_LOAD_UBOOT, device, SMC_DESCRIPTOR_BASE, device, 0);
}

int boot_request_coldboot(boot_device_t device)
{
	uint64_t monitor_position = 0;

	if (device == BOOT_SDMMC_CH2)
		monitor_position = 0x1ad9;
	else if (device == BOOT_UFS)
		monitor_position = 0x35b;

	return (int)smc_call(SMC_COLDBOOT, monitor_position, 0x40000, LK_BASE,0);
}

void boot_request_warmboot(void)
{
	smc_call(SMC_WARMBOOT, 0, 0, 0xbffff000, 0);
}
