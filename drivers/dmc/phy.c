#include <drivers/dmc/dmc_layout.h>
#include <drivers/dmc/dmc_phy.h>
#include <drivers/dmc/dmc_phy_regs.h>
#include <drivers/dmc/dmc_poll.h>
#include <drivers/dmc/dmc_timing.h>
#include <drivers/ect/ect.h>
#include <core/memory.h>
#include <arch/mmio.h>

static const dmc_phy_settings_t phy_settings = { 0x42002000, 0x000c5740,
												 0x04000000, 0x00040001,
												 0x0000088f, 0x0000007c,
												 0x00000000, 0x00050010 };

int dmc_phy_run_training(uint32_t channel, uint32_t rank, uint32_t training, uint32_t configured_rank_mask)
{
	uintptr_t base;
	uint32_t first_channel;
	uint32_t last_channel;
	uint32_t control;
	uint32_t current;

	if (channel > 4 || rank > configured_rank_mask || (training != 2 && training != 4))
		return -1;

	first_channel = channel == 4 ? 0 : channel;
	last_channel = channel == 4 ? 3 : channel;
	base = dmc_phy_base(channel);
	control = readl(dmc_phy_base(first_channel) + DMC_PHY_SCHD_TRAIN_CON0_OFFSET);

	if (training == 2)
		control = (control & 0xffffc000) | (control & 0xfff) | 0x20 | ((rank & 3) << 12);
	else
		control = (control & 0xffff0000) | (control & 0x3fff) | 0x40 | ((rank & 3) << 14);

	writel(control | 1, base + DMC_PHY_SCHD_TRAIN_CON0_OFFSET);

	for (current = first_channel; current <= last_channel; ++current) {
		uintptr_t current_base = dmc_phy_base(current);

		while ((readl(current_base + DMC_PHY_SCHD_TRAIN_CON0_OFFSET) & 2) == 0)
			;
	}

	control = readl(dmc_phy_base(first_channel) + DMC_PHY_SCHD_TRAIN_CON0_OFFSET);
	control &= ~(training == 2 ? 0x21 : 0x41);
	writel(control, base + DMC_PHY_SCHD_TRAIN_CON0_OFFSET);

	return 0;
}

static void save_training_prefix(uint32_t channel, uint32_t first_rank, uint32_t last_rank, uint32_t mask, uint8_t *training_data, const dmc_phy_policy_t *policy, const dmc_phy_timing_t *boot)
{
	uintptr_t base = dmc_phy_base(channel);
	uint32_t lane;

	writel(readl(base + DMC_PHY_MDLL_CON1_OFFSET) >> 21, training_data);

	if (policy->enable_cbt != 0 || (mask & 1) != 0) {
		static const uint16_t offsets[7] = { 0x7c, 0x80, 0x84, 0x88, 0x8c, 0x90, 0x94 };
		static const uint8_t destinations[7] = { 4, 8, 12, 16, 16, 20, 24 };

		for (lane = 0; lane < 7; ++lane) {
			uint32_t value = readl(base + offsets[lane]);
			uint16_t *destination = (void *)(training_data + destinations[lane]);

			destination[0] = (uint16_t)(value & 0x3ff);

			if (lane != 3)
				destination[1] = (uint16_t)((value >> 16) & 0x3ff);
		}
	}

	if (policy->enable_write_leveling != 0 || (mask & 2) != 0) {
		uint32_t control = readl(base + 0x10);

		writel((control & ~7) | 4, base + 0x10);
		writew((uint16_t)(readl(base + 0x6c) & 0x3ff), training_data + 0x1c);
		control = readl(base + 0x10);
		writel((control & ~7) | 5, base + 0x10);
		writew((uint16_t)((readl(base + 0x6c) >> 16) & 0x3ff), training_data + 0x1e);
		control = readl(base + 0x10);
		writel(control & ~7, base + 0x10);
	}

	if ((boot->con[6] & 15) == 0 || (mask & 4) != 0) {
		static const uint16_t gate_offsets[2][2] = { { 0xf0, 0xfc }, { 0x5e4, 0x5f0 } };
		uint32_t rank;

		for (rank = first_rank; rank <= last_rank; ++rank) {
			uint32_t value = readl(base + gate_offsets[rank][0]);
			uint8_t *gate = training_data + 0x20 + rank * 6;

			writew((uint16_t)(value & 0x3ff), gate);
			writew((uint16_t)((value >> 16) & 0x3ff), gate + 2);
			value = readl(base + gate_offsets[rank][1]);
			gate[4] = (uint8_t)(value & 15);
			gate[5] = (uint8_t)((value >> 8) & 15);
		}
	}
}

static void save_read_group(uintptr_t base, uint32_t rank, uint8_t *destination, int16_t level_offset)
{
	static const uint16_t read_deskew_offsets[2][18] = {
		{ 0x18c, 0x190, 0x19c, 0x1a8, 0x1b4, 0x1c0, 0x1cc, 0x1d8, 0x1e4,
		  0x610, 0x614, 0x620, 0x62c, 0x638, 0x644, 0x650, 0x65c,
		  0x668 },
		{ 0x76c, 0x770, 0x774, 0x778, 0x77c, 0x780, 0x784, 0x788, 0x78c,
		  0x790, 0x794, 0x798, 0x79c, 0x7a0, 0x7a4, 0x7a8, 0x7ac,
		  0x7b0 }
	};
	static const uint16_t read_dqs_offsets[2][2] = { { 0x580, 0x574 }, { 0x768, 0x764 } };
	uint32_t lane;

	for (lane = 0; lane < 9; ++lane) {
		uint32_t value = readl(base + read_deskew_offsets[rank][lane]);

		writew((uint16_t)(value & 0x3ff), destination + lane * 4);
		writew((uint16_t)((value >> 16) & 0x3ff), destination + lane * 4 + 2);
		value = readl(base + read_deskew_offsets[rank][lane + 9]);
		writew((uint16_t)(value & 0x3ff), destination + 0x24 + lane * 4);
		writew((uint16_t)((value >> 16) & 0x3ff), destination + 0x26 + lane * 4);
	}

	for (lane = 0; lane < 2; ++lane) {
		uint32_t value = readl(base + read_dqs_offsets[rank][lane]);
		uint32_t mask = lane == 0 ? 0x1ff : 0x3ff;
		uint8_t *dqs = destination + 0x48 + lane * 4;
		int32_t compensation = lane == 0 ? level_offset : 0;

		writew((uint16_t)((value & mask) - compensation), dqs);
		writew((uint16_t)(((value >> 16) & mask) - compensation), dqs + 2);
	}
}

int dmc_phy_capture_read_deskew(uint32_t channel, uint32_t rank, uint8_t pattern_run[0x6c], uint8_t *training_data, const dmc_phy_policy_t *policy, const dmc_phy_timing_t *boot)
{
	const uint8_t *read_data;
	uint32_t sample;
	uint32_t lane;

	if (channel >= 4 || rank >= 2 || pattern_run == 0 || training_data == 0 || policy == 0 || boot == 0)
		return -1;

	save_training_prefix(channel, rank, rank, 0, training_data, policy, boot);
	save_read_group(dmc_phy_base(channel), rank, training_data + 0x2c + rank * 0x50, 0);
	read_data = training_data + 0x2c + rank * 0x50;

	for (sample = 0; sample < 2; ++sample) {
		for (lane = 0; lane < 9; ++lane) {
			uint8_t *entry = pattern_run + sample * 2 + lane * 4;
			uint32_t offset = sample * 2 + lane * 4;
			uint16_t left = readw(read_data + 0x24 + offset);
			uint16_t center = readw(read_data + offset);
			int lock = dmc_phy_dll_get_lock_value(channel, -2);

			if (lock < 0 || lock < (int)left)
				return -1;

			lock = dmc_phy_dll_get_lock_value(channel, -2);

			if (lock < 0 || lock < (int)center)
				return -1;

			writew(left, entry + 0x48);
			writew(center, entry + 0x24);
			writew((uint16_t)(center * 2 - left), entry);
		}
	}

	return 0;
}

static void save_write_group(uintptr_t base, uint32_t rank, uint8_t *write_data)
{
	static const uint16_t offsets[2][22] = {
		{ 0x1f0, 0x1fc, 0x208, 0x214, 0x220, 0x22c, 0x238, 0x244,
		  0x250, 0x254, 0x490, 0x49c, 0x4a8, 0x4b4, 0x4c0, 0x4cc,
		  0x4d8, 0x4e4, 0x4f0, 0x4f4, 0xdc0, 0xdc4 },
		{ 0x410, 0x41c, 0x428, 0x434, 0x440, 0x44c, 0x458, 0x464,
		  0x470, 0x474, 0x500, 0x50c, 0x518, 0x524, 0x530, 0x53c,
		  0x548, 0x554, 0x560, 0x564, 0xdc8, 0xdcc }
	};
	uint32_t lane;

	for (lane = 0; lane < 10; ++lane) {
		uint32_t value = readl(base + offsets[rank][lane]);

		writew((uint16_t)(value & 0x3ff), write_data + lane * 4);
		writew((uint16_t)((value >> 16) & 0x3ff), write_data + lane * 4 + 2);
		value = readl(base + offsets[rank][lane + 10]);
		writew((uint16_t)(value & 0x3ff), write_data + 0x28 + lane * 4);
		writew((uint16_t)((value >> 16) & 0x3ff), write_data + 0x2a + lane * 4);
		value = readl(base + offsets[rank][20]);
		write_data[0x50 + lane * 2] = (uint8_t)((value >> (lane * 3)) & 7);
		value = readl(base + offsets[rank][21]);
		write_data[0x51 + lane * 2] = (uint8_t)((value >> (lane * 3)) & 7);
	}
}

int dmc_phy_capture_write_deskew(uint32_t channel, uint32_t rank, uint8_t pattern_run[0x6c], uint8_t *training_data, const dmc_phy_policy_t *policy, const dmc_phy_timing_t *boot)
{
	uint8_t *write_data;
	uint32_t lane;
	uint32_t sample;

	if (channel >= 4 || rank >= 2 || pattern_run == 0 || training_data == 0 || policy == 0 || boot == 0)
		return -1;

	write_data = training_data + 0xcc + rank * 0x64;
	save_training_prefix(channel, rank, rank, 0, training_data, policy, boot);
	save_write_group(dmc_phy_base(channel), rank, write_data);

	for (sample = 0; sample < 2; ++sample) {
		for (lane = 0; lane < 9; ++lane) {
			uint32_t offset = sample * 2 + lane * 4;
			uint16_t left = readw(write_data + 0x28 + offset);
			uint16_t center = readw(write_data + offset);
			int lock = dmc_phy_dll_get_lock_value(channel, -2);

			if ((int)left < lock / 4) {
				lock = dmc_phy_dll_get_lock_value(channel, -2);
				left = (uint16_t)(left + lock / 2);
				lock = dmc_phy_dll_get_lock_value(channel, -2);
				center = (uint16_t)(center + lock / 2);
			}

			writew(left, pattern_run + 0x48 + offset);
			writew(center, pattern_run + 0x24 + offset);
			writew((uint16_t)(center * 2 - left), pattern_run + offset);
		}
	}

	return 0;
}

int dmc_phy_training_slot(const dmc_phy_policy_t *policy, const uint8_t *channel0_data, uint32_t level)
{
	uint32_t slot;

	if (policy == 0 || channel0_data == 0 || policy->enable_wr_cycle_trn == 0)
		return -1;

	for (slot = 0; slot < 4; ++slot) {
		if (channel0_data[0x194 + slot * 0x16a] == level)
			return (int)slot;
	}

	return -1;
}

int dmc_phy_save_training(uint32_t channel, uint32_t rank, uint32_t mask, int16_t level_offset, uint32_t level, uint8_t *training_base, const dmc_phy_policy_t *policy, const dmc_phy_timing_t *boot)
{
	uint32_t current;
	uint32_t first_rank = rank == 2 ? 0 : rank;
	uint32_t last_rank = rank == 2 ? 1 : rank;

	if (channel > 4 || rank > 2 || level >= 12 || training_base == 0 || policy == 0 || boot == 0)
		return -1;

	for (current = channel == 4 ? 0 : channel; current <= (channel == 4 ? 3 : channel); ++current) {
		uint8_t *training = training_base + current * DMC_PHY_TRAINING_SIZE;
		uintptr_t base = dmc_phy_base(current);
		uint32_t group;

		save_training_prefix(current, first_rank, last_rank, mask, training, policy, boot);

		for (group = 3; group < 7; ++group) {
			int slot = -1;
			uint32_t current_rank;

			if ((mask & ((uint32_t)1 << group)) == 0)
				continue;

			if (group >= 5) {
				slot = dmc_phy_training_slot(policy, training_base, level);

				if (slot < 0)
					return -1;
			}

			for (current_rank = first_rank; current_rank <= last_rank; ++current_rank) {
				uint8_t *destination;

				if ((group & 1) != 0) {
					destination = training + (group == 3 ? 0x2c : 0x196 + (uint32_t)slot * 0x16a);
					save_read_group(base, current_rank, destination + current_rank * 0x50, level_offset);
				} else {
					destination = training + (group == 4 ? 0xcc : 0x236 + (uint32_t)slot * 0x16a);
					save_write_group(base, current_rank, destination + current_rank * 0x64);
				}
			}
		}
	}

	return 0;
}

static int restore_write_code(uint32_t channel, uint32_t rank, uint32_t level, uint8_t *training_data, const uint8_t *channel0_data, const dmc_phy_policy_t *policy, uint32_t cycle_disable, uint32_t manage_low_power)
{
	static const uint16_t offsets[2][22] = {
		{ 0x880, 0x884, 0x888, 0x88c, 0x890, 0x894, 0x898, 0x89c,
		  0x8a0, 0x8a4, 0x8b0, 0x8b4, 0x8b8, 0x8bc, 0x8c0, 0x8c4,
		  0x8c8, 0x8cc, 0x8d0, 0x8d4, 0xdd0, 0xdd4 },
		{ 0x8e0, 0x8e4, 0x8e8, 0x8ec, 0x8f0, 0x8f4, 0x8f8, 0x8fc,
		  0x900, 0x904, 0x910, 0x914, 0x918, 0x91c, 0x920, 0x924,
		  0x928, 0x92c, 0x930, 0x90c, 0xdd8, 0xddc }
	};
	uintptr_t base;
	uint32_t saved_low_power = 0;
	uint32_t control;
	int slot;
	uint32_t lane;
	const uint8_t *source;
	const uint8_t *centers;
	uint32_t cycles[2] = { 0, 0 };
	int32_t offset0 = 0;
	int32_t offset1 = 0;

	if (channel >= 4 || rank >= 2 || level >= 12 || training_data == 0 || channel0_data == 0 || policy == 0)
		return -1;

	base = dmc_phy_base(channel);

	if (manage_low_power != 0) {
		saved_low_power = readl(base + 0x18);
		control = readl(base + 0x18);
		writel(control & ~0x1000, base + 0x18);
	}

	slot = dmc_phy_training_slot(policy, channel0_data, level);
	source = training_data + 0xcc + rank * 0x64;
	centers = source;

	if (slot >= 0 && cycle_disable == 1) {
		source = training_data + 0x236 + slot * 0x16a + rank * 0x64;
		centers = training_data + 0x236 + level * 0x16a + rank * 0x64;
	} else {
		offset0 = (int8_t)training_data[0x76c + level * 4 + rank * 2];
		offset1 = (int8_t)training_data[0x76d + level * 4 + rank * 2];
	}

	for (lane = 0; lane < 10; ++lane) {
		int32_t wck0 = (int8_t)training_data[0x79c + rank * 20 + lane * 2];
		int32_t wck1 = (int8_t)training_data[0x79d + rank * 20 + lane * 2];
		int32_t prbs0 = (int16_t)readw(training_data + 0x7cc + rank * 4);
		int32_t prbs1 = (int16_t)readw(training_data + 0x7ce + rank * 4);
		uint32_t first = (uint32_t)(offset0 + wck0 + prbs0 + readw(centers + lane * 4));
		uint32_t second = (uint32_t)(offset1 + wck1 + prbs1 + readw(centers + lane * 4 + 2));

		writel(first | (second << 16), base + offsets[rank][lane]);
		
		first = (uint32_t)(offset0 + readw(source + 0x28 + lane * 4));
		second = (uint32_t)(offset1 + readw(source + 0x2a + lane * 4));

		writel(first | (second << 16), base + offsets[rank][lane + 10]);

		cycles[0] |= (uint32_t)source[0x50 + lane * 2] << (lane * 3);
		cycles[1] |= (uint32_t)source[0x51 + lane * 2] << (lane * 3);
	}

	writel(cycles[0], base + offsets[rank][20]);
	writel(cycles[1], base + offsets[rank][21]);

	if (manage_low_power != 0) {
		control = readl(base + 0x18);
		writel((control & ~0x1000) | (saved_low_power & 0x1000), base + 0x18);
	}

	return 0;
}

static int restore_read_code(uint32_t channel, uint32_t rank, uint32_t level, uint8_t *training_data, const uint8_t *channel0_data, const dmc_phy_policy_t *policy, uint32_t cycle_disable, uint32_t manage_low_power)
{
	static const uint16_t offsets[2][20] = {
		{ 0x7c8, 0x7cc, 0x7d0, 0x7d4, 0x7d8, 0x7dc, 0x7e0,
		  0x7e4, 0x7e8, 0x7f0, 0x7f4, 0x7f8, 0x7fc, 0x800,
		  0x804, 0x808, 0x80c, 0x810, 0x7c0, 0x7c4 },
		{ 0x820, 0x824, 0x828, 0x82c, 0x830, 0x834, 0x838,
		  0x83c, 0x840, 0x850, 0x854, 0x858, 0x85c, 0x860,
		  0x864, 0x868, 0x86c, 0x870, 0x814, 0x818 }
	};
	uintptr_t base;
	uint32_t saved_low_power = 0;
	uint32_t control;
	int slot;
	uint32_t lane;
	const uint8_t *source;
	int32_t offset0 = 0;
	int32_t offset1 = 0;
	int32_t prbs0;
	int32_t prbs1;

	if (channel >= 4 || rank >= 2 || level >= 12 || training_data == 0 || channel0_data == 0 || policy == 0)
		return -1;

	base = dmc_phy_base(channel);

	if (manage_low_power != 0) {
		saved_low_power = readl(base + 0x18);
		control = readl(base + 0x18);
		writel(control & ~0x1000, base + 0x18);
	}

	slot = dmc_phy_training_slot(policy, channel0_data, level);
	source = training_data + 0x2c + rank * 0x50;

	if (slot >= 0 && cycle_disable == 1) {
		source = training_data + 0x196 + slot * 0x16a + rank * 0x50;
	} else {
		offset0 = (int8_t)training_data[0x73c + level * 4 + rank * 2];
		offset1 = (int8_t)training_data[0x73d + level * 4 + rank * 2];
	}

	for (lane = 0; lane < 9; ++lane) {
		uint32_t left = read_le32(source + 0x24 + lane * 4);
		uint32_t first = (uint32_t)(offset0 + readw(source + lane * 4));
		uint32_t second = (uint32_t)(offset1 + readw(source + lane * 4 + 2));

		writel(left, base + offsets[rank][lane + 9]);
		writel(first | (second << 16), base + offsets[rank][lane]);
	}

	writel(read_le32(source + 0x4c), base + offsets[rank][18]);
	prbs0 = (int16_t)readw(training_data + 0x7c4 + rank * 4);
	prbs1 = (int16_t)readw(training_data + 0x7c6 + rank * 4);

	if (slot >= 0 && cycle_disable == 1)
		prbs1 = (uint16_t)prbs1;

	control = (uint32_t)(offset0 + readw(source + 0x48) + prbs0) |
		  ((uint32_t)(offset1 + readw(source + 0x4a) + prbs1) << 16);
	writel(control, base + offsets[rank][19]);

	if (manage_low_power != 0) {
		control = readl(base + 0x18);
		writel((control & ~0x1000) | (saved_low_power & 0x1000), base + 0x18);
	}

	return 0;
}

int dmc_phy_restore_read_code(uint32_t channel, uint32_t rank, uint32_t level, uint8_t *training_data, const uint8_t *channel0_data, const dmc_phy_policy_t *policy, uint32_t cycle_disable)
{
	return restore_read_code(channel, rank, level, training_data, channel0_data, policy, cycle_disable, 1);
}

int dmc_phy_restore_write_code(uint32_t channel, uint32_t rank, uint32_t level, uint8_t *training_data, const uint8_t *channel0_data, const dmc_phy_policy_t *policy, uint32_t cycle_disable)
{
	return restore_write_code(channel, rank, level, training_data, channel0_data, policy, cycle_disable, 1);
}

static void phy_update(uintptr_t base, uint32_t offset, uint32_t clear, uint32_t set)
{
	uint32_t value = readl(base + offset);

	writel((value & ~clear) | set, base + offset);
}

int dmc_phy_restore_rw(uint32_t channel, uint32_t rank, uint32_t mask, uint32_t level, uint8_t *training_base, const dmc_phy_policy_t *policy, uint32_t cycle_disable)
{
	uint32_t current;
	uint32_t first_rank = rank == 2 ? 0 : rank;
	uint32_t last_rank = rank == 2 ? 1 : rank;

	if (channel > 4 || rank > 2 || level >= 12 || training_base == 0 || policy == 0)
		return -1;

	for (current = channel == 4 ? 0 : channel; current <= (channel == 4 ? 3 : channel); ++current) {
		uintptr_t base = dmc_phy_base(current);
		uint8_t *training = training_base + current * DMC_PHY_TRAINING_SIZE;
		uint32_t saved = readl(base + 0x18);
		uint32_t current_rank;

		phy_update(base, 0x18, 0x1000, 0);

		if ((mask & 2) != 0) {
			for (current_rank = first_rank; current_rank <= last_rank; ++current_rank)
				restore_read_code(current, current_rank, level, training, training_base, policy, cycle_disable, 0);
		}

		if ((mask & 4) != 0) {
			for (current_rank = first_rank; current_rank <= last_rank; ++current_rank)
				restore_write_code(current, current_rank, level, training, training_base, policy, cycle_disable, 0);
		}

		phy_update(base, 0x18, 0x1000, saved & 0x1000);
	}

	return 0;
}

int dmc_phy_restore_training(uint32_t channel, uint32_t rank, uint32_t level, uint8_t *training_base, const dmc_phy_policy_t *policy, const dmc_phy_timing_t *boot, uint32_t cycle_disable)
{
	static const uint16_t gate_offsets[3][2] = { { 0xf0, 0xfc }, { 0x5e4, 0x5f0 }, { 0x7c8, 0x7cc } };
	uint32_t current;
	uint32_t first_rank = rank == 2 ? 0 : rank;
	uint32_t last_rank = rank == 2 ? 1 : rank;

	if (channel > 4 || rank > 2 || level >= 12 || training_base == 0 || policy == 0 || boot == 0)
		return -1;

	for (current = channel == 4 ? 0 : channel; current <= (channel == 4 ? 3 : channel); ++current) {
		uintptr_t base = dmc_phy_base(current);
		uint8_t *training = training_base + current * DMC_PHY_TRAINING_SIZE;
		uint32_t saved = readl(base + 0x18);

		phy_update(base, 0x18, 0x1000, 0);
		phy_update(base, 0xafc, 0x7ff, readl(training) & 0x7ff);
		phy_update(base, 0xb4, 0, 0x20000);
		phy_update(base, 0xb4, 0x20000, 0);

		if (policy->enable_cbt != 0) {
			phy_update(base, 4, 0, 4);
			writel(readl(training + 4), base + 0x7c);
			writel(readl(training + 8), base + 0x80);
			writel(readl(training + 12), base + 0x84);
			writel((uint32_t)readw(training + 18) << 16, base);
			writel(readl(training + 20), base);
			writel(readl(training + 24), base);
		}

		if (policy->enable_write_leveling != 0) {
			phy_update(base, 4, 0, 1);
			phy_update(base, 0x10, 0, 0x80);
			writel(readl(training + 0x1c), base + 0x6c);
			phy_update(base, 0x78, 0, 1);
			phy_update(base, 0x78, 1, 0);
			phy_update(base, 4, 1, 0);
			phy_update(base, 0x10, 0x80, 0);
		}

		if ((boot->con[6] & 15) == 0 && (boot->con[2] & (1 << 30)) != 0) {
			const uint8_t *gate = training + 0x20 + rank * 6;
			uint32_t current_rank;

			phy_update(base, 4, 0, 2);
			phy_update(base, 0x10, 0, 0x400);

			for (current_rank = first_rank; current_rank <= last_rank; ++current_rank) {
				writel(readl(gate), base + gate_offsets[rank][0]);
				writel(readw(gate + 4), base + gate_offsets[rank][1]);
			}

			phy_update(base, 0x10, 0x400, 0);
		}

		phy_update(base, 4, 0, 8);
		phy_update(base, 0x10, 0, 0x100);
		dmc_phy_restore_rw(current, rank, 2, level, training_base, policy, cycle_disable);
		phy_update(base, 0x10, 0x100, 0);
		phy_update(base, 4, 0, 0x20);
		phy_update(base, 0x10, 0, 0x200);
		dmc_phy_restore_rw(current, rank, 4, level, training_base, policy, cycle_disable);
		phy_update(base, 0x10, 0x200, 0);
		phy_update(base, 0x10, 0, 0x40);
		writel(0, base + 0x694);
		writel(0, base + 0x698);
		phy_update(base, 0x10, 0x40, 0);
		dmc_phy_dll_resync(current);
		phy_update(base, 0x18, 0x1000, saved & 0x1000);
	}

	return 0;
}

uint32_t dmc_phy_per_dvfs_train_disable(uint32_t channel, uint32_t disable)
{
	uint32_t value;

	if (channel > 4)
		return 0;

	value = readl(dmc_phy_base(channel == 4 ? 0 : channel) + 0xb8);
	writel((value & ~0x2000) | ((disable & 1) << 13), dmc_phy_base(channel) + 0xb8);
	return (value >> 13) & 1;
}

int dmc_phy_set_wr_cycle_mode(uint32_t channel, uint32_t enable, uint32_t mode, uint32_t threshold)
{
	uint32_t value;

	if (channel > 4)
		return -1;

	value = readl(dmc_phy_base(channel == 4 ? 0 : channel) + 0x160);
	writel((value & ~0x3ff) | ((threshold & 0xff) << 2) | ((enable & 1) << 1) | (mode & 1), dmc_phy_base(channel) + 0x160);
	return 0;
}

uint32_t dmc_phy_set_fsbst(uint32_t channel, uint32_t enable)
{
	uintptr_t source;
	uintptr_t destination;
	uint32_t control;

	if (channel > 4)
		return 0;

	source = dmc_phy_base(channel < 4 ? channel : 0);
	destination = dmc_phy_base(channel);
	control = readl(source + 4);
	writel((control & 0xff800000) | (control & 0x003fffff) | ((enable & 1) << 22), destination + 4);
	return (control >> 22) & 1;
}

int dmc_phy_enable_prbs_training(uint32_t channel, uint32_t rank, uint32_t write_latency, uint32_t training)
{
	uintptr_t source;
	uintptr_t base;
	uint32_t control;
	uint32_t timing;
	uint32_t calibration;
	uint32_t scheduler;

	if (channel > 4)
		return -1;

	source = dmc_phy_base(channel == 4 ? 0 : channel);
	base = dmc_phy_base(channel);
	control = readl(source + 0x684);
	timing = readl(source + 0x688);
	calibration = readl(source + 0x10);
	scheduler = readl(source + 0xa24);
	writel(calibration | 0x40, base + 0x10);
	writel(0, base + 0x694);
	writel(0, base + 0x698);
	writel(calibration & ~0x40, base + 0x10);
	writel(scheduler | 1, base + 0xa24);
	timing = (timing & 0xfc03ffff) | (rank == 1 ? 0x02000000 : 0x01000000) | ((write_latency & 0x3f) << 18);
	writel(timing, base + 0x688);
	control = (control & 0xffa7) | (phy_settings.prbs_con0 & 0xffff0058);
	writel(control, base + 0x684);

	if ((training & 0x80) != 0)
		control |= 2;
	else if ((training & 0x100) != 0)
		control |= 4;
	else
		return -1;

	writel(control, base + 0x684);

	return 0;
}

int dmc_phy_disable_prbs_training(uint32_t channel, uint32_t training)
{
	uintptr_t source;
	uintptr_t base;
	uint32_t control;
	uint32_t scheduler;

	if (channel > 4)
		return -1;

	source = dmc_phy_base(channel == 4 ? 0 : channel);
	base = dmc_phy_base(channel);
	control = readl(source + 0x684);
	scheduler = readl(source + 0xa24);

	if ((training & 0x80) != 0)
		control &= ~2;

	if ((training & 0x100) != 0)
		control &= ~4;

	writel(control & ~1, base + 0x684);
	writel(scheduler & ~1, base + 0xa24);

	return 0;
}

int dmc_phy_get_prbs_offset(uint32_t channel, uint32_t write, uint16_t offsets[2])
{
	uintptr_t address;

	if (channel >= 4 || offsets == 0)
		return -1;

	address = dmc_phy_base(channel) + (write == 0 ? 0x68c : 0x690);
	offsets[0] = (uint16_t)(readl(address) & 0x3ff);
	offsets[1] = (uint16_t)((readl(address) >> 16) & 0x3ff);

	if ((offsets[0] & 0x200) != 0)
		offsets[0] = 0;

	if ((offsets[1] & 0x200) != 0)
		offsets[1] = 0;

	return 0;
}

int dmc_phy_clear_prbs_value(uint32_t channel)
{
	uintptr_t base;
	uint32_t control;

	if (channel > 4)
		return -1;

	base = dmc_phy_base(channel);
	control = readl(dmc_phy_base(channel == 4 ? 0 : channel) + 0x10);
	writel(control | 0x40, base + 0x10);
	writel(0, base + 0x694);
	writel(0, base + 0x698);
	writel(control & ~0x40, base + 0x10);

	return 0;
}

int dmc_phy_set_vref(uint32_t channel, uint32_t vref, uint32_t timing_set)
{
	uintptr_t source;
	uintptr_t destination;
	uint32_t dvfs0;
	uint32_t dvfs1;
	uint32_t zq9;
	uint32_t code;

	if (channel > 4)
		return -1;

	source = dmc_phy_base(channel == 4 ? 0 : channel);
	destination = dmc_phy_base(channel);
	dvfs0 = readl(source + DMC_PHY_DVFS0_CON3_OFFSET);
	dvfs1 = readl(source + DMC_PHY_DVFS1_CON3_OFFSET);
	zq9 = readl(source + DMC_PHY_ZQ_CON9_OFFSET);
	code = vref & 0x3f;

	if (timing_set == 0)
		writel((dvfs0 & 0x000fffff) | (code << 20) | (code << 26), destination + DMC_PHY_DVFS0_CON3_OFFSET);
	else
		writel((dvfs1 & 0x000fffff) | (code << 20) | (code << 26), destination + DMC_PHY_DVFS1_CON3_OFFSET);
	writel((zq9 & 0xffffc0c0) | code | (code << 8), destination + DMC_PHY_ZQ_CON9_OFFSET);
	return dmc_phy_dll_resync(channel);
}

int dmc_phy_set_duty(uint32_t channel, int32_t duty)
{
	uintptr_t source;
	uintptr_t destination;
	uint32_t current;
	uint32_t fine;
	uint32_t coarse;

	if (channel > 4)
		return -1;

	source = dmc_phy_base(channel == 4 ? 0 : channel);
	destination = dmc_phy_base(channel);
	current = readl(source + DMC_PHY_IO_DUTY_CTRL5_OFFSET);
	fine = (uint32_t)((duty % 4) + 8) & 7;
	coarse = (uint32_t)(duty / 4) & 7;
	current = (current & 0xfff00000) | (coarse << 17) | (current & 0x2000) | (coarse << 10) | (current & 0x60) |
		  (((uint32_t)(duty / 4) & 3) << 3) | fine | (fine << 7) | (fine << 14);
	writel(current, destination + DMC_PHY_IO_DUTY_CTRL5_OFFSET);

	return 0;
}

int dmc_phy_set_duty_enable(uint32_t channel, uint32_t enable)
{
	uintptr_t source;
	uintptr_t destination;
	uint32_t control;
	uint32_t bit = enable & 1;

	if (channel > 4)
		return -1;

	source = dmc_phy_base(channel == 4 ? 0 : channel);
	destination = dmc_phy_base(channel);
	control = readl(source + DMC_PHY_IO_DUTY_CTRL5_OFFSET);
	control = (control & 0xffe00000) | (control & 0x000fc000) | (control & 0x00001f80) | (control & 0x3f) | (bit << 6) | (bit << 13) |
		  (bit << 20);
	writel(control, destination + DMC_PHY_IO_DUTY_CTRL5_OFFSET);

	return 0;
}

int dmc_phy_set_cal_vtc_en(uint32_t channel, uint32_t enable)
{
	uintptr_t source;
	uintptr_t destination;
	uint32_t control;

	if (channel > 4)
		return -1;

	source = dmc_phy_base(channel == 4 ? 0 : channel);
	destination = dmc_phy_base(channel);
	control = readl(source + DMC_PHY_DVFS_CON_OFFSET);
	control = (control & 0xffffe000) | (control & 0xfff) | ((enable & 1) << 12);
	writel(control, destination + DMC_PHY_DVFS_CON_OFFSET);

	return 0;
}

static int phy_freq_to_period(uint32_t frequency)
{
	uintptr_t base = dmc_phy_base(0);
	uint32_t dvfs = readl(base + DMC_PHY_DVFS_CON_OFFSET) & 0xfff;
	uint32_t lock = readl(base + DMC_PHY_MDLL_CON1_OFFSET) >> 21;
	uint64_t period;
	uint64_t reference;
	uint32_t ratio;

	period = frequency == 0 ? 0 : ((uint64_t)100000000000) / frequency;
	reference = dvfs == 0 ? 0 : ((uint64_t)100000000000) / dvfs;
	ratio = lock == 0 ? 0 : (uint32_t)(reference / lock);

	return ratio == 0 ? 0 : (period / ratio) > 0x3be;
}

int dmc_phy_apply_training_timing(uint32_t training_type, uint8_t *mc_timing, uint8_t *phy_timing, uint8_t *dram_mr, uint32_t mr_count, uint64_t ect_key)
{
	uint32_t frequency;
	uint32_t index;

	if (mc_timing == 0 || phy_timing == 0 || (mr_count != 0 && dram_mr == 0))
		return -1;

	if (training_type == 0 || training_type > 4)
		return 0;

	if (training_type < 4) {
		if ((phy_timing[0x0b] & 0x80) != 0)
			phy_timing[0x0b] &= 0x3f;

		frequency = (readw(phy_timing + 2)) >> 4;

		if ((ect_key & ((uint64_t)0x000f000000000000)) == 0 && phy_freq_to_period(frequency) != 0)
			phy_timing[0] |= 0x10;

		phy_timing[0x38] = 1;
		phy_timing[0x39] = 0;
		phy_timing[0x3a] = 0;
		phy_timing[0x3b] = 0;
		phy_timing[1] &= 0xfd;

		if (frequency >= 800)
			return 0;
	} else if ((mc_timing[0x73] & 0x10) != 0) {
		return 0;
	}

	mc_timing[0x73] |= 0x10;
	phy_timing[0x20] = (phy_timing[0x20] & 0xfc) | 1;
	phy_timing[0x34] &= 0xfe;

	for (index = 0; index < mr_count; ++index) {
		if (dram_mr[1] == 0x12)
			dram_mr[0] |= 0x10;

		dram_mr += 4;
	}

	return 0;
}

static int zq_poll(uint32_t channel, const char *function, uint32_t line, const dmc_poll_service_t *service)
{
	dmc_poll_request_t request = {
		.channel = channel,
		.address = dmc_phy_base(channel == 4 ? 0 : channel) + 0x3cc,
		.expected = 1,
		.mask = 1,
		.shift = 0,
		.failure_code = 0,
		.file = "../src/phy/phy_v9r1.c",
		.function = function,
		.line = line
	};

	return service->poll(&request, service->context);
}

int dmc_phy_io_zq_cal(uint32_t channel, const dmc_poll_service_t *service)
{
	uintptr_t destination = dmc_phy_base(channel);
	uintptr_t source = dmc_phy_base(channel == 4 ? 0 : channel);
	uint32_t original;
	uint32_t original_zq2;
	uint32_t enabled;
	uint32_t control;
	int status;

	if (destination == 0 || service == 0 || service->poll == 0)
		return -1;

	original = readl(source + 0x3c8);
	original_zq2 = readl(source + 0x3d0);
	enabled = (original & 0xfffffff0) | 0x08040000;
	control = enabled | (original & 3) | 4;
	writel((original_zq2 & 0xffff0000) | 7, destination + 0x3d0);
	writel(control, destination + 0x3c8);
	writel(control | 2, destination + 0x3c8);
	status = zq_poll(channel, "phy_io_zq_cal", channel == 4 ? 0x5a9 : 0x5ab, service);

	if (status != 0)
		return status;

	writel(enabled | (original & 1) | 4, destination + 0x3c8);
	writel(control & 0xfffbfffd, destination + 0x3c8);

	return 0;
}

int dmc_phy_io_zq_force(uint32_t channel, uint32_t pull_up, uint32_t pull_down, const dmc_poll_service_t *service)
{
	uintptr_t base = dmc_phy_base(channel);
	uint32_t original;
	uint32_t original_zq2;
	uint32_t control;
	int status;

	if (channel > 3 || service == 0 || service->poll == 0)
		return -1;

	original = readl(base + 0x3c8);
	original_zq2 = readl(base + 0x3d0);
	control = (original & 0xfffc0000) | ((pull_up & 7) << 15) | (original & 0xff3) | ((pull_down & 7) << 12) | 0x08040000;
	writel((original_zq2 & 0xffff0000) | 7, base + 0x3d0);
	writel(control, base + 0x3c8);
	control |= 2;
	writel(control, base + 0x3c8);
	status = zq_poll(channel, "phy_io_zq_force", 0x5d3, service);

	if (status != 0)
		return status;

	writel(control & ~2, base + 0x3c8);
	writel(control & 0xfffbfffd, base + 0x3c8);

	return 0;
}

int dmc_ap_zq_calibration(const dmc_poll_service_t *service, uint8_t *using_fuses)
{
	uint32_t channel;
	int status;

	if (service == 0 || service->poll == 0 || using_fuses == 0)
		return -1;

	if ((readl(0x1000c308) & 8) != 0) {
		for (channel = 0; channel < 4; ++channel) {
			uint8_t fuse = readb(0x1000c304 + channel);

			status = dmc_phy_io_zq_force(channel, (fuse >> 3) & 7, fuse & 7, service);

			if (status != 0)
				return status;
		}

		*using_fuses = 1;
	} else {
		uint32_t pull_up;
		uint32_t pull_down;

		status = dmc_phy_io_zq_cal(0, service);

		if (status != 0)
			return status;

		pull_up = (readl(dmc_phy_base(0) + 0x3cc) >> 3) & 7;
		pull_down = (readl(dmc_phy_base(0) + 0x3cc) >> 6) & 7;

		for (channel = 1; channel < 4; ++channel) {
			status = dmc_phy_io_zq_force(channel, pull_up, pull_down, service);

			if (status != 0)
				return status;
		}

		*using_fuses = 0;
	}

	return 0;
}

static uint32_t insert_field(uint32_t value, uint32_t source, uint32_t source_shift, uint32_t destination_shift, uint32_t width)
{
	uint32_t mask = ((uint32_t)1 << width) - 1;

	return (value & ~(mask << destination_shift)) | (((source >> source_shift) & mask) << destination_shift);
}

static int config_valid(const dmc_phy_config_t *config)
{
	return config != 0 && config->settings != 0 && config->policy != 0 && config->boot != 0 && config->target != 0;
}

const dmc_phy_settings_t *dmc_phy_default_settings(void)
{
	return &phy_settings;
}

int dmc_phy_read_parameters(const dmc_timing_selection_t *selection, dmc_phy_timing_t *timing, dmc_phy_policy_t *policy)
{
	uint32_t timing_words[16];
	uint32_t policy_words[18];
	uint32_t index;

	if (selection == 0 || timing == 0 || policy == 0)
		return -1;

	for (index = 0; index < 16; ++index)
		if (ect_timing_entry_read_flat32(selection->phy_timing, selection->ect_level * selection->phy_timing->num_of_timing_param + index, &timing_words[index]) != 0)
			return -1;

	for (index = 0; index < 18; ++index)
		if (ect_timing_entry_read_flat32(selection->training_policy, index, &policy_words[index]) != 0)
			return -1;

	memcpy(timing, timing_words, sizeof(*timing));
	memcpy(policy, policy_words, sizeof(*policy));

	return 0;
}

int dmc_phy_ca_preset(uint32_t channel, const dmc_phy_config_t *config)
{
	uintptr_t base = dmc_phy_base(channel);
	uintptr_t source = dmc_phy_base(0);
	uint32_t value;
	uint32_t schedule;

	if (base == 0 || !config_valid(config))
		return -1;

	value = readl(source + 4) | 0x8400000;
	value = insert_field(value, config->settings->cal_con0 >> 26, 0, 26, 1);
	writel(value, base + 4);
	value = readl(source + 8);
	value = insert_field(value, config->settings->cal_con1 >> 16, 0, 16, 4);
	value = insert_field(value, config->target->rdlvl_incr_adj, 0, 20, 7);
	writel(value, base + 8);
	writel(config->settings->lp_con, base + 0x18);
	value = readl(source + 0x18);
	value = insert_field(value, config->boot->con[2] >> 24, 0, 0, 2);
	writel(value, base + 0x18);
	value = readl(source + 0xb8);
	value = insert_field(value, config->settings->dvfs_con >> 13, 0, 13, 1);
	writel(value, base + 0xb8);
	schedule = config->target->schd_time[3];
	writel(schedule, base + 0xa48);
	value = readl(source + 0xa24);
	value = insert_field(value, (schedule >> 14) & config->rank_mask, 0, 22, 2);
	value = insert_field(value, (schedule >> 10) & config->rank_mask, 0, 18, 2);
	writel(value, base + 0xa24);
	writel(((schedule >> 17) << 31) | 0x3f7a0, base + 0xa28);
	dmc_phy_dll_resync(channel);

	return 0;
}

int dmc_phy_postset(uint32_t channel, uint32_t bank, dmc_phy_config_t *config)
{
	static const uint16_t destinations[14] = { 0x0bc, 0x0c4, 0x0cc, 0x0d4,
						   0x0dc, 0x934, 0xa00, 0xbf0,
						   0xaf4, 0xae4, 0xa3c, 0xa40,
						   0xa44, 0xa48 };
	dmc_phy_timing_t *timing;
	uint32_t words[14];
	uint32_t schedule;
	uint32_t index;
	uintptr_t base = dmc_phy_base(channel);

	if (base == 0 || !config_valid(config))
		return -1;

	timing = config->target;
	timing->schd_time[3] = insert_field(timing->schd_time[3], (timing->schd_time[3] >> 14) & config->rank_mask, 0, 14, 2);
	timing->schd_time[3] = insert_field(timing->schd_time[3], (timing->schd_time[3] >> 10) & config->rank_mask, 0, 10, 2);
	schedule = timing->schd_time[3];

	if ((readl(dmc_phy_base(0) + DMC_PHY_CAL_CON0_OFFSET) & (1 << 22)) == 0)
		schedule &= 0xfffd33ff;

	timing->wck2cksync[0] = insert_field(timing->wck2cksync[0], (timing->wck2cksync[0] >> 2) & config->rank_mask, 0, 2, 2);

	if (config->rank_mask == 1)
		timing->con[0] &= ~0xc00;

	if (bank != 1 && bank != 2)
		return 0;

	for (index = 0; index < 7; ++index)
		words[index] = timing->con[index];

	words[7] = timing->clkmode;
	words[8] = timing->wck2cksync[0];
	words[9] = timing->wck2cksync[1];

	for (index = 0; index < 3; ++index)
		words[index + 10] = timing->schd_time[index];

	words[13] = schedule;

	for (index = 0; index < 14; ++index) {
		uint32_t stride = index >= 10 ? 16 : 4;

		writel(words[index], base + destinations[index] + (bank - 1) * stride);
	}

	if (((config->ect_key >> 48) & 0xf) == 1)
		writel(timing->wrtrn_para, base + 0xdfc + (bank - 1) * 4);

	return 0;
}

int dmc_phy_preset(uint32_t channel, uint32_t dvfs_mode, dmc_phy_config_t *config)
{
	const dmc_phy_settings_t *settings;
	const dmc_phy_policy_t *policy;
	dmc_phy_timing_t *boot;
	dmc_phy_timing_t *target;
	uintptr_t base = dmc_phy_base(channel);
	uintptr_t source = dmc_phy_base(channel == 4 ? 0 : channel);
	uint32_t value;
	uint32_t zq_control;
	uint32_t zq_drive;
	uint32_t zq_force;
	uint32_t zq_term;
	uint32_t variant;
	uint32_t index;

	if (base == 0 || !config_valid(config))
		return -1;

	settings = config->settings;
	policy = config->policy;
	boot = config->boot;
	target = config->target;
	variant = (uint32_t)(config->ect_key >> 48) & 0xf;

	value = readl(source);
	value = insert_field(value, settings->gnr_con, 30, 30, 2);
	value = insert_field(value, settings->gnr_con, 27, 27, 1);
	value = insert_field(value, settings->gnr_con, 16, 16, 8);

	if (((config->mr3 >> 3) & 3) == 1)
		value &= ~(1 << 14);
	else
		value |= 1 << 14;

	value = insert_field(value, settings->gnr_con, 8, 8, 6);
	value = insert_field(value, settings->gnr_con, 7, 7, 1);
	value = insert_field(value, settings->gnr_con, 24, 24, 2);
	value = insert_field(value, policy->upd_range, 0, 28, 2);
	value = insert_field(value, boot->con[2], 30, 26, 1);
	value = insert_field(value, boot->con[0], 13, 15, 1);
	value = insert_field(value, boot->con[2], 31, 6, 1);
	value = insert_field(value, boot->con[0], 14, 0, 6);
	writel(value, base);

	if (config->rank_mask == 1) {
		value = readl(source + 0x1c);
		value = insert_field(value, (value >> 24) & 1, 0, 24, 2);
		writel(value & ~0x3000, base + 0x1c);
	}

	value = readl(source + 0x18) | 0xc0000;
	value &= 0xfffc7fff;
	value = insert_field(value, settings->lp_con, 14, 14, 1);
	value = (value & 0xffffc07f) | 0x640;
	value &= ~8;
	value = insert_field(value, boot->con[2], 24, 0, 2);
	writel(value, base + 0x18);

	value = readl(source + 0xb0);
	value = insert_field(value, target->con[1], 30, 0, 1);
	value = insert_field(value, target->con[1], 18, 24, 8);
	writel(value, base + 0xb0);

	value = readl(source + 0x04) & ~(1 << 22);

	if (config->rank_mask == 1) {
		value = insert_field(value, 1, 0, 30, 2);
		boot->con[0] &= ~0xc00;
	}

	value = insert_field(value, boot->con[0], 10, 28, 2);
	value = insert_field(value, boot->con[0], 2, 18, 1);
	value = insert_field(value, boot->con[0], 1, 17, 1);
	value = insert_field(value, boot->con[0], 0, 15, 1);
	value = insert_field(value, boot->con[0], 9, 23, 1);
	value = insert_field(value, policy->average_window_size, 0, 24, 2);
	value = insert_field(value, policy->lock_average_en, 0, 4, 1);
	writel(value, base + 0x04);

	value = readl(source + 0x08);
	value = insert_field(value, settings->cal_con1, 0, 0, 7);
	value = insert_field(value, boot->con[5], 0, 7, 7);
	value = insert_field(value, boot->con[0], 5, 14, 2);
	writel(value, base + 0x08);

	value = readl(source + 0x0c);
	value = insert_field(value, boot->con[5], 11, 28, 1);
	value = insert_field(value, boot->con[2], 23, 3, 1);
	value = insert_field(value, boot->con[2], 22, 2, 1);
	value = insert_field(value, boot->con[2], 21, 11, 1);
	value = insert_field(value, boot->con[2], 20, 10, 1);
	value = insert_field(value, boot->con[2], 29, 30, 1);
	value = insert_field(value, boot->con[2], 12, 24, 4);
	value = insert_field(value, boot->con[2], 8, 20, 4);
	value = insert_field(value, boot->con[2], 4, 16, 4);
	value = insert_field(value, boot->con[2], 0, 12, 4);
	value = insert_field(value, boot->con[0], 12, 31, 1);
	value = insert_field(value, boot->con[2], 16, 29, 1);
	value = insert_field(value, boot->con[5], 12, 7, 1);
	value = insert_field(value, boot->con[5], 8, 4, 3);
	writel(value, base + 0x0c);

	value = readl(source + 0x10);
	value = insert_field(value, boot->con[0], 8, 11, 1);
	value = insert_field(value, boot->con[4], 8, 16, 6);
	value = insert_field(value, boot->con[4], 0, 26, 6);
	writel(value, base + 0x10);

	value = readl(source + 0x14);
	value = insert_field(value, settings->cal_con4, 0, 0, 12);
	value = insert_field(value, boot->con[5], 16, 24, 7);
	value = insert_field(value, policy->upd_range_ext, 0, 12, 2);
	value = insert_field(value, boot->con[0], 7, 22, 1);
	value = insert_field(value, policy->glitch_removal_length, 0, 23, 1);
	writel(value, base + 0x14);

	value = readl(source + 0x160);
	value = insert_field(value, settings->cal_con5, 0, 0, 10);
	writel(value, base + 0x160);

	zq_control = readl(source + 0x3c8);
	zq_control = (zq_control | 0x80000000) & ~0x100000;
	zq_control = insert_field(zq_control, boot->con[3], 15, 24, 3);
	zq_control = insert_field(zq_control, boot->con[3], 12, 28, 3);
	zq_drive = readl(source + 0x3d4);
	zq_force = readl(source + 0x3e0);
	zq_term = readl(source + 0x3ec);
	zq_drive = insert_field(zq_drive, boot->con[6], 19, 19, 3);
	zq_drive = insert_field(zq_drive, boot->con[6], 16, 16, 3);
	zq_drive = insert_field(zq_drive, boot->con[3], 3, 3, 3);
	zq_drive = insert_field(zq_drive, boot->con[3], 0, 0, 3);
	zq_drive = insert_field(zq_drive, boot->con[3], 9, 11, 3);
	zq_drive = insert_field(zq_drive, boot->con[3], 6, 8, 3);
	zq_force = insert_field(zq_force, boot->con[4], 16, 3, 3);
	zq_force = insert_field(zq_force, ((boot->con[4] >> 16) & 7) == 0, 0, 1, 1);
	zq_force = (zq_force | 1) & ~4;
	zq_force = insert_field(zq_force, boot->con[4], 19, 11, 3);
	zq_force = insert_field(zq_force, (target->con[4] & 0x380000) == 0, 0, 9, 1);
	zq_force = (zq_force | 0x100) & ~0x400;
	zq_term = insert_field(zq_term, boot->con[3], 20, 0, 6);
	zq_term = insert_field(zq_term, boot->con[3], 26, 8, 6);
	writel(zq_control, base + 0x3c8);
	writel(zq_drive, base + 0x3d4);
	writel(zq_force, base + 0x3e0);
	writel(zq_term, base + 0x3ec);

	value = readl(source + 0x400);
	value = insert_field(value, boot->con[6], 12, 14, 2);
	value = insert_field(value, boot->con[6], 10, 12, 2);
	value = insert_field(value, boot->con[6], 8, 8, 2);
	value = insert_field(value, boot->con[6], 0, 0, 8);
	writel(value, base + 0x400);

	value = readl(source + 0xa94);
	value = insert_field(value, boot->clkmode, 0, 0, 4);
	writel(value, base + 0xa94);

	value = readl(source + 0xadc);
	value = insert_field(value, boot->wck2cksync[0], 0, 0, 4);
	writel(value, base + 0xadc);

	value = readl(source + 0xae0);
	value = insert_field(value, boot->wck2cksync[1], 8, 8, 5);
	value = insert_field(value, boot->wck2cksync[1], 0, 0, 8);
	value = insert_field(value, boot->wck2cksync[1], 24, 24, 3);
	value = insert_field(value, boot->wck2cksync[1], 28, 28, 4);
	value = insert_field(value, boot->wck2cksync[1], 16, 16, 8);

	writel(value, base + 0xae0);
	value = readl(source + 0xa70);
	value = insert_field(value, (boot->wck2cksync[0] & 3) == 0, 0, 0, 1);

	writel(value, base + 0xa70);
	value = readl(source + 0xa2c);
	value = insert_field(value, boot->schd_time[0], 6, 6, 5);
	value = insert_field(value, boot->schd_time[0], 14, 14, 4);
	value = insert_field(value, boot->schd_time[0], 18, 18, 6);
	value = insert_field(value, boot->schd_time[0], 0, 0, 6);
	writel(value, base + 0xa2c);

	value = readl(source + 0xa30);
	value = insert_field(value, boot->schd_time[1], 0, 0, 8);
	value = insert_field(value, boot->schd_time[1], 28, 28, 4);
	value = insert_field(value, boot->schd_time[1], 14, 14, 8);
	value = insert_field(value, boot->schd_time[1], 8, 8, 6);
	value = insert_field(value, boot->schd_time[1], 22, 22, 6);
	writel(value, base + 0xa30);

	value = readl(source + 0xa34);
	value = insert_field(value, boot->schd_time[2], 6, 6, 7);
	value = insert_field(value, boot->schd_time[2], 13, 13, 8);
	value = insert_field(value, boot->schd_time[2], 21, 21, 6);
	value = insert_field(value, boot->schd_time[2], 27, 27, 4);
	writel(value, base + 0xa34);

	value = readl(source + 0xa38);
	value = insert_field(value, boot->schd_time[3], 27, 0, 2);
	value = insert_field(value, boot->schd_time[3], 23, 4, 4);
	writel(value, base + 0xa38);

	if (variant == 0) {
		value = readl(dmc_phy_base(0) + 0x600);
		writel(value | 0x80000000, base + 0x600);

		for (index = 0; index < 3; ++index) {
			uint32_t deskew = readl(dmc_phy_base(0) + 0x7c + index * 4);

			deskew = insert_field(deskew, 500, 0, 0, 10);
			deskew = insert_field(deskew, 500, 0, 16, 10);
			writel(deskew, base + 0x7c + index * 4);
		}

		writel(insert_field(readl(dmc_phy_base(0) + 0x8c), 500, 0, 0, 10), base + 0x8c);
		writel(value & ~0x80000000, base + 0x600);
	}

	value = (boot->con[1] >> 9) & 0x1ff;
	writel(value | (value << 16), base + 0x20);

	value = boot->con[1] & 0x1ff;
	writel(value | (value << 16), base + 0x30);

	dmc_phy_postset(channel, 1, config);

	value = readl(source + 0xb8);
	value = insert_field(value, config->frequency_mhz, 0, 0, 12);
	value = insert_field(value, dvfs_mode, 0, 30, 2);
	writel(value, base + 0xb8);

	if (variant == 1)
		writel(boot->wrtrn_para, base + 0xdf8);

	return 0;
}
