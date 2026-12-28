#include <drivers/acpm/acpm_layout.h>
#include <drivers/acpm/asv.h>
#include <drivers/acpm/dvfs.h>
#include <drivers/clock/clock_regs.h>
#include <drivers/ect/ect.h>

typedef struct {
	uint32_t sfr;
	uint16_t lock_offset;
	const char *ect_name;
} fvmap_pll_desc_t;

static const fvmap_pll_desc_t fvmap_plls[] = {
	{ CMU_MIF_PLL_CON3, PLL_LOCK_OFFSET, "PLL_MIF" },
	{ CMU_CPUCL0_PLL_CON3, PLL_LOCK_OFFSET, "PLL_CPUCL0" },
	{ CMU_CPUCL1_PLL_CON3, PLL_LOCK_OFFSET, "PLL_CPUCL1" },
	{ CCMU_CPUCL2_PLL_CON3, CPUCL2_PLL_LOCK_OFFSET, "PLL_CPUCL2" },
	{ CMU_TOP_PLL_G3D_CON3, PLL_LOCK_OFFSET, "PLL_G3D" },
	{ CMU_TOP_PLL_SHARED1_CON3, SHARED1_PLL_LOCK_OFFSET, "PLL_SHARED1" },
	{ CMU_TOP_PLL_SHARED3_CON3, SHARED3_PLL_LOCK_OFFSET, "PLL_SHARED3" }
};

static int arena_alloc(uint32_t *cursor, uint32_t size, uint32_t arena_size, uint32_t *offset)
{
	uint64_t end = (uint64_t)*cursor + size;
	uint64_t aligned_end = (end + 3) & ~(uint64_t)3;

	if (offset == 0 || aligned_end > arena_size || aligned_end > FVMAP_MAX_BYTES || *cursor > 0xffff)
		return -1;
	*offset = *cursor;
	*cursor = (uint32_t)aligned_end;
	return 0;
}

static int open_dvfs_domain(const ect_image_view_t *ect, dvfs_domain_t domain_id, int is_evt1, ect_table_block_t *block, ect_table_entry_t *entry, ect_dvfs_domain_view_t *domain)
{
	ect_section_t section;

	if (ect_find_section(ect, "DVFS", &section) != 0 || ect_open_table_block(ect, &section, block) != 0 || ect_table_find_entry(block, acpm_dvfs_domain_name(domain_id, is_evt1), entry) != 0 || ect_open_dvfs_domain(block, entry, domain) != 0 || domain->num_of_clock == 0 || domain->num_of_clock > 0xff)
			return -1;
	return 0;
}

static int build_pll_record(const ect_image_view_t *ect, const fvmap_pll_desc_t *pll_desc, uint8_t *arena, uint32_t arena_size, uint32_t *cursor, uint32_t *relative_offset)
{
	ect_section_t section;
	ect_table_block_t block;
	ect_table_entry_t entry;
	ect_pll_view_t pll;
	fvmap_pll_header_t *header;
	uint32_t offset;
	uint32_t index;

	if (pll_desc == 0 || ect_find_section(ect, "PLL", &section) != 0 || ect_open_table_block(ect, &section, &block) != 0 || ect_table_find_entry(&block, pll_desc->ect_name, &entry) != 0 || ect_open_pll(&block, &entry, &pll) != 0 || pll.num_of_frequency > 0xffff || arena_alloc(cursor, 8 + pll.num_of_frequency * 4, arena_size, &offset) != 0)
			return -1;

	header = (fvmap_pll_header_t *)(arena + offset);
	header->address = pll_desc->sfr + APM_SFR_ALIAS;
	header->lock_offset = pll_desc->lock_offset;
	header->level_count = (uint16_t)pll.num_of_frequency;

	for (index = 0; index < pll.num_of_frequency; ++index) {
		ect_pll_frequency_t frequency;
		uint32_t pms;

		if (ect_pll_read_frequency(&pll, index, &frequency) != 0)
			return -1;

		pms = (frequency.p << 8) | (frequency.m << 16) | frequency.s;
		((uint32_t *)(arena + offset + 8))[index] = pms;
	}
	*relative_offset = offset;
	return 0;
}

int acpm_fvmap_init(fvmap_builder_t *builder, uint8_t *arena, uint32_t arena_size)
{
	if (builder == 0 || arena == 0 || arena_size < FVMAP_PREFIX_SIZE || arena_size > FVMAP_MAX_BYTES || ((uintptr_t)arena & 3) != 0)
		return -1;

	builder->data = arena;
	builder->capacity = arena_size;
	builder->used = FVMAP_PREFIX_SIZE;
	builder->next_domain = 0;
	builder->init_level = DVFS_UNSET;
	builder->mif_max_frequency_mhz = DVFS_UNSET;
	builder->mif_max_level = DVFS_UNSET;
	builder->mif_boot_level = DVFS_UNSET;
	builder->cpucl2_asv_group = DVFS_UNSET;
	return 0;
}

int acpm_fvmap_append(fvmap_builder_t *builder, const ect_image_view_t *ect, const asv_fuses_t *fuses, int usb_boot, int is_evt1)
{
	fvmap_header_t header;
	fvmap_rate_volt_t *rate_volt;
	uint16_t *members;
	uint8_t *clock_table;
	domain_dvfs_table_t table;
	ect_table_block_t block;
	ect_table_entry_t entry;
	ect_dvfs_domain_view_t domain;
	dvfs_domain_t domain_id;
	uint32_t member_offset;
	uint32_t table_offset;
	uint32_t rate_volt_offset;
	uint32_t cursor;
	uint32_t index;
	uint32_t previous_block = 0;
	uint32_t block_slot = 0;
	uint32_t mif_max_frequency_mhz = DVFS_UNSET;
	uint32_t mif_max_level = DVFS_UNSET;
	uint32_t mif_boot_level = DVFS_UNSET;
	uint8_t *arena;

	if (builder == 0 || ect == 0 || fuses == 0 || builder->data == 0 || ((uintptr_t)builder->data & 3) != 0 || builder->capacity > FVMAP_MAX_BYTES || builder->used < FVMAP_PREFIX_SIZE || builder->used > builder->capacity || (builder->used & 3) != 0 || builder->next_domain >= FVMAP_DOMAIN_COUNT)
		return -1;

	domain_id = (dvfs_domain_t)builder->next_domain;

	if (domain_id != DVFS_MIF && domain_id != DVFS_INT && domain_id != DVFS_CPUCL0 && domain_id != DVFS_CPUCL1 && domain_id != DVFS_CPUCL2 && domain_id != DVFS_NPU && domain_id != DVFS_DISP && domain_id != DVFS_DSP && domain_id != DVFS_AUD && domain_id != DVFS_CP && domain_id != DVFS_G3D && domain_id != DVFS_INTCAM && domain_id != DVFS_CAM && domain_id != DVFS_TNR && domain_id != DVFS_DNC && domain_id != DVFS_MFC)
		return FVMAP_UNAVAILABLE;

	if (open_dvfs_domain(ect, domain_id, is_evt1, &block, &entry, &domain) != 0)
		return -1;

	arena = builder->data;
	header = ((fvmap_header_t *)arena)[domain_id];
	header.num_of_pll = 0;
	header.num_of_mux = 0;
	header.num_of_div = 0;
	header.num_of_gate = 0;
	cursor = builder->used;

	if (arena_alloc(&cursor, domain.num_of_clock * sizeof(uint16_t), builder->capacity, &member_offset) != 0)
		return -1;

	members = (uint16_t *)(arena + member_offset);

	if (arena_alloc(&cursor, domain.num_of_level * domain.num_of_clock, builder->capacity, &table_offset) != 0)
		return -1;

	clock_table = arena + table_offset;

	for (index = 0; index < domain.num_of_level; ++index) {
		uint32_t clock;

		for (clock = 0; clock < domain.num_of_clock; ++clock) {
			uint32_t value;
			if (ect_dvfs_domain_read_value(&domain, index, clock, &value) != 0)
				return -1;

			clock_table[index * domain.num_of_clock + clock] = (uint8_t)value;
		}
	}

	if (domain_id == DVFS_MIF) {
		mif_dvfs_table_t mif_table;

		if (acpm_build_mif_dvfs_table(ect, fuses, usb_boot, &mif_table) != 0 || mif_table.num_levels != domain.num_of_level)
			return -1;

		mif_max_frequency_mhz = mif_table.max_frequency_mhz;
		mif_max_level = mif_table.max_level;
		mif_boot_level = mif_table.boot_level;
		table.num_levels = mif_table.num_levels;
		table.boot_level = DVFS_UNSET;

		for (index = 0; index < table.num_levels; ++index) {
			ect_dvfs_level_t level;

			if (ect_dvfs_domain_read_level(&domain, index, &level) != 0)
				return -1;

			table.levels[index].rate = level.level;
			table.levels[index].voltage = mif_table.voltage_uv[index];

			if (level.level == mif_table.boot_frequency_mhz * 1000)
				table.boot_level = index;
		}

		if (table.boot_level == DVFS_UNSET)
			return -1;
	} else if (domain_id == DVFS_CPUCL0 || domain_id == DVFS_CPUCL1 || domain_id == DVFS_CPUCL2 || domain_id == DVFS_G3D) {
		if (acpm_build_cpupll_dvfs_table(ect, fuses, domain_id, is_evt1, &table) != 0)
			return -1;
	} else if (acpm_build_nonpll_dvfs_table(ect, fuses, domain_id, is_evt1, &table) != 0) {
		return -1;
	}

	if (domain_id == DVFS_CP) {
		if (builder->init_level == DVFS_UNSET)
			return -1;

		table.boot_level = builder->init_level;
	}
	if (arena_alloc(&cursor, domain.num_of_level * sizeof(*rate_volt), builder->capacity, &rate_volt_offset) != 0)
		return -1;

	rate_volt = (fvmap_rate_volt_t *)(arena + rate_volt_offset);

	for (index = 0; index < domain.num_of_level; ++index)
		rate_volt[index] = table.levels[index];

	for (index = 0; domain_id != DVFS_CP && index < domain.num_of_clock; ++index) {
		uint32_t sfr;
		uint32_t member_value;
		uint32_t pll_index;
		uint32_t sfr_class;

		if (ect_dvfs_domain_read_sfr(&domain, index, &sfr) != 0)
			return -1;

		sfr_class = sfr & 0x3800;
		member_value = sfr & 0xffff;

		if (domain_id == DVFS_CPUCL2 && index == 1) {
			uint32_t forced_value = member_value | 0x1000;

			sfr_class |= 0x1000;

			if (member_value == 0)
				member_value = forced_value;
		}

		if (sfr_class == 0) {
			uint32_t pll_offset;

			for (pll_index = 0; pll_index < sizeof(fvmap_plls) / sizeof(fvmap_plls[0]); ++pll_index) {
				if (fvmap_plls[pll_index].sfr == sfr)
					break;
			}

			if (pll_index == sizeof(fvmap_plls) / sizeof(fvmap_plls[0]) || build_pll_record(ect, &fvmap_plls[pll_index], arena, builder->capacity, &cursor, &pll_offset) != 0 || pll_offset > 0xffff)
				return -1;

			members[index] = (uint16_t)pll_offset;
			++header.num_of_pll;
		} else {
			uint32_t alias_address = sfr + APM_SFR_ALIAS;
			uint32_t current_block = alias_address >> 16;

			if (current_block != previous_block) {
				if (previous_block != 0) {
					++block_slot;
					if (block_slot >= 3)
						return -1;
				}

				header.block_addr[block_slot] = (uint16_t)current_block;
				previous_block = current_block;
			}

			members[index] = (uint16_t)(member_value | block_slot);

			if (sfr_class == 0x1000)
				++header.num_of_mux;

			else if (sfr_class == 0x1800 || sfr_class == 0x2000)
				++header.num_of_div;
		}
	}

	header.dvfs_type = (uint8_t)domain_id;
	header.num_of_lv = (uint8_t)domain.num_of_level;
	header.num_of_members = (uint8_t)domain.num_of_clock;
	header.init_lv = (uint8_t)table.boot_level;
	header.o_members = (uint16_t)member_offset;
	header.o_ratevolt = (uint16_t)rate_volt_offset;
	header.o_tables = (uint16_t)table_offset;
	((fvmap_header_t *)arena)[domain_id] = header;

	builder->used = cursor;
	builder->init_level = table.boot_level;

	if (domain_id == DVFS_MIF) {
		builder->mif_max_frequency_mhz = mif_max_frequency_mhz;
		builder->mif_max_level = mif_max_level;
		builder->mif_boot_level = mif_boot_level;
	}

	if (domain_id == DVFS_CPUCL2)
		builder->cpucl2_asv_group = table.voltage_group;

	++builder->next_domain;
	return 0;
}

int acpm_fvmap_finish(fvmap_builder_t *builder, uint8_t *trailer, uint32_t trailer_size)
{
	uint32_t *fields;

	if (builder == 0 || trailer == 0 || trailer_size < ACPM_TRAILER_SIZE || builder->next_domain != FVMAP_DOMAIN_COUNT || builder->mif_max_frequency_mhz == DVFS_UNSET || builder->cpucl2_asv_group == DVFS_UNSET || ((uintptr_t)trailer & 3) != 0)
			return -1;

	fields = (uint32_t *)trailer;
	fields[4] = builder->mif_max_frequency_mhz;
	trailer[0x1a] = (uint8_t)builder->cpucl2_asv_group;

	return 0;
}

int acpm_build_mif_fvmap(const ect_image_view_t *ect, const asv_fuses_t *fuses, int usb_boot, uint8_t *arena, uint32_t arena_size, uint32_t *used_size)
{
	fvmap_builder_t builder;

	if (used_size == 0 || acpm_fvmap_init(&builder, arena, arena_size) != 0 || acpm_fvmap_append(&builder, ect, fuses, usb_boot, 1) != 0)
		return -1;

	*used_size = builder.used;
	return 0;
}
