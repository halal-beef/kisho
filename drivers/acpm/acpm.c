#include <drivers/acpm/acpm.h>
#include <drivers/acpm/acpm_layout.h>
#include <arch/arch.h>
#include <core/blob.h>
#include <core/memory.h>
#include <arch/mmio.h>
#include <drivers/pmu/pmu.h>
#include <drivers/pmu/pmu_regs.h>
#include <arch/smc.h>
#include <boot/smc_ids.h>

static const uint8_t acpm_test_signature[ACPM_TEST_SIGNATURE_SIZE] = {
	'A', 'C', 'P', 'M', '_', 'T', 'E', 'S', 'T', '\0'
};

int acpm_stage_images(void)
{
	if (blob_framework_size() != ACPM_FRAMEWORK_SIZE || blob_plugins_size() != ACPM_PLUGIN_SIZE)
		return -1;

	memcpy((void *)ACPM_FRAMEWORK_DST, _binary_blobs_acpm_framework_bin_start, ACPM_FRAMEWORK_SIZE);
	memcpy((void *)ACPM_PLUGIN_DST, _binary_blobs_acpm_plugins_bin_start, ACPM_PLUGIN_SIZE);

	dsb(sy);
	arch_sync_code_range((const void *)ACPM_FRAMEWORK_DST, ACPM_FRAMEWORK_SIZE);
	arch_sync_code_range((const void *)ACPM_PLUGIN_DST, ACPM_PLUGIN_SIZE);
	return 0;
}

int acpm_verify_vectors(void)
{
	const volatile uint32_t *vectors = (const volatile uint32_t *)ACPM_FRAMEWORK_DST;

	if (vectors[0] != 0xe800 || vectors[1] != 0x3261)
		return -1;
	return 0;
}

int acpm_load_test_image(uint32_t image, uint32_t mode)
{
	uint64_t result = smc_call(SMC_LOAD_PM_TEST_BIN, image, mode, 0, 0);

	return result == 0 ? 0 : -1;
}

int acpm_test_binary(void)
{
	const volatile uint8_t *head = (const volatile uint8_t *)ACPM_TEST_HEAD_BASE;
	uint32_t index;

	if ((readl(PMU_SYSIP_DAT3) & (1 << 1)) != 0)
		return 0;

	acpm_load_test_image(TEST_BIN_ACPM, TEST_BIN_LOAD_HEAD);

	for (index = 0; index < ACPM_TEST_SIGNATURE_SIZE; ++index) {
		if (head[index] != acpm_test_signature[index]) {
			acpm_load_test_image(TEST_BIN_ACPM, TEST_BIN_LOAD_SKIP);
			return 0;
		}
	}
	pmu_set_sysip_dat3(1 << 1);
	return acpm_load_test_image(TEST_BIN_ACPM, TEST_BIN_LOAD_ALL);
}
