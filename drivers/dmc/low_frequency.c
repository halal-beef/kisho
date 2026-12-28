#include <drivers/clock/clock.h>
#include <drivers/dmc/dmc_dram.h>
#include <drivers/dmc/dmc_layout.h>
#include <drivers/dmc/dmc_low_frequency.h>
#include <drivers/dmc/dmc_mc.h>
#include <drivers/dmc/dmc_phy.h>
#include <drivers/dmc/dmc_timing.h>
#include <drivers/ect/ect.h>
#include <drivers/mct/mct.h>
#include <core/memory.h>

int dmc_dvfs_to_boot_frequency(const void *fvmap, uint32_t fvmap_size, uint32_t rank_mask)
{
	if (clock_mif_init_frequency(fvmap, fvmap_size) != 0)
		return -1;

	return dmc_mc_command_wck2ck_sync(4, 3, rank_mask);
}

static int tmrs_write(uint32_t rank_mask, uint32_t reg, uint32_t value)
{
	return dmc_mc_command_mode_write(4, rank_mask, reg, value);
}

static int tmrs_latch(uint32_t rank_mask)
{
	return tmrs_write(rank_mask, 9, 0) != 0 || tmrs_write(rank_mask, 9, 0) != 0 ? -1 : 0;
}

static int tmrs_operation(uint32_t rank_mask, uint32_t operation)
{
	if (operation < 8)
		return tmrs_write(rank_mask, 9, (uint32_t)1 << operation);

	if (operation <= 10) {
		static const uint8_t registers[3] = { 0x49, 0x39, 0x3b };

		return tmrs_write(rank_mask, registers[operation - 8], 0);
	}

	return 0;
}

int dmc_dram_tmrs_preset(const dmc_timing_selection_t *selection, uint32_t rank_mask)
{
	uint32_t index;
	uint32_t record;

	if (selection == 0 || selection->tmrs == 0)
		return -1;

	if (selection->tmrs_level_count < 2)
		return 0;

	for (index = 0; index < 3; ++index)
		if (tmrs_write(rank_mask, 9, 0x20) != 0)
			return -1;

	if (tmrs_write(rank_mask, 9, 0xff) != 0)
		return -1;

	for (index = 0; index < selection->tmrs_level_count; ++index) {
		uint32_t phase;

		if (ect_timing_entry_read_flat32(selection->tmrs, index, &record) != 0)
			return -1;

		phase = (record >> 12) & 0x1f;

		if (tmrs_write(rank_mask, 9, phase == 1 ? 1 : 2) != 0 || tmrs_write(rank_mask, 9, phase == 1 ? 1 : 4) != 0 || tmrs_write(rank_mask, 9, 1) != 0 || tmrs_latch(rank_mask) != 0 || tmrs_operation(rank_mask, (record >> 8) & 15) != 0 || tmrs_operation(rank_mask, (record >> 4) & 15) != 0 || tmrs_operation(rank_mask, record & 15) != 0 || tmrs_latch(rank_mask) != 0)
			return -1;
	}

	return 0;
}

int dmc_low_frequency_init(const dmc_timing_selection_t *selection, dmc_phy_config_t *phy, uint32_t revision, uint64_t dram_size)
{
	static const uint8_t read_pattern[4] = { 0xaa, 0x55, 0xaa, 0xaa };
	static const uint8_t write_pattern[32] = {
		0x55, 0xaa, 0x55, 0xaa, 0x55, 0xaa, 0x55, 0xaa,
		0xaa, 0x55, 0xaa, 0x55, 0xaa, 0x55, 0xaa, 0x55,
		0,    1,    0,	  1,	0,    1,    0,	  1,
		1,    0,    1,	  0,	1,    0,    1,	  0
	};
	uint32_t channel;

	if (selection == 0 || phy == 0)
		return -1;

	if (dmc_mc_set_tz(selection, phy->ect_key, dram_size) != 0 || dmc_mc_ctrl_cke(4, (uint32_t)(phy->ect_key >> 4) & 15, 1) != 0)
		return -1;

	mct_udelay(2);

	if (dmc_dram_preset(selection, 0, 0) != 0 || dmc_dram_tmrs_preset(selection, phy->rank_mask) != 0 || dmc_mc_preset(4, 0, revision, phy->ect_key, selection) != 0)
		return -1;

	for (channel = 0; channel < 4; ++channel) {
		uint8_t *record = (void *)(uintptr_t)(DMC_PHY_TRAINING_BASE + channel * DMC_PHY_TRAINING_SIZE);

		if (dmc_phy_preset(channel, 1, phy) != 0)
			return -1;

		memcpy(record + 0x8d0, read_pattern, sizeof(read_pattern));

		if (dmc_phy_set_read_training_pattern(channel, record + 0x8d0, record + 0x8d2) != 0)
			return -1;

		memcpy(record + 0x8d4, write_pattern, sizeof(write_pattern));

		if (dmc_phy_set_write_training_pattern(channel, record + 0x8d4, record + 0x8e4) != 0)
			return -1;
	}

	if (dmc_mc_command_zq_calibrate(4, 1) != 0)
		return -1;

	mct_udelay(1);

	if (phy->rank_mask == 3) {
		if (dmc_mc_command_zq_calibrate(4, 2) != 0)
			return -1;

		mct_udelay(1);
	}

	if (dmc_phy_set_offset(4, 0, 2, 0) < 0 || dmc_phy_set_offset(4, 1, 2, 0) < 0)
		return -1;

	return 0;
}
