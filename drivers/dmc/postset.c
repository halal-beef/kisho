#include <drivers/dmc/dmc_diagnostics.h>
#include <drivers/dmc/dmc_dram.h>
#include <drivers/dmc/dmc_layout.h>
#include <drivers/dmc/dmc_mc.h>
#include <drivers/dmc/dmc_postset.h>
#include <drivers/dmc/dmc_training.h>
#include <drivers/ect/ect.h>
#include <core/memory.h>
#include <arch/mmio.h>

uint32_t dmc_training_checksum(const volatile void *data, uint32_t size)
{
	const volatile uint8_t *bytes = data;
	uint32_t checksum = 0;
	uint32_t index;

	for (index = 0; index < size; ++index) {
		uint32_t value = bytes[index];

		checksum ^= (value << (8 - (index & 7))) | (value >> (index & 7));
	}

	return checksum;
}

int dmc_soc_postset(const dmc_training_config_t *config, uint64_t dram_size)
{
	volatile uint8_t *context = (void *)(uintptr_t)DMC_CONTEXT_BASE;
	uint32_t ecc_control;
	uint32_t ecc = 0;
	uint32_t bit;
	uint32_t value;
	uint32_t bank;
	uint32_t mr16;

	if (config == 0 || config->selection == 0 || ect_timing_entry_read_flat32(config->selection->mc_tz, 1, &ecc_control) != 0)
		return -1;

	writel((dmc_dram_lookup_mr(config->selection, 3) >> 3) & 3, context + 0x94);

	if ((ecc_control & 1) != 0)
		for (bit = 4; bit < 31; ++bit)
			if (((ecc_control >> bit) & 1) != 0) {
				ecc = bit + 8;
				break;
			}

	writel(ecc, context + 0x5c);

	dmc_dram_lookup_mr(config->selection, 3);

	value = readl(0x1a021400);
	writel(readl(context + 0x94) == 1 ? value & ~1 : value | 1, 0x1a021400);

	bank = readl(context + 0x90) & 3;
	mr16 = dmc_dram_lookup_mr(config->selection, 16);

	dmc_mc_command_mode_write(4, config->selection->rank_mask, 16, (mr16 & 0xb0) | bank | (bank << 2));

	writel(dmc_training_checksum((const volatile void *)(uintptr_t)DMC_PHY_TRAINING_BASE, DMC_PHY_TRAINING_TOTAL_SIZE), context + DMC_CONTEXT_CRC_OFFSET);
	*(volatile float *)(context + 0x30) = (float)((double)dram_size * 0x1p-10 * 0x1p-10 * 0x1p-10);

	return 0;
}

int dmc_training_load_result(const dmc_training_config_t *config)
{
	static const char *const names[4] = { "phy_trn_ch0", "phy_trn_ch1", "phy_trn_ch2", "phy_trn_ch3" };
	const uint8_t *header = (const void *)DMC_TRAINING_CACHE_BASE;
	uint32_t channel;

	for (channel = 0; channel < 4; ++channel) {
		const uint8_t *partition = 0;
		uint32_t slot;

		for (slot = 0; slot < 15; ++slot) {
			const uint8_t *entry = header + 0x28 + slot * 0x18;
			uint32_t character = 0;

			while (entry[character] == (uint8_t)names[channel][character]) {
				if (entry[character] == 0) {
					partition = entry;
					break;
				}

				++character;
			}

			if (partition != 0)
				break;
		}

		if (partition == 0) {
			dmc_error_halt(0x1b, config->diagnostics);
			return -1;
		}

		memcpy((void *)(uintptr_t)(DMC_PHY_TRAINING_BASE + channel * DMC_PHY_TRAINING_SIZE), (const void *)(uintptr_t)readl(partition + 0x10), readl(partition + 0x14));
	}

	return 0;
}

int dmc_training_save_result(const dmc_training_config_t *config)
{
	static const char *const names[4] = { "phy_trn_ch0", "phy_trn_ch1", "phy_trn_ch2", "phy_trn_ch3" };
	uint32_t channel;

	for (channel = 0; channel < 4; ++channel)
		if (dmc_training_store_data(config, names[channel], (const void *)(uintptr_t)(DMC_PHY_TRAINING_BASE + channel * DMC_PHY_TRAINING_SIZE), DMC_PHY_TRAINING_SIZE) != 0)
			return -1;

	writel(0xac8338a9, DMC_TRAINING_METADATA_BASE);
	writel(dmc_training_checksum((const volatile void *)DMC_TRAINING_CACHE_BASE, DMC_TRAINING_CACHE_SIZE), DMC_TRAINING_CHECKSUM_BASE);

	return 0;
}
