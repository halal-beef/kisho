#include <drivers/chipid/chipid.h>
#include <drivers/dmc/dmc_layout.h>
#include <drivers/dmc/dmc_timing.h>
#include <drivers/dmc/dmc_timing_state.h>
#include <drivers/ect/ect.h>
#include <core/memory.h>
#include <arch/mmio.h>
#include <drivers/pmu/pmu_regs.h>

int dmc_load_timing_state(const ect_image_view_t *ect, uint64_t key, ect_timing_set_t *set, uint64_t *config_key)
{
	ect_section_t section;
	ect_newtime_block_t block;
	ect_header_t header;
	dmc_retained_timing_module_t *modules = (void *)(uintptr_t)(DMC_CONTEXT_BASE + DMC_TIMING_MODULE_OFFSET);
	uint8_t *context = (void *)(uintptr_t)DMC_CONTEXT_BASE;
	uint32_t sizes[ECT_MAX_TIMING_MODULES];
	uint32_t cursor;
	uint32_t index;
	uint32_t revision;

	if (ect == 0 || set == 0 || config_key == 0)
		return -1;

	writeq(key, context + 0x38);

	if (ect_parse_header(ect, &header) != 0 || ect_find_section(ect, "NEWTIME", &section) != 0 || ect_open_newtime(ect, &section, &block) != 0 || ect_resolve_timing_set(&block, key, set) != 0)
		return -1;

	cursor = DMC_TIMING_MODULE_OFFSET + set->module_count * sizeof(*modules);

	for (index = 0; index < set->module_count; ++index) {
		const ect_timing_entry_t *entry = &set->module[index].entry;
		uint64_t bytes = (uint64_t)entry->num_of_level * entry->num_of_timing_param * 4;

		if (bytes > DMC_TIMING_ARENA_SIZE - cursor)
			return -1;

		sizes[index] = (uint32_t)bytes;
		cursor += sizes[index];
	}

	writeq(key, context);
	writel(header.version, context + 8);
	writel(block.version_code, context + 12);
	writeq((uint64_t)(uintptr_t)modules, context + 0x20);
	cursor = DMC_TIMING_MODULE_OFFSET + set->module_count * sizeof(*modules);

	for (index = 0; index < set->module_count; ++index) {
		ect_timing_entry_t *entry = &set->module[index].entry;

		modules[index].key = (uint32_t)set->module[index].key;
		modules[index].offset = cursor;
		modules[index].num_of_timing_param = entry->num_of_timing_param;
		modules[index].num_of_level = entry->num_of_level;
		memcpy(context + cursor, entry->timing_parameter, sizes[index]);
		entry->timing_parameter = context + cursor;
		cursor += sizes[index];
	}

	writel(cursor, context + 0x10);
	revision = chipid_main_rev();
	*config_key = (key & ~(((uint64_t)0xf) << 48)) | ((uint64_t)revision << 48);

	return 0;
}

int dmc_prepare_timing_state(const ect_timing_set_t *set, uint32_t boot_level, uint32_t alternate_requested, uint32_t reset_status, dmc_timing_selection_t *selection, uint64_t *config_key)
{
	uint32_t calibration;
	uint32_t revision;
	uint32_t subrevision;
	uint32_t wck_sync;
	uint8_t *scheduler;

	if (set == 0 || selection == 0 || config_key == 0)
		return -1;

	calibration = readl(PMU_BASE + 0x9b0);

	if ((calibration & 0xffff0000) == 0xfeed0000 && (reset_status & 0x20000000) != 0)
		return -2;

	if (dmc_select_timing_modules(set, boot_level, alternate_requested, selection) != 0)
		return -1;

	revision = chipid_main_rev();
	*config_key = (set->link_key & ~(((uint64_t)0xf) << 48)) | ((uint64_t)revision << 48);
	subrevision = chipid_sub_rev();

	if (subrevision == 0 && revision == 1) {
		if (ect_timing_entry_read32(selection->mc_timing, boot_level, 28, &wck_sync) != 0 || selection->phy_timing->num_of_timing_param < 14)
			return -1;

		if ((wck_sync & 0x10000000) == 0) {
			scheduler = (uint8_t *)(uintptr_t)selection->phy_timing->timing_parameter + boot_level * selection->phy_timing->num_of_timing_param * 4 + 0x36;
			*scheduler &= 0xfd;
		}
	}

	return 0;
}
