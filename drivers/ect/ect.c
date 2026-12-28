#include <core/blob.h>
#include <drivers/ect/ect.h>
#include <drivers/ect/ect_layout.h>
#include <arch/mmio.h>
#include <drivers/pmu/pmu_regs.h>
#include <arch/smc.h>
#include <boot/smc_ids.h>

static uint32_t read_le32(const uint8_t *address)
{
	return (uint32_t)address[0] | ((uint32_t)address[1] << 8) |
	       ((uint32_t)address[2] << 16) | ((uint32_t)address[3] << 24);
}

static uint64_t read_le64(const uint8_t *address)
{
	return (uint64_t)read_le32(address) |
	       ((uint64_t)read_le32(address + 4) << 32);
}

static uint32_t align4(uint32_t value)
{
	return (value + 3) & ~3;
}

int ect_open_embedded(ect_image_view_t *view)
{
	if (view == 0 || blob_ect_size() != ECT_SIZE)
		return -1;
	if (read_le32(_binary_blobs_ect_bin_start) != ECT_HEADER_PARA || read_le32(_binary_blobs_ect_bin_start + 4) != ECT_HEADER_VERSION)
		return -1;

	view->image = (const uint8_t *)ECT_BASE;
	view->image_size = (uint32_t)blob_ect_size();
	view->revision = 0;
	return 0;
}

int ect_apply_boot_selection(ect_image_view_t *view, const uint8_t *test_header)
{
	smc_result_t second_boot = { 0 };
	uint32_t selector;
	uint32_t selected;
	uint32_t pmu_status;
	uint64_t smc_status;
	uint32_t index;

	if (view == 0 || view->image == 0 || view->image_size != ECT_SIZE || test_header == 0)
		return -1;

	smc_call(SMC_CHECK_SECOND_BOOT, 0, 0, 0, &second_boot);
	selector = (uint32_t)second_boot.x2;
	index = (selector & 7) << 2;
	selected = (selector >> index) & 0xf;
	if (selected == 4 || selected == 5)
		return 0;

	pmu_status = readl(PMU_SYSIP_DAT3);
	if ((pmu_status & 1) != 0) {
		smc_status = smc_call(SMC_LOAD_PM_TEST_BIN, TEST_BIN_ECT, TEST_BIN_LOAD_HEAD, 0, 0);
		if (smc_status != 0)
			return (int)smc_status;
		smc_status = smc_call(SMC_LOAD_PM_TEST_BIN, TEST_BIN_ECT, TEST_BIN_LOAD_SKIP, 0, 0);
		return (int)smc_status;
	}

	smc_call(SMC_LOAD_PM_TEST_BIN, TEST_BIN_ECT, TEST_BIN_LOAD_HEAD, 0, 0);
	if (read_le32(test_header) == read_le32(view->image) && test_header[4] == view->image[4] && test_header[5] == view->image[5] && test_header[6] == view->image[6]) {
		setbits_32(PMU_SYSIP_DAT3, 1);
		smc_call(SMC_LOAD_PM_TEST_BIN, TEST_BIN_ECT, TEST_BIN_LOAD_ALL, 0, 0);
	} else {
		smc_call(SMC_LOAD_PM_TEST_BIN, TEST_BIN_ECT, TEST_BIN_LOAD_SKIP, 0, 0);
	}
	return 0;
}

int ect_publish_after_dram_init(const ect_image_view_t *view)
{
	volatile uint64_t *destination = (volatile uint64_t *)ECT_DRAM_DST;
	const uint64_t *source;
	uint32_t index;

	if (view == 0 || view->image != _binary_blobs_ect_bin_start || view->image_size != ECT_SIZE)
		return -1;

	if (ect_materialize_native(view, (uint8_t *)view->image, ECT_BASE, 0) != 0)
		return -1;

	source = (const uint64_t *)view->image;
	for (index = 0; index < view->image_size / sizeof(uint64_t); ++index)
		destination[index] = source[index];
	dsb(sy);
	isb();
	return 0;
}

int ect_parse_header(const ect_image_view_t *view, ect_header_t *header)
{
	if (view == 0 || header == 0 || view->image_size < 16)
		return -1;
	header->para = read_le32(view->image);
	header->version = read_le32(view->image + 4);
	header->image_size = read_le32(view->image + 8);
	header->header_count = read_le32(view->image + 12);
	if (header->para != ECT_HEADER_PARA || header->version != ECT_HEADER_VERSION || header->image_size > view->image_size || header->header_count > 64)
		return -1;
	return 0;
}

static int ect_read_directory_entry(const uint8_t *base, uint32_t size, uint32_t *cursor, const uint8_t **name, uint32_t *name_length, uint32_t *offset)
{
	uint32_t length;

	if (*cursor > size || size - *cursor < 4)
		return -1;

	length = read_le32(base + *cursor);
	*cursor += 4;

	if (length == 0 || length > 128 || length + 1 > size - *cursor)
		return -1;

	*name = base + *cursor;
	*name_length = length;
	*cursor += align4(length + 1);

	if (*cursor > size || size - *cursor < 4)
		return -1;

	*offset = read_le32(base + *cursor);
	*cursor += 4;
	return 0;
}

static int ect_section_extent(const ect_image_view_t *view, uint32_t header_count, uint32_t selected_offset, uint32_t *section_size)
{
	uint32_t cursor = 16;
	uint32_t end = view->image_size;
	uint32_t index;

	for (index = 0; index < header_count; ++index) {
		const uint8_t *name;
		uint32_t length;
		uint32_t offset;

		if (ect_read_directory_entry(view->image, view->image_size, &cursor, &name, &length, &offset) != 0)
			return -1;

			
		if (offset > selected_offset && offset < end)
			end = offset;
	}

	if (selected_offset >= end || end > view->image_size)
		return -1;

	*section_size = end - selected_offset;
	return 0;
}

int ect_find_section(const ect_image_view_t *view, const char *name, ect_section_t *section)
{
	ect_header_t header;
	uint32_t cursor = 16;
	uint32_t index;
	uint32_t name_length = 0;
	const char *needle;
	uint32_t selected_offset = 0;
	const uint8_t *selected_name = 0;
	int found = 0;

	if (view == 0 || name == 0 || section == 0 || ect_parse_header(view, &header) != 0)
		return -1;

	needle = name;

	while (needle[name_length] != '\0')
		++name_length;

	for (index = 0; index < header.header_count; ++index) {
		const uint8_t *candidate;
		uint32_t length;
		uint32_t offset;
		uint32_t i;

		if (ect_read_directory_entry(view->image, view->image_size, &cursor, &candidate, &length, &offset) != 0)
			return -1;

		if (length != name_length || offset >= view->image_size)
			continue;

		for (i = 0; i < length && candidate[i] == (uint8_t)name[i]; ++i)
			;

		if (i == length) {
			selected_name = candidate;
			selected_offset = offset;
			found = 1;
			break;
		}
	}

	if (!found || ect_section_extent(view, header.header_count, selected_offset, &section->size) != 0)
		return -1;

	section->name = selected_name;
	section->name_length = name_length;
	section->offset = selected_offset;
	return 0;
}

static int ect_name_matches(const uint8_t *candidate, uint32_t candidate_length, const char *name)
{
	uint32_t length = 0;
	uint32_t index;

	while (name[length] != '\0')
		++length;

	if (length != candidate_length)
		return 0;

	for (index = 0; index < length; ++index) {
		if (candidate[index] != (uint8_t)name[index])
			return 0;
	}
	return 1;
}

int ect_open_table_block(const ect_image_view_t *view, const ect_section_t *section, ect_table_block_t *block)
{
	if (view == 0 || section == 0 || block == 0 || section->offset >= view->image_size || section->size < 12 || section->size > view->image_size - section->offset)
		return -1;

	block->base = view->image + section->offset;
	block->size = section->size;
	block->parser_version = read_le32(block->base);
	block->version_code = read_le32(block->base + 4);
	block->entry_count = read_le32(block->base + 8);

	if (block->entry_count == 0 || block->entry_count > 128)
		return -1;

	return 0;
}

int ect_table_find_entry(const ect_table_block_t *block, const char *name, ect_table_entry_t *entry)
{
	uint32_t cursor = 12;
	uint32_t index;
	uint32_t selected_offset = 0;
	const uint8_t *selected_name = 0;
	uint32_t selected_length = 0;
	int found = 0;

	if (block == 0 || block->base == 0 || name == 0 || entry == 0 || block->size < 12 || block->entry_count == 0 || block->entry_count > 128)
		return -1;

	for (index = 0; index < block->entry_count; ++index) {
		const uint8_t *candidate;
		uint32_t length;
		uint32_t offset;

		if (ect_read_directory_entry(block->base, block->size, &cursor, &candidate, &length, &offset) != 0 || offset >= block->size)
			return -1;

		if (!found && ect_name_matches(candidate, length, name)) {
			selected_name = candidate;
			selected_length = length;
			selected_offset = offset;
			found = 1;
		}
	}

	if (!found)
		return -1;

	cursor = 12;
	entry->size = block->size - selected_offset;

	for (index = 0; index < block->entry_count; ++index) {
		const uint8_t *candidate;
		uint32_t length;
		uint32_t offset;

		if (ect_read_directory_entry(block->base, block->size, &cursor, &candidate, &length, &offset) != 0)
			return -1;

		if (offset > selected_offset && offset - selected_offset < entry->size)
			entry->size = offset - selected_offset;
	}

	entry->name = selected_name;
	entry->name_length = selected_length;
	entry->offset = selected_offset;
	entry->data = block->base + selected_offset;

	return 0;
}

int ect_open_dvfs_domain(const ect_table_block_t *block, const ect_table_entry_t *entry, ect_dvfs_domain_view_t *domain)
{
	const uint8_t *data;
	uint32_t cursor = 0;
	uint64_t needed;
	uint32_t index;

	if (block == 0 || entry == 0 || domain == 0 || entry->data == 0 || entry->size < 16)
		return -1;

	data = entry->data;

	domain->max_frequency = read_le32(data + cursor);
	cursor += 4;

	domain->min_frequency = read_le32(data + cursor);
	cursor += 4;

	if (block->parser_version >= 2) {
		domain->boot_level_idx = (int32_t)read_le32(data + cursor);
		cursor += 4;

		domain->resume_level_idx = (int32_t)read_le32(data + cursor);
		cursor += 4;
	} else {
		domain->boot_level_idx = -1;
		domain->resume_level_idx = -1;
	}
	if (block->parser_version >= 3) {
		if (entry->size - cursor < 4)
			return -1;

		domain->mode = read_le32(data + cursor);
		cursor += 4;
	} else {
		domain->mode = 1;
	}
	if (entry->size - cursor < 8)
		return -1;

	domain->num_of_clock = read_le32(data + cursor);
	cursor += 4;

	domain->num_of_level = read_le32(data + cursor);
	cursor += 4;

	if (domain->num_of_clock == 0 || domain->num_of_clock > 256 || domain->num_of_level == 0 || domain->num_of_level > 256)
		return -1;

	domain->clock_data = 0;
	domain->clock_sfrs = 0;

	if (domain->mode == 2) {
		needed = (uint64_t)domain->num_of_clock * 4;

		if (needed > entry->size - cursor)
			return -1;

		domain->clock_sfrs = data + cursor;
		cursor += (uint32_t)needed;
	} else if (domain->mode == 1) {
		domain->clock_data = data + cursor;

		for (index = 0; index < domain->num_of_clock; ++index) {
			uint32_t string_length;

			if (entry->size - cursor < 4)
				return -1;

			string_length = read_le32(data + cursor);

			if (string_length >= entry->size - cursor)
				return -1;

			++string_length;

			cursor += 4;

			if (string_length > entry->size - cursor)
				return -1;

			cursor += align4(string_length);
		}
	} else {
		return -1;
	}

	needed = (uint64_t)domain->num_of_level * 8;

	if (needed > entry->size - cursor)
		return -1;

	domain->levels = data + cursor;

	cursor += (uint32_t)needed;
	needed = (uint64_t)domain->num_of_level * domain->num_of_clock * 4;

	if (needed > entry->size - cursor)
		return -1;

	domain->values = data + cursor;
	cursor += (uint32_t)needed;
	domain->size = cursor;
	return 0;
}

int ect_dvfs_domain_read_level(const ect_dvfs_domain_view_t *domain, uint32_t index, ect_dvfs_level_t *level)
{
	if (domain == 0 || level == 0 || domain->levels == 0 || index >= domain->num_of_level)
		return -1;

	level->level = read_le32(domain->levels + (uint64_t)index * 8);
	level->enabled =(int32_t)read_le32(domain->levels + (uint64_t)index * 8 + 4);
	return 0;
}

int ect_dvfs_domain_read_sfr(const ect_dvfs_domain_view_t *domain, uint32_t index, uint32_t *address)
{
	if (domain == 0 || address == 0 || domain->clock_sfrs == 0 || index >= domain->num_of_clock)
		return -1;

	*address = read_le32(domain->clock_sfrs + (uint64_t)index * 4);
	return 0;
}

int ect_dvfs_domain_read_value(const ect_dvfs_domain_view_t *domain, uint32_t level, uint32_t clock, uint32_t *value)
{
	uint64_t index;

	if (domain == 0 || value == 0 || domain->values == 0 || level >= domain->num_of_level || clock >= domain->num_of_clock)
		return -1;

	index = (uint64_t)level * domain->num_of_clock + clock;
	*value = read_le32(domain->values + index * 4);
	return 0;
}

int ect_open_pll(const ect_table_block_t *block, const ect_table_entry_t *entry, ect_pll_view_t *pll)
{
	uint64_t required;
	if (block == 0 || entry == 0 || pll == 0 || entry->data == 0 || entry->size < 8)
		return -1;

	pll->type = read_le32(entry->data);
	pll->num_of_frequency = read_le32(entry->data + 4);

	required = 8 + (uint64_t)pll->num_of_frequency * 20;

	if (pll->num_of_frequency == 0 || pll->num_of_frequency > 256 || required > entry->size)
		return -1;

	pll->frequency_list = entry->data + 8;
	pll->size = (uint32_t)required;
	return 0;
}

int ect_pll_read_frequency(const ect_pll_view_t *pll, uint32_t index, ect_pll_frequency_t *frequency)
{
	const uint8_t *record;

	if (pll == 0 || frequency == 0 || pll->frequency_list == 0 || index >= pll->num_of_frequency)
		return -1;

	record = pll->frequency_list + (uint64_t)index * 20;

	frequency->frequency = read_le32(record);
	frequency->p = read_le32(record + 4);
	frequency->m = read_le32(record + 8);
	frequency->s = read_le32(record + 12);
	frequency->k = read_le32(record + 16);
	return 0;
}

static int ect_voltage_table_extent(const ect_voltage_domain_view_t *domain, const uint8_t *cursor, uint32_t *extent, const uint8_t **level_enable, const uint8_t **compact_values, const uint8_t **full_values, int32_t *boot_level, int32_t *resume_level, uint32_t *table_version)
{
	uint64_t values_count = (uint64_t)domain->num_of_group * domain->num_of_level;
	uint32_t offset = 0;
	uint32_t table_offset;

	if (cursor < domain->tables)
		return -1;

	table_offset = (uint32_t)(cursor - domain->tables);

	if (table_offset > domain->size || domain->size - table_offset < 4)
		return -1;

	*table_version = read_le32(cursor);
	offset = 4;

	*boot_level = -1;
	*resume_level = -1;
	*level_enable = 0;
	*compact_values = 0;
	*full_values = 0;

	if (domain->parser_version >= 2) {
		if (domain->size - table_offset - offset < 8)
			return -1;

		*boot_level = (int32_t)read_le32(cursor + offset);
		offset += 4;

		*resume_level = (int32_t)read_le32(cursor + offset);
		offset += 4;

		if ((uint64_t)offset + (uint64_t)domain->num_of_level * 4 > domain->size - table_offset)
			return -1;

		*level_enable = cursor + offset;
		offset += domain->num_of_level * 4;
	}
	if (domain->parser_version >= 3) {
		if ((uint64_t)offset + values_count > domain->size - table_offset)
			return -1;

		*compact_values = cursor + offset;
		offset += (uint32_t)values_count;
		offset = align4(offset);
	} else {
		values_count *= 4;
		if ((uint64_t)offset + values_count > domain->size - table_offset)
			return -1;

		*full_values = cursor + offset;
		offset += (uint32_t)values_count;
	}
	if (offset > domain->size - table_offset)
		return -1;

	*extent = offset;
	return 0;
}

int ect_open_voltage_domain(const ect_table_block_t *block, const ect_table_entry_t *entry, ect_voltage_domain_view_t *domain)
{
	uint64_t level_bytes;
	uint32_t index;
	const uint8_t *cursor;

	if (block == 0 || entry == 0 || domain == 0 || entry->data == 0 || entry->size < 12)
		return -1;

	domain->num_of_group = read_le32(entry->data);
	domain->num_of_level = read_le32(entry->data + 4);
	domain->num_of_table = read_le32(entry->data + 8);
	domain->parser_version = block->parser_version;

	if (domain->num_of_group == 0 || domain->num_of_group > 256 || domain->num_of_level == 0 || domain->num_of_level > 256 || domain->num_of_table == 0 || domain->num_of_table > 32)
		return -1;

	level_bytes = (uint64_t)domain->num_of_level * 4;

	if (12 + level_bytes > entry->size)
		return -1;

	domain->levels = entry->data + 12;
	domain->tables = domain->levels + level_bytes;
	domain->size = entry->size - 12 - (uint32_t)level_bytes;

	cursor = domain->tables;

	for (index = 0; index < domain->num_of_table; ++index) {
		uint32_t extent;
		const uint8_t *enabled;
		const uint8_t *compact;
		const uint8_t *full;
		int32_t boot_level;
		int32_t resume_level;
		uint32_t table_version;
	
		if (ect_voltage_table_extent(domain, cursor, &extent, &enabled, &compact, &full, &boot_level, &resume_level, &table_version) != 0)
			return -1;

		cursor += extent;
	}
	return 0;
}

int ect_voltage_domain_find_table(const ect_voltage_domain_view_t *domain, uint32_t table_version, ect_voltage_table_view_t *table)
{
	uint32_t offset = 0;
	uint32_t index;
	ect_voltage_table_view_t first;

	if (domain == 0 || table == 0 || domain->tables == 0 || domain->num_of_table == 0)
		return -1;

	for (index = 0; index < domain->num_of_table; ++index) {
		uint32_t extent;
		const uint8_t *enabled;
		const uint8_t *compact;
		const uint8_t *full;
		int32_t boot_level;
		int32_t resume_level;
		uint32_t current_version;
		const uint8_t *cursor = domain->tables + offset;

		if (ect_voltage_table_extent(domain, cursor, &extent, &enabled, &compact, &full, &boot_level, &resume_level, &current_version) != 0)
			return -1;

		if (index == 0) {
			first.version = current_version;
			first.boot_level_idx = boot_level;
			first.resume_level_idx = resume_level;
			first.level_enable = enabled;
			first.compact_values = compact;
			first.full_values = full;
			first.voltage_step = domain->parser_version >= 3 ? 6250 : 0;
			first.size = extent;
		}

		if (current_version == table_version) {
			table->version = current_version;
			table->boot_level_idx = boot_level;
			table->resume_level_idx = resume_level;
			table->level_enable = enabled;
			table->compact_values = compact;
			table->full_values = full;
			table->voltage_step = domain->parser_version >= 3 ? 6250 : 0;
			table->size = extent;
			return 0;
		}
		offset += extent;
	}

	table->version = first.version;
	table->boot_level_idx = first.boot_level_idx;
	table->resume_level_idx = first.resume_level_idx;
	table->level_enable = first.level_enable;
	table->compact_values = first.compact_values;
	table->full_values = first.full_values;
	table->voltage_step = first.voltage_step;
	table->size = first.size;
	return 0;
}

int ect_voltage_table_read_value(const ect_voltage_domain_view_t *domain, const ect_voltage_table_view_t *table, uint32_t group, uint32_t level, int32_t *value)
{
	uint64_t index;
	if (domain == 0 || table == 0 || value == 0 || group >= domain->num_of_group || level >= domain->num_of_level)
		return -1;

	index = (uint64_t)level * domain->num_of_group + group;

	if (table->compact_values != 0) {
		*value = (int32_t)table->compact_values[index] * (int32_t)table->voltage_step;
		return 0;
	}

	if (table->full_values == 0)
		return -1;

	*value = (int32_t)read_le32(table->full_values + index * 4);
	return 0;
}

int ect_open_margin_domain(const ect_table_block_t *block, const ect_table_entry_t *entry, ect_margin_domain_view_t *domain)
{
	uint64_t value_count;

	if (block == 0 || entry == 0 || domain == 0 || entry->data == 0 || entry->size < 8)
		return -1;

	domain->num_of_group = read_le32(entry->data);
	domain->num_of_level = read_le32(entry->data + 4);

	if (domain->num_of_group == 0 || domain->num_of_group > 256 || domain->num_of_level == 0 || domain->num_of_level > 256)
		return -1;

	value_count = (uint64_t)domain->num_of_group * domain->num_of_level;

	if (block->parser_version >= 2) {
		if (value_count > entry->size - 8)
			return -1;

		domain->values = entry->data + 8;
		domain->voltage_step = 6250;
		domain->size = 8 + (uint32_t)value_count;
	} else {
		value_count *= 4;
		if (value_count > entry->size - 8)
			return -1;

		domain->values = entry->data + 8;
		domain->voltage_step = 0;
		domain->size = 8 + (uint32_t)value_count;
	}
	return 0;
}

int ect_margin_domain_read_value(const ect_margin_domain_view_t *domain, uint32_t group, uint32_t level, uint32_t *value)
{
	uint64_t index;

	if (domain == 0 || value == 0 || domain->values == 0 || group >= domain->num_of_group || level >= domain->num_of_level)
		return -1;

	index = (uint64_t)level * domain->num_of_group + group;

	if (domain->voltage_step != 0) {
		*value = (uint32_t)domain->values[index] * domain->voltage_step;
		return 0;
	}

	*value = read_le32(domain->values + index * 4);
	return 0;
}

int ect_open_gen_table(const ect_table_block_t *block, const ect_table_entry_t *entry, ect_gen_table_view_t *table)
{
	uint64_t required;

	if (block == 0 || entry == 0 || table == 0 || entry->data == 0 || entry->size < 8)
		return -1;

	table->num_of_col = read_le32(entry->data);
	table->num_of_row = read_le32(entry->data + 4);

	required = 8 + (uint64_t)table->num_of_col * table->num_of_row * 4;

	if (table->num_of_col == 0 || table->num_of_col > 256 || table->num_of_row == 0 || table->num_of_row > 256 || required > entry->size)
		return -1;

	table->parameters = entry->data + 8;
	table->size = (uint32_t)required;
	return 0;
}

int ect_gen_table_read_value(const ect_gen_table_view_t *table, uint32_t row, uint32_t column, uint32_t *value)
{
	uint64_t index;

	if (table == 0 || value == 0 || table->parameters == 0 || row >= table->num_of_row || column >= table->num_of_col)
		return -1;

	index = (uint64_t)row * table->num_of_col + column;
	*value = read_le32(table->parameters + index * 4);
	return 0;
}

int ect_open_newtime(const ect_image_view_t *view, const ect_section_t *section, ect_newtime_block_t *block)
{
	const uint8_t *base;

	if (view == 0 || section == 0 || block == 0 || section->offset >= view->image_size || view->image_size - section->offset < 12)
		return -1;

	base = view->image + section->offset;

	block->base = base;
	block->size = view->image_size - section->offset;
	block->format_version = read_le32(base);
	block->version_code = read_le32(base + 4);
	block->entry_count = read_le32(base + 8);

	if (block->entry_count == 0 || block->entry_count > 256 || 12 + block->entry_count * 12 > block->size)
		return -1;

	return 0;
}

int ect_newtime_find_key(const ect_newtime_block_t *block, uint64_t key, ect_timing_entry_t *entry)
{
	uint32_t index;

	if (block == 0 || entry == 0 || block->base == 0)
		return -1;

	for (index = 0; index < block->entry_count; ++index) {
		const uint8_t *record = block->base + 12 + index * 12;
		uint64_t candidate_key = read_le64(record);
		uint32_t offset = read_le32(record + 8);
		const uint8_t *payload;
		uint64_t word_count;

		if (candidate_key != key)
			continue;

		if (offset >= block->size || block->size - offset < 12)
			return -1;

		payload = block->base + offset;

		entry->key = candidate_key;
		entry->num_of_level = read_le32(payload + 8);
		entry->num_of_timing_param = read_le32(payload + 4);
		entry->auxiliary_count = read_le32(payload);
		word_count = (uint64_t)entry->num_of_level *
			    	 (uint64_t)entry->num_of_timing_param *
			    	 entry->auxiliary_count;

		if (entry->num_of_level == 0 || entry->num_of_timing_param == 0 || (entry->auxiliary_count != 1 && entry->auxiliary_count != 2) || word_count > (uint64_t)(block->size - offset - 12) / sizeof(uint32_t))
			return -1;

		entry->timing_parameter = payload + 12;
		return 0;
	}
	return -1;
}

int ect_timing_entry_read32(const ect_timing_entry_t *entry, uint32_t level, uint32_t parameter, uint32_t *value)
{
	uint64_t index;

	if (entry == 0 || value == 0 || level >= entry->num_of_level || parameter >= entry->num_of_timing_param)
		return -1;

	index = (uint64_t)level * entry->num_of_timing_param + parameter;
	*value = read_le32(entry->timing_parameter + index * sizeof(uint32_t));
	return 0;
}

int ect_timing_entry_read_flat32(const ect_timing_entry_t *entry, uint32_t index, uint32_t *value)
{
	if (entry == 0 || value == 0 || entry->timing_parameter == 0 || (uint64_t)index >= (uint64_t)entry->num_of_level * entry->num_of_timing_param)
		return -1;

	*value = read_le32(entry->timing_parameter + (uint64_t)index * 4);
	return 0;
}

int ect_timing_entry_read64(const ect_timing_entry_t *entry, uint32_t level, uint32_t parameter, uint64_t *value)
{
	uint64_t index;

	if (entry == 0 || value == 0 || level >= entry->num_of_level || parameter >= entry->num_of_timing_param)
		return -1;

	index = (uint64_t)level * entry->num_of_timing_param + parameter;
	*value = read_le64(entry->timing_parameter + index * sizeof(uint64_t));
	return 0;
}

int ect_resolve_timing_set(const ect_newtime_block_t *block, uint64_t link_key, ect_timing_set_t *set)
{
	ect_timing_entry_t linker;
	uint32_t level;
	uint32_t parameter;
	uint64_t selected_key;

	if (block == 0 || set == 0 || ect_newtime_find_key(block, ECT_NEWTIME_LINKER_KEY, &linker) != 0)
		return -1;
	if (linker.num_of_timing_param < 2 || linker.num_of_timing_param - 1 > ECT_MAX_TIMING_MODULES)
		return -1;

	for (level = 0; level < linker.num_of_level; ++level) {
		if (ect_timing_entry_read64(&linker, level, 0, &selected_key) != 0)
			return -1;
		if (selected_key == link_key)
			break;
	}
	if (level == linker.num_of_level)
		return -1;

	set->link_key = selected_key;
	set->level = level;
	set->level_count = linker.num_of_level;
	set->module_count = linker.num_of_timing_param - 1;

	for (parameter = 0; parameter < set->module_count; ++parameter) {
		uint64_t module_key;
		if (ect_timing_entry_read64(&linker, level, parameter + 1, &module_key) != 0 || module_key == 0 || ect_newtime_find_key(block, module_key, &set->module[parameter].entry) != 0)
			return -1;

		set->module[parameter].key = module_key;
	}
	return 0;
}
