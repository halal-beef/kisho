#include <drivers/dmc/dmc_mc.h>
#include <drivers/dmc/dmc_mc_regs.h>
#include <drivers/dmc/dmc_poll.h>
#include <drivers/dmc/dmc_timing.h>
#include <drivers/ect/ect.h>
#include <arch/mmio.h>
#include <arch/smc.h>
#include <boot/smc_ids.h>

static uintptr_t mc_base(uint32_t channel);

int dmc_mc_enable_aref(uint32_t channel)
{
	uintptr_t base = mc_base(channel);

	if (base == 0)
		return -1;

	writel(0xc, base + 0x44);

	return 1;
}

int dmc_mc_enable_low_power(uint32_t channel, uint64_t ect_key, uint32_t rank_mask)
{
	uintptr_t base = mc_base(channel);
	uint32_t value;

	if (((ect_key >> 48) & 15) != 1)
		return 0;

	if (base == 0)
		return -1;

	writel(0x1c0, base + 0x48c);
	dmc_mc_command_mode_write(4, rank_mask, 21, 0x40);
	value = readl(mc_base(0) + DMC_MC_ZQ_CAL_CTL0_OFFSET);
	value = (value & 0xfc000000) | 0x10000000 | (value & 0xacc000) | ((rank_mask & 3) << 24) | (value & 0xff8) | 0x1002;
	writel(value, mc_base(4) + DMC_MC_ZQ_CAL_CTL0_OFFSET);

	return 0;
}

int dmc_mc_postset(uint32_t channel, uint64_t ect_key, const dmc_timing_selection_t *selection)
{
	uintptr_t base = mc_base(channel);
	uint32_t mode;

	if (base == 0 || selection == 0 || ect_timing_entry_read32(selection->mc_timing, selection->ect_level, 25, &mode) != 0)
		return -1;

	writel(((ect_key >> 48) & 15) == 0 ? 0xb0000 : 0xb2000, base + 0x4c);
	writel(8, base + DMC_MC_PWRMGMT_MODE_OFFSET);
	writel(mode, base + DMC_MC_PWRMGMT_MODE_DVFS0_OFFSET);
	writel(mode, base + DMC_MC_PWRMGMT_MODE_DVFS1_OFFSET);

	return 0;
}

int dmc_mc_dram_sanity_check(volatile void *buffer)
{
	static const uint64_t row_patterns[18] = {
		((uint64_t)0x1d1d1b1b17170f0f), ((uint64_t)0x2d2d2b2b27271e1e),
		((uint64_t)0x3636353533332e2e), ((uint64_t)0x47473c3c3a3a3939),
		((uint64_t)0x53534e4e4d4d4b4b), ((uint64_t)0x5a5a595956565555),
		((uint64_t)0x6666656563635c5c), ((uint64_t)0x71716c6c6a6a6969),
		((uint64_t)0x74747272f0f07878), ((uint64_t)0x17170f0f1d1d1b1b),
		((uint64_t)0x27271e1e2d2d2b2b), ((uint64_t)0x33332e2e36363535),
		((uint64_t)0x3a3a393947473c3c), ((uint64_t)0x4d4d4b4b53534e4e),
		((uint64_t)0x565655555a5a5959), ((uint64_t)0x63635c5c66666565),
		((uint64_t)0x6a6a696971716c6c), 0x74747272f0f07878
	};
	volatile uint64_t *words = buffer;
	volatile uint8_t *bytes = buffer;
	uint32_t row;
	uint32_t column;
	uint32_t index;

	if (buffer == 0)
		return -1;

	for (index = 0; index < 0x1200; ++index)
		bytes[index] = 0;

	for (row = 0; row < 18; ++row)
		for (column = 0; column < 32; ++column)
			words[row * 32 + column] = (column & 1) == 0 ? row_patterns[row] : ~row_patterns[row];

	for (row = 0; row < 18; ++row)
		for (column = 0; column < 32; ++column)
			if (words[row * 32 + column] != ((column & 1) == 0 ? row_patterns[row] : ~row_patterns[row]))
				return -1;

	return 0;
}

int dmc_mc_init_done(uint32_t channel, uint32_t set)
{
	uintptr_t base = mc_base(channel);
	uint32_t value;

	if (base == 0)
		return -1;

	value = readl(mc_base(channel == 4 ? 0 : channel) + DMC_MC_INIT_CTL_OFFSET);
	if (set == 0xffffffff)
		return (int)((value >> 4) & 1);

	value = (value & 0xffffffe0) | (value & 0xf) | ((set & 1) << 4);
	writel(value, base + DMC_MC_INIT_CTL_OFFSET);

	return 0;
}

int dmc_mc_set_tz(const dmc_timing_selection_t *selection, uint64_t ect_key, uint64_t dram_size)
{
	static const uint16_t offsets[15] = {
		0x400, 0x404, 0x410, 0x414, 0x418, 0x41c, 0x428, 0x42c,
		0x430, 0x434, 0x438, 0x43c, 0x440, 0x444, 0x114
	};
	uint32_t words[15];
	uint32_t index;

	if (selection == 0 || selection->mc_tz == 0 || selection->mc_tz->timing_parameter == 0)
		return -1;

	for (index = 0; index < 15; ++index)
		if (ect_timing_entry_read_flat32(selection->mc_tz, index, &words[index]) != 0)
			return -1;

	for (index = 0; index < 15; ++index) {
		uint64_t value = index == 14 ? (uint64_t)(int64_t)(int32_t)words[index] : words[index];

		smc_call(SMC_CMD_REG, SMC_REG_ID_SFR_W(DMC_MC_TZ_BASE + offsets[index]), value, 0, 0);
	}

	if (((ect_key >> 48) & 0xf) == 1)
		smc_call(SMC_CMD_REG, SMC_REG_ID_SFR_W(DMC_MC_TZ_BASE + 0x4b4), dram_size != ((uint64_t)0x400000000), 0, 0);

	return 0;
}

static const uint32_t mc_timing_offsets[25] = {
	DMC_MC_DRAM_TIMING0_OFFSET,
	DMC_MC_DRAM_TIMING1_OFFSET,
	DMC_MC_DRAM_TIMING2_OFFSET,
	DMC_MC_DRAM_TIMING3_OFFSET,
	DMC_MC_DRAM_TIMING4_OFFSET,
	DMC_MC_DRAM_TIMING5_OFFSET,
	DMC_MC_DRAM_TIMING6_OFFSET,
	DMC_MC_DRAM_TIMING7_OFFSET,
	DMC_MC_DRAM_TIMING8_OFFSET,
	DMC_MC_DRAM_TIMING9_OFFSET,
	DMC_MC_DERATE_TIMING0_OFFSET,
	DMC_MC_DERATE_TIMING1_OFFSET,
	DMC_MC_DIMM0_AUTOREF_TIMING1_OFFSET,
	DMC_MC_DIMM1_AUTOREF_TIMING1_OFFSET,
	DMC_MC_AUTOREF_TIMING2_OFFSET,
	DMC_MC_PWRMGMT_TIMING0_OFFSET,
	DMC_MC_PWRMGMT_TIMING1_OFFSET,
	DMC_MC_PWRMGMT_TIMING2_OFFSET,
	DMC_MC_PWRMGMT_TIMING3_OFFSET,
	DMC_MC_PWRMGMT_TIMING4_OFFSET,
	DMC_MC_TRN_TIMING0_OFFSET,
	DMC_MC_TRN_TIMING1_OFFSET,
	DMC_MC_TRN_TIMING2_OFFSET,
	DMC_MC_DFI_DELAY1_OFFSET,
	DMC_MC_DFI_DELAY2_OFFSET
};

static const uint32_t mc_scheduler_offsets[5] = {
	DMC_MC_SCHEDULER_CTL2_OFFSET, DMC_MC_SCHEDULER_CTL3_OFFSET,
	DMC_MC_SCHEDULER_CTL4_OFFSET, DMC_MC_SCHEDULER_CTL5_OFFSET,
	DMC_MC_SCHEDULER_CTL6_OFFSET
};

static const uint32_t mc_qos_register_offsets[14] = {
	DMC_MC_QOS_RD_TKN_CTRL_OFFSET,	   DMC_MC_QOS_WR_TKN_CTRL_OFFSET,
	DMC_MC_QOS_PARAM2_OFFSET,	   DMC_MC_QOS_PARAM3_OFFSET,
	DMC_MC_QOS_SCHEDULER_CTRL2_OFFSET, DMC_MC_QOS_SCHEDULER_CTRL3_OFFSET,
	DMC_MC_QOS_BUNDLE_CTRL4_OFFSET,	   DMC_MC_QOS_PARAM7_OFFSET,
	DMC_MC_HURRY_RD_TKN_CTRL0_OFFSET,  DMC_MC_HURRY_RD_TKN_CTRL1_OFFSET,
	DMC_MC_HURRY_RD_TKN_CTRL2_OFFSET,  DMC_MC_HURRY_WR_TKN_CTRL0_OFFSET,
	DMC_MC_HURRY_WR_TKN_CTRL1_OFFSET,  DMC_MC_HURRY_WR_TKN_CTRL2_OFFSET
};

static uintptr_t mc_base(uint32_t channel)
{
	switch (channel) {
	case 0:
		return DMC_MC_CH0_BASE;
	case 1:
		return DMC_MC_CH1_BASE;
	case 2:
		return DMC_MC_CH2_BASE;
	case 3:
		return DMC_MC_CH3_BASE;
	case 4:
		return DMC_MC_COMMON_BASE;
	default:
		return 0;
	}
}

int dmc_mc_command_mode_read(uint32_t channel, uint32_t rank, uint32_t mode_register)
{
	uintptr_t base;
	uint32_t address;

	if (channel >= 4)
		return -1;

	base = mc_base(channel);
	address = ((rank & 3) << 28) | ((mode_register & 0x7f) << 20);
	writel(address, base + DMC_MC_MODE_REG_ADDR_OFFSET);
	writel(1, base + DMC_MC_MPR_MR_CTL_OFFSET);

	return (int)readl(base + DMC_MC_MODE_REG_RDDATA0_OFFSET);
}

int dmc_mc_command_mode_write(uint32_t channel, uint32_t rank, uint32_t mode_register, uint32_t value)
{
	uintptr_t base;
	uint32_t first;
	uint32_t last;
	uint32_t address;
	uint32_t channel_index;

	if (channel == 4) {
		base = mc_base(4);
		first = 0;
		last = 3;
	} else {
		if (channel > 3)
			return -1;

		base = mc_base(channel);
		first = channel;
		last = channel;
	}

	address = ((rank & 3) << 28) | ((mode_register & 0x7f) << 20);
	writel(address, base + DMC_MC_MODE_REG_ADDR_OFFSET);
	writel(0x16, base + DMC_MC_MODE_REG_ADDR2_OFFSET);
	writel(value, base + DMC_MC_MODE_REG_WRDATA_OFFSET);
	writel(0x10, base + DMC_MC_MPR_MR_CTL_OFFSET);

	for (channel_index = first; channel_index <= last; ++channel_index) {
		while (readl(mc_base(channel_index) + DMC_MC_MPR_MR_CTL_OFFSET) != 0)
			;
	}

	return 0;
}

int dmc_mc_command_zq_calibrate(uint32_t channel, uint32_t rank_mask)
{
	uintptr_t base;
	uint32_t first;
	uint32_t last;
	uint32_t channel_index;
	uint32_t value;

	if (channel == 4) {
		base = mc_base(4);
		first = 0;
		last = 3;
	} else {
		if (channel > 3)
			return -1;

		base = mc_base(channel);
		first = channel;
		last = channel;
	}

	value = readl(mc_base(channel == 4 ? 0 : channel) + DMC_MC_ZQ_CAL_CTL0_OFFSET);
	value = (value & 0xfc000000) | (value & 0x00afffff) | ((rank_mask & 3) << 24);
	writel(value, base + DMC_MC_ZQ_CAL_CTL0_OFFSET);
	writel(value | 0x100000, base + DMC_MC_ZQ_CAL_CTL0_OFFSET);

	for (channel_index = first; channel_index <= last; ++channel_index) {
		while ((readl(mc_base(channel_index) + DMC_MC_ZQ_CAL_CTL0_OFFSET) & 0x100000) != 0)
			;
	}

	return 0;
}

int dmc_mc_dfi_preset(uint32_t channel, uint32_t dfi_control)
{
	uintptr_t base = mc_base(channel);

	if (base == 0)
		return -1;

	writel(dfi_control, base + DMC_MC_DFI_CTRL0_OFFSET);

	return 1;
}

int dmc_mc_dfi_init(uint32_t channel, const dmc_poll_service_t *service)
{
	uintptr_t base = mc_base(channel);
	uintptr_t source = mc_base(channel == 4 ? 0 : channel);
	dmc_poll_request_t request = {
		.channel = channel,
		.address = source + DMC_MC_INIT_CTL_OFFSET,
		.expected = 1,
		.mask = 1,
		.shift = 1,
		.failure_code = 1,
		.file = "../src/mc/smc_s5e9830.c",
		.function = "mc_dfi_init",
		.line = channel == 4 ? 401 : 403
	};
	uint32_t value;
	int status;

	if (base == 0 || service == 0 || service->poll == 0)
		return -1;

	value = readl(source + DMC_MC_INIT_CTL_OFFSET);
	writel(value | 1, base + DMC_MC_INIT_CTL_OFFSET);
	status = service->poll(&request, service->context);

	if (status != 0)
		return status;

	writel(value & ~1, base + DMC_MC_INIT_CTL_OFFSET);

	return 1;
}

static int ect_read_word(const ect_timing_entry_t *entry, uint32_t level, uint32_t parameter, uint32_t *value)
{
	return ect_timing_entry_read32(entry, level, parameter, value);
}

int dmc_mc_preset(uint32_t channel, uint32_t timing_set, uint32_t soc_main_revision, uint64_t ect_key, const dmc_timing_selection_t *selection)
{
	uintptr_t base = mc_base(channel);
	uint32_t source;
	uint32_t value;
	uint32_t index;

	if (base == 0 || selection == 0 || selection->mc_timing == 0 || selection->qos == 0 || selection->mc_timing->num_of_timing_param < (soc_main_revision == 1 ? 36 : 28) || (uint64_t)selection->qos->num_of_timing_param * selection->qos->num_of_level < 14)
		return -1;

	value = readl(DMC_MC_CH0_BASE + DMC_MC_WCK_SYNC_CONTROL_OFFSET);
	value = (value & 0xffffcfff) | ((selection->rank_mask & 3) << 12);
	writel(value, base + DMC_MC_WCK_SYNC_CONTROL_OFFSET);
	writel(0x0ffffff0, base + DMC_MC_PWRMGMT_MODE_OFFSET);

	if (ect_read_word(selection->mc_timing, selection->ect_level, 25, &source) != 0)
		return -1;

	value = (((source >> 5) & 1) << 5) | 0x7000001c | (((source >> 1) & 1) << 1);
	writel(value, base + DMC_MC_PWRMGMT_MODE_DVFS0_OFFSET);
	writel(value, base + DMC_MC_PWRMGMT_MODE_DVFS1_OFFSET);

	value = DMC_MC_PRESET_DRAM_MODE0;

	if ((ect_key & ((uint64_t)0xffff)) != DMC_ECT_LINK_KEY) {
		uint32_t key_revision = (uint32_t)(ect_key >> 24);

		if ((key_revision & 0xf) == 1)
			value = (value & 0xfffc0000) | (value & 0xffff) | ((key_revision & 3) << 16);

		if (((uint32_t)(ect_key >> 16) & 0xf) == 1)
			value |= 0x20000;
	}

	writel(value, base + DMC_MC_DRAM_MODE0_OFFSET);
	writel(DMC_MC_PRESET_PARAM_0008, base + DMC_MC_PRESET_PARAM_0008_OFFSET);
	writel(DMC_MC_PRESET_PARAM_001C, base + DMC_MC_PRESET_PARAM_001C_OFFSET);
	writel(DMC_MC_PRESET_PARAM_0020, base + DMC_MC_PRESET_PARAM_0020_OFFSET);

	for (index = 0; index < 14; ++index) {
		uint32_t parameter = index < 2 ? index + 6 : index < 8 ? index - 2 : index;

		if (ect_timing_entry_read_flat32(selection->qos, parameter, &source) != 0)
			return -1;

		writel(source, base + mc_qos_register_offsets[index]);
	}

	return dmc_mc_set_timing_parameter(channel, timing_set, soc_main_revision, selection);
}

int dmc_mc_set_timing_parameter(uint32_t channel, uint32_t timing_set, uint32_t soc_main_revision, const dmc_timing_selection_t *selection)
{
	uintptr_t base = mc_base(channel);
	uint32_t init_value;
	uint32_t initialized;
	uint32_t bank;
	uint32_t parameter;
	uint32_t value;

	if (base == 0 || timing_set > 1 || selection == 0 || selection->mc_timing == 0 || selection->mc_refresh == 0 || selection->mc_timing->num_of_timing_param < (soc_main_revision == 1 ? 36 : 28) || selection->mc_refresh->num_of_timing_param < 16)
		return -1;

	for (bank = 0; bank < 2; ++bank) {
		uintptr_t bank_base;

		init_value = readl(DMC_MC_CH0_BASE + DMC_MC_INIT_CTL_OFFSET);
		initialized = (init_value >> 4) & 1;

		if (initialized != 0 && timing_set != bank)
			continue;

		bank_base = base + (bank == 0 ? 0 : DMC_MC_TIMING_BANK1_DELTA);

		for (parameter = 0; parameter < 25; ++parameter) {
			if (ect_read_word(selection->mc_timing, selection->ect_level, parameter, &value) != 0)
				return -1;

			writel(value, bank_base + mc_timing_offsets[parameter]);
		}

		for (parameter = 0; parameter < 16; ++parameter) {
			if (ect_read_word(selection->mc_refresh, selection->ect_level, parameter, &value) != 0)
				return -1;

			writel(value, bank_base + DMC_MC_REFRESH_RATE0_OFFSET + parameter * sizeof(uint32_t));
		}

		if (((readl(DMC_MC_CH0_BASE + DMC_MC_PWRMGMT_MODE_DVFS0_OFFSET) >> 8) & 0xff) != 0) {
			if (ect_read_word(selection->mc_timing, selection->ect_level, 25, &value) != 0)
				return -1;

			writel(value, bank_base + DMC_MC_PWRMGMT_MODE_DVFS0_OFFSET);
		}

		if (ect_read_word(selection->mc_timing, selection->ect_level, 26, &value) != 0)
			return -1;

		writel(value, base + (bank == 0 ? DMC_MC_DRAM_TIMING10_BANK0_OFFSET : DMC_MC_DRAM_TIMING10_BANK1_OFFSET));
		if (ect_read_word(selection->mc_timing, selection->ect_level, 27, &value) != 0)
			return -1;

		writel(value, base + (bank == 0 ? DMC_MC_DFI_CTRL0_BANK0_OFFSET : DMC_MC_DFI_CTRL0_BANK1_OFFSET));

		if (soc_main_revision == 1) {
			static const uint32_t revision1_bank0_offsets[3] = {
				DMC_MC_WCK_SYNC_CTL_BANK0_OFFSET,
				DMC_MC_MISC_MODE_CFG_BANK0_OFFSET,
				DMC_MC_DVFS_TRN_CTL_BANK0_OFFSET
			};
			static const uint32_t revision1_bank1_offsets[3] = {
				DMC_MC_WCK_SYNC_CTL_BANK1_OFFSET,
				DMC_MC_MISC_MODE_CFG_BANK1_OFFSET,
				DMC_MC_DVFS_TRN_CTL_BANK1_OFFSET
			};
			const uint32_t *offsets = bank == 0 ? revision1_bank0_offsets : revision1_bank1_offsets;

			for (parameter = 0; parameter < 3; ++parameter) {
				if (ect_read_word(selection->mc_timing, selection->ect_level, 28 + parameter, &value) != 0)
					return -1;

				writel(value, base + offsets[parameter]);
			}
		}
	}

	if (soc_main_revision == 1) {
		for (parameter = 0; parameter < 5; ++parameter) {
			if (ect_read_word(selection->mc_timing, selection->ect_level, 31 + parameter, &value) != 0)
				return -1;

			writel(value, base + mc_scheduler_offsets[parameter]);
		}
	}

	return 0;
}

int dmc_mc_ctrl_dram_clk(uint32_t channel, int clock_off)
{
	uintptr_t base;
	uint32_t value;

	if (channel > 4)
		return -1;

	base = mc_base(channel);

	if (base == 0)
		return -1;

	/* The binary reads channel 0's InitCtl for the common channel (4). */
	if (channel == 4)
		value = readl(DMC_MC_CH0_BASE + DMC_MC_INIT_CTL_OFFSET);
	else
		value = readl(base + DMC_MC_INIT_CTL_OFFSET);

	value &= ~0x1000;
	writel(value, base + DMC_MC_INIT_CTL_OFFSET);

	if (clock_off == 0)
		writel(value | 0x1000, base + DMC_MC_INIT_CTL_OFFSET);

	return 0;
}

int dmc_mc_ctrl_dram_reset(uint32_t channel, uint32_t reset_value)
{
	uintptr_t base = mc_base(channel);

	if (base == 0)
		return -1;

	writel(reset_value, base + DMC_MC_DRAM_RESET_CTL_OFFSET);

	return 0;
}

int dmc_mc_ctrl_cke(uint32_t channel, uint32_t cke, int state)
{
	uintptr_t base = mc_base(channel);
	uint32_t value;

	if (base == 0 || cke > 3)
		return -1;

	value = readl(mc_base(channel == 4 ? 0 : channel) + DMC_MC_DRAM_PIN_CTL_OFFSET);
	writel(value & ~1, base + DMC_MC_DRAM_PIN_CTL_OFFSET);
	value = (value & 0xffffffc0) | (value & 0xe) | ((cke & 3) << 4) | ((uint32_t)state & 1);
	writel(value, base + DMC_MC_DRAM_PIN_CTL_OFFSET);

	return 0;
}

int dmc_mc_command_wck2ck_sync(uint32_t channel, uint32_t requested_rank, uint32_t configured_rank_mask)
{
	uintptr_t base = mc_base(channel);
	uintptr_t source = mc_base(channel == 4 ? 0 : channel);
	uint32_t value;
	uint32_t control;
	uint32_t first;
	uint32_t last;
	uint32_t index;

	if (base == 0 || channel > 4)
		return -1;

	if (channel == 4) {
		first = 0;
		last = 3;
	} else {
		first = channel;
		last = channel;
	}

	control = readl(source + DMC_MC_DRAM_CMD_CONTROL_OFFSET);
	value = readl(source + DMC_MC_WCK_SYNC_CONTROL_OFFSET);
	value = (value & 0xffffc000) | (value & 0x800) | ((requested_rank & configured_rank_mask & 3) << 12) | 0x480;
	writel(value, base + DMC_MC_WCK_SYNC_CONTROL_OFFSET);
	writel(control | 8, base + DMC_MC_DRAM_CMD_CONTROL_OFFSET);

	for (index = first; index <= last; ++index) {
		uintptr_t poll_base = mc_base(index);

		while ((readl(poll_base + DMC_MC_DRAM_CMD_CONTROL_OFFSET) & 8) != 0)
			;
	}

	return 0;
}
