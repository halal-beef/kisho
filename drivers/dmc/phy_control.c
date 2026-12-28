#include <drivers/dmc/dmc_phy.h>
#include <drivers/dmc/dmc_phy_regs.h>
#include <drivers/dmc/dmc_poll.h>
#include <arch/mmio.h>

static uint32_t g_phy_training_mode_state;
static uint32_t g_saved_phy_ctrl_bit2;
static uint32_t g_saved_phy_ctrl_bit0;

int dmc_phy_dll_resync(uint32_t channel)
{
	uintptr_t base = dmc_phy_base(channel);
	uint32_t value;

	if (base == 0)
		return -1;

	value = readl(dmc_phy_base(channel == 4 ? 0 : channel) + DMC_PHY_OFFSETD_CON0_OFFSET);
	writel(value | (1 << 24), base + DMC_PHY_OFFSETD_CON0_OFFSET);
	writel(value & ~(1 << 24), base + DMC_PHY_OFFSETD_CON0_OFFSET);

	return 0;
}

int dmc_phy_clkm_cg_enable(uint32_t channel, int enable)
{
	uintptr_t base = dmc_phy_base(channel);
	uint32_t value;

	if (base == 0)
		return -1;

	value = readl(dmc_phy_base(channel == 4 ? 0 : channel) + DMC_PHY_MDLL_CON0_OFFSET);
	value = (value & 0xff000000) | (value & 0x007fffff) | (((uint32_t)enable & 1) << 23);
	writel(value, base + DMC_PHY_MDLL_CON0_OFFSET);

	return 0;
}

int dmc_phy_dll_enable(uint32_t channel)
{
	uintptr_t base = dmc_phy_base(channel);
	uint32_t value;

	if (base == 0)
		return -1;

	value = readl(dmc_phy_base(channel == 4 ? 0 : channel) + DMC_PHY_MDLL_CON0_OFFSET);
	writel(value | 0x20, base + DMC_PHY_MDLL_CON0_OFFSET);
	writel((value & ~0x40) | 0x20, base + DMC_PHY_MDLL_CON0_OFFSET);
	writel((value & ~0x40) | 0x60, base + DMC_PHY_MDLL_CON0_OFFSET);

	return 0;
}

int dmc_phy_dll_disable(uint32_t channel, uint32_t force)
{
	uintptr_t base = dmc_phy_base(channel);
	uint32_t value;
	uint32_t encoded;

	if (base == 0)
		return -1;

	value = readl(dmc_phy_base(channel == 4 ? 0 : channel) + DMC_PHY_MDLL_CON0_OFFSET);
	encoded = (force & 0x7ff) << 8;
	writel((value & 0xfff80000) | (value & 0xff) | encoded, base + DMC_PHY_MDLL_CON0_OFFSET);
	writel((value & 0xfff80000) | (value & 0xdf) | encoded, base + DMC_PHY_MDLL_CON0_OFFSET);
	return 0;
}

int dmc_phy_dll_check_locked(uint32_t channel, const dmc_poll_service_t *service)
{
	uintptr_t base = dmc_phy_base(channel);
	uint32_t control;
	dmc_poll_request_t request = {
		.channel = channel,
		.address = dmc_phy_base(channel == 4 ? 0 : channel) + DMC_PHY_MDLL_CON1_OFFSET,
		.expected = 1,
		.mask = 1,
		.shift = 18,
		.failure_code = 7,
		.file = "../src/phy/phy_v9r1.c",
		.function = "phy_dll_check_locked",
		.line = 0x560
	};

	if (base == 0 || service == 0 || service->poll == 0)
		return -1;

	control = readl(dmc_phy_base(channel == 4 ? 0 : channel) + DMC_PHY_MDLL_CON0_OFFSET);

	if ((control & 0x60) != 0x60)
		return -1;

	service->poll(&request, service->context);

	return 0;
}

int dmc_phy_dll_get_lock_value(uint32_t channel, int mode)
{
	uintptr_t base = dmc_phy_base(channel);
	uint32_t control;

	if (base == 0)
		return -1;

	control = readl(dmc_phy_base(channel == 4 ? 0 : channel) + DMC_PHY_MDLL_CON0_OFFSET);
	if (mode == -1)
		return (int)(readl(base + DMC_PHY_MDLL_CON1_OFFSET) >> 21);

	if (mode == -2) {
		uint32_t lock;

		writel(control | 0x00800000, base + DMC_PHY_MDLL_CON0_OFFSET);
		lock = readl(base + DMC_PHY_MDLL_CON1_OFFSET);
		writel((control & 0xff000000) | (control & 0x007fffff) | (((control >> 23) & 1) << 23), base + DMC_PHY_MDLL_CON0_OFFSET);
		return (int)(lock & 0x7ff);
	}

	return -1;
}

int dmc_phy_set_training_mode(uint32_t channel, int restore_saved_state)
{
	uintptr_t base = dmc_phy_base(channel);
	uintptr_t first_base = dmc_phy_base(0);
	uint32_t phy_control;
	uint32_t training_control;

	if (base == 0 || first_base == 0)
		return -1;

	if (g_phy_training_mode_state == 2) {
		g_phy_training_mode_state = 0;
		g_saved_phy_ctrl_bit2 = 0;
		g_saved_phy_ctrl_bit0 = 0;
	}

	if (g_phy_training_mode_state == 0) {
		phy_control = readl(first_base + DMC_PHY_CAL_CON0_OFFSET);
		g_saved_phy_ctrl_bit2 = (phy_control >> 2) & 1;
		g_saved_phy_ctrl_bit0 = phy_control & 1;
		g_phy_training_mode_state = 1;
	}

	phy_control = readl(first_base + DMC_PHY_CAL_CON0_OFFSET);
	training_control = readl(first_base + DMC_PHY_CAL_CON3_OFFSET);

	if (restore_saved_state == 0) {
		writel(training_control | 0x80, base + DMC_PHY_CAL_CON3_OFFSET);
		writel(phy_control | 5, base + DMC_PHY_CAL_CON0_OFFSET);
	} else {
		g_phy_training_mode_state = 0;
		phy_control = (phy_control & 0xfffffff8) | (phy_control & 2) | (g_saved_phy_ctrl_bit2 << 2) | g_saved_phy_ctrl_bit0;
		writel(phy_control, base + DMC_PHY_CAL_CON0_OFFSET);
		writel(training_control & ~0x80, base + DMC_PHY_CAL_CON3_OFFSET);
	}

	return 0;
}

static uint32_t dmc_phy_remap_dq_bits(uint32_t channel, uint32_t bits)
{
	static const uint8_t dq_map[4][16] = {
		{ 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 },
		{ 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 },
		{ 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 },
		{ 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 }
	};
	uint32_t result = 0;
	uint32_t bit;

	if (channel >= 4)
		return 0xffffffff;

	for (bit = 0; bit < 16; ++bit)
		result |= ((bits >> bit) & 1) << dq_map[channel][bit];

	return result;
}

int dmc_phy_set_read_training_pattern(uint32_t channel, const uint8_t pattern[2], const uint8_t invert[2])
{
	uintptr_t base;
	uint32_t first;
	uint32_t last;
	uint32_t pattern_word;
	uint32_t invert_word;
	uint32_t opcode;
	uint32_t current;

	if (pattern == 0 || invert == 0 || channel > 4)
		return -1;

	base = dmc_phy_base(channel);

	if (base == 0)
		return -1;

	current = ((uint32_t)pattern[1]) | ((uint32_t)pattern[0] << 8) | ((uint32_t)invert[1] << 16) | ((uint32_t)invert[0] << 24);
	writel(current, base + DMC_PHY_CAL_RD_PATTERN_CON0_OFFSET);
	pattern_word = (uint32_t)pattern[0] | ((uint32_t)pattern[1] << 8);
	invert_word = (uint32_t)invert[0] | ((uint32_t)invert[1] << 8);
	opcode = ((pattern_word & 0xff) << 16) | (((pattern_word >> 8) & 0xff) << 24) | dmc_phy_remap_dq_bits(0, invert_word);
	first = channel == 4 ? 0 : channel;
	last = channel == 4 ? 3 : channel;

	for (; first <= last; ++first) {
		uint32_t mapped = dmc_phy_remap_dq_bits(first, invert_word);
		uintptr_t channel_base = dmc_phy_base(first);

		writel((opcode & 0xffff0000) | mapped, channel_base + DMC_PHY_OP_CODE_RDC_OFFSET);
	}

	return 0;
}

static uint32_t dmc_phy_pattern_word(const uint8_t *pattern)
{
	return (uint32_t)pattern[0] | ((uint32_t)pattern[1] << 8) | ((uint32_t)pattern[2] << 16) | ((uint32_t)pattern[3] << 24);
}

static uint32_t dmc_phy_invert_word(const uint8_t *invert)
{
	return (((uint32_t)(invert[1] & 1) << 1) | (invert[0] & 1)) << 14 | (((uint32_t)(invert[3] & 1) << 1) | (invert[2] & 1)) << 12 |
	       (((uint32_t)(invert[5] & 1) << 1) | (invert[4] & 1)) << 10 | (((uint32_t)(invert[7] & 1) << 1) | (invert[6] & 1)) << 8 |
	       (((uint32_t)(invert[9] & 1) << 1) | (invert[8] & 1)) << 6 | (((uint32_t)(invert[11] & 1) << 1) | (invert[10] & 1)) << 4 |
	       (((uint32_t)(invert[13] & 1) << 1) | (invert[12] & 1)) << 2 | ((uint32_t)(invert[15] & 1) << 1) | (invert[14] & 1);
}

int dmc_phy_set_write_training_pattern(uint32_t channel, const uint8_t pattern[16], const uint8_t invert[16])
{
	static const uint32_t offsets[20] = {
		DMC_PHY_CAL_WR_PATTERN_CON0_OFFSET + 0x00,
		DMC_PHY_CAL_WR_PATTERN_CON0_OFFSET + 0x04,
		DMC_PHY_CAL_WR_PATTERN_CON0_OFFSET + 0x08,
		DMC_PHY_CAL_WR_PATTERN_CON0_OFFSET + 0x0c,
		DMC_PHY_CAL_WR_PATTERN_CON0_OFFSET + 0x10,
		DMC_PHY_CAL_WR_PATTERN_CON5_OFFSET + 0x00,
		DMC_PHY_CAL_WR_PATTERN_CON5_OFFSET + 0x04,
		DMC_PHY_CAL_WR_PATTERN_CON5_OFFSET + 0x08,
		DMC_PHY_CAL_WR_PATTERN_CON5_OFFSET + 0x0c,
		DMC_PHY_CAL_WR_PATTERN_CON5_OFFSET + 0x30,
		DMC_PHY_CAL_WR_PATTERN_CON5_OFFSET + 0x10,
		DMC_PHY_CAL_WR_PATTERN_CON5_OFFSET + 0x14,
		DMC_PHY_CAL_WR_PATTERN_CON5_OFFSET + 0x18,
		DMC_PHY_CAL_WR_PATTERN_CON5_OFFSET + 0x1c,
		DMC_PHY_CAL_WR_PATTERN_CON5_OFFSET + 0x34,
		DMC_PHY_CAL_WR_PATTERN_CON5_OFFSET + 0x20,
		DMC_PHY_CAL_WR_PATTERN_CON5_OFFSET + 0x24,
		DMC_PHY_CAL_WR_PATTERN_CON5_OFFSET + 0x28,
		DMC_PHY_CAL_WR_PATTERN_CON5_OFFSET + 0x2c,
		DMC_PHY_CAL_WR_PATTERN_CON5_OFFSET + 0x38
	};
	uint32_t values[5];
	uintptr_t base;
	uint32_t index;

	if (pattern == 0 || invert == 0 || channel >= 4)
		return -1;

	base = dmc_phy_base(channel);

	if (base == 0)
		return -1;

	values[0] = dmc_phy_pattern_word(pattern + 0);
	values[1] = dmc_phy_pattern_word(pattern + 4);
	values[2] = dmc_phy_pattern_word(pattern + 8);
	values[3] = dmc_phy_pattern_word(pattern + 12);
	values[4] = dmc_phy_invert_word(invert);

	for (index = 0; index < 20; ++index)
		writel(values[index % 5], base + offsets[index]);

	return 0;
}

int dmc_phy_set_offset(uint32_t channel, uint32_t type, uint32_t byte, int32_t offset)
{
	uintptr_t base;
	uint32_t first;
	uint32_t end;
	uint32_t value;
	uint32_t encoded;

	if (channel > 4 || type > 2)
		return -1;

	if (offset < 0) {
		if (type == 2)
			return -1;

		offset = -offset | 0x100;
	}

	encoded = (uint32_t)offset & 0x3ff;
	first = channel == 4 ? 0 : channel;
	end = channel == 4 ? 3 : channel;

	for (; first <= end; ++first) {
		base = dmc_phy_base(first);

		if (type == 1) {
			value = readl(base + DMC_PHY_OFFSETW_CON0_OFFSET);

			if (byte == 0)
				value = (value & 0xfffffc00) | encoded;
			else {
				if (byte != 1) {
					value = (value & 0xfffffc00) | encoded;
					writel(value, base + DMC_PHY_OFFSETW_CON0_OFFSET);
					value = readl(base + DMC_PHY_OFFSETW_CON0_OFFSET);
				}

				value = (value & 0xfc000000) | (value & 0xffff) | (encoded << 16);
			}

			writel(value, base + DMC_PHY_OFFSETW_CON0_OFFSET);
		} else if (type == 0) {
			value = readl(base + DMC_PHY_OFFSETR_CON0_OFFSET);

			if (byte == 0)
				value = (value & 0xfffffc00) | encoded;
			else {
				if (byte != 1) {
					value = (value & 0xfffffc00) | encoded;
					writel(value, base + DMC_PHY_OFFSETR_CON0_OFFSET);
					value = readl(base + DMC_PHY_OFFSETR_CON0_OFFSET);
				}

				value = (value & 0xfc000000) | (value & 0xffff) | (encoded << 16);
			}

			writel(value, base + DMC_PHY_OFFSETR_CON0_OFFSET);
		} else {
			value = readl(base + DMC_PHY_OFFSET_DQ_CON0_OFFSET);
			value = (value & 0xffffff00) | ((uint32_t)offset & 0xff);
			writel(value, base + DMC_PHY_OFFSET_DQ_CON0_OFFSET);
		}
	}

	return 1;
}
