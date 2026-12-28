#include <drivers/acpm/asv.h>
#include <drivers/chipid/chipid.h>
#include <boot/smc_reg.h>

static asv_fuses_t cached_fuses __attribute__((section(".data.boot_retained")));
static uint32_t cache_valid __attribute__((section(".data.boot_retained")));

int acpm_asv_read_fuses(asv_fuses_t *fuses)
{
	uint32_t index;

	if (fuses == 0)
		return -1;

	if (cache_valid == 0) {
		cached_fuses.chipid_unique_low = chipid_unique_low();
		cached_fuses.chipid_unique_high = chipid_unique_high();
		cached_fuses.voltage_group = smc_read_sfr(ASV_TABLE_VERSION) & 0x7f;

		for (index = 0; index < ASV_FUSED_VMIN_WORDS; ++index)
			cached_fuses.fused_vmin[index] = smc_read_sfr_indexed(ASV_VMIN(index));

		for (index = 0; index < ASV_PACKED_VOLTAGE_WORDS; ++index)
			cached_fuses.packed_voltage[index] = smc_read_sfr_indexed(ASV_VOLTAGE(index));

		cached_fuses.domain_group_fuse0 = smc_read_sfr(ASV_GROUP0);
		cached_fuses.domain_group_fuse2 = smc_read_sfr(ASV_GROUP2);
		cache_valid = 1;
	}

	fuses->voltage_group = cached_fuses.voltage_group;

	for (index = 0; index < ASV_FUSED_VMIN_WORDS; ++index)
		fuses->fused_vmin[index] = cached_fuses.fused_vmin[index];

	for (index = 0; index < ASV_PACKED_VOLTAGE_WORDS; ++index)
		fuses->packed_voltage[index] = cached_fuses.packed_voltage[index];

	fuses->domain_group_fuse0 = cached_fuses.domain_group_fuse0;
	fuses->domain_group_fuse2 = cached_fuses.domain_group_fuse2;
	fuses->chipid_unique_low = cached_fuses.chipid_unique_low;
	fuses->chipid_unique_high = cached_fuses.chipid_unique_high;
	return 0;
}

int acpm_asv_table_value(const asv_fuses_t *fuses, uint32_t group_index, uint32_t field_index, int32_t *value)
{
	uint32_t word_index;
	uint32_t shift;
	uint16_t packed;

	if (fuses == 0 || value == 0 || group_index >= 4 || field_index >= 4)
		return -1;

	word_index = group_index * 2 + field_index / 2;
	shift = (field_index & 1) * 16;
	packed = (uint16_t)(fuses->packed_voltage[word_index] >> shift);

	*value = (int32_t)packed;
	return 0;
}
