#include <drivers/chipid/chipid.h>
#include <drivers/acpm/dvfs.h>
#include <arch/mmio.h>
#include <drivers/pmu/pmu_regs.h>
#include <boot/smc_reg.h>
#include <drivers/acpm/asv.h>

static int32_t minmax_adjustments[3][3] __attribute__((section(".data.boot_retained"))) = { { -1, -1, -1 },
																							{ -1, -1, -1 },
																							{ -1, -1, -1 } };
static const uint32_t minmax_frequencies[3][3] = { { 2626, 1898, 962 },
												   { 2600, 2504, 0 },
												   { 0, 0, 0 } };
static uint32_t minmax_initialized
	__attribute__((section(".data.boot_retained")));

static void set_refresh_interval(uint32_t refresh_mode)
{
	if (refresh_mode < 2) {
		minmax_adjustments[1][0] = ((minmax_adjustments[1][0] + 25001) / 6250) * 6250;
		minmax_adjustments[1][1] = ((minmax_adjustments[1][1] + 12501) / 6250) * 6250;
	} else if (refresh_mode == 2) {
		minmax_adjustments[1][0] = 50000;
		minmax_adjustments[1][1] = 25000;
	} else {
		return;
	}

	minmax_adjustments[1][2] = 0;
}

static void initialize_minmax_table(void)
{
	uint32_t refresh_mode;
	uint32_t fuse_b_high;
	uint32_t fuse_40;
	uint64_t fuse_a;
	uint64_t fuse_b;
	uint32_t entry;

	if (minmax_initialized != 0)
		return;

	minmax_initialized = 1;

	refresh_mode = (smc_read_sfr(ASV_GROUP1) >> 24) & 3;
	if (refresh_mode)
		set_refresh_interval(refresh_mode);

	fuse_b_high = chipid_fuse_b_high();
	if (((fuse_b_high >> 18) & 0xf) == 8)
		set_refresh_interval(0);

	fuse_40 = chipid_fuse_40();
	if ((fuse_40 >> 24) <= 2)
		return;

	fuse_b_high = chipid_fuse_b_high();
	if (((fuse_b_high >> 16) & 0xf) != 4 && ((fuse_b_high >> 16) & 0xf) != 7)
		return;

	fuse_a = chipid_fuse_a();
	fuse_b = chipid_fuse_b();
	if ((fuse_a & 0x3f) == 0 || (fuse_a & 0x3f) == 0x3f || (fuse_b & 0x3f) == 0 || (fuse_b & 0x3f) == 0x3f)
		return;

	writel((readl(PMU_INFORM11) & 0x00ffffff) | 0x5c000000, PMU_INFORM11);
	for (entry = 0; entry < 3; ++entry) {
		int64_t delta;
		int64_t adjustment;

		if (minmax_frequencies[0][entry] != 0 && minmax_adjustments[0][entry] == -1) {
			delta = (int64_t)(fuse_b & 0x3f) -
				(int64_t)(fuse_a & 0x3f);
			adjustment = (delta * 0x109a) / 0x186a * -0x186a;
			if (adjustment > 6250)
				adjustment = 6250;
			if (adjustment < -12500)
				adjustment = -12500;
			minmax_adjustments[0][entry] = (int32_t)adjustment;
		}
		fuse_a >>= 6;
		fuse_b >>= 6;
	}
}

int32_t acpm_cpupll_minmax_value(uint32_t domain_id, uint32_t frequency_mhz)
{
	uint32_t entry;
	uint32_t row;

	if (domain_id == 0 || domain_id > 3)
		return 0;

	initialize_minmax_table();

	row = domain_id - 1;

	if (minmax_adjustments[row][0] == -1)
		return 0;

	for (entry = 0; entry < 3; ++entry) {
		if (minmax_frequencies[row][entry] != 0 && minmax_frequencies[row][entry] <= frequency_mhz)
			return minmax_adjustments[row][entry];
	}

	return 0;
}

int acpm_cpupll_spline_voltage(const uint32_t frequencies_mhz[4], const uint32_t voltages_uv[4], uint32_t frequency_mhz, uint32_t *voltage_uv)
{
	double frequencies[4];
	double voltages[4];
	double intervals[3];
	double slopes[3];
	double second_derivatives[4] = { 0.0, 0.0, 0.0, 0.0 };
	double first_diagonal;
	double second_diagonal;
	double first_rhs;
	double second_rhs;
	double factor;
	double frequency_offset;
	double cubic;
	double quadratic;
	double linear;
	double scaled_voltage;
	uint32_t knot_index;
	uint32_t segment_index;

	if (frequencies_mhz == 0 || voltages_uv == 0 || voltage_uv == 0)
		return -1;

	for (knot_index = 0; knot_index < 4; ++knot_index) {
		frequencies[knot_index] = (double)frequencies_mhz[3 - knot_index];
		voltages[knot_index] = (double)voltages_uv[3 - knot_index];
	}

	if ((double)frequency_mhz == frequencies[3]) {
		*voltage_uv = voltages_uv[0];
		return 0;
	}

	if ((double)frequency_mhz == frequencies[1]) {
		*voltage_uv = voltages_uv[2];
		return 0;
	}

	if ((double)frequency_mhz == frequencies[2]) {
		*voltage_uv = voltages_uv[1];
		return 0;
	}

	if ((double)frequency_mhz <= frequencies[0]) {
		*voltage_uv = voltages_uv[3];
		return 0;
	}

	for (knot_index = 0; knot_index < 3; ++knot_index) {
		if (frequencies[knot_index + 1] <= frequencies[knot_index])
			return -1;

		intervals[knot_index] = frequencies[knot_index + 1] - frequencies[knot_index];
		slopes[knot_index] = (voltages[knot_index + 1] - voltages[knot_index]) / intervals[knot_index];
	}

	first_diagonal = 2.0 * (intervals[0] + intervals[1]);
	second_diagonal = 2.0 * (intervals[1] + intervals[2]);
	first_rhs = 6.0 * (slopes[1] - slopes[0]);
	second_rhs = 6.0 * (slopes[2] - slopes[1]);
	factor = intervals[1] / first_diagonal;
	second_diagonal -= intervals[1] * factor;
	second_rhs -= first_rhs * factor;

	if (second_diagonal <= 0.0)
		return -1;

	second_derivatives[2] = second_rhs / second_diagonal;
	second_derivatives[1] = (first_rhs - intervals[1] * second_derivatives[2]) / first_diagonal;

	if ((double)frequency_mhz <= frequencies[1])
		segment_index = 0;
	else if ((double)frequency_mhz <= frequencies[2])
		segment_index = 1;
	else
		segment_index = 2;

	frequency_offset = (double)frequency_mhz - frequencies[segment_index];
	cubic = (second_derivatives[segment_index + 1] - second_derivatives[segment_index]) / (intervals[segment_index] * 6.0);
	quadratic = second_derivatives[segment_index] * 0.5;
	linear = (voltages[segment_index + 1] - voltages[segment_index]) /
			 intervals[segment_index] - (second_derivatives[segment_index + 1] * intervals[segment_index] + (intervals[segment_index] + intervals[segment_index]) * second_derivatives[segment_index]) /
			 6.0;

	scaled_voltage = ((cubic * frequency_offset + quadratic) * frequency_offset + linear) * frequency_offset + voltages[segment_index];
	scaled_voltage = (scaled_voltage * 0.001) / 6.25;

	if (scaled_voltage < 0.0 || scaled_voltage >= 687193.0)
		return -1;

	*voltage_uv = (uint32_t)scaled_voltage * 6250 + 6250;

	if (*voltage_uv < voltages_uv[3])
		*voltage_uv = voltages_uv[3];

	return 0;
}
