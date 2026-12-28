#include <drivers/dmc/dmc_layout.h>
#include <drivers/dmc/dmc_timing.h>
#include <drivers/dmc/dmc_timing_state.h>
#include <drivers/dmc/dmc_training.h>
#include <drivers/acpm/dvfs.h>
#include <arch/mmio.h>
#include <drivers/pmu/pmu_regs.h>
#include <drivers/speedy/speedy.h>
#include <drivers/speedy/speedy_regs.h>

static uint32_t speedy_initialized __attribute__((section(".data.boot_retained")));

static int32_t decode_voltage(const uint32_t *entry)
{
	uint32_t total = 0;
	uint32_t power = 1;
	uint32_t index;

	for (index = 0; index < 8; ++index) {
		total += ((entry[1] >> (index * 4)) & 15) * power;
		power *= 10;
	}

	return (int32_t)(entry[0] == 1 ? 0 - total : total);
}

static void adjust_rail(uintptr_t base, uint8_t reg, int32_t margin, int32_t step, uint32_t ldo)
{
	uint8_t value = 0;

	if (margin == 0 || margin % step != 0)
		return;

	speedy_read(base, 1, reg, &value);

	if (ldo != 0)
		value = (uint8_t)(((value + margin / step) & 0x3f) | (value & 0xc0));
	else
		value = (uint8_t)(value + margin / step);

	speedy_write(base, 1, reg, value);
}

int dmc_set_vdd2l_margin(const dmc_timing_selection_t *selection, uint32_t base_voltage)
{
	const uint32_t *margins;
	int32_t voltage;
	uint32_t value;
	uint8_t rail = 0;

	if (selection == 0 || selection->voltage_margin == 0 || (uint64_t)selection->voltage_margin->num_of_level * selection->voltage_margin->num_of_timing_param < 28)
			return -1;

	margins = (const uint32_t *)selection->voltage_margin->timing_parameter;
	voltage = (int32_t)(base_voltage + (uint32_t)decode_voltage(margins + 26));

	if (speedy_initialized == 0) {
		speedy_init(SPEEDY0_BASE);
		speedy_init(SPEEDY1_BASE);
		speedy_initialized = 1;
	}

	value = readl(PMU_DEBUG);
	writel(value & ~1, PMU_DEBUG);

	speedy_read(SPEEDY1_BASE, 1, 0x22, &rail);
	rail = (uint8_t)((int32_t)((uint32_t)voltage - 450000) / 6250 + 0x18);
	speedy_write(SPEEDY1_BASE, 1, 0x22, rail);

	value = readl(PMU_DEBUG);
	writel(value | 1, PMU_DEBUG);

	return 0;
}

int dmc_apply_voltage_margin(const dmc_timing_selection_t *selection, uint32_t max_level, uint32_t boot_level, void *fvmap, uint32_t fvmap_size)
{
	const uint32_t *margins;
	const fvmap_header_t *header = fvmap;
	volatile uint32_t *voltages;
	volatile uint32_t *context = (void *)(uintptr_t)DMC_CONTEXT_BASE;
	uint32_t override_magic;
	uint32_t override_voltage;
	uint32_t override_level;
	uint32_t level;
	uint32_t value;
	uint8_t rail = 0;

	if (selection == 0 || selection->voltage_margin == 0 || fvmap == 0 || ((uintptr_t)fvmap & 3) != 0 || fvmap_size < sizeof(*header) || max_level > 12 || boot_level >= 12 || (uint64_t)selection->voltage_margin->num_of_level * selection->voltage_margin->num_of_timing_param < 32 || (uint32_t)header->o_ratevolt + 12 * 8 > fvmap_size)
			return -1;

	margins = (const uint32_t *)selection->voltage_margin->timing_parameter;
	voltages = (void *)((uint8_t *)fvmap + header->o_ratevolt + 4);
	override_magic = context[0x50 / 4];
	override_voltage = context[0x54 / 4];
	override_level = (readl(PMU_BASE + 0x9b4) >> 4) & 0x1f;

	if (override_magic == 0xabcdef && (uint32_t)header->o_ratevolt + override_level * 8 + 8 > fvmap_size)
		return -1;

	if (speedy_initialized == 0) {
		speedy_init(SPEEDY0_BASE);
		speedy_init(SPEEDY1_BASE);
		speedy_initialized = 1;
	}

	value = readl(PMU_DEBUG);
	writel(value & ~1, PMU_DEBUG);

	if (override_magic == 0xabcdef) {
		voltages[override_level * 2] = override_voltage;

		if (override_level == boot_level) {
			speedy_read(SPEEDY0_BASE, 1, 0x1e, &rail);
			rail = (uint8_t)((override_voltage - 450000) / 6250 + 0x18);
			speedy_write(SPEEDY0_BASE, 1, 0x1e, rail);
		}
	}

	for (level = max_level; level < 12; ++level)
		voltages[level * 2] += (uint32_t)decode_voltage(margins + level * 2);

	adjust_rail(SPEEDY0_BASE, 0x1e, decode_voltage(margins + boot_level * 2), 6250, 0);
	adjust_rail(SPEEDY1_BASE, 0x2d, decode_voltage(margins + 24), 25000, 1);
	adjust_rail(SPEEDY1_BASE, 0x22, decode_voltage(margins + 26), 6250, 0);
	adjust_rail(SPEEDY0_BASE, 0x27, decode_voltage(margins + 28), 6250, 0);
	adjust_rail(SPEEDY0_BASE, 0x31, decode_voltage(margins + 30), 6250, 0);

	value = readl(PMU_DEBUG);
	writel(value | 1, PMU_DEBUG);

	return 0;
}
