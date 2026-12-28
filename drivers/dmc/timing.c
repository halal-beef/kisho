#include <drivers/dmc/dmc_timing.h>
#include <drivers/ect/ect.h>

static int module_available(const ect_timing_set_t *set, uint32_t index)
{
	return set != 0 && index < set->module_count && set->module[index].entry.timing_parameter != 0;
}

static int select_stride(const ect_timing_entry_t **selected, ect_timing_entry_t *adjusted, uint32_t stride, uint32_t level)
{
	const ect_timing_entry_t *entry = *selected;
	uint64_t available = (uint64_t)entry->num_of_level * entry->num_of_timing_param;

	if (stride == 0 || ((uint64_t)level + 1) * stride > available)
		return -1;

	if (entry->num_of_timing_param != stride) {
		*adjusted = *entry;
		adjusted->num_of_timing_param = stride;
		adjusted->num_of_level = (uint32_t)(available / stride);
		*selected = adjusted;
	}

	return 0;
}

int dmc_select_timing_modules(const ect_timing_set_t *set, uint32_t target_level, uint32_t alternate_requested, dmc_timing_selection_t *selection)
{
	uint32_t timing_index;
	uint32_t phy_index;
	uint32_t mr_index;
	uint32_t alternate;

	if (set == 0 || selection == 0 || set->module_count != 14)
		return -1;

	for (timing_index = 0; timing_index < 14; ++timing_index)
		if (!module_available(set, timing_index))
			return -1;

	alternate = alternate_requested != 0 && target_level < set->module[DMC_ECT_MODULE_MC_TIMING_ALT].entry.num_of_level;
	timing_index = alternate ? DMC_ECT_MODULE_MC_TIMING_ALT : DMC_ECT_MODULE_MC_TIMING;
	phy_index = alternate ? DMC_ECT_MODULE_PHY_TIMING_ALT : DMC_ECT_MODULE_PHY_TIMING;
	mr_index = alternate ? DMC_ECT_MODULE_DRAM_MR_ALT : DMC_ECT_MODULE_DRAM_MR;

	if (target_level >= set->module[timing_index].entry.num_of_level || target_level >= set->module[phy_index].entry.num_of_level || target_level >= set->module[mr_index].entry.num_of_level || target_level >= set->module[DMC_ECT_MODULE_MC_REFRESH].entry.num_of_level)
		return -1;

	selection->mc_refresh = &set->module[DMC_ECT_MODULE_MC_REFRESH].entry;
	selection->mc_tz = &set->module[DMC_ECT_MODULE_MC_TZ].entry;
	selection->mc_timing = &set->module[timing_index].entry;
	selection->phy_timing = &set->module[phy_index].entry;
	selection->dram_mr = &set->module[mr_index].entry;
	selection->tmrs = &set->module[DMC_ECT_MODULE_TMRS].entry;
	selection->training_policy = &set->module[DMC_ECT_MODULE_TRAINING_POLICY].entry;
	selection->qos = &set->module[DMC_ECT_MODULE_QOS].entry;
	selection->voltage_margin = &set->module[DMC_ECT_MODULE_VOLTAGE_MARGIN].entry;
	selection->patterns = &set->module[DMC_ECT_MODULE_PATTERNS].entry;
	selection->training_levels = &set->module[DMC_ECT_MODULE_TRAINING_LEVELS].entry;

	if (select_stride(&selection->mc_timing, &selection->adjusted_mc, set->module[DMC_ECT_MODULE_MC_TIMING].entry.num_of_timing_param, target_level) != 0 || select_stride(&selection->phy_timing, &selection->adjusted_phy, set->module[DMC_ECT_MODULE_PHY_TIMING].entry.num_of_timing_param, target_level) != 0 || select_stride(&selection->dram_mr, &selection->adjusted_mr, (uint8_t)set->module[DMC_ECT_MODULE_DRAM_MR].entry.num_of_timing_param, target_level) != 0 || select_stride(&selection->mc_refresh, &selection->adjusted_refresh, 16, target_level) != 0)
			return -1;

	selection->ect_level_count = (uint8_t)set->module[DMC_ECT_MODULE_MC_TIMING].entry.num_of_level;
	selection->mr_count = (uint8_t)set->module[DMC_ECT_MODULE_DRAM_MR].entry.num_of_timing_param;
	selection->tmrs_level_count = selection->tmrs->num_of_level;
	selection->rank_mask = (uint32_t)((set->link_key >> 4) & 0xf);
	selection->alternate_selected = alternate;
	selection->ect_level = target_level;

	return 0;
}
