#include <drivers/acpm/acpm_mailbox.h>
#include <drivers/chipid/chipid.h>
#include <drivers/clock/clock.h>
#include <drivers/dmc/dmc_diagnostics.h>
#include <drivers/dmc/dmc_dram.h>
#include <drivers/dmc/dmc_layout.h>
#include <drivers/dmc/dmc_log.h>
#include <drivers/dmc/dmc_mc.h>
#include <drivers/dmc/dmc_mc_regs.h>
#include <drivers/dmc/dmc_phy.h>
#include <drivers/dmc/dmc_phy_regs.h>
#include <drivers/dmc/dmc_poll.h>
#include <drivers/dmc/dmc_postset.h>
#include <drivers/dmc/dmc_timing.h>
#include <drivers/dmc/dmc_timing_state.h>
#include <drivers/dmc/dmc_training.h>
#include <drivers/dmc/dmc_vref_algo.h>
#include <drivers/ect/ect.h>
#include <drivers/mct/mct.h>
#include <core/memory.h>
#include <arch/mmio.h>
#include <drivers/dmc/retention.h>

static int select_training_level(const dmc_training_config_t *config, uint32_t level)
{
	return dmc_prepare_timing_state(config->timings, level, readl(DMC_CONTEXT_BASE + 0x58), config->reset_status, config->selection, config->ect_key);
}

int dmc_training_with_modified_rows(uint32_t training_type, uint8_t *mc_timing, uint8_t *mc_backup_source, uint32_t mc_size, uint8_t *phy_timing, uint8_t *phy_backup_source, uint32_t phy_size, uint8_t *dram_mr, uint32_t mr_count, uint64_t ect_key, dmc_training_row_action_t action, void *context)
{
	uint8_t mc_backup[0x90];
	uint8_t phy_backup[0x40];
	uint8_t mr_backup[0x7c];
	uint32_t mr_size;
	int status;

	if (mc_timing == 0 || mc_backup_source == 0 || phy_timing == 0 || phy_backup_source == 0 || action == 0 || mc_size < sizeof(mc_backup) || phy_size < sizeof(phy_backup) || mr_count > sizeof(mr_backup) / 4 || (mr_count != 0 && dram_mr == 0))
		return -1;

	mr_size = mr_count * 4;
	memcpy(mc_backup, mc_backup_source, sizeof(mc_backup));
	memcpy(phy_backup, phy_backup_source, sizeof(phy_backup));

	if (mr_size != 0)
		memcpy(mr_backup, dram_mr, mr_size);

	if (dmc_phy_apply_training_timing(training_type, mc_timing, phy_timing, dram_mr, mr_count, ect_key) != 0)
		status = -1;
	else
		status = action(context);

	memcpy(mc_backup_source, mc_backup, sizeof(mc_backup));
	memcpy(phy_backup_source, phy_backup, sizeof(phy_backup));

	if (mr_size != 0)
		memcpy(dram_mr, mr_backup, mr_size);

	return status;
}

typedef struct {
	const dmc_training_config_t *config;
	dmc_timing_selection_t *selection;
	uint32_t target_level;
	uint32_t alternate_requested;
} dmc_training_dfs_action_t;

static int dmc_training_dfs_action(void *context)
{
	const dmc_training_dfs_action_t *action = context;
	const dmc_timing_selection_t *selection = action->selection;
	uintptr_t mdll = DMC_PHY_CH0_BASE + DMC_PHY_MDLL_CON0_OFFSET;
	uint32_t saved_mdll = readl(mdll);
	uint32_t mr18;
	int status;

	if (dmc_phy_clkm_cg_enable(4, 0) != 0)
		return -1;

	status = acpm_mif_set_frequency(action->target_level, 0);

	if (status == 0) {
		dmc_timing_selection_t selected;

		status = dmc_prepare_timing_state(action->config->timings, action->target_level, action->alternate_requested, action->config->reset_status, &selected, action->config->ect_key);

		if (status == 0) {
			memcpy(action->selection, &selected, sizeof(selected));
		}
	}

	if (status == 0) {
		mr18 = dmc_dram_lookup_mr(selection, 0x12);

		if (mr18 == 0xffffffff)
			status = -1;
		else if ((mr18 & 0x10) != 0)
			status = dmc_mc_command_wck2ck_sync(4, 3, selection->rank_mask);
	}

	if (dmc_phy_clkm_cg_enable(4, (int)((saved_mdll >> 23) & 1)) != 0 && status == 0)
		status = -1;

	return status;
}

int dmc_training_dfs_with_modified_ect(const dmc_training_config_t *config, uint32_t training_type, uint32_t target_level, uint32_t alternate_requested)
{
	dmc_timing_selection_t target;
	dmc_training_dfs_action_t action;
	uint8_t *mc;
	uint8_t *mc_backup;
	uint8_t *phy;
	uint8_t *phy_backup;
	uintptr_t source;
	uint8_t *mr;
	uint32_t mr_count;
	uint32_t mc_stride;
	uint32_t phy_stride;

	if (config == 0 || config->timings == 0 || config->selection == 0 || config->phy == 0 || config->ect_key == 0 || dmc_prepare_timing_state(config->timings, target_level, alternate_requested, config->reset_status, &target, config->ect_key) != 0)
		return -1;

	mc_stride = target.mc_timing->num_of_timing_param * 4;
	phy_stride = target.phy_timing->num_of_timing_param * 4;
	mr_count = target.mr_count;

	if (mc_stride < 0x70 || phy_stride < 0x3c || mr_count > 31)
		return -1;

	mc = (uint8_t *)(uintptr_t)target.mc_timing->timing_parameter + target_level * mc_stride;
	mc_backup = (uint8_t *)(uintptr_t)target.mc_timing->timing_parameter + target_level * 0x90;
	phy = (uint8_t *)(uintptr_t)target.phy_timing->timing_parameter + target_level * phy_stride;
	phy_backup = (uint8_t *)(uintptr_t)target.phy_timing->timing_parameter + target_level * 0x40;

	if ((uintptr_t)mc < DMC_CONTEXT_BASE || (uintptr_t)mc + 0x90 > DMC_CONTEXT_BASE + DMC_TIMING_ARENA_SIZE || (uintptr_t)mc_backup < DMC_CONTEXT_BASE || (uintptr_t)mc_backup + 0x90 > DMC_CONTEXT_BASE + DMC_TIMING_ARENA_SIZE || (uintptr_t)phy < DMC_CONTEXT_BASE || (uintptr_t)phy + 0x40 > DMC_CONTEXT_BASE + DMC_TIMING_ARENA_SIZE || (uintptr_t)phy_backup < DMC_CONTEXT_BASE || (uintptr_t)phy_backup + 0x40 > DMC_CONTEXT_BASE + DMC_TIMING_ARENA_SIZE)
		return -1;

	mr = (uint8_t *)(uintptr_t)target.dram_mr->timing_parameter + target_level * mr_count * 4;
	action.config = config;
	action.selection = &target;
	action.target_level = target_level;
	action.alternate_requested = alternate_requested;

	if (dmc_training_with_modified_rows(training_type, mc, mc_backup, 0x90, phy, phy_backup, 0x40, mr, mr_count, *config->ect_key, dmc_training_dfs_action, &action) != 0)
		return -1;

	memcpy(config->selection, &target, sizeof(target));
	source = (uintptr_t)target.phy_timing->timing_parameter + target_level * target.phy_timing->num_of_timing_param * 4;

	if (source < DMC_CONTEXT_BASE || source + sizeof(*config->phy) > DMC_CONTEXT_BASE + DMC_TIMING_ARENA_SIZE)
		return -1;

	memcpy(config->phy, (const void *)source, sizeof(*config->phy));

	return 0;
}

static int training_io_key(const dmc_training_config_t *config, uint32_t type, uint32_t level, uint32_t *key)
{
	uint32_t policy;
	uint32_t selected;
	uint32_t minimum = readl(DMC_CONTEXT_BASE + 0x9c);

	if (ect_timing_entry_read_flat32(config->selection->training_levels, level * 2 + type, &policy) != 0)
		return -1;

	policy &= 255;
	selected = (policy & 0xf0) == 0x10 ? policy & 15 : level;

	if ((policy & 0xf0) == 0x20)
		selected = minimum;
	else if (selected < minimum)
		dmc_error_halt(0x1b, config->diagnostics);

	if (select_training_level(config, selected) != 0)
		return -1;

	if (type == 0) {
		uint32_t words[3];

		if (ect_timing_entry_read32(config->selection->phy_timing, selected, 2, &words[0]) != 0 || ect_timing_entry_read32(config->selection->phy_timing, selected, 3, &words[1]) != 0 || ect_timing_entry_read32(config->selection->phy_timing, selected, 4, &words[2]) != 0)
			return -1;

		*key = ((words[0] >> 31) & 1) | (((words[0] >> 30) & 1) << 1) | (((words[1] >> 3) & 7) << 2) | ((words[1] & 7) << 5) |
		       (((words[1] >> 9) & 7) << 8) | (((words[1] >> 6) & 7) << 11) | (((words[2] >> 16) & 7) << 14) |
		       (((words[2] >> 19) & 7) << 17);
	} else {
		*key = (dmc_dram_lookup_mr(config->selection, 11) & 7) << 20;
		*key |= (dmc_dram_lookup_mr(config->selection, 3) & 7) << 23;
		*key |= (dmc_dram_lookup_mr(config->selection, 17) & 7) << 26;
	}

	if (level != selected && select_training_level(config, level) != 0)
		return -1;

	return 0;
}

static int training_vref_slot(const dmc_training_config_t *config, uint32_t type, uint32_t level)
{
	uint32_t key;
	uint32_t slot;

	if (training_io_key(config, type, level, &key) != 0)
		return -1;

	for (slot = 0; slot < 5; ++slot)
		if (readl(DMC_PHY_TRAINING_BASE + 0x7f0 + slot * 0x30) == key)
			return (int)slot;

	return -1;
}

int dmc_training_restore_cached(const dmc_training_config_t *config, uint32_t from_sram)
{
	volatile uint8_t *context = (void *)(uintptr_t)DMC_CONTEXT_BASE;
	uint32_t channel;
	int slot;

	if (config->policy->enable_wr_cycle_trn != 0)
		writel(1, context + 0x98);

	writel(readl(context + 0x48) + 1, context + 0x48);

	if (from_sram == 0 && dmc_training_load_result(config) != 0)
		return -1;

	writel(from_sram == 0 ? 1 : 0, context + 0x40);

	if (dmc_phy_restore_training(4, 2, config->boot_level, (void *)(uintptr_t)DMC_PHY_TRAINING_BASE, config->policy, config->phy, readl(context + 0x98)) != 0)
		return -1;

	clock_top_dmc_pll_set(1);

	if ((dmc_dram_lookup_mr(config->selection, 18) & 0x10) != 0)
		dmc_mc_command_wck2ck_sync(4, 3, config->selection->rank_mask);

	if (config->policy->enable_memory_vref_trn != 0) {
		slot = training_vref_slot(config, 1, config->boot_level);

		if (slot >= 0)
			for (channel = 0; channel < 4; ++channel) {
				const uint8_t *record = (const void *)(uintptr_t)(DMC_PHY_TRAINING_BASE + channel * DMC_PHY_TRAINING_SIZE + 0x7e0 +
								       (uint32_t)slot * 0x30);
				uint32_t rank;

				for (rank = 0; rank < config->selection->rank_mask; ++rank)
					if (rank < 2 && readl(record) != 0 && readl(record + 8) != 0) {
						uint32_t vref = record[0x18 + rank * 12];

						dmc_mc_command_mode_write(channel, rank + 1, 14, vref);
						dmc_mc_command_mode_write(channel, rank + 1, 15, vref);
					}
			}
	}

	if (config->policy->enable_soc_vref_trn != 0) {
		slot = training_vref_slot(config, 0, config->boot_level);

		if (slot >= 0)
			for (channel = 0; channel < 4; ++channel) {
				const uint8_t *record = (const void *)(uintptr_t)(DMC_PHY_TRAINING_BASE + channel * DMC_PHY_TRAINING_SIZE + 0x7e0 +
								       (uint32_t)slot * 0x30);
				uintptr_t base = DMC_PHY_CH0_BASE + channel * 0x100000;
				uint32_t vref = record[0x18];
				uint32_t value;

				if (readl(record) == 0 || readl(record + 8) == 0)
					continue;

				if (config->selection->rank_mask == 3)
					vref = (vref + record[0x24]) / 2;

				vref &= 0x3f;
				value = readl(base + 0xd4);
				writel((value & 0xfffff) | (vref << 20) | (vref << 26), base + 0xd4);
				value = readl(base + 0x3ec);
				writel((value & 0xffffc0c0) | vref | (vref << 8), base + 0x3ec);
			}
	}

	if (config->policy->enable_dca_trn != 0)
		dmc_training_apply_dca_all(config);

	return dmc_phy_read_parameters(config->selection, config->phy, config->policy);
}

int dmc_training_get_vref_info(const dmc_training_config_t *config)
{
	uint32_t count = 0;
	uint32_t type;
	uint32_t level;

	if (config == 0 || config->timings == 0 || config->selection == 0 || config->phy == 0 || config->policy == 0 || config->ect_key == 0 || config->diagnostics == 0 || config->max_level >= 12 || config->boot_level >= 12)
		return -1;

	for (type = 0; type < 2; ++type) {
		for (level = config->max_level; level < 12; ++level) {
			uint32_t key;
			uint32_t existing;
			uint32_t found = 0;
			uint32_t mask = type == 0 ? 0xfffff : 0x1ff00000;
			uint32_t channel;
			uint32_t policy;

			if (training_io_key(config, type, level, &key) != 0)
				return -1;

			for (existing = 0; existing <= count; ++existing) {
				volatile uint32_t *stored = (void *)(uintptr_t)(DMC_PHY_TRAINING_BASE + 0x7f0 + existing * 0x30);

				if ((*stored & mask) == (key & mask))
					found = 1;
			}

			if (found != 0)
				continue;

			if (ect_timing_entry_read_flat32(config->selection->training_levels, level * 2 + type, &policy) != 0)
				return -1;

			for (channel = 0; channel < 4; ++channel) {
				volatile uint32_t *record =
					(void *)(uintptr_t)(DMC_PHY_TRAINING_BASE + channel * DMC_PHY_TRAINING_SIZE + 0x7e0 + count * 0x30);

				record[0] = (policy & 0xf0) == 0x30 ? 0 : 1;
				record[1] = level;
				record[3] = type;
				record[4] = key;
			}

			if (count > 4) {
				dmc_error_halt(0x1b, config->diagnostics);
				return -1;
			}

			++count;
		}
	}

	if (select_training_level(config, config->boot_level) != 0)
		return -1;

	return dmc_phy_read_parameters(config->selection, config->phy, config->policy);
}

int64_t dmc_training_status_check(const dmc_training_config_t *config, uint32_t channel, uint32_t rank, uint32_t training_type, uint32_t boot_step, uint32_t timing_set)
{
	uint32_t first;
	uint32_t last;
	uint32_t current;
	uint64_t status = 0;

	if (config == 0 || config->diagnostics == 0 || config->diagnostics->log == 0 || channel > 4 || rank > 1 || (training_type != 2 && training_type != 4) || timing_set > 1)
		return -1;

	first = channel == 4 ? 0 : channel;
	last = channel == 4 ? 3 : channel;

	for (current = first; current <= last; ++current) {
		uintptr_t base = DMC_PHY_CH0_BASE + (uintptr_t)current * 0x100000;
		uint32_t failure = readl(base + 0xe8);
		uint32_t failure_high = readl(base + 0xec);

		status = failure | ((uint64_t)failure_high << 32);

		if (status != 0) {
			dmc_training_log_add(config->diagnostics->log, training_type, (uint8_t)current, (uint8_t)rank, boot_step, timing_set);
		}
	}

	return (int64_t)status;
}

int64_t dmc_training_run_read_pattern(const dmc_training_config_t *config, uint32_t channel, uint32_t rank, uint32_t boot_step, uint32_t timing_set, uint32_t status_mode)
{
	static const uint8_t pattern[4] = { 0xaa, 0x55, 0xaa, 0xaa };
	uint8_t *retained_pattern;
	uint32_t control;
	int64_t status;

	if (config == 0 || config->selection == 0 || config->diagnostics == 0 || config->diagnostics->log == 0 || channel >= 4 || rank > 2 || timing_set > 1 || ect_timing_entry_read32(config->selection->phy_timing, config->selection->ect_level, 0, &control) != 0)
		return -1;

	retained_pattern = (void *)(uintptr_t)(DMC_PHY_TRAINING_BASE + channel * DMC_PHY_TRAINING_SIZE + 0x8d0);
	memcpy(retained_pattern, pattern, sizeof(pattern));

	if (dmc_phy_set_read_training_pattern(channel, retained_pattern, retained_pattern + 2) != 0)
		return -1;

	if (rank == 2) {
		rank = 0;
		dmc_error_halt(0x1b, config->diagnostics);
	}

	if (dmc_training_set_dq_training(config, 2, timing_set) != 0)
		return -1;

	if (rank == 1 && (control & 0x400) == 0)
		return 0;

	status = dmc_phy_run_training(channel, rank + 1, 2, config->selection->rank_mask);

	if (status == 0) {
		if (status_mode == 0)
			status = dmc_training_status_check(config, channel, rank, 2, boot_step, timing_set);
		else
			status = dmc_training_poll_status(config, channel, rank, 2);
	}

	if (dmc_training_set_dq_training(config, 0, timing_set) != 0 && status == 0)
		status = -1;

	return status;
}

static int64_t training_run_write(const dmc_training_config_t *config, uint32_t channel, uint32_t rank, uint32_t boot_step, uint32_t timing_set, uint32_t status_mode)
{
	uint32_t control;
	int64_t status;

	if (config == 0 || config->selection == 0 || config->diagnostics == 0 || config->diagnostics->log == 0 || channel > 4 || rank > 2 || timing_set > 1 || status_mode > 1 || ect_timing_entry_read32(config->selection->phy_timing, config->selection->ect_level, 0, &control) != 0)
		return -1;

	if (rank == 2) {
		rank = 0;
		dmc_error_halt(0x1b, config->diagnostics);
	}

	if (dmc_training_set_dq_training(config, 4, timing_set) != 0)
		return -1;

	if (rank == 1 && (control & 0x800) == 0)
		return 0;

	status = dmc_phy_run_training(channel, rank + 1, 4, config->selection->rank_mask);

	if (status == 0) {
		if (status_mode == 0)
			status = dmc_training_status_check(config, channel, rank, 4, boot_step, timing_set);
		else
			status = dmc_training_poll_status(config, channel, rank, 4);
	}

	if (dmc_training_set_dq_training(config, 0, timing_set) != 0 && status == 0)
		status = -1;

	return status;
}

int64_t dmc_training_run_write_pattern(const dmc_training_config_t *config, uint32_t channel, uint32_t rank, uint32_t boot_step, uint32_t timing_set, uint32_t status_mode)
{
	static const uint8_t pattern[32] = { 0x55, 0xaa, 0x55, 0xaa, 0x55, 0xaa,
					     0x55, 0xaa, 0xaa, 0x55, 0xaa, 0x55,
					     0xaa, 0x55, 0xaa, 0x55, 0,	   1,
					     0,	   1,	 0,    1,    0,	   1,
					     1,	   0,	 1,    0,    1,	   0,
					     1,	   0 };
	uint8_t *retained_pattern;

	if (config == 0 || channel >= 4)
		return -1;

	retained_pattern = (void *)(uintptr_t)(DMC_PHY_TRAINING_BASE + channel * DMC_PHY_TRAINING_SIZE + 0x8d4);
	memcpy(retained_pattern, pattern, sizeof(pattern));

	if (dmc_phy_set_write_training_pattern(channel, retained_pattern, retained_pattern + 16) != 0)
		return -1;

	return training_run_write(config, channel, rank, boot_step, timing_set, status_mode);
}

static void *training_partition(const dmc_training_config_t *config, const char *name, uint32_t size)
{
	uint8_t *header = (void *)DMC_TRAINING_CACHE_BASE;
	uint32_t count = readl(header + 0x24);
	uint32_t address = readl(header + 0x20);
	uint32_t index;
	uint8_t *partition;

	for (index = 0; index < count; ++index) {
		const uint8_t *existing = header + 0x28 + index * 0x18;
		uint32_t character = 0;

		while (character < 16 && existing[character] == (uint8_t)name[character]) {
			if (name[character] == 0) {
				dmc_error_halt(0x1b, config->diagnostics);
				break;
			}

			++character;
		}
	}

	partition = header + 0x28 + count * 0x18;
	memset(partition, 0, 16);

	for (index = 0; index < 16 && name[index] != 0; ++index)
		partition[index] = (uint8_t)name[index];

	writel(address, partition + 0x10);
	writel(size, partition + 0x14);
	writel(address + size, header + 0x20);
	writel(count + 1, header + 0x24);

	if (address + size > 0x156fdfdf)
		dmc_error_halt(0x1b, config->diagnostics);

	if (count + 1 > 15)
		dmc_error_halt(0x1b, config->diagnostics);

	return (void *)(uintptr_t)address;
}

int dmc_training_store_data(const dmc_training_config_t *config, const char *name, const void *data, uint32_t size)
{
	uint8_t *header = (void *)DMC_TRAINING_CACHE_BASE;
	uint8_t *context = (void *)(uintptr_t)DMC_CONTEXT_BASE;

	if (config == 0 || config->policy == 0 || config->selection == 0 || name == 0 || data == 0)
		return -1;

	if (config->policy->enable_storage_saving == 0)
		return 0;

	if (readl(header + 0x1c) != 0xfeedbeef) {
		uint32_t control;

		if (ect_timing_entry_read32(config->selection->phy_timing, config->selection->ect_level, 0, &control) != 0)
			return -1;

		dmc_training_cache_erase_header();
		writeq(readq(context), header);
		writel(chipid_unique_low(), header + 8);
		writel(chipid_unique_high(), header + 12);
		writel(readl(context + 0x28), header + 16);
		writel(readl(context + 0x2c), header + 20);
		writel(control >> 20, header + 24);
		writel(0xfeedbeef, header + 28);
		writel(DMC_TRAINING_CACHE_BASE, header + 32);
		writel(0, header + 36);
		training_partition(config, "header", 0x190);
	}

	memcpy(training_partition(config, name, size), data, size);

	return 0;
}

static int training_apply_intersection(const dmc_training_config_t *config, uint32_t channel, uint32_t rank, const uint8_t *intersection, uint32_t type)
{
	uintptr_t base = DMC_PHY_CH0_BASE + channel * 0x100000;
	uint8_t *training = (void *)(uintptr_t)(DMC_PHY_TRAINING_BASE + channel * DMC_PHY_TRAINING_SIZE);
	uint8_t *read_data = training + (type == 0 ? 0x2c + rank * 0x50 : 0xcc + rank * 0x64);
	uint32_t left_offset = type == 0 ? 0x24 : 0x28;
	uint32_t sample;
	uint32_t value;

	for (sample = 0; sample < 2; ++sample) {
		uint32_t lane;

		for (lane = 0; lane < 9; ++lane) {
			uint32_t offset = sample * 2 + lane * 4;
			uint16_t left = readw(intersection + 0x24 + offset);
			uint16_t right = readw(intersection + offset);
			uint16_t center = (uint16_t)(left + ((int32_t)right - (int32_t)left) / 2);

			writew(left, read_data + left_offset + offset);
			writew(center, read_data + offset);

			if (type == 0 && (lane == 0 || center < readw(read_data + 0x48 + sample * 2))) {
				writew(left, read_data + 0x4c + sample * 2);
				writew(center, read_data + 0x48 + sample * 2);
			}
		}
	}

	value = readl(base + 4);
	writel(value | (type == 0 ? 8 : 0x20), base + 4);
	value = readl(base + 0x10);
	writel(value | (type == 0 ? 0x100 : 0x200), base + 0x10);

	if (type == 0 && dmc_phy_restore_read_code(channel, rank, config->max_level, training, (const void *)(uintptr_t)DMC_PHY_TRAINING_BASE, config->policy, readl(DMC_CONTEXT_BASE + 0x98)) != 0)
		return -1;

	if (type == 1 && dmc_phy_restore_write_code(channel, rank, config->max_level, training, (const void *)(uintptr_t)DMC_PHY_TRAINING_BASE, config->policy, readl(DMC_CONTEXT_BASE + 0x98)) != 0)
		return -1;

	value = readl(base + 0x10);
	writel(value & ~(type == 0 ? 0x100 : 0x200), base + 0x10);

	return dmc_phy_dll_resync(channel);
}

static int training_point(const dmc_training_config_t *config, uint32_t channel, uint32_t rank, uint32_t step, uint8_t *sweep_data, uint32_t type, uint32_t status_mode)
{
	volatile uint32_t *context = (void *)(uintptr_t)DMC_CONTEXT_BASE;
	uint8_t pattern_run[0x6c];
	uint8_t intersection[0x6c];
	int64_t status;

	memset(intersection, 0, sizeof(intersection));
	memset(pattern_run, 0, sizeof(pattern_run));

	if (type == 1)
		status = dmc_training_run_write_pattern(config, channel, rank, context[0x48 / 4], context[0x90 / 4], status_mode);
	else
		status = dmc_training_run_read_pattern(config, channel, rank, context[0x48 / 4], context[0x90 / 4], status_mode);

	if (status == 0) {
		uint8_t *training_data = (void *)(uintptr_t)(DMC_PHY_TRAINING_BASE + channel * DMC_PHY_TRAINING_SIZE);

		if (type == 0)
			dmc_phy_capture_read_deskew(channel, rank, pattern_run, training_data, config->policy, config->phy);
		else
			dmc_phy_capture_write_deskew(channel, rank, pattern_run, training_data, config->policy, config->phy);
	}

	if ((int32_t)status != 0)
		return (int32_t)status;

	dmc_vref_find_window_intersection(pattern_run, intersection, 1);

	if (sweep_data == 0)
		return training_apply_intersection(config, channel, rank, intersection, type);

	dmc_vref_fill_window(channel, rank, step, (int32_t)config->policy->vref_trn_save_dq, sweep_data, intersection);

	return 0;
}

static int training_option(const dmc_training_config_t *config, uint32_t type, uint32_t enable)
{
	uint32_t bank;
	uint32_t mr16;

	if (type == 0)
		return dmc_phy_set_cal_vtc_en(4, enable);

	bank = readl(DMC_CONTEXT_BASE + 0x90) & 3;
	mr16 = dmc_dram_lookup_mr(config->selection, 0x10);

	return dmc_mc_command_mode_write(4, config->selection->rank_mask, 0x10, (mr16 & 0xb0) | bank | (bank << 2) | ((enable & 1) << 6));
}

static int training_record(const dmc_training_config_t *config, uint32_t record_index, uint32_t type)
{
	volatile uint32_t *context = (void *)(uintptr_t)DMC_CONTEXT_BASE;
	uint8_t sweep_data[0x407e];
	char name[16] = "vref_soc_lv";
	uint32_t level;
	uint8_t info[0x10];
	uint32_t steps = type == 0 ? 32 : 61;
	uint32_t control;
	uint32_t rank_count;
	uint32_t channel;

	memset(info, 0, sizeof(info));
	info[0] = (uint8_t)type;
	info[0xc] = (uint8_t)steps;

	if (ect_timing_entry_read32(config->selection->phy_timing, config->selection->ect_level, 0, &control) != 0)
		return -1;

	rank_count = config->selection->rank_mask == 3 && (control & (type == 0 ? 0x400 : 0x800)) != 0 ? 2 : 1;

	if (training_option(config, type, 1) != 0)
		return -1;

	memset(sweep_data, 0, sizeof(sweep_data));

	for (channel = 0; channel < 4; ++channel) {
		uint32_t rank;
		uint8_t *record = (void *)(uintptr_t)(DMC_PHY_TRAINING_BASE + channel * DMC_PHY_TRAINING_SIZE + 0x7e0 + record_index * 0x30);
		dmc_vref_rank_result_t *results = (void *)(record + 0x18);

		for (rank = 0; rank < rank_count; ++rank) {
			uint32_t step;

			for (step = 0; step < steps; ++step) {
				sweep_data[step * 0x82] = (uint8_t)(step * 2);

				if (type == 0) {
					if (dmc_phy_set_vref(channel, step * 2, context[0x90 / 4]) != 0)
						return -1;
				} else {
					dmc_mc_command_mode_write(channel, rank == 0 ? 1 : 2, 0x0e, step * 2);
					dmc_mc_command_mode_write(channel, rank == 0 ? 1 : 2, 0x0f, step * 2);
				}

				mct_udelay(1);

				if (training_point(config, channel, rank, step, sweep_data, type, 0) != 0)
					sweep_data[(channel * 2 + rank) * 0x10 + step * 0x82 + 2] = 1;
			}
		}

		if (dmc_vref_cal_average(channel, rank_count, sweep_data, info, results) != 0)
			return -1;

		if (dmc_vref_find_best(channel, rank_count, config->selection->rank_mask, sweep_data, info, results) != 0)
			dmc_error_halt(type == 0 ? 0x14 : 0x17, config->diagnostics);

		writel(1, record + 8);
	}

	level = config->selection->ect_level;

	if (type == 1) {
		name[5] = 'm';
		name[6] = 'e';
		name[7] = 'm';
	}

	if (level >= 10) {
		name[11] = '1';
		name[12] = (char)('0' + level - 10);
	} else {
		name[11] = (char)('0' + level);
	}

	if (dmc_training_store_data(config, name, sweep_data, sizeof(sweep_data)) != 0)
		return -1;

	return training_option(config, type, 0);
}

static int training_apply_dca(const dmc_training_config_t *config, uint32_t type, uint32_t status_mode)
{
	uint32_t channel;
	uint32_t ranks = config->selection->rank_mask == 3 ? 2 : 1;

	for (channel = 0; channel < 4; ++channel) {
		uint32_t rank;

		for (rank = 0; rank < ranks; ++rank) {
			int status = training_point(config, channel, rank, 0, 0, type, status_mode);

			if (status != 0)
				return status;
		}
	}

	return 0;
}

static int training_advanced(const dmc_training_config_t *config, uint32_t max_level, uint32_t type)
{
	volatile uint32_t *context = (void *)(uintptr_t)DMC_CONTEXT_BASE;
	volatile uint8_t *records = (void *)(uintptr_t)(DMC_PHY_TRAINING_BASE + 0x7e0);
	uint32_t record_index;
	uint32_t saved_fsbst;

	if (config == 0 || config->phy == 0 || max_level >= 12)
		return -1;

	++context[0x48 / 4];
	saved_fsbst = dmc_phy_set_fsbst(4, 0);

	for (record_index = 0; record_index < 5; ++record_index) {
		volatile uint8_t *record = records + record_index * 0x30;

		if (record[0] == 1 && readl(record + 0x0c) == type) {
			if (dmc_training_dfs_with_modified_ect(config, 1, readl(record + 4), readl(DMC_CONTEXT_BASE + 0x58)) != 0)
				return -1;

			if (training_record(config, record_index, type) != 0)
				return -1;
		}
	}

	if (dmc_training_dfs_with_modified_ect(config, 0, max_level, readl(DMC_CONTEXT_BASE + 0x58)) != 0)
		return -1;

	training_apply_dca(config, type, 1);
	dmc_phy_set_fsbst(4, saved_fsbst);

	return 0;
}

int dmc_training_start_advanced_read(const dmc_training_config_t *config, uint32_t max_level)
{
	if (dmc_training_get_vref_info(config) != 0)
		return -1;

	return training_advanced(config, max_level, 0);
}

int dmc_training_start_advanced_write(const dmc_training_config_t *config, uint32_t max_level)
{
	return training_advanced(config, max_level, 1);
}

__attribute__((noinline)) int dmc_training_save_base(const dmc_training_config_t *config)
{
	volatile uint32_t *context = (void *)(uintptr_t)DMC_CONTEXT_BASE;

	if (config->policy->enable_dca_trn != 0 && (dmc_dram_lookup_mr(config->selection, 0x12) & 8) != 0) {
		++context[0x48 / 4];

		if (dmc_training_dca(config) != 0)
			return -1;

		training_apply_dca(config, 0, 1);
		training_apply_dca(config, 1, 1);
	}

	dmc_phy_set_offset(4, 2, 2, 0);
	dmc_phy_dll_resync(4);

	if (dmc_phy_save_training(4, 2, 0x1f, 15, config->max_level, (void *)(uintptr_t)DMC_PHY_TRAINING_BASE, config->policy, config->phy) != 0)
		return -1;

	return dmc_phy_restore_training(4, 2, config->max_level, (void *)(uintptr_t)DMC_PHY_TRAINING_BASE, config->policy, config->phy, context[0x98 / 4]);
}

static void training_frequency_error(const dmc_training_config_t *config, int64_t status, uint32_t error)
{
	uintptr_t base = DMC_PHY_CH0_BASE;

	if ((((readl(base + 0xb8) >> 30) == 1 && (readl(base + 0xbc) >> 20) > 0x640) || ((readl(base + 0xb8) >> 30) == 2 && (readl(base + 0xc0) >> 20) > 0x640)) && status != 0)
		dmc_error_halt(error, config->diagnostics);
}

__attribute__((noinline)) int dmc_training_all_level_read(const dmc_training_config_t *config)
{
	uint8_t backup[0x280];
	uint8_t *training_base = (void *)(uintptr_t)DMC_PHY_TRAINING_BASE;
	uint32_t saved_disable;
	uint32_t channel;
	uint32_t level;

	memset(backup, 0, sizeof(backup));

	for (channel = 0; channel < 4; ++channel)
		memcpy(backup + channel * 0xa0, training_base + channel * DMC_PHY_TRAINING_SIZE + 0x2c, 0xa0);

	saved_disable = dmc_phy_per_dvfs_train_disable(4, 0);
	dmc_phy_set_offset(4, 2, 2, 15);
	dmc_phy_dll_resync(4);

	for (level = config->max_level; level < 12; ++level) {
		int64_t status;

		if (dmc_training_dfs_with_modified_ect(config, 2, level, readl(DMC_CONTEXT_BASE + 0x58)) != 0)
			return -1;

		status = training_apply_dca(config, 0, 0);
		training_frequency_error(config, status, 0x12);

		if (dmc_phy_training_slot(config->policy, training_base, level) < 0) {
			for (channel = 0; channel < 4; ++channel) {
				uint8_t *training = training_base + channel * DMC_PHY_TRAINING_SIZE;
				const uint8_t *saved = backup + channel * 0xa0 + 0x28;

				training[0x73c + level * 4] = (uint8_t)(training[0x54] - saved[0]);
				training[0x73d + level * 4] = (uint8_t)(training[0x56] - saved[2]);

				if ((readl(DMC_PHY_CH0_BASE + 0xbc) & 0x400) != 0) {
					training[0x73e + level * 4] = (uint8_t)(training[0xa4] - saved[0x50]);
					training[0x73f + level * 4] = (uint8_t)(training[0xa6] - saved[0x52]);
				}
			}
		} else if (dmc_phy_save_training(4, 2, 0x20, 15, level, training_base, config->policy, config->phy) != 0) {
			return -1;
		}
	}

	dmc_phy_set_offset(4, 2, 2, 0);

	for (channel = 0; channel < 4; ++channel)
		memcpy(training_base + channel * DMC_PHY_TRAINING_SIZE + 0x2c, backup + channel * 0xa0, 0xa0);

	if (dmc_training_dfs_with_modified_ect(config, 0, config->max_level, readl(DMC_CONTEXT_BASE + 0x58)) != 0)
		return -1;

	dmc_phy_per_dvfs_train_disable(4, saved_disable);

	return 0;
}

__attribute__((noinline)) int dmc_training_all_level_write(const dmc_training_config_t *config)
{
	uint8_t backup[0x320];
	uint8_t *training_base = (void *)(uintptr_t)DMC_PHY_TRAINING_BASE;
	volatile uint32_t *context = (void *)(uintptr_t)DMC_CONTEXT_BASE;
	uint32_t saved_disable;
	uint32_t channel;
	uint32_t level;

	memset(backup, 0, sizeof(backup));

	for (channel = 0; channel < 4; ++channel)
		memcpy(backup + channel * 0xc8, training_base + channel * DMC_PHY_TRAINING_SIZE + 0xcc, 0xc8);

	saved_disable = dmc_phy_per_dvfs_train_disable(4, 0);

	for (level = config->max_level; level < 12; ++level) {
		int slot = dmc_phy_training_slot(config->policy, training_base, level);
		uint32_t rank;

		dmc_phy_set_wr_cycle_mode(4, slot < 0 ? 0 : 1, 0, 0x1e);

		if (dmc_training_dfs_with_modified_ect(config, 3, level, context[0x58 / 4]) != 0)
			return -1;

		for (rank = 0; rank < config->selection->rank_mask && rank < 2; ++rank) {
			int64_t status = training_run_write(config, 4, rank, context[0x48 / 4], context[0x90 / 4], 0);

			training_frequency_error(config, status, 0x13);
		}

		slot = dmc_phy_training_slot(config->policy, training_base, level);

		if (slot < 0) {
			for (channel = 0; channel < 4; ++channel) {
				uint8_t *training = training_base + channel * DMC_PHY_TRAINING_SIZE;
				const uint8_t *saved = backup + channel * 0xc8 + 0x28;

				if (dmc_phy_save_training(4, 2, 0x10, 15, level, training_base, config->policy, config->phy) != 0)
					return -1;

				training[0x76c + level * 4] = (uint8_t)(training[0xf4] - saved[0]);
				training[0x76d + level * 4] = (uint8_t)(training[0xf6] - saved[2]);

				if ((readl(DMC_PHY_CH0_BASE + 0xbc) & 0x800) != 0) {
					training[0x76e + level * 4] = (uint8_t)(training[0x158] - saved[0x64]);
					training[0x76f + level * 4] = (uint8_t)(training[0x15a] - saved[0x66]);
				}
			}
		} else if (dmc_phy_save_training(4, 2, 0x40, 15, level, training_base, config->policy, config->phy) != 0) {
			return -1;
		}

		dmc_phy_set_wr_cycle_mode(4, 0, 0, 0x1e);

		for (channel = 0; channel < 4; ++channel)
			memset(training_base + channel * DMC_PHY_TRAINING_SIZE + 0xcc, 0, 0xc8);
	}

	for (channel = 0; channel < 4; ++channel)
		memcpy(training_base + channel * DMC_PHY_TRAINING_SIZE + 0xcc, backup + channel * 0xc8, 0xc8);

	if (dmc_training_dfs_with_modified_ect(config, 0, config->max_level, context[0x58 / 4]) != 0)
		return -1;

	dmc_phy_per_dvfs_train_disable(4, saved_disable);

	return 0;
}

static int training_prbs(const dmc_training_config_t *config, uint32_t channel, uint32_t rank, uint32_t latency, uint32_t type)
{
	uint32_t current;
	uint32_t bank = readl(DMC_CONTEXT_BASE + 0x90);

	dmc_training_set_dq_training(config, type, bank);
	dmc_phy_enable_prbs_training(channel, rank, latency, type);

	for (current = channel == 4 ? 0 : channel; current <= (channel == 4 ? 3 : channel); ++current)
		dmc_training_poll_prbs(config, current, type);

	dmc_phy_disable_prbs_training(channel, type);
	dmc_phy_dll_resync(channel);
	dmc_training_set_dq_training(config, 0, bank);

	return 1;
}

__attribute__((noinline)) int dmc_training_all_level_prbs(const dmc_training_config_t *config)
{
	uint32_t channel;
	uint32_t control;
	uint32_t ranks = config->selection->rank_mask == 3 ? 2 : 1;

	if (ect_timing_entry_read32(config->selection->phy_timing, config->selection->ect_level, 0, &control) != 0)
		return -1;

	if ((control & 0xc00) != 0xc00)
		ranks = 1;

	for (channel = 0; channel < 4; ++channel) {
		uint8_t *training = (void *)(uintptr_t)(DMC_PHY_TRAINING_BASE + channel * DMC_PHY_TRAINING_SIZE);
		uint32_t rank;

		for (rank = 0; rank < ranks; ++rank) {
			uint16_t offsets[2];
			uint32_t latency = (readl(DMC_MC_CH0_BASE + 0x58) >> 16) & 255;

			training_prbs(config, channel, rank, latency, 0x80);
			dmc_phy_get_prbs_offset(channel, 0, offsets);
			memcpy(training + 0x7c4 + rank * 4, offsets, sizeof(offsets));
			latency = (readl(DMC_MC_CH0_BASE + 0x58) >> 16) & 255;
			training_prbs(config, channel, rank, latency, 0x100);
			dmc_phy_get_prbs_offset(channel, 1, offsets);
			memcpy(training + 0x7cc + rank * 4, offsets, sizeof(offsets));
			dmc_phy_clear_prbs_value(channel);
			dmc_phy_dll_resync(channel);
		}
	}

	return 0;
}

int dmc_training_all_levels(const dmc_training_config_t *config)
{
	volatile uint32_t *context = (void *)(uintptr_t)DMC_CONTEXT_BASE;

	if (config->policy->enable_all_lv_read_trn != 0) {
		++context[0x48 / 4];

		if (dmc_training_all_level_read(config) != 0)
			return -1;
	}

	if (config->policy->enable_all_lv_write_trn != 0) {
		++context[0x48 / 4];

		if (dmc_training_all_level_write(config) != 0)
			return -1;

		if (config->policy->enable_wr_cycle_trn != 0)
			context[0x98 / 4] = 1;
	}

	return 0;
}

__attribute__((noinline)) int dmc_training_wck2dqi(const dmc_training_config_t *config)
{
	uint8_t backup[0x320];
	uint8_t low_voltage[0x320];
	uint8_t *training_base = (void *)(uintptr_t)DMC_PHY_TRAINING_BASE;
	volatile uint32_t *context = (void *)(uintptr_t)DMC_CONTEXT_BASE;
	uint32_t cycle_disable = context[0x98 / 4];
	uint32_t channel;
	uint32_t ranks;

	memset(backup, 0, sizeof(backup));
	context[0x98 / 4] = 0;

	for (channel = 0; channel < 4; ++channel)
		memcpy(backup + channel * 0xc8, training_base + channel * DMC_PHY_TRAINING_SIZE + 0xcc, 0xc8);

	memset(low_voltage, 0, sizeof(low_voltage));

	if (dmc_set_vdd2l_margin(config->selection, 0xfde80) != 0)
		return -1;

	if (training_apply_dca(config, 1, 0) != 0)
		dmc_error_halt(0x19, config->diagnostics);

	dmc_phy_save_training(4, 2, 0x10, 15, config->max_level, training_base, config->policy, config->phy);

	for (channel = 0; channel < 4; ++channel)
		memcpy(low_voltage + channel * 0xc8, training_base + channel * DMC_PHY_TRAINING_SIZE + 0xcc, 0xc8);

	if (dmc_set_vdd2l_margin(config->selection, 0x100590) != 0)
		return -1;

	if (training_apply_dca(config, 1, 0) != 0)
		dmc_error_halt(0x19, config->diagnostics);

	dmc_phy_save_training(4, 2, 0x10, 15, config->max_level, training_base, config->policy, config->phy);
	ranks = config->selection->rank_mask == 3 ? 2 : 1;

	for (channel = 0; channel < 4; ++channel) {
		uint8_t *training = training_base + channel * DMC_PHY_TRAINING_SIZE;
		uint32_t rank;

		for (rank = 0; rank < ranks; ++rank) {
			uint32_t sample;

			for (sample = 0; sample < 2; ++sample) {
				uint32_t lane;

				for (lane = 0; lane < 9; ++lane) {
					uint32_t offset = rank * 0x64 + lane * 4 + sample * 2;

					training[0x79c + rank * 20 + lane * 2 + sample] = (uint8_t)(low_voltage[channel * 0xc8 + offset] - training[0xcc + offset]);
				}
			}
		}
	}

	for (channel = 0; channel < 4; ++channel)
		memcpy(training_base + channel * DMC_PHY_TRAINING_SIZE + 0xcc, backup + channel * 0xc8, 0xc8);

	context[0x98 / 4] = cycle_disable;

	return 0;
}

__attribute__((noinline)) int dmc_training_finish(const dmc_training_config_t *config)
{
	volatile uint32_t *context = (void *)(uintptr_t)DMC_CONTEXT_BASE;

	++context[0x48 / 4];

	if (dmc_training_all_level_prbs(config) != 0)
		return -1;

	if (config->policy->enable_wck2dqi_trn != 0 && dmc_training_wck2dqi(config) != 0)
		return -1;

	return dmc_phy_restore_training(4, 2, config->max_level, (void *)(uintptr_t)DMC_PHY_TRAINING_BASE, config->policy, config->phy, context[0x98 / 4]);
}

int dmc_phy_enable_training(uint32_t channel, const dmc_phy_timing_t *boot)
{
	uintptr_t source;
	uintptr_t destination;
	uint32_t control;

	if (channel > 4 || boot == 0)
		return -1;

	source = DMC_PHY_CH0_BASE + (channel == 4 ? 0 : channel) * 0x100000;
	destination = channel == 4 ? DMC_PHY_COMMON_BASE : source;
	control = readl(source + DMC_PHY_CAL_CON0_OFFSET);

	if ((boot->con[6] & 15) == 0 && (boot->con[2] & (1 << 30)) != 0)
		control |= 2;
	else
		control &= ~2;

	writel(control | 0x28, destination + DMC_PHY_CAL_CON0_OFFSET);

	return 0;
}

int dmc_training_begin(const dmc_phy_timing_t *boot, int32_t dq_offset)
{
	if (boot == 0)
		return -1;

	dmc_phy_set_offset(4, 2, 2, dq_offset);
	dmc_phy_dll_resync(4);

	return dmc_phy_enable_training(4, boot);
}

int dmc_high_frequency_prepare(uint16_t initial_dll_lock[4], const dmc_poll_service_t *poll)
{
	uint32_t channel;

	if (initial_dll_lock == 0 || poll == 0 || poll->poll == 0)
		return -1;

	for (channel = 0; channel < 4; ++channel) {
		dmc_phy_dll_enable(channel);
		dmc_phy_dll_check_locked(channel, poll);
		initial_dll_lock[channel] = (uint16_t)dmc_phy_dll_get_lock_value(channel, -2);
	}

	return dmc_phy_clkm_cg_enable(4, 1);
}
