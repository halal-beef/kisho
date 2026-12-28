#include <drivers/dmc/dmc_log.h>
#include <drivers/dmc/dmc_mc.h>
#include <drivers/dmc/dmc_phy.h>
#include <drivers/dmc/dmc_phy_regs.h>
#include <core/memory.h>
#include <arch/mmio.h>

void dmc_training_log_init(dmc_training_log_t *log)
{
	if (log == 0)
		return;

	memset(log, 0, sizeof(*log));
	log->cursor = 0xff;
}

int dmc_training_log_add(dmc_training_log_t *log, uint32_t type, uint8_t channel, uint8_t detail, uint32_t boot_step, uint32_t timing_set)
{
	static const uintptr_t bases[4] = { DMC_PHY_CH0_BASE, DMC_PHY_CH1_BASE, DMC_PHY_CH2_BASE, DMC_PHY_CH3_BASE };
	dmc_training_log_entry_t *entry;
	uintptr_t base;
	uint32_t frequency_offset;
	uint16_t first_fail;
	uint8_t sample;

	if (log == 0 || channel > 3 || (type != 2 && type != 4) || (log->cursor != 0xff && log->cursor >= 19))
		return -1;

	log->cursor = (uint8_t)(log->cursor + 1);
	entry = &log->entry[log->cursor];
	entry->type = type;
	entry->boot_step = (uint8_t)boot_step;
	frequency_offset = (readl(bases[0] + 0xb8) >> 30) == 1 ? 0xbc : 0xc0;
	entry->frequency = (uint16_t)(readl(bases[0] + frequency_offset) >> 20);
	entry->channel = channel;
	entry->detail = detail;
	base = bases[channel];
	first_fail = (uint16_t)readl(base + 0xe8);

	if (detail == 0) {
		entry->fail0[0] = first_fail;
		entry->fail0[1] = (uint16_t)readl(base + 0xec);
	} else {
		entry->fail1[0] = first_fail;
		entry->fail1[1] = (uint16_t)readl(base + 0xec);
	}

	if (type == 2) {
		sample = (uint8_t)((readl(base + (timing_set == 0 ? 0xd4 : 0xd8)) >> 20) & 0x3f);
	} else {
		int readback;

		if (dmc_phy_dll_resync(channel) != 0)
			return -1;

		readback = dmc_mc_command_mode_read(channel, (uint32_t)detail + 1, 0x0e);

		if (dmc_phy_dll_resync(channel) != 0)
			return -1;

		sample = (uint8_t)readback;
	}

	if (detail == 0)
		entry->sample0 = sample;
	else
		entry->sample1 = sample;

	if (log->cursor == 19)
		log->cursor = 0xff;

	return 0;
}
