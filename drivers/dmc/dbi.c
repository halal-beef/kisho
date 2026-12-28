#include <drivers/dmc/dmc_dram.h>
#include <drivers/dmc/dmc_mc.h>
#include <drivers/dmc/dmc_phy.h>
#include <drivers/dmc/dmc_phy_regs.h>
#include <drivers/dmc/dmc_training.h>
#include <arch/mmio.h>

/* Stock bl2.img table at 0x15615630, indexed by MR18/MR19/MR2 and DBI. */
static const uint8_t read_latency_table[144] = {
	3,  3,	3,  4,	4,  4,	5,  5,	6,  6,	7,  7,	8,  8,	9,  9,	10, 10,
	10, 11, 12, 12, 13, 14, 13, 14, 15, 15, 16, 17, 16, 17, 19, 17, 18, 20,
	3,  3,	3,  4,	5,  5,	6,  6,	7,  6,	7,  7,	8,  8,	9,  9,	10, 10,
	10, 11, 12, 12, 13, 14, 13, 14, 15, 15, 16, 17, 16, 17, 19, 17, 18, 20,
	6,  6,	6,  8,	8,  8,	10, 10, 12, 12, 14, 14, 16, 16, 18, 18, 20, 20,
	10, 11, 12, 12, 13, 14, 13, 14, 15, 15, 16, 17, 16, 17, 19, 17, 18, 20,
	6,  6,	6,  8,	10, 10, 12, 12, 14, 6,	7,  7,	8,  8,	9,  9,	10, 10,
	10, 11, 12, 12, 13, 14, 13, 14, 15, 15, 16, 17, 16, 17, 19, 17, 18, 20,
};

int dmc_phy_training_read_latency(uint32_t mr2, uint32_t mr19, uint32_t mr18, uint32_t dbi_enable, uint32_t *latency)
{
	uint32_t index;

	if (latency == 0 || dbi_enable > 1 || mr2 > 0xff || mr19 > 0xff || mr18 > 0xff)
		return -1;

	index = (((mr18 >> 7) & 1) * 0x48) + ((mr19 & 3) * 0x24) + ((mr2 & 0xf) * 3) + dbi_enable;

	if (index >= sizeof(read_latency_table))
		return -1;

	*latency = read_latency_table[index];

	return 0;
}

int dmc_phy_set_dbi_for_training(uint32_t channel, uint32_t training_type, uint32_t read_latency, uint32_t dbi_enable, uint32_t timing_set)
{
	uintptr_t source;
	uintptr_t destination;
	uintptr_t con_offset;
	uintptr_t wck_offset;
	uint32_t control;
	uint32_t wck;
	uint32_t prbs;
	static uint32_t saved_control;

	if (channel > 4 || (training_type != 0 && training_type != 2 && training_type != 4 && training_type != 0x80 && training_type != 0x100) || read_latency > 0x3f || dbi_enable > 1 || timing_set > 1)
		return -1;

	source = DMC_PHY_CH0_BASE + (channel < 4 ? channel * 0x100000 : 0);
	destination = channel == 4 ? DMC_PHY_COMMON_BASE : source;
	con_offset = timing_set == 0 ? 0xbc : 0xc0;
	wck_offset = timing_set == 0 ? 0xae4 : 0xae8;
	prbs = readl(source + 0x688);
	control = readl(source + con_offset);
	wck = readl(source + wck_offset);

	if (training_type != 0)
		saved_control = control;

	control = (control & 0xfff00000) | (control & 0x3fff) | ((read_latency & 0x3f) << 14);
	wck = (wck & 0xffffff00) | ((read_latency + 4) * 4 & 0xff);

	if (training_type == 2)
		control = (control & ~0x7) | (control & 3) | (dbi_enable << 2);
	else if (training_type == 4)
		control = (control & ~3) | (control & 1) | (dbi_enable << 1);
	else if (training_type == 0x80 || training_type == 0x100)
		prbs = (prbs & 0xf8000000) | (prbs & 0x03ffffff) | (dbi_enable << 26);
	else if (training_type == 0)
		control = saved_control;

	writel(prbs, destination + 0x688);
	writel(control, destination + con_offset);
	writel(wck, destination + wck_offset);

	return 0;
}

int dmc_training_set_dq_training(const dmc_training_config_t *config, uint32_t training_type, uint32_t timing_set)
{
	uint32_t mr2;
	uint32_t mr3;
	uint32_t mr19;
	uint32_t mr18;
	uint32_t current_read_dbi;
	uint32_t current_write_dbi;
	uint32_t selected_dbi;
	uint32_t mr3_value;
	uint32_t latency;

	if (config == 0 || config->selection == 0 || timing_set > 1 || (training_type != 0 && training_type != 2 && training_type != 4 && training_type != 0x80 && training_type != 0x100))
		return -1;

	mr2 = dmc_dram_lookup_mr(config->selection, 2);
	mr3 = dmc_dram_lookup_mr(config->selection, 3);
	mr19 = dmc_dram_lookup_mr(config->selection, 0x13);
	mr18 = dmc_dram_lookup_mr(config->selection, 0x12);

	if (mr2 == 0xffffffff || mr3 == 0xffffffff || mr19 == 0xffffffff || mr18 == 0xffffffff)
		return -1;

	current_read_dbi = (mr3 >> 6) & 1;
	current_write_dbi = (mr3 >> 7) & 1;

	if (current_read_dbi == current_write_dbi)
		return 0;

	selected_dbi = current_read_dbi;
	mr3_value = mr3 & 0xff;

	if (current_read_dbi != current_write_dbi) {
		if (training_type == 2 || training_type == 4) {
			selected_dbi = 1;
			mr3_value |= 0xc0;
		} else if (training_type == 0x80) {
			mr3_value = (mr3_value & 0x3f) | (current_read_dbi << 6) | (current_read_dbi << 7);
		} else if (training_type == 0x100) {
			selected_dbi = current_write_dbi;
			mr3_value = (mr3_value & 0x3f) | (selected_dbi << 6) | (selected_dbi << 7);
		}

		if (dmc_mc_command_mode_write(4, config->selection->rank_mask, 3, mr3_value) != 0)
			return -1;
	}

	if (training_type == 0x100)
		selected_dbi = current_write_dbi;

	if (dmc_phy_training_read_latency(mr2, mr19, mr18, selected_dbi, &latency) != 0)
		return -1;

	return dmc_phy_set_dbi_for_training(4, training_type, latency, selected_dbi, timing_set);
}
