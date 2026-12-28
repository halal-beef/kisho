#include <drivers/acpm/asv.h>
#include <drivers/acpm/dvfs.h>
#include <drivers/ect/ect.h>
#include <core/memory.h>
#include <arch/mmio.h>

#define MIF_USB_MHZ 1716
#define MIF_MAX_COL 3
#define MIF_BOOT_COL 4

static const char dvfs_domain_names[FVMAP_DOMAIN_COUNT][8] = {
	"MIF", "INT", "CPUCL0", "CPUCL1", "CPUCL2", "NPU", "DISP", "DSP",
	"AUD", "CP",  "G3D",	"INTCAM", "CAM",    "TNR", "DNC",  "MFC"
};

static const char *const dvfs_domain_names_evt0[FVMAP_DOMAIN_COUNT] = {
	[DVFS_MIF] = "MIF_EVT0",
	[DVFS_INT] = "INT_EVT0",
	[DVFS_INTCAM] = "INTCAM_EVT0",
	[DVFS_CAM] = "CAM_EVT0",
	[DVFS_TNR] = "TNR_EVT0"
};

const char *acpm_dvfs_domain_name(dvfs_domain_t domain, int is_evt1)
{
	if ((uint32_t)domain >= FVMAP_DOMAIN_COUNT)
		return 0;

	if (is_evt1 == 0 && dvfs_domain_names_evt0[domain] != 0)
		return dvfs_domain_names_evt0[domain];

	return dvfs_domain_names[domain];
}

static int32_t sign_extend_nibble(uint32_t value)
{
	int32_t nibble = (int32_t)(value & 0xf);

	return (nibble & 8) != 0 ? nibble - 16 : nibble;
}

static int open_named_entry(const ect_image_view_t *ect, const char *section_name, const char *entry_name, ect_table_block_t *block, ect_table_entry_t *entry)
{
	ect_section_t section;

	if (ect_find_section(ect, section_name, &section) != 0 || ect_open_table_block(ect, &section, block) != 0 || ect_table_find_entry(block, entry_name, entry) != 0)
		return -1;

	return 0;
}

static int nonpll_group_shift(dvfs_domain_t domain, int is_evt1, uint32_t *shift)
{
	switch (domain) {
	case DVFS_INT:
	case DVFS_INTCAM:
		*shift = 20;
		return 0;
	case DVFS_NPU:
	case DVFS_DSP:
	case DVFS_DNC:
		*shift = 28;
		return 0;
	case DVFS_DISP:
	case DVFS_AUD:
	case DVFS_CAM:
	case DVFS_MFC:
		*shift = 24;
		return 0;
	case DVFS_TNR:
		*shift = is_evt1 != 0 ? 24 : 20;
		return 0;
	default:
		return -1;
	}
}

static int select_domain_minmax(const ect_image_view_t *ect, const char *name, uint32_t voltage_group, uint32_t *version, uint32_t *boot_rate_khz)
{
	ect_table_block_t block;
	ect_table_entry_t entry;
	ect_gen_table_view_t minmax;
	char minmax_name[24] = "MINMAX_";
	uint32_t index;
	uint32_t row;
	uint32_t value;

	for (index = 0; name[index] != '\0'; ++index) {
		if (index >= sizeof(minmax_name) - 8)
			return -1;
		minmax_name[7 + index] = name[index];
	}

	if (open_named_entry(ect, "GEN", minmax_name, &block, &entry) != 0 || ect_open_gen_table(&block, &entry, &minmax) != 0 || minmax.num_of_col < 5)
			return -1;

	for (row = 0; row < minmax.num_of_row; ++row) {
		if (ect_gen_table_read_value(&minmax, row, 0, &value) != 0)
			return -1;

		if (value != voltage_group)
			continue;

		if (ect_gen_table_read_value(&minmax, row, 1, version) != 0 || ect_gen_table_read_value(&minmax, row, 4, &value) != 0 || value > 0xffffffff / 1000)
				return -1;

		*boot_rate_khz = value * 1000;
		return 0;
	}
	return -1;
}

int acpm_build_nonpll_dvfs_table(const ect_image_view_t *ect, const asv_fuses_t *fuses, dvfs_domain_t domain, int is_evt1, domain_dvfs_table_t *table)
{
	ect_table_block_t block;
	ect_table_entry_t entry;
	ect_dvfs_domain_view_t dvfs;
	ect_voltage_domain_view_t asv;
	ect_voltage_table_view_t asv_table;
	ect_margin_domain_view_t margin;
	const char *name = acpm_dvfs_domain_name(domain, 1);
	uint32_t shift = 0;
	uint32_t version;
	uint32_t row;
	uint32_t value;
	int32_t group;
	int margin_present = 0;

	if (ect == 0 || fuses == 0 || table == 0 || name == 0 || (domain != DVFS_CP && nonpll_group_shift(domain, is_evt1, &shift) != 0) || open_named_entry(ect, "DVFS", acpm_dvfs_domain_name(domain, is_evt1), &block, &entry) != 0 || ect_open_dvfs_domain(&block, &entry, &dvfs) != 0 || dvfs.num_of_level > DVFS_MAX_LEVELS)
			return -1;

	table->boot_rate_khz = 0;
	table->boot_level = DVFS_UNSET;
	table->voltage_group = DVFS_UNSET;
	table->asv_table_version = DVFS_UNSET;
	table->num_levels = dvfs.num_of_level;

	for (row = 0; row < table->num_levels; ++row) {
		ect_dvfs_level_t level;

		if (ect_dvfs_domain_read_level(&dvfs, row, &level) != 0)
			return -1;
		table->levels[row].rate = level.level;
		table->levels[row].voltage = 0;
	}

	if (domain == DVFS_CP)
		return 0;

	if (select_domain_minmax(ect, name, fuses->voltage_group, &version, &table->boot_rate_khz) != 0 || open_named_entry(ect, "ASV", name, &block, &entry) != 0 || ect_open_voltage_domain(&block, &entry, &asv) != 0 || ect_voltage_domain_find_table(&asv, version, &asv_table) != 0 || asv.num_of_level != table->num_levels)
			return -1;

	group = (int32_t)((fuses->domain_group_fuse0 >> shift) & 0xf) + sign_extend_nibble(fuses->domain_group_fuse2 >> shift);
	if (group < 0 || (uint32_t)group >= asv.num_of_group)
		return -1;

	if (open_named_entry(ect, "MARGIN", name, &block, &entry) == 0) {
		if (ect_open_margin_domain(&block, &entry, &margin) != 0 || (uint32_t)group >= margin.num_of_group || table->num_levels > margin.num_of_level)
			return -1;

		margin_present = 1;
	}

	table->voltage_group = (uint32_t)group;
	table->asv_table_version = asv_table.version;

	for (row = 0; row < table->num_levels; ++row) {
		int32_t voltage;

		if (ect_voltage_table_read_value(&asv, &asv_table, (uint32_t)group, row, &voltage) != 0 || voltage < 0)
			return -1;

		table->levels[row].voltage = (uint32_t)voltage;
		if (margin_present != 0) {
			if (ect_margin_domain_read_value(&margin, (uint32_t)group, row, &value) != 0 || value > 0xffffffff - table->levels[row].voltage)
					return -1;

			table->levels[row].voltage += value;
		}

		if (table->levels[row].rate == table->boot_rate_khz)
			table->boot_level = row;
	}

	return table->boot_level == DVFS_UNSET ? -1 : 0;
}

static int apply_cpupll_dd_margin(const ect_image_view_t *ect, dvfs_domain_t domain, domain_dvfs_table_t *table)
{
	ect_table_block_t block;
	ect_table_entry_t entry;
	ect_gen_table_view_t margin;
	uint32_t row;

	if (domain != DVFS_G3D || (readl(0x1000c308) & 0xf0) == 0)
		return 0;

	if (open_named_entry(ect, "GEN", "G3D_DD_margin", &block, &entry) != 0)
		return 0;

	if (ect_open_gen_table(&block, &entry, &margin) != 0 || margin.num_of_col < 2)
		return -1;

	for (row = 0; row < table->num_levels; ++row) {
		uint32_t reduction;
		uint32_t voltage;

		if (ect_gen_table_read_value(&margin, row, 1, &reduction) != 0)
			return -1;

		voltage = table->levels[row].voltage - reduction;
		table->levels[row].voltage = voltage < 0x757e2 ? 0x757e2 : voltage;
	}
	return 0;
}

int acpm_build_cpupll_dvfs_table(const ect_image_view_t *ect, const asv_fuses_t *fuses, dvfs_domain_t domain, int is_evt1, domain_dvfs_table_t *table)
{
	ect_table_block_t block;
	ect_table_entry_t entry;
	ect_dvfs_domain_view_t dvfs;
	ect_gen_table_view_t vtyp;
	ect_voltage_domain_view_t asv;
	ect_voltage_table_view_t asv_table;
	ect_margin_domain_view_t margin;
	const char *name = acpm_dvfs_domain_name(domain, 1);
	char vtyp_name[24] = "VTYP_";
	uint32_t frequency_knots[4];
	uint32_t voltage_knots[4];
	int32_t fused_frequencies[4];
	uint32_t selected_version;
	uint32_t boot_rate_khz;
	uint32_t vtyp_row = DVFS_UNSET;
	uint32_t voltage_group;
	uint32_t group;
	uint32_t fuse_group_shift;
	uint32_t asv_domain_index;
	uint32_t minmax_domain_id;
	uint32_t row;
	uint32_t column;
	int32_t adjustment;
	uint32_t name_index;
	int margin_present = 0;

	if (ect == 0 || fuses == 0 || table == 0 || name == 0 || (domain != DVFS_CPUCL0 && domain != DVFS_CPUCL1 && domain != DVFS_CPUCL2 && domain != DVFS_G3D))
			return -1;

	if (domain == DVFS_CPUCL0) {
		asv_domain_index = 2;
		fuse_group_shift = 8;
		minmax_domain_id = 0;
	} else if (domain == DVFS_CPUCL1) {
		asv_domain_index = 1;
		fuse_group_shift = 4;
		minmax_domain_id = 2;
	} else if (domain == DVFS_CPUCL2) {
		asv_domain_index = 0;
		fuse_group_shift = 0;
		minmax_domain_id = 1;
	} else {
		asv_domain_index = 3;
		fuse_group_shift = 12;
		minmax_domain_id = 0;
	}

	for (name_index = 0; name[name_index] != '\0'; ++name_index) {
		if (name_index >= sizeof(vtyp_name) - 6)
			return -1;

		vtyp_name[5 + name_index] = name[name_index];
	}
	if (open_named_entry(ect, "DVFS", acpm_dvfs_domain_name(domain, is_evt1), &block, &entry) != 0 || ect_open_dvfs_domain(&block, &entry, &dvfs) != 0 || dvfs.num_of_level > DVFS_MAX_LEVELS || dvfs.num_of_level == 0)

		return -1;
	for (row = 0; row < dvfs.num_of_level; ++row) {
		ect_dvfs_level_t level;

		if (ect_dvfs_domain_read_level(&dvfs, row, &level) != 0)
			return -1;

		table->levels[row].rate = level.level;
		table->levels[row].voltage = 0;
	}
	if (select_domain_minmax(ect, name, fuses->voltage_group, &selected_version, &boot_rate_khz) != 0 || open_named_entry(ect, "GEN", vtyp_name, &block, &entry) != 0 || ect_open_gen_table(&block, &entry, &vtyp) != 0 || vtyp.num_of_col < 9)
		return -1;

	voltage_group = (fuses->domain_group_fuse0 >> fuse_group_shift) & 0xf;
	group = voltage_group;

	for (row = 0; row < vtyp.num_of_row; ++row) {
		uint32_t row_group;

		if (ect_gen_table_read_value(&vtyp, row, 0, &row_group) != 0)
			return -1;

		if (row_group == fuses->voltage_group) {
			vtyp_row = row;
			break;
		}
	}

	if (vtyp_row == DVFS_UNSET)
		return -1;

	for (column = 0; column < 4; ++column) {
		uint32_t frequency;
		uint32_t voltage;

		if (ect_gen_table_read_value(&vtyp, vtyp_row, column + 1, &frequency) != 0 || ect_gen_table_read_value(&vtyp, vtyp_row, column + 5, &voltage) != 0)
			return -1;

		if (acpm_asv_table_value(fuses, asv_domain_index, column, &fused_frequencies[column]) != 0)
			return -1;

		frequency_knots[column] = frequency;
		voltage_knots[column] = voltage;
	}

	if (fused_frequencies[0] != 0) {
		for (column = 0; column < 4; ++column)
			frequency_knots[column] = (uint32_t)fused_frequencies[column];
	}

	if ((fuses->fused_vmin[asv_domain_index] & 0xff) != 0) {
		for (column = 0; column < 4; ++column)
			voltage_knots[column] = ((fuses->fused_vmin[asv_domain_index] >> (column * 8)) & 0xff) * 6250;
	}

	if (open_named_entry(ect, "ASV", name, &block, &entry) != 0 || ect_open_voltage_domain(&block, &entry, &asv) != 0 || ect_voltage_domain_find_table(&asv, selected_version, &asv_table) != 0 || group >= asv.num_of_group || asv.num_of_level != dvfs.num_of_level)
			return -1;

	if (open_named_entry(ect, "MARGIN", name, &block, &entry) == 0) {
		if (ect_open_margin_domain(&block, &entry, &margin) != 0 || group >= margin.num_of_group || dvfs.num_of_level > margin.num_of_level)
			return -1;

		margin_present = 1;
	}

	table->boot_rate_khz = boot_rate_khz;
	table->boot_level = DVFS_UNSET;
	table->voltage_group = group;
	table->asv_table_version = asv_table.version;
	table->num_levels = dvfs.num_of_level;

	for (row = 0; row < table->num_levels; ++row) {
		int32_t encoded_voltage;
		uint32_t base_voltage;

		if (acpm_cpupll_spline_voltage(frequency_knots, voltage_knots, table->levels[row].rate / 1000, &base_voltage) != 0 || ect_voltage_table_read_value(&asv, &asv_table, group, row, &encoded_voltage) != 0)
				return -1;

		adjustment = acpm_cpupll_minmax_value(minmax_domain_id, table->levels[row].rate / 1000);

		if (adjustment < 0) {
			uint32_t reduction = (uint32_t)(-adjustment);
			if (reduction > base_voltage)
				return -1;

			base_voltage -= reduction;
		} else if ((uint32_t)adjustment > 0xffffffff - base_voltage) {
			return -1;
		} else {
			base_voltage += (uint32_t)adjustment;
		}

		if (encoded_voltage < 0)
			return -1;

		if ((uint32_t)encoded_voltage < 1000001) {
			if ((uint32_t)encoded_voltage > 0xffffffff - base_voltage)
				return -1;

			base_voltage += (uint32_t)encoded_voltage;
		} else {
			uint32_t reduction = (uint32_t)encoded_voltage - 1000000;
			if (reduction > base_voltage)
				return -1;

			base_voltage -= reduction;
		}

		if (margin_present != 0) {
			uint32_t margin_voltage;

			if (ect_margin_domain_read_value(&margin, group, row, &margin_voltage) != 0 || margin_voltage > 0xffffffff - base_voltage)
				return -1;

			base_voltage += margin_voltage;
		}

		table->levels[row].voltage = base_voltage;

		if (table->levels[row].rate == boot_rate_khz)
			table->boot_level = row;
	}

	if (apply_cpupll_dd_margin(ect, domain, table) != 0)
		return -1;

	return table->boot_level == DVFS_UNSET ? -1 : 0;
}

static int open_mif_limits(const ect_image_view_t *ect, ect_gen_table_view_t *limits)
{
	ect_table_block_t block;
	ect_table_entry_t entry;

	if (open_named_entry(ect, "GEN", "MINMAX_MIF", &block, &entry) != 0 || ect_open_gen_table(&block, &entry, limits) != 0 || limits->num_of_col <= MIF_BOOT_COL)
		return -1;

	return 0;
}

int acpm_apply_usb_mif_limits(const ect_image_view_t *ect, uint8_t *storage)
{
	ect_gen_table_view_t limits;
	const uint32_t cap = MIF_USB_MHZ;
	uint8_t *entry;
	uint32_t row;

	if (!ect || !storage || ect->image != storage || open_mif_limits(ect, &limits) != 0)
		return -1;

	entry = storage + (limits.parameters - ect->image);

	for (row = 0; row < limits.num_of_row; row++) {
		memcpy(entry + MIF_MAX_COL * sizeof(cap), &cap, sizeof(cap));
		memcpy(entry + MIF_BOOT_COL * sizeof(cap), &cap, sizeof(cap));
		entry += limits.num_of_col * sizeof(cap);
	}

	return 0;
}

int acpm_build_mif_dvfs_table(const ect_image_view_t *ect, const asv_fuses_t *fuses, int usb_boot, mif_dvfs_table_t *table)
{
	ect_table_block_t asv_block;
	ect_table_block_t dvfs_block;
	ect_table_block_t margin_block;
	ect_table_entry_t asv_entry;
	ect_table_entry_t dvfs_entry;
	ect_table_entry_t margin_entry;
	ect_gen_table_view_t minmax;
	ect_voltage_domain_view_t asv_domain;
	ect_voltage_table_view_t asv_table;
	ect_dvfs_domain_view_t dvfs_domain;
	ect_margin_domain_view_t margin_domain;
	uint32_t row;
	uint32_t selected_row = 0xffffffff;
	uint32_t selected_version;
	uint32_t group;
	uint32_t base_group;
	uint32_t value;
	int32_t voltage;
	int32_t group_adjust;
	int margin_present = 0;

	if (ect == 0 || fuses == 0 || table == 0)
		return -1;

	if (open_mif_limits(ect, &minmax) != 0)
		return -1;

	for (row = 0; row < minmax.num_of_row; ++row) {
		if (ect_gen_table_read_value(&minmax, row, 0, &value) != 0)
			return -1;

		if (value == fuses->voltage_group) {
			selected_row = row;
			break;
		}
	}
	if (selected_row == 0xffffffff || ect_gen_table_read_value(&minmax, selected_row, 1, &selected_version) != 0 || ect_gen_table_read_value(&minmax, selected_row, MIF_MAX_COL, &table->max_frequency_mhz) != 0 || ect_gen_table_read_value(&minmax, selected_row, MIF_BOOT_COL, &table->boot_frequency_mhz) != 0)
			return -1;

	if (usb_boot != 0) {
		table->max_frequency_mhz = MIF_USB_MHZ;
		table->boot_frequency_mhz = MIF_USB_MHZ;
	}

	if (open_named_entry(ect, "ASV", "MIF", &asv_block, &asv_entry) != 0 || ect_open_voltage_domain(&asv_block, &asv_entry, &asv_domain) != 0 || ect_voltage_domain_find_table(&asv_domain, selected_version, &asv_table) != 0 || open_named_entry(ect, "DVFS", "MIF", &dvfs_block, &dvfs_entry) != 0 || ect_open_dvfs_domain(&dvfs_block, &dvfs_entry, &dvfs_domain) != 0 || asv_domain.num_of_level != dvfs_domain.num_of_level || dvfs_domain.num_of_level > MIF_DVFS_MAX_LEVELS)
			return -1;

	base_group = (fuses->domain_group_fuse0 >> 16) & 0xf;
	group_adjust = sign_extend_nibble(fuses->domain_group_fuse2 >> 16);

	if ((int32_t)base_group + group_adjust < 0)
		return -1;

	group = (uint32_t)((int32_t)base_group + group_adjust);

	if (group >= asv_domain.num_of_group)
		return -1;

	if (open_named_entry(ect, "MARGIN", "MIF", &margin_block, &margin_entry) == 0) {
		if (ect_open_margin_domain(&margin_block, &margin_entry, &margin_domain) != 0 || group >= margin_domain.num_of_group || dvfs_domain.num_of_level > margin_domain.num_of_level)
				return -1;

		margin_present = 1;
	}

	table->max_level = 0xffffffff;
	table->boot_level = 0xffffffff;
	table->voltage_group = group;
	table->asv_table_version = asv_table.version;
	table->num_levels = dvfs_domain.num_of_level;

	for (row = 0; row < dvfs_domain.num_of_level; ++row) {
		ect_dvfs_level_t level;
		uint32_t target_rate;

		if (ect_dvfs_domain_read_level(&dvfs_domain, row, &level) != 0 || ect_voltage_table_read_value(&asv_domain, &asv_table, group, row, &voltage) != 0 || voltage < 0)
				return -1;

		table->voltage_uv[row] = (uint32_t)voltage;

		if (margin_present != 0) {
			if (ect_margin_domain_read_value(&margin_domain, group, row, &value) != 0 || value > 0xffffffff - table->voltage_uv[row])
					return -1;
			table->voltage_uv[row] += value;
		}

		target_rate = level.level;

		if (target_rate == table->max_frequency_mhz * 1000)
			table->max_level = row;

		if (target_rate == table->boot_frequency_mhz * 1000)
			table->boot_level = row;
	}

	if (table->max_level == 0xffffffff || table->boot_level == 0xffffffff)
		return -1;

	return 0;
}
