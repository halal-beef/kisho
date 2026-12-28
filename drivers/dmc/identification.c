#include <drivers/clock/clock.h>
#include <drivers/dmc/dmc_dram.h>
#include <drivers/dmc/dmc_identification.h>
#include <drivers/dmc/dmc_mc.h>
#include <drivers/dmc/dmc_phy.h>
#include <drivers/mct/mct.h>
#include <drivers/pmu/pmu.h>

int dmc_preset_for_identification(const dmc_identification_config_t *config, uint8_t *using_zq_fuses, uint32_t *target_result)
{
	uint32_t mr18;
	int status;

	if (config == 0 || config->timing == 0 || config->phy == 0 || config->phy->settings == 0 || config->phy->policy == 0 || config->phy->boot == 0 || config->phy->target == 0 || config->poll == 0 || config->poll->poll == 0 || using_zq_fuses == 0 || target_result == 0)
		return -1;

	if (dmc_mc_preset(4, 0, config->soc_main_revision, config->phy->ect_key, config->timing) != 0 || dmc_phy_preset(4, 0, config->phy) != 0 || dmc_phy_set_offset(4, 0, 2, 0x134) < 0 || dmc_phy_set_offset(4, 1, 2, 0x334) < 0)
		return -1;

	status = dmc_ap_zq_calibration(config->poll, using_zq_fuses);

	if (status != 0)
		return status;

	if (dmc_mc_dfi_preset(4, config->dfi_control) < 0 || dmc_phy_dll_disable(4, 751) < 0 || dmc_phy_dll_resync(4) < 0)
		return -1;

	status = dmc_mc_dfi_init(4, config->poll);

	if (status != 1)
		return status < 0 ? status : -1;

	clock_top_dmc_pll_set(0);

	if (pmu_dram_reset(0) < 0 || dmc_mc_ctrl_cke(4, 3, 0) < 0)
		return -1;

	mct_udelay(200);

	if (pmu_dram_reset(1) < 0)
		return -1;

	mct_udelay(2000);

	if (dmc_mc_ctrl_dram_clk(4, 0) < 0)
		return -1;

	mct_udelay(1);

	if (dmc_mc_set_tz(config->timing, config->phy->ect_key, config->dram_size) != 0 || dmc_mc_ctrl_cke(4, 3, 1) < 0)
		return -1;

	mct_udelay(2);

	if (dmc_mc_ctrl_cke(4, 3, 0) < 0)
		return -1;

	mct_udelay(2);

	if (dmc_dram_preset(config->timing, 0, 0) != 0)
		return -1;

	mr18 = dmc_dram_lookup_mr(config->timing, 0x12);

	if ((mr18 & 0x10) != 0) {
		status = dmc_mc_command_wck2ck_sync(4, 3, config->phy->rank_mask);

		if (status < 0)
			return status;

		*target_result = (uint32_t)status;
	} else {
		*target_result = mr18;
	}

	return 0;
}
