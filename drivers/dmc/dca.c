#include <drivers/dmc/dmc_diagnostics.h>
#include <drivers/dmc/dmc_dram.h>
#include <drivers/dmc/dmc_layout.h>
#include <drivers/dmc/dmc_mc.h>
#include <drivers/dmc/dmc_phy.h>
#include <drivers/dmc/dmc_training.h>
#include <drivers/mct/mct.h>
#include <core/memory.h>
#include <arch/mmio.h>

uint8_t dmc_training_convert_dca(uint64_t key, int8_t value)
{
	if (((key >> 52) & 15) == 0 && ((key >> 28) & 15) == 5 && ((key >> 20) & 15) == 5 && ((key >> 8) & 255) == 1)
		return value < 0 ? (uint8_t)(-value | 8) : (uint8_t)value;

	return value < 1 ? (uint8_t)-value : (uint8_t)(value | 8);
}

static void set_dca(uint32_t channel, uint32_t rank, uint8_t low, uint8_t high)
{
	dmc_mc_command_mode_write(channel, rank, 0x1e, (uint8_t)((low & 15) | (high << 4)));
}

static void run_dcm(const dmc_training_config_t *config, uint32_t channel, uint32_t rank, volatile uint8_t *result, int8_t value)
{
	uint64_t key = *config->ect_key;
	uint32_t phase;
	uint32_t sample;

	result[0] = (uint8_t)value;

	for (phase = 0; phase < 2; ++phase) {
		uint32_t low;
		uint32_t high;

		dmc_mc_command_mode_write(channel, rank, 0x1a, (phase << 1) | 1);
		mct_udelay(2);
		dmc_mc_command_mode_write(channel, rank, 0x1a, phase << 1);
		dmc_phy_dll_resync(channel);
		low = (uint32_t)dmc_mc_command_mode_read(channel, rank, 0x1a);
		high = low;

		if ((((key >> 24) & 15) == 1 && rank == 1) || (((key >> 16) & 15) == 1 && rank == 2))
			high = (uint32_t)dmc_mc_command_mode_read(channel, rank, 0x1a) >> 8;

		result[1 + phase] = (uint8_t)((low >> (2 + phase)) & 1);
		result[5 + phase] = (uint8_t)((high >> (4 + phase)) & 1);
	}

	for (sample = 0; sample < 2; ++sample) {
		uint32_t first = result[sample * 4 + 1];
		uint32_t second = result[sample * 4 + 2];
		uint32_t vendor = (key >> 8) & 255;

		if (first == 0 && second == (vendor == 255 ? 0 : 1))
			result[sample * 4 + 3] = 1;

		if (first == 1 && second == (vendor == 255 ? 1 : 0))
			result[sample * 4 + 4] = 1;
	}
}

void dmc_training_choose_dca(volatile uint8_t *data, dmc_diagnostics_t *diagnostics)
{
	uint32_t sample;

	for (sample = 0; sample < 2; ++sample) {
		uint32_t found_left = 0;
		uint32_t found_right = 0;
		int32_t left = 0;
		int32_t right = 0;
		int32_t step;

		for (step = 0; step < 16; ++step) {
			int32_t offset = (int32_t)sample * 4;

			if (step == 0) {
				if (data[offset + 3] != 0) {
					left = (int8_t)data[0];
					found_left = 1;
				}
			} else if (data[offset + step * 9 + 3] != 0 && data[offset + (step + 1) * 9 + 3] != 0) {
				left = (int8_t)data[step * 9] + 1;
				found_left = 1;
			}

			if (step == 0) {
				if (data[offset + 0x8b] != 0) {
					right = (int8_t)data[0x87];
					found_right = 1;
				}
			} else if (data[offset + (15 - step) * 9 + 4] != 0 && data[offset + (14 - step) * 9 + 4] != 0) {
				right = (int8_t)data[(15 - step) * 9] - 1;
				found_right = 1;
			}
		}

		data[sample * 3 + 0x88] = (uint8_t)left;
		data[sample * 3 + 0x89] = (uint8_t)right;

		if (found_left != 0 && found_right != 0)
			data[sample * 3 + 0x87] = (uint8_t)((left + right) / 2);
		else if (found_left != 0) {
			data[sample * 3 + 0x87] = 7;
			data[sample * 3 + 0x89] = 99;
		} else if (found_right != 0) {
			data[sample * 3 + 0x87] = (uint8_t)-7;
			data[sample * 3 + 0x88] = 99;
		} else {
			dmc_error_halt(0x18, diagnostics);
		}
	}
}

int dmc_training_apply_dca_all(const dmc_training_config_t *config)
{
	uint32_t channel;
	uint32_t ranks = config->selection->rank_mask == 3 ? 2 : 1;

	for (channel = 0; channel < 4; ++channel) {
		const uint8_t *training = (const void *)(uintptr_t)(DMC_PHY_TRAINING_BASE + channel * DMC_PHY_TRAINING_SIZE);
		uint32_t rank;

		for (rank = 0; rank < ranks; ++rank) {
			uint8_t low = dmc_training_convert_dca(*config->ect_key, (int8_t)training[0x7d4 + rank * 6]);
			uint8_t high = dmc_training_convert_dca(*config->ect_key, (int8_t)training[0x7d7 + rank * 6]);
			uint32_t bank = readl(DMC_CONTEXT_BASE + 0x90);
			uint32_t mr16 = dmc_dram_lookup_mr(config->selection, 0x10);
			uint32_t base = (mr16 & 0xb0) | ((bank & 3) << 2);

			dmc_mc_command_mode_write(channel, rank + 1, 0x10, base | (bank == 0 ? 1 : 0));
			set_dca(channel, rank + 1, low, high);
			dmc_mc_command_mode_write(channel, rank + 1, 0x10, base | (bank & 3));
			set_dca(channel, rank + 1, low, high);
		}
	}

	return 0;
}

int dmc_training_dca(const dmc_training_config_t *config)
{
	volatile uint8_t raw_frame[12 + 0x488];
	volatile uint8_t *scratch = raw_frame + 12;
	uint32_t ranks = config->selection->rank_mask == 3 ? 2 : 1;
	uint32_t channel;

	memset((void *)scratch, 0, 0x468);
	writel(0, scratch + 0x468);

	if (dmc_training_dfs_with_modified_ect(config, 4, config->max_level, readl(DMC_CONTEXT_BASE + 0x58)) != 0)
		return -1;

	for (channel = 0; channel < 4; ++channel) {
		uint32_t rank;

		for (rank = 0; rank < ranks; ++rank) {
			int32_t value;

			for (value = -7; value < 8; ++value) {
				uint8_t code = dmc_training_convert_dca(*config->ect_key, (int8_t)value);

				set_dca(channel, rank + 1, code, code);
				run_dcm(config, channel, rank + 1, scratch + channel * 0x11a + rank * 0x8d + (uint32_t)(value + 7) * 9, (int8_t)value);
			}
		}
	}

	writel(dmc_training_convert_dca(*config->ect_key, 7), scratch + 0x470);
	writel(15, scratch + 0x474);
	writel(8, scratch + 0x478);
	writel(ranks, scratch + 0x47c);

	for (channel = 0; channel < 4; ++channel) {
		uint32_t rank;

		for (rank = 0; rank < ranks; ++rank) {
			volatile uint8_t *result = scratch + channel * 0x11a + rank * 0x8d;
			uint8_t *training = (void *)(uintptr_t)(DMC_PHY_TRAINING_BASE + channel * DMC_PHY_TRAINING_SIZE);
			uint32_t index;

			writel(rank, scratch + 0x480);
			writel(channel, scratch + 0x484);

			dmc_training_choose_dca(result, config->diagnostics);

			for (index = 0; index < 6; ++index)
				training[0x7d4 + rank * 6 + index] = result[0x87 + index];
		}
	}

	dmc_training_apply_dca_all(config);

	return dmc_training_dfs_with_modified_ect(config, 0, config->max_level, readl(DMC_CONTEXT_BASE + 0x58));
}
