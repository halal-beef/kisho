#include <drivers/acpm/acpm.h>
#include <drivers/acpm/acpm_layout.h>
#include <drivers/acpm/acpm_mailbox.h>
#include <boot/boot.h>
#include <drivers/chipid/chipid.h>
#include <drivers/dmc/dmc.h>
#include <drivers/dmc/dmc_diagnostics.h>
#include <drivers/dmc/dmc_dram.h>
#include <drivers/dmc/dmc_identification.h>
#include <drivers/dmc/dmc_layout.h>
#include <drivers/dmc/dmc_log.h>
#include <drivers/dmc/dmc_low_frequency.h>
#include <drivers/dmc/dmc_mc.h>
#include <drivers/dmc/dmc_phy.h>
#include <drivers/dmc/dmc_poll.h>
#include <drivers/dmc/dmc_postset.h>
#include <drivers/dmc/dmc_timing.h>
#include <drivers/dmc/dmc_timing_state.h>
#include <drivers/dmc/dmc_training.h>
#include <drivers/ect/ect.h>
#include <core/memory.h>
#include <arch/mmio.h>
#include <drivers/pmu/pmu_regs.h>
#include <drivers/dmc/retention.h>
#include <arch/smc.h>
#include <soc/sysreg.h>
#include <drivers/uart/uart.h>

static dmc_context_t g_dmc_context;
static ect_timing_set_t g_dmc_timing_set;
static dmc_timing_selection_t g_dmc_timing_selection;
static dmc_training_log_t g_dmc_training_log;

static dmc_phy_timing_t g_dmc_phy_timing;
static dmc_phy_policy_t g_dmc_phy_policy;
static dmc_diagnostics_t g_dmc_diagnostics;
static dmc_dram_info_t g_dmc_dram_info;

static volatile uint8_t *dmc_phy_training_record(uint32_t channel)
{
	return (volatile uint8_t *)(uintptr_t)(DMC_PHY_TRAINING_BASE + (uintptr_t)channel * DMC_PHY_TRAINING_SIZE);
}

static uint32_t dmc_training_crc(void)
{
	volatile const uint8_t *data = (volatile const uint8_t *)(uintptr_t)DMC_PHY_TRAINING_BASE;
	uint32_t crc = 0;
	uint32_t index;

	for (index = 0; index < DMC_PHY_TRAINING_TOTAL_SIZE; ++index) {
		uint32_t shift = 8 - (index & 7);
		uint32_t byte = data[index];

		crc ^= (byte << shift) | (byte >> (index & 7));
	}

	return crc;
}

static int dmc_training_data_is_valid(uint32_t reset_status)
{
	volatile uint32_t *saved_crc = (volatile uint32_t *)(uintptr_t)(DMC_CONTEXT_BASE + DMC_CONTEXT_CRC_OFFSET);

	return ((reset_status & 0x10000) == 0 && readl(PMU_BASE + 0x09b8) == DMC_PHY_TRAINING_MARKER && *saved_crc == dmc_training_crc());
}

static void dmc_init_training_data(uint32_t reset_status)
{
	static const uint16_t level_offsets[DMC_PHY_TRAINING_COUNT] = {
		DMC_PHY_LEVEL0_OFFSET, DMC_PHY_LEVEL1_OFFSET,
		DMC_PHY_LEVEL2_OFFSET, DMC_PHY_LEVEL3_OFFSET
	};
	uint32_t channel;
	uint32_t level;

	if (dmc_training_data_is_valid(reset_status)) {
		g_dmc_context.training_data_valid = 1;
		return;
	}

	memset((void *)(uintptr_t)DMC_CONTEXT_BASE, 0, 44);
	memset((void *)(uintptr_t)(DMC_CONTEXT_BASE + 0x30), 0, 32);
	memset((void *)(uintptr_t)(DMC_CONTEXT_BASE + 0x58), 0, 7080);

	for (channel = 0; channel < DMC_PHY_TRAINING_COUNT; ++channel) {
		volatile uint8_t *record = dmc_phy_training_record(channel);

		memset((void *)record, 0, DMC_PHY_TRAINING_SIZE);
		writel((uint32_t)((uintptr_t)record - ACPM_FRAMEWORK_DST), DMC_CONTEXT_BASE + DMC_CONTEXT_PHY_MARKERS_OFFSET + channel * sizeof(uint32_t));

		for (level = 0; level < DMC_PHY_TRAINING_COUNT; ++level)
			record[level_offsets[level]] = (uint8_t)level;
	}

	g_dmc_context.training_data_valid = 0;
}

static void dmc_set_phase(dmc_phase_t phase)
{
	g_dmc_context.phase = phase;
}

const dmc_context_t *dmc_context(void)
{
	return &g_dmc_context;
}

const dmc_training_log_t *dmc_training_log(void)
{
	return &g_dmc_training_log;
}

const ect_timing_set_t *dmc_timing_set(void)
{
	return &g_dmc_timing_set;
}

const dmc_timing_selection_t *dmc_timing_selection(void)
{
	return &g_dmc_timing_selection;
}

static void dmc_store_identifiers(void)
{
	volatile uint8_t *lot = (volatile uint8_t *)(uintptr_t)(DMC_CONTEXT_BASE + DMC_CONTEXT_LOT_OFFSET);
	uint32_t unique_id;
	uint32_t reversed = 0;
	uint32_t index;
	uint32_t encoded;

	writel(DMC_COMPAT_COMMIT_ID, DMC_CONTEXT_BASE + DMC_CONTEXT_COMMIT_OFFSET);
	unique_id = chipid_unique_low();

	for (index = 0; index < 32; ++index) {
		reversed = (reversed << 1) | (unique_id & 1);
		unique_id >>= 1;
	}

	encoded = (reversed >> 11) & 0x1fffff;

	for (index = 4; index != 0; --index) {
		uint32_t digit = encoded % 36;

		lot[index] = (uint8_t)(digit < 10 ? digit + '0' : digit + '7');
		encoded /= 36;
	}

	lot[0] = 'N';
	lot[5] = 0;
}

int dmc_soc_preset(void)
{
	volatile uint32_t *timing_set = (volatile uint32_t *)(uintptr_t)(DMC_CONTEXT_BASE + 0x90);
	uint32_t bus0;

	uart_init(26000000, 115200);
	dmc_init_training_data(g_dmc_context.reset_status);
	dmc_store_identifiers();
	*timing_set = 0;
	bus0 = readl(DMC_BUS0_DVFS_FLAG);
	writel(bus0 & ~1, DMC_BUS0_DVFS_FLAG);
	dmc_training_log_init(&g_dmc_training_log);
	writel(0x3fec8000, DMC_CORE_CTRL);
	writel(0xbffff9ff, DMC_SYSREG_CORE_DRCG);
	writel(0x1f, DMC_SYSREG_MIF0_DRCG);
	writel(0x1f, DMC_SYSREG_MIF1_DRCG);
	writel(0x1f, DMC_SYSREG_MIF2_DRCG);
	writel(0x1f, DMC_SYSREG_MIF3_DRCG);
	writel(0x20007, DMC_SYSREG_BUS0_DRCG);
	writel(0x10000013, DMC_SYSREG_BUS1_DRCG);

	return 0;
}

static uint32_t dmc_boot_device_index(void)
{
	uint32_t selector = boot_get_second_boot_selector();

	return (selector >> ((selector & 7) << 2)) & 0xf;
}

static void dmc_configure_phy(dmc_phy_config_t *phy, uint64_t config_key, uint32_t frequency_mhz, uint32_t rank_mask)
{
	phy->settings = dmc_phy_default_settings();
	phy->policy = &g_dmc_phy_policy;
	phy->boot = &g_dmc_phy_timing;
	phy->target = &g_dmc_phy_timing;
	phy->ect_key = config_key;
	phy->frequency_mhz = frequency_mhz;
	phy->rank_mask = rank_mask;
	phy->mr3 = dmc_dram_lookup_mr(&g_dmc_timing_selection, 3);
}

static dmc_status_t dmc_probe_dram(dmc_boot_result_t *result, uint64_t config_key)
{
	dmc_poll_runtime_t runtime = { 1, dmc_poll_timeout, &g_dmc_diagnostics };
	dmc_poll_service_t poll = { dmc_poll_register, &runtime };
	dmc_phy_config_t phy;
	dmc_identification_config_t config;
	uint8_t using_fuses;
	uint32_t target_result;
	uint32_t mismatch;
	int probe;

	if (dmc_phy_read_parameters(&g_dmc_timing_selection, &g_dmc_phy_timing, &g_dmc_phy_policy) != 0)
		return DMC_STATUS_ECT_UNSUPPORTED;

	dmc_configure_phy(&phy, config_key, result->boot_frequency_mhz, g_dmc_timing_selection.rank_mask);
	g_dmc_diagnostics.log = &g_dmc_training_log;
	g_dmc_diagnostics.uart_available = 1;

	config.timing = &g_dmc_timing_selection;
	config.phy = &phy;
	config.poll = &poll;
	config.dram_size = result->dram_size;
	config.soc_main_revision = (uint32_t)(config_key >> 48) & 0xf;
	config.dfi_control = 0x01020322;

	writel(5, DMC_CONTEXT_BASE + 0x48);
	dmc_set_phase(DMC_PHASE_IDENTIFICATION_PRESET);

	if (dmc_preset_for_identification(&config, &using_fuses, &target_result) != 0)
		return DMC_STATUS_HARDWARE_FAILURE;

	writel(6, DMC_CONTEXT_BASE + 0x48);
	dmc_set_phase(DMC_PHASE_MRW_PROBE);
	probe = dmc_dram_examine_mrw(g_dmc_context.dram_mrw_probe);
	memcpy((void *)(uintptr_t)(DMC_CONTEXT_BASE + 0x180), g_dmc_context.dram_mrw_probe, sizeof(g_dmc_context.dram_mrw_probe));

	if (probe != 0)
		dmc_error_halt(2, &g_dmc_diagnostics);

	writel(7, DMC_CONTEXT_BASE + 0x48);
	dmc_set_phase(DMC_PHASE_DRAM_IDENTIFICATION);

	if (dmc_identify_dram(&g_dmc_dram_info, &result->dram_size, &mismatch) != 0)
		dmc_error_halt(3, &g_dmc_diagnostics);

	return DMC_STATUS_OK;
}

static void dmc_configure_training(dmc_training_config_t *training, const dmc_boot_result_t *result, uint64_t *config_key)
{
	training->timings = &g_dmc_timing_set;
	training->selection = &g_dmc_timing_selection;
	training->phy = &g_dmc_phy_timing;
	training->policy = &g_dmc_phy_policy;
	training->ect_key = config_key;
	training->diagnostics = &g_dmc_diagnostics;
	training->max_level = result->max_mif_level;
	training->boot_level = result->boot_mif_level;
	training->reset_status = result->reset_status;
}

static dmc_status_t dmc_run_training(const dmc_boot_result_t *result, uint64_t *config_key)
{
	dmc_poll_runtime_t runtime = { 1, dmc_poll_timeout, &g_dmc_diagnostics };
	dmc_poll_service_t poll = { dmc_poll_register, &runtime };
	dmc_training_config_t training;

	writel(11, DMC_CONTEXT_BASE + 0x48);
	dmc_set_phase(DMC_PHASE_HIGH_FREQUENCY_TRAINING);

	if (dmc_high_frequency_prepare(g_dmc_context.initial_dll_lock, &poll) != 0)
		return DMC_STATUS_HARDWARE_FAILURE;

	g_dmc_context.training_update_required = (uint32_t)dmc_training_cache_needs_update(result->boot_frequency_mhz);

	if ((g_dmc_context.training_update_required != 0 || g_dmc_phy_policy.enable_storage_saving != 1) && g_dmc_context.training_data_valid == 0) {
		g_dmc_context.training_dq_offset = 15;
		writel(15, DMC_CONTEXT_BASE + 0x44);

		if (acpm_mif_set_frequency(result->max_mif_level, 1) != 0)
			return DMC_STATUS_HARDWARE_FAILURE;

		if (dmc_training_begin(&g_dmc_phy_timing, (int32_t)g_dmc_context.training_dq_offset) != 0)
			return DMC_STATUS_HARDWARE_FAILURE;

		dmc_configure_training(&training, result, config_key);

		if (dmc_training_start_advanced_read(&training, result->max_mif_level) != 0 || dmc_training_start_advanced_write(&training, result->max_mif_level) != 0 || dmc_training_save_base(&training) != 0 || dmc_training_all_levels(&training) != 0 || dmc_training_finish(&training) != 0)
			return DMC_STATUS_ECT_UNSUPPORTED;
	} else {
		dmc_configure_training(&training, result, config_key);

		if (dmc_training_restore_cached(&training, g_dmc_context.training_data_valid) != 0)
			return DMC_STATUS_HARDWARE_FAILURE;
	}

	return DMC_STATUS_OK;
}

static dmc_status_t dmc_post_training_setup(const dmc_boot_result_t *result, uint64_t *config_key)
{
	dmc_phy_config_t phy;
	dmc_training_config_t training;

	dmc_phy_clkm_cg_enable(4, 0);
	dmc_configure_phy(&phy, *config_key, result->boot_frequency_mhz, g_dmc_dram_info.rank_mask);
	writel(readl(DMC_CONTEXT_BASE + 0x48) + 1, DMC_CONTEXT_BASE + 0x48);
	dmc_set_phase(DMC_PHASE_POSTSET);

	if (dmc_phy_ca_preset(4, &phy) != 0 || dmc_mc_enable_aref(4) < 0 || dmc_mc_enable_low_power(4, *config_key, phy.rank_mask) != 0 || dmc_mc_postset(4, *config_key, &g_dmc_timing_selection) != 0)
		return DMC_STATUS_HARDWARE_FAILURE;

	dmc_configure_training(&training, result, config_key);

	if (dmc_training_cache_needs_update(result->boot_frequency_mhz) != 0 && g_dmc_phy_policy.enable_storage_saving != 0 && g_dmc_context.training_data_valid == 0 && dmc_training_save_result(&training) != 0)
		return DMC_STATUS_HARDWARE_FAILURE;

	if (dmc_soc_postset(&training, result->dram_size) != 0)
		return DMC_STATUS_ECT_UNSUPPORTED;

	return DMC_STATUS_OK;
}

dmc_status_t dmc_initialize(dmc_boot_result_t *result)
{
	ect_image_view_t ect;
	ect_timing_set_t timing_set;
	dmc_phy_config_t phy;
	dmc_status_t status;
	uint64_t config_key;

	if (result == 0)
		return DMC_STATUS_INVALID_INPUT;

	result->dram_size = 0;

	if (acpm_get_mif_boot_config(&result->boot_frequency_mhz, &result->max_mif_level, &result->boot_mif_level) != 0)
		return DMC_STATUS_INVALID_INPUT;

	result->wakeup_status = readl(PMU_WAKEUP_STATUS);
	result->reset_status = readl(PMU_RESET_STATUS);
	result->boot_device = dmc_boot_device_index();

	g_dmc_context.phase = DMC_PHASE_RESET_STATE;
	g_dmc_context.reset_status = result->reset_status;
	g_dmc_context.failure_code = 0;
	g_dmc_context.training_data_valid = 0;
	g_dmc_context.dram_mrw_probe[0] = 0;
	g_dmc_context.dram_mrw_probe[1] = 0;
	g_dmc_context.dram_mrw_probe[2] = 0;
	g_dmc_context.dram_mrw_probe[3] = 0;
	g_dmc_context.ect_link_key = 0;
	g_dmc_context.ect_level_count = 0;
	g_dmc_context.ect_timing_count = 0;
	g_dmc_context.ect_module_count = 0;

	if (dmc_soc_preset() != 0) {
		g_dmc_context.failure_code = 1;
		dmc_set_phase(DMC_PHASE_UNAVAILABLE);

		return DMC_STATUS_HARDWARE_FAILURE;
	}

	dmc_set_phase(DMC_PHASE_SOC_PRESET);
	writel(4, DMC_CONTEXT_BASE + 0x48);

	if (ect_open_embedded(&ect) != 0 || dmc_load_timing_state(&ect, DMC_ECT_LINK_KEY, &timing_set, &config_key) != 0) {
		g_dmc_context.failure_code = 2;
		dmc_set_phase(DMC_PHASE_UNAVAILABLE);

		return DMC_STATUS_ECT_UNSUPPORTED;
	}

	memcpy(&g_dmc_timing_set, &timing_set, sizeof(g_dmc_timing_set));
	dmc_set_phase(DMC_PHASE_ECT_LOW_FREQUENCY);
	g_dmc_context.ect_link_key = timing_set.link_key;
	g_dmc_context.ect_level_count = timing_set.level_count;
	g_dmc_context.ect_timing_count = timing_set.module_count + 1;
	g_dmc_context.ect_module_count = timing_set.module_count;

	if (dmc_prepare_timing_state(&g_dmc_timing_set, result->boot_mif_level, readl(DMC_CONTEXT_BASE + 0x58), result->reset_status, &g_dmc_timing_selection, &config_key) != 0) {
		g_dmc_context.failure_code = 3;
		dmc_set_phase(DMC_PHASE_UNAVAILABLE);

		return DMC_STATUS_ECT_UNSUPPORTED;
	}

	status = dmc_probe_dram(result, config_key);

	if (status != DMC_STATUS_OK)
		return status;

	writel(8, DMC_CONTEXT_BASE + 0x48);
	dmc_set_phase(DMC_PHASE_ECT_TARGET_FREQUENCY);

	if (dmc_load_timing_state(&ect, g_dmc_dram_info.ect_key[0], &g_dmc_timing_set, &config_key) != 0 || dmc_prepare_timing_state(&g_dmc_timing_set, result->boot_mif_level, readl(DMC_CONTEXT_BASE + 0x58), result->reset_status, &g_dmc_timing_selection, &config_key) != 0)
		return DMC_STATUS_ECT_UNSUPPORTED;

	if (dmc_apply_voltage_margin(&g_dmc_timing_selection, result->max_mif_level, result->boot_mif_level, (void *)acpm_runtime()->parameter_base, ACPM_PARAMETER_SIZE) != 0)
		return DMC_STATUS_INVALID_INPUT;

	if (dmc_phy_read_parameters(&g_dmc_timing_selection, &g_dmc_phy_timing, &g_dmc_phy_policy) != 0)
		return DMC_STATUS_ECT_UNSUPPORTED;

	dmc_configure_phy(&phy, config_key, result->boot_frequency_mhz, g_dmc_dram_info.rank_mask);
	writel(9, DMC_CONTEXT_BASE + 0x48);
	dmc_set_phase(DMC_PHASE_LOW_FREQUENCY_INIT);

	if (dmc_low_frequency_init(&g_dmc_timing_selection, &phy, (uint32_t)(config_key >> 48) & 15, result->dram_size) != 0)
		return DMC_STATUS_HARDWARE_FAILURE;

	writel(10, DMC_CONTEXT_BASE + 0x48);
	dmc_set_phase(DMC_PHASE_DVFS_TO_BOOT);

	if (dmc_dvfs_to_boot_frequency((void *)acpm_runtime()->parameter_base, ACPM_PARAMETER_SIZE, g_dmc_dram_info.rank_mask) != 0)
		return DMC_STATUS_HARDWARE_FAILURE;

	status = dmc_run_training(result, &config_key);

	if (status != DMC_STATUS_OK)
		return status;

	status = dmc_post_training_setup(result, &config_key);

	if (status != DMC_STATUS_OK)
		return status;

	writel(readl(DMC_CONTEXT_BASE + 0x48) + 1, DMC_CONTEXT_BASE + 0x48);
	dmc_mc_init_done(4, 1);
	writel(readl(DMC_CONTEXT_BASE + 0x48) + 1, DMC_CONTEXT_BASE + 0x48);
	dmc_set_phase(DMC_PHASE_SANITY_CHECK);

	if (dmc_mc_dram_sanity_check((volatile void *)(uintptr_t)readl(PMU_DREX_CALIBRATION0)) != 0)
		dmc_error_halt(0x1a, &g_dmc_diagnostics);

	acpm_mif_set_frequency(result->boot_mif_level, 1);
	writel(readl(DMC_CONTEXT_BASE + 0x48) + 1, DMC_CONTEXT_BASE + 0x48);

	if (dmc_boot_device_index() == 4)
	{
		smc_call(0x82000301, (uintptr_t)"BL2 Pass", 8, 0, 0);
		dmc_usb_dram_report(&g_dmc_diagnostics, &g_dmc_dram_info, result->dram_size);
	}

	uart_puts("\nDMC Done \n\n");
	dmc_set_phase(DMC_PHASE_COMPLETE);

	return DMC_STATUS_OK;
}
